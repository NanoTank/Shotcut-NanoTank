// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include "scrolltextproducerwidget.h"
#include "src/mainwindow.h"
#include "src/mltcontroller.h"
#include "src/qmltypes/colordialog.h"
#include "src/models/multitrackmodel.h"
#include "src/docks/timelinedock.h"
#include <Mlt.h>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QGroupBox>
#include <QDateTime>
#include <QKeyEvent>
#include <QContextMenuEvent>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFontComboBox>
#include <QFontDatabase>
#include <QFontInfo>
#include <QFormLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPushButton>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QStringConverter>
#include <QTextEdit>
#include "scrolltexthtml.h"
#include <QToolBar>
#include <QUndoStack>
#include <QVBoxLayout>
#include <cmath>

namespace {
ScrollText::State readState(Mlt::Producer &producer)
{
    double speed = producer.get_double("scrolltext.speed");
    if (!std::isfinite(speed) || speed <= 0) speed = 80;
    return {QString::fromUtf8(producer.get("scrolltext.html")), speed,
            ScrollText::readShadow(producer.get_properties()),
            ScrollText::readMotion(producer.get_properties()),
            QString::fromUtf8(producer.get("scrolltext.import.original")),
            QByteArray::fromBase64(producer.get("scrolltext.import.bytes"))};
}
// Like Shotcut's filter commands, resolve the live graph on every undo/redo.
// The UUID survives timeline UndoHelper reconstruction; no widget or clip-row
// pointer is retained in history. Cuts use their underlying source producer.
class FindSource : public Mlt::Parser
{
    QUuid m_uuid;
public:
    Mlt::Producer result;
    explicit FindSource(const QUuid &uuid) : m_uuid(uuid) {}
    int on_start_producer(Mlt::Producer *producer) override
    {
        auto parent = producer->parent();
        if (MLT.uuid(parent) == m_uuid) { result = parent; return 1; }
        return 0;
    }
    int on_start_playlist(Mlt::Playlist *p) override { return on_start_producer(p); }
    int on_start_tractor(Mlt::Tractor *p) override { return on_start_producer(p); }
    int on_start_chain(Mlt::Chain *p) override { return on_start_producer(p); }
    int on_end_producer(Mlt::Producer *) override { return 0; }
    int on_end_playlist(Mlt::Playlist *) override { return 0; }
    int on_end_tractor(Mlt::Tractor *) override { return 0; }
    int on_end_chain(Mlt::Chain *) override { return 0; }
    int on_start_multitrack(Mlt::Multitrack *) override { return 0; }
    int on_end_multitrack(Mlt::Multitrack *) override { return 0; }
    int on_start_track() override { return 0; }
    int on_end_track() override { return 0; }
    int on_start_filter(Mlt::Filter *) override { return 0; }
    int on_end_filter(Mlt::Filter *) override { return 0; }
    int on_start_transition(Mlt::Transition *) override { return 0; }
    int on_end_transition(Mlt::Transition *) override { return 0; }
    int on_start_link(Mlt::Link *) override { return 0; }
    int on_end_link(Mlt::Link *) override { return 0; }

};
Mlt::Producer findSource(const QUuid &uuid)
{
    FindSource parser(uuid);
    if (MAIN.isMultitrackValid()) parser.start(*MAIN.multitrack());
    if (!parser.result.is_valid() && MAIN.playlist()) parser.start(*MAIN.playlist());
    if (!parser.result.is_valid() && MLT.producer()) parser.start(*MLT.producer());
    if (!parser.result.is_valid() && MLT.savedProducer()) parser.start(*MLT.savedProducer());
    return parser.result;
}
class EditCommand : public QUndoCommand
{
    QUuid m_uuid;
    ScrollText::State m_before, m_after;
    QString m_kind;
    qint64 m_time;
    void apply(const ScrollText::State &state)
    {
        auto target = findSource(m_uuid);
        if (!target.is_valid()) return;
        // get_frame uses the same service lock. HTML and speed enter each
        // frame snapshot together; worker layout never runs under this lock.
        mlt_service_lock(target.get_service());
        target.set("scrolltext.html", state.html.toUtf8().constData());
        target.set("scrolltext.import.original", state.originalHtml.toUtf8().constData());
        target.set("scrolltext.import.bytes", state.originalBytes.toBase64().constData());
        target.set("scrolltext.speed", state.speed);
        ScrollText::writeShadow(target.get_properties(), state.shadow);
        ScrollText::writeMotion(target.get_properties(), state.motion);
        mlt_service_unlock(target.get_service());
        QMetaObject::invokeMethod(&MAIN, "onProducerModified", Qt::DirectConnection);
        emit MAIN.timelineDock()->model()->modified();
    }
public:
    EditCommand(const QUuid &uuid, const ScrollText::State &before,
                const ScrollText::State &after, const QString &kind)
        : m_uuid(uuid), m_before(before), m_after(after), m_kind(kind),
          m_time(QDateTime::currentMSecsSinceEpoch())
    { setText(QObject::tr("Edit ScrollText")); }
    int id() const override { return 1701; }
    bool mergeWith(const QUndoCommand *command) override
    {
        auto other = dynamic_cast<const EditCommand *>(command);
        if (!other || other->m_uuid != m_uuid || m_kind != other->m_kind
            || m_kind != "typing" || other->m_time - m_time > 1000
            || !(m_after == other->m_before)) return false;
        m_after = other->m_after;
        m_time = other->m_time;
        return true;
    }
    void undo() override { apply(m_before); }
    void redo() override { apply(m_after); }
};
class Editor : public QTextEdit
{
public:
    std::function<void(const QString &)> importContent;
    explicit Editor(QWidget *parent) : QTextEdit(parent)
    {
        setDocument(new ScrollText::Document(this));
        setUndoRedoEnabled(true);
        setAcceptDrops(false); // HTML comes through the offline importer/paste path.
    }
    void insertFromMimeData(const QMimeData *data) override
    {
        if (data->hasHtml() && importContent) importContent(data->html());
        else if (data->hasText()) insertPlainText(data->text());
    }
    void keyPressEvent(QKeyEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
};
void Editor::keyPressEvent(QKeyEvent *event)
{
    if (isUndoRedoEnabled()) { QTextEdit::keyPressEvent(event); return; }
    if (event->matches(QKeySequence::Undo)) MAIN.undoStack()->undo();
    else if (event->matches(QKeySequence::Redo)) MAIN.undoStack()->redo();
    else QTextEdit::keyPressEvent(event);
}
void Editor::contextMenuEvent(QContextMenuEvent *event)
{
    if (isUndoRedoEnabled()) {
        std::unique_ptr<QMenu> menu(createStandardContextMenu());
        menu->exec(event->globalPos());
        return;
    }
    QMenu menu(this);
    auto *undo = menu.addAction(tr("Undo"), MAIN.undoStack(), &QUndoStack::undo);
    undo->setEnabled(MAIN.undoStack()->canUndo());
    auto *redo = menu.addAction(tr("Redo"), MAIN.undoStack(), &QUndoStack::redo);
    redo->setEnabled(MAIN.undoStack()->canRedo());
    menu.addSeparator();
    menu.addAction(tr("Cut"), this, &QTextEdit::cut);
    menu.addAction(tr("Copy"), this, &QTextEdit::copy);
    menu.addAction(tr("Paste"), this, &QTextEdit::paste);
    menu.addAction(tr("Select All"), this, &QTextEdit::selectAll);
    menu.exec(event->globalPos());
}
} // namespace

ScrollTextProducerWidget::ScrollTextProducerWidget(QWidget *parent) : QWidget(parent)
{
    setObjectName("ScrollTextProducerWidget");
    auto *layout = new QVBoxLayout(this);
    m_editor = new Editor(this);
    m_editor->setObjectName("scrolltextEditor");
    m_editor->setMinimumHeight(240);
    // Dark editing canvas keeps the default white credits readable.
    m_editor->setStyleSheet("QTextEdit { background: #303030; color: white; }");
    auto *fontRow = new QHBoxLayout;
    m_family = new QFontComboBox(this);
    m_family->setObjectName("scrolltextFont");
    fontRow->addWidget(m_family, 1);
    m_size = new QDoubleSpinBox(this);
    m_size->setObjectName("scrolltextFontSize");
    m_size->setRange(1, 1000);
    m_size->setSuffix(tr(" pt"));
    m_size->setKeyboardTracking(false);
    fontRow->addWidget(m_size);
    layout->addLayout(fontRow);
    auto *tools = new QToolBar(this);
    tools->setIconSize(QSize(16, 16));
    layout->addWidget(tools);
    for (const auto &name : {QString("Bold"), QString("Italic"), QString("Underline")}) {
        auto *action = tools->addAction(name == "Bold" ? tr("Bold") : name == "Italic" ? tr("Italic") : tr("Underline"));
        action->setObjectName("scrolltext" + name);
        action->setCheckable(true);
        connect(action, &QAction::triggered, this, [this, name](bool checked) {
            QTextCharFormat format;
            if (name == "Bold") format.setFontWeight(checked ? QFont::Bold : QFont::Normal);
            if (name == "Italic") format.setFontItalic(checked);
            if (name == "Underline") format.setFontUnderline(checked);
            this->format([&] { m_editor->mergeCurrentCharFormat(format); });
            m_editor->setFocus();
        });
        connect(m_editor, &QTextEdit::currentCharFormatChanged, action, [action, name](const QTextCharFormat &format) {
            QSignalBlocker blocker(action);
            action->setChecked(name == "Bold" ? format.fontWeight() >= QFont::Bold
                              : name == "Italic" ? format.fontItalic() : format.fontUnderline());
        });
    }
    auto *color = tools->addAction(tr("Color"));
    color->setObjectName("scrolltextColor");
    connect(color, &QAction::triggered, this, [this] {
        auto color = ColorDialog::getColor(m_editor->textColor(), this);
        if (color.isValid()) format([&] { m_editor->setTextColor(color); });
    });
    auto *paragraphs = new QHBoxLayout;
    for (const auto &entry : {std::make_pair(tr("Left"), Qt::AlignLeft),
                             std::make_pair(tr("Center"), Qt::AlignHCenter),
                             std::make_pair(tr("Right"), Qt::AlignRight),
                             std::make_pair(tr("Justify"), Qt::AlignJustify)}) {
        auto *button = new QPushButton(entry.first, this);
        paragraphs->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, alignment = entry.second] { format([&] { m_editor->setAlignment(alignment); }); });
    }
    layout->addLayout(paragraphs);
    auto *spacing = new QDoubleSpinBox(this);
    spacing->setObjectName("scrolltextParagraphSpacing");
    spacing->setRange(0, 1000);
    spacing->setSuffix(tr(" px after paragraph"));
    spacing->setKeyboardTracking(false);
    layout->addWidget(spacing);
    connect(spacing, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double value) {
        if (m_loading) return;
        auto cursor = m_editor->textCursor();
        QTextBlockFormat format;
        format.setBottomMargin(value);
        this->format([&] { cursor.mergeBlockFormat(format); });
    });
    layout->addWidget(m_editor, 1);
    auto *files = new QHBoxLayout;
    auto *import = new QPushButton(tr("Import HTML…"), this);
    import->setObjectName("scrolltextImport");
    import->setToolTip(tr("Importiert Qt-Rich-Text-HTML ohne externe Ressourcen. Die Originalvorlage bleibt separat erhalten; erkannte Formatverluste erscheinen unter dem Editor."));
    auto *exportButton = new QPushButton(tr("Export HTML…"), this);
    exportButton->setObjectName("scrolltextExport");
    files->addWidget(import); files->addWidget(exportButton);
    m_exportOriginal = new QPushButton(tr("Original-HTML speichern…"), this);
    m_exportOriginal->setObjectName("scrolltextExportOriginal");
    m_exportOriginal->setToolTip(tr("Speichert die unveränderte HTML-Vorlage des letzten Imports in ihrer ursprünglichen Kodierung. Spätere Bearbeitungen sind darin nicht enthalten."));
    layout->addWidget(m_exportOriginal);
    layout->addLayout(files);
    auto *form = new QFormLayout;
    m_speed = new QDoubleSpinBox(this);
    m_speed->setObjectName("scrolltextSpeed");
    m_speed->setDecimals(2);
    m_speed->setRange(.01, 100000);
    m_speed->setSuffix(tr(" px/s"));
    m_speed->setKeyboardTracking(false);
    form->addRow(tr("Speed"), m_speed);
    layout->addLayout(form);
    auto *motionForm = new QFormLayout;
    m_direction = new QComboBox(this);
    m_direction->setObjectName("scrolltextDirection");
    m_direction->addItem(tr("Unten nach oben"), "up");
    m_direction->addItem(tr("Oben nach unten"), "down");
    m_direction->addItem(tr("Rechts nach links"), "left");
    m_direction->addItem(tr("Links nach rechts"), "right");
    motionForm->addRow(tr("Laufrichtung"), m_direction);
    m_loop = new QCheckBox(tr("Endlosschleife"), this);
    m_loop->setObjectName("scrolltextLoop");
    motionForm->addRow(m_loop);
    m_gap = new QDoubleSpinBox(this);
    m_gap->setObjectName("scrolltextGap");
    m_gap->setRange(0, 100000);
    m_gap->setDecimals(2);
    m_gap->setKeyboardTracking(false);
    m_gap->setSuffix(tr(" px"));
    motionForm->addRow(tr("Abstand zwischen Wiederholungen"), m_gap);
    layout->addLayout(motionForm);
    auto *presets = new QHBoxLayout;
    auto *credits = new QPushButton(tr("Filmabspann"), this);
    credits->setObjectName("scrolltextCreditsPreset");
    auto *ticker = new QPushButton(tr("Nachrichtenticker"), this);
    ticker->setObjectName("scrolltextTickerPreset");
    presets->addWidget(credits); presets->addWidget(ticker);
    layout->addLayout(presets);
    auto applyPreset = [this](const QString &direction, bool loop) {
        m_loading = true;
        m_direction->setCurrentIndex(m_direction->findData(direction));
        m_loop->setChecked(loop);
        m_gap->setEnabled(loop);
        m_loading = false;
        edit("preset");
    };
    connect(credits, &QPushButton::clicked, this, [applyPreset] { applyPreset("up", false); });
    connect(ticker, &QPushButton::clicked, this, [applyPreset] { applyPreset("left", true); });
    connect(m_direction, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { edit("motion"); });
    connect(m_loop, &QCheckBox::toggled, this, [this](bool enabled) {
        m_gap->setEnabled(enabled);
        edit("motion");
    });
    connect(m_gap, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this] { edit("motion"); });
    auto *shadowGroup = new QGroupBox(tr("Text shadow"), this);
    auto *shadowForm = new QFormLayout(shadowGroup);
    m_shadowEnabled = new QCheckBox(tr("Enable shadow"), shadowGroup);
    m_shadowEnabled->setObjectName("scrolltextShadowEnabled");
    shadowForm->addRow(m_shadowEnabled);
    m_shadowColor = new QPushButton(tr("Color…"), shadowGroup);
    m_shadowColor->setObjectName("scrolltextShadowColor");
    shadowForm->addRow(tr("Color"), m_shadowColor);
    auto spin = [shadowGroup, shadowForm](const char *name, const QString &label,
                                         double minimum, double maximum, const QString &suffix) {
        auto *control = new QDoubleSpinBox(shadowGroup);
        control->setObjectName(name);
        control->setRange(minimum, maximum);
        control->setDecimals(2);
        control->setSuffix(suffix);
        control->setKeyboardTracking(false);
        shadowForm->addRow(label, control);
        return control;
    };
    m_shadowOpacity = spin("scrolltextShadowOpacity", tr("Opacity"), 0, 100, tr(" %"));
    m_shadowX = spin("scrolltextShadowX", tr("Horizontal offset"), -1000, 1000, tr(" px"));
    m_shadowY = spin("scrolltextShadowY", tr("Vertical offset"), -1000, 1000, tr(" px"));
    m_shadowBlur = spin("scrolltextShadowBlur", tr("Blur radius"), 0, 100, tr(" px"));
    layout->addWidget(shadowGroup);
    auto updateShadow = [this] {
        const bool enabled = m_shadowEnabled->isChecked();
        m_shadowColor->setEnabled(enabled);
        for (auto *control : {m_shadowOpacity, m_shadowX, m_shadowY, m_shadowBlur})
            control->setEnabled(enabled);
        edit("shadow");
    };
    connect(m_shadowEnabled, &QCheckBox::toggled, this, updateShadow);
    for (auto *control : {m_shadowOpacity, m_shadowX, m_shadowY, m_shadowBlur})
        connect(control, qOverload<double>(&QDoubleSpinBox::valueChanged), this, updateShadow);
    connect(m_shadowColor, &QPushButton::clicked, this, [this] {
        const auto color = ColorDialog::getColor(m_shadowColorValue, this, tr("Shadow color"), false);
        if (!color.isValid()) return;
        m_shadowColorValue = QColor(color.red(), color.green(), color.blue());
        m_shadowColor->setText(m_shadowColorValue.name());
        edit("shadow");
    });
    m_duration = new QLabel(this);
    m_duration->setWordWrap(true);
    layout->addWidget(m_duration);
    m_notice = new QLabel(this);
    m_notice->setObjectName("scrolltextImportNotice");
    m_notice->setWordWrap(true);
    layout->addWidget(m_notice);
    static_cast<Editor *>(m_editor)->importContent = [this](const QString &html) { importContent(html, false); };
    connect(m_exportOriginal, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getSaveFileName(this, tr("Original-HTML speichern"), {}, tr("HTML (*.html *.htm)"));
        if (path.isEmpty()) return;
        QString error;
        if (!exportOriginalFile(path, &error)) QMessageBox::warning(this, tr("Original-HTML speichern"), error);
    });
    connect(import, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("Import HTML"), {}, tr("HTML (*.html *.htm);;All Files (*)"));
        if (path.isEmpty()) return;
        QString error;
        if (!importFile(path, &error)) QMessageBox::warning(this, tr("Import HTML"), error);
    });
    connect(exportButton, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getSaveFileName(this, tr("Export HTML"), {}, tr("HTML (*.html *.htm)"));
        if (path.isEmpty()) return;
        QString error;
        if (!exportFile(path, &error)) QMessageBox::warning(this, tr("Export HTML"), error);
    });
    connect(m_family, &QFontComboBox::currentFontChanged, this, [this](const QFont &font) {
        if (m_loading) return;
        QTextCharFormat format; format.setFontFamilies(font.families());
        this->format([&] { m_editor->mergeCurrentCharFormat(format); });
    });
    connect(m_size, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double value) {
        if (!m_loading) format([&] { setFontSize(value); });
    });
    connect(m_editor, &QTextEdit::currentCharFormatChanged, this, [this](const QTextCharFormat &format) {
        QSignalBlocker familyBlock(m_family), sizeBlock(m_size);
        m_family->setCurrentFont(format.font());
        const auto font = format.font();
        const double points = font.pointSizeF() > 0 ? font.pointSizeF()
            : font.pixelSize() > 0 ? font.pixelSize() * 72.0 / 96.0
                                  : QFontInfo(m_editor->currentFont()).pointSizeF();
        m_size->setValue(points);
    });
    connect(m_editor, &QTextEdit::cursorPositionChanged, this, [this, spacing] {
        QSignalBlocker blocker(spacing);
        spacing->setValue(m_editor->textCursor().blockFormat().bottomMargin());
    });
    connect(m_editor, &QTextEdit::textChanged, this, [this] { edit("typing"); });
    connect(m_speed, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this] { edit("speed"); });
    connect(MAIN.undoStack(), &QUndoStack::indexChanged, this, [this] { refresh(); });
    Mlt::Producer seed(MLT.profile(), "nanotank_scrolltext");
    if (seed.is_valid()) sync(readState(seed));
}

void ScrollTextProducerWidget::sync(const ScrollText::State &state)
{
    m_loading = true;
    if (m_state.html != state.html || m_editor->toPlainText().isEmpty()) {
        auto cursor = m_editor->textCursor();
        const int position = cursor.position(), anchor = cursor.anchor();
        m_editor->setHtml(state.html);
        cursor = m_editor->textCursor();
        const int last = m_editor->document()->characterCount() - 1;
        cursor.setPosition(qMin(anchor, last));
        cursor.setPosition(qMin(position, last), QTextCursor::KeepAnchor);
        m_editor->setTextCursor(cursor);
    }
    m_speed->setValue(state.speed);
    m_direction->setCurrentIndex(m_direction->findData(state.motion.direction));
    m_loop->setChecked(state.motion.loop);
    m_gap->setValue(state.motion.gap);
    m_gap->setEnabled(state.motion.loop);
    m_shadowEnabled->setChecked(state.shadow.enabled);
    m_shadowColorValue = state.shadow.color;
    m_shadowColor->setText(state.shadow.color.name());
    m_shadowColor->setEnabled(state.shadow.enabled);
    m_shadowOpacity->setValue(state.shadow.opacity * 100);
    m_shadowX->setValue(state.shadow.x);
    m_shadowY->setValue(state.shadow.y);
    m_shadowBlur->setValue(state.shadow.blur);
    for (auto *control : {m_shadowOpacity, m_shadowX, m_shadowY, m_shadowBlur})
        control->setEnabled(state.shadow.enabled);
    m_state = state;
    m_loading = false;
    updateDuration();
}
void ScrollTextProducerWidget::setProducer(Mlt::Producer *producer)
{
    AbstractProducerWidget::setProducer(producer);
    if (!producer || !producer->is_valid()) return;
    auto parent = producer->parent();
    m_uuid = MLT.ensureHasUuid(parent);
    m_editor->setUndoRedoEnabled(false);
    sync(readState(parent));
}
void ScrollTextProducerWidget::refresh()
{
    if (m_uuid.isNull()) return;
    auto target = findSource(m_uuid);
    if (target.is_valid()) sync(readState(target));
}
void ScrollTextProducerWidget::edit(const QString &kind)
{
    if (m_loading) return;
    ScrollText::Shadow shadow;
    shadow.enabled = m_shadowEnabled->isChecked();
    shadow.color = m_shadowColorValue;
    shadow.opacity = m_shadowOpacity->value() / 100;
    shadow.x = m_shadowX->value(); shadow.y = m_shadowY->value();
    shadow.blur = m_shadowBlur->value();
    ScrollText::Motion motion;
    motion.direction = m_direction->currentData().toString();
    motion.loop = m_loop->isChecked(); motion.gap = m_gap->value();
    const QString html = kind == "typing" || kind == "format" || kind == "import"
        ? ScrollText::exportHtml(*m_editor->document()) : m_state.html;
    ScrollText::State after{html, m_speed->value(), shadow, motion};
    after.originalHtml = m_state.originalHtml;
    after.originalBytes = m_state.originalBytes;
    if (after == m_state) return;
    const auto before = m_state;
    m_state = after;
    if (!m_uuid.isNull()) MAIN.undoStack()->push(new EditCommand(m_uuid, before, after, kind));
    updateDuration();
}
void ScrollTextProducerWidget::setFontSize(double points)
{
    auto selection = m_editor->textCursor();
    const int start = selection.selectionStart(), end = selection.selectionEnd();
    struct Run { int start, end; QTextCharFormat format; };
    std::vector<Run> runs;
    for (auto block = m_editor->document()->findBlock(start); block.isValid(); block = block.next()) {
        if (block.position() > end || (selection.hasSelection() && block.position() == end)) break;
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto fragment = it.fragment();
            const int first = qMax(start, fragment.position());
            const int last = qMin(end, fragment.position() + fragment.length());
            if (first < last) runs.push_back({first, last, fragment.charFormat()});
        }
    }
    auto absolute = [points](QTextCharFormat format) {
        // Qt's relative heading/CSS adjustment overrides FontPointSize even
        // when that property and toHtml() report the requested absolute size.
        format.clearProperty(QTextFormat::FontSizeAdjustment);
        format.clearProperty(QTextFormat::FontPixelSize);
        format.setFontPointSize(points);
        return format;
    };
    selection.beginEditBlock();
    for (auto block = m_editor->document()->findBlock(start); block.isValid(); block = block.next()) {
        if (block.position() > end || (selection.hasSelection() && block.position() == end)) break;
        // A retained <h1> would reintroduce FontSizeAdjustment when reloading
        // HTML. Keep margins/alignment and every run's visual styles, but
        // serialize an explicitly resized heading as a normal paragraph.
        auto format = block.blockFormat();
        if (format.headingLevel()) {
            format.setHeadingLevel(0);
            QTextCursor cursor(block);
            cursor.setBlockFormat(format);
        }
    }
    for (const auto &run : runs) {
        QTextCursor cursor(m_editor->document());
        cursor.setPosition(run.start);
        cursor.setPosition(run.end, QTextCursor::KeepAnchor);
        cursor.setCharFormat(absolute(run.format));
    }
    selection.endEditBlock();
    m_editor->setTextCursor(selection);
    if (!selection.hasSelection()) m_editor->setCurrentCharFormat(absolute(m_editor->currentCharFormat()));
}
void ScrollTextProducerWidget::format(const std::function<void()> &change)
{
    m_loading = true;
    change();
    m_loading = false;
    edit("format");
}
void ScrollTextProducerWidget::updateDuration()
{
    const auto size = ScrollText::documentSize(m_state.html, MLT.profile().width(), m_state.motion.horizontal());
    const double seconds = ScrollText::passSeconds(size, QSizeF(MLT.profile().width(), MLT.profile().height()),
                                                  m_state.speed, m_state.shadow, m_state.motion);
    m_duration->setText(m_state.motion.loop
        ? tr("Endlosschleife bis zum Clipende. Abstand in Projektpixeln.")
        : tr("Full pass: %1 s. Clip duration is unchanged; extend it if needed.").arg(seconds, 0, 'f', 2));
    QStringList missing;
    const auto available = QFontDatabase::families();
    for (auto block = m_editor->document()->begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            for (const auto &family : it.fragment().charFormat().fontFamilies().toStringList()) {
                if (!available.contains(family, Qt::CaseInsensitive)
                    && !QStringList{"serif", "sans-serif", "sans serif", "monospace", "cursive", "fantasy"}.contains(family.toLower()))
                    missing << family;
            }
        }
    }
    missing.removeDuplicates();
    QString notice;
    if (m_reportSource != m_state.originalHtml) {
        m_reportSource = m_state.originalHtml;
        m_importLosses = ScrollText::importWithReport(m_reportSource).losses;
    }
    m_exportOriginal->setEnabled(!m_state.originalHtml.isEmpty());
    if (!m_importLosses.isEmpty()) {
        QStringList details;
        for (const auto &loss : m_importLosses) {
            if (loss == "img") details << tr("Bilder (img) werden durch Leerzeichen ersetzt");
            else if (loss == "a[href]") details << tr("Linkziele (a[href]) werden entfernt; der Text bleibt erhalten");
            else if (loss == "external-resource") details << tr("Externe Ressourcen wurden nicht geladen");
            else if (loss == "text-shadow") details << tr("CSS text-shadow wird nicht übernommen; alternativ den ScrollText-Textschatten verwenden");
            else details << tr("CSS %1 wird nicht übernommen").arg(loss);
        }
        notice = tr("Hinweise zum letzten HTML-Import: %1. Die Originalvorlage bleibt separat im Projekt erhalten.").arg(details.join("; "));
    }
    if (m_state.motion.horizontal())
        notice += "\n" + tr("Ticker: Absätze, Zeilenumbrüche und Tabellenzellen erscheinen in einer Zeile mit Trennzeichen. Original-HTML bleibt erhalten.");
    if (!missing.isEmpty()) notice += "\n" + tr("Missing fonts (Qt fallback): %1").arg(missing.join(", "));
    m_notice->setText(notice);
    m_notice->setVisible(!notice.isEmpty());

}
Mlt::Producer *ScrollTextProducerWidget::newProducer(Mlt::Profile &profile)
{
    auto *producer = new Mlt::Producer(profile, "nanotank_scrolltext");
    if (!producer->is_valid()) return producer;
    producer->set("scrolltext.html", m_state.html.toUtf8().constData());
    producer->set("scrolltext.import.original", m_state.originalHtml.toUtf8().constData());
    producer->set("scrolltext.import.bytes", m_state.originalBytes.toBase64().constData());
    producer->set("scrolltext.speed", m_state.speed);
    ScrollText::writeShadow(producer->get_properties(), m_state.shadow);
    ScrollText::writeMotion(producer->get_properties(), m_state.motion);
    const auto size = ScrollText::documentSize(m_state.html, profile.width(), m_state.motion.horizontal());
    const double seconds = ScrollText::passSeconds(size, QSizeF(profile.width(), profile.height()),
                                                  m_state.speed, m_state.shadow, m_state.motion);
    const int out = int(std::ceil(seconds * profile.fps()));
    // Keep the native generator capacity separate from this initial selection.
    producer->set_in_and_out(0, out);
    return producer;
}
bool ScrollTextProducerWidget::importFile(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { if (error) *error = file.errorString(); return false; }
    const auto bytes = file.readAll();
    QString html;
    if (!ScrollText::decodeHtml(bytes, html)) {
        if (error) *error = tr("Die HTML-Kodierung wird nicht unterstützt oder die Datei enthält dafür ungültige Zeichen. Der bisherige Text bleibt erhalten. Bitte gegebenenfalls als UTF-8 speichern.");
        return false;
    }
    importContent(html, true, bytes);
    return true;
}
void ScrollTextProducerWidget::importContent(const QString &html, bool replace, const QByteArray &bytes)
{
    const auto imported = ScrollText::importWithReport(html);
    const auto before = m_state;
    m_loading = true;
    if (replace) m_editor->setHtml(imported.html);
    else {
        auto cursor = m_editor->textCursor();
        cursor.insertHtml(imported.html);
        m_editor->setTextCursor(cursor);
    }
    m_loading = false;
    auto after = before;
    after.html = ScrollText::exportHtml(*m_editor->document());
    after.originalHtml = html;
    after.originalBytes = bytes.isEmpty() ? html.toUtf8() : bytes;
    if (after == before) return;
    m_state = after;
    if (!m_uuid.isNull()) MAIN.undoStack()->push(new EditCommand(m_uuid, before, after, "import"));
    updateDuration();
}
bool ScrollTextProducerWidget::exportOriginalFile(const QString &path, QString *error) const
{
    if (m_state.originalHtml.isEmpty()) {
        if (error) *error = tr("Keine HTML-Importvorlage vorhanden.");
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) { if (error) *error = file.errorString(); return false; }
    const auto bytes = m_state.originalBytes.isEmpty() ? m_state.originalHtml.toUtf8() : m_state.originalBytes;
    if (file.write(bytes) != bytes.size() || !file.commit()) {
        if (error) *error = file.errorString(); return false;
    }
    return true;
}
bool ScrollTextProducerWidget::exportFile(const QString &path, QString *error) const
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) { if (error) *error = file.errorString(); return false; }
    const auto bytes = ScrollText::exportHtml(*m_editor->document()).toUtf8();
    if (file.write(bytes) != bytes.size() || !file.commit()) {
        if (error) *error = file.errorString(); return false;
    }
    return true;
}
