// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include "frameinspectordialog.h"
#include <functional>
#include <QAbstractTableModel>
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QTableView>
#include <QTimer>
#include <QUndoCommand>
#include <QUndoStack>
#include <QVBoxLayout>
namespace Extensions {
namespace {
double seconds(const QString &text)
{
    const auto parts = text.split('/');
    return parts.size() == 2 ? parts[0].toDouble() / parts[1].toDouble() : text.toDouble();
}
class DecisionCommand : public QUndoCommand
{
public:
    DecisionCommand(std::function<void()> redo, std::function<void()> undo)
        : m_redo(std::move(redo))
        , m_undo(std::move(undo))
    {}
    void redo() override { m_redo(); }
    void undo() override { m_undo(); }

private:
    std::function<void()> m_redo, m_undo;
};
} // namespace
class FrameSequenceModel : public QAbstractTableModel
{
public:
    QJsonArray rows;
    QJsonObject decisions;
    bool range = false;
    double start = 0, end = 0;
    explicit FrameSequenceModel(QObject *parent)
        : QAbstractTableModel(parent)
    {}
    int rowCount(const QModelIndex & = {}) const override { return rows.size(); }
    int columnCount(const QModelIndex & = {}) const override { return 7; }
    QString decision(int i) const
    {
        const auto row = rows[i].toObject();
        if (i == 0 || i == rows.size() - 1
            || (range
                && (seconds(row["pts"].toString()) < start
                    || seconds(row["pts"].toString()) >= end)))
            return "keep";
        return decisions[QString::number(i)].toString(row["suggested"].toString());
    }
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (role != Qt::DisplayRole || orientation != Qt::Horizontal)
            return {};
        return QStringList{tr("Originalbild (ab 0)"),
                           tr("Original-PTS [s]"),
                           tr("Bild-ID"),
                           tr("Messung"),
                           tr("Vorschlag"),
                           tr("Entscheidung"),
                           tr("Sicherheit")}
            .value(section);
    }
    QVariant data(const QModelIndex &index, int role) const override
    {
        if (!index.isValid())
            return {};
        const auto row = rows[index.row()].toObject();
        if (role == Qt::ToolTipRole)
            return row["reason"].toString();
        if (role == Qt::ForegroundRole && decision(index.row()) == "drop")
            return QColor(185, 85, 15);
        if (role != Qt::DisplayRole)
            return {};
        switch (index.column()) {
        case 0:
            return index.row();
        case 1:
            return row["pts"].toString();
        case 2:
            return row["group"].toString();
        case 3:
            return row["exact"].toBool()   ? tr("Pixelidentisch")
                   : row["near"].toBool()  ? tr("Ähnlich")
                   : row["scene"].toBool() ? tr("Schnitt-Indiz")
                                           : tr("Bildwechsel");
        case 4:
            return row["suggested"] == "drop" ? tr("Entfernen") : tr("Behalten");
        case 5:
            return (decision(index.row()) == "drop" ? tr("Entfernen") : tr("Behalten"))
                   + (decisions.contains(QString::number(index.row())) ? tr(" (manuell)")
                                                                       : QString());
        case 6:
            return row["confidence"].toString();
        }
        return {};
    }
    void changed() { emit dataChanged(index(0, 0), index(rows.size() - 1, 6)); }
};
FrameInspectorDialog::FrameInspectorDialog(const QJsonObject &report, QWidget *parent)
    : QDialog(parent)
    , m_report(report)
{
    setObjectName("nanotankFrameInspector");
    setWindowTitle(tr("NanoTank Cleanup – Frame-Inspektor"));
    resize(1120, 800);
    auto layout = new QVBoxLayout(this);
    auto intro = new QLabel(
        tr("Gleiche Bild-ID = identische Originalpixel. Orange = zur Entfernung vorgesehen. "
           "Eine Wiederholung beweist keinen technischen Fehler. Original-PTS bleiben erhalten; "
           "identische Bilder "
           "werden länger gehalten. Fehlende Bewegung lässt sich erst durch spätere Interpolation "
           "ergänzen. Shotcut/MLT kann bei VFR-Reimport ein nachfolgendes Bild vorziehen; "
           "hier erfolgt der Vergleich direkt am Original-PTS."),
        this);
    intro->setWordWrap(true);
    layout->addWidget(intro);
    auto nav = new QHBoxLayout;
    auto prev = new QPushButton(tr("◀ Einzelbild"), this);
    auto next = new QPushButton(tr("Einzelbild ▶"), this);
    m_index = new QSpinBox(this);
    m_index->setObjectName("inspectorIndex");
    m_index->setRange(0, report["frames"].toInt() - 1);
    auto sections = new QComboBox(this);
    sections->setObjectName("inspectorSections");
    sections->addItem(tr("Auffälligen Abschnitt wählen…"), -1);
    for (const auto value : report["sections"].toArray()) {
        const auto section = value.toObject();
        sections->addItem(tr("%1 s: %2")
                              .arg(section["start"].toString(), section["pattern"].toString()),
                          section["first_frame"].toInt());
    }
    for (auto button : {prev, next})
        nav->addWidget(button);
    nav->addWidget(m_index);
    nav->addWidget(sections, 1);
    layout->addLayout(nav);
    m_model = new FrameSequenceModel(this);
    m_model->rows = report["inspector"].toArray();
    m_table = new QTableView(this);
    m_table->setObjectName("inspectorFrames");
    m_table->setModel(m_model);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->hide();
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setColumnWidth(1, 140);
    m_table->setColumnWidth(3, 125);
    m_table->setColumnWidth(5, 145);
    layout->addWidget(m_table, 1);
    m_reason = new QLabel(this);
    m_reason->setWordWrap(true);
    m_reason->setTextFormat(Qt::PlainText);
    layout->addWidget(m_reason);
    m_sequence = new QLabel(this);
    m_sequence->setObjectName("inspectorSequence");
    m_sequence->setTextFormat(Qt::PlainText);
    layout->addWidget(m_sequence);
    auto images = new QHBoxLayout;
    m_original = new QLabel(tr("Original am ausgewählten Zeitpunkt"), this);
    m_proposed = new QLabel(tr("Variante am selben Zeitpunkt"), this);
    for (auto image : {m_original, m_proposed}) {
        image->setAlignment(Qt::AlignCenter);
        image->setMinimumSize(300, 150);
        image->setMaximumHeight(210);
        images->addWidget(image);
    }
    layout->addLayout(images);
    auto controls = new QHBoxLayout;
    m_undo = new QUndoStack(this);
    m_undo->setUndoLimit(200);
    auto keep = new QPushButton(tr("Bild behalten / ablehnen"), this);
    keep->setObjectName("inspectorKeep");
    auto drop = new QPushButton(tr("Entfernung bestätigen"), this);
    drop->setObjectName("inspectorDrop");
    auto reset = new QPushButton(tr("Alle Entscheidungen verwerfen"), this);
    reset->setObjectName("inspectorReset");
    auto undo = new QPushButton(tr("Rückgängig"), this);
    undo->setObjectName("inspectorUndo");
    auto redo = new QPushButton(tr("Wiederholen"), this);
    redo->setObjectName("inspectorRedo");
    for (auto b : {keep, drop, undo, redo, reset}) {
        controls->addWidget(b);
        m_actions.append(b);
    }
    layout->addLayout(controls);
    m_experimental = new QCheckBox(tr("Experimentell: auch unterschiedliche Bilder entfernbar "
                                      "markieren (verändert sichtbaren Inhalt)"),
                                   this);
    m_experimental->setObjectName("inspectorExperimental");
    layout->addWidget(m_experimental);
    auto range = new QHBoxLayout;
    m_range = new QCheckBox(tr("Nur Zeitbereich reparieren:"), this);
    m_range->setObjectName("inspectorRange");
    m_start = new QDoubleSpinBox(this);
    m_end = new QDoubleSpinBox(this);
    m_start->setObjectName("inspectorStart");
    m_end->setObjectName("inspectorEnd");
    for (auto s : {m_start, m_end}) {
        s->setDecimals(6);
        s->setRange(0, seconds(report["duration"].toString()));
        s->setSuffix(tr(" s"));
    }
    m_end->setValue(seconds(report["duration"].toString()));
    range->addWidget(m_range);
    range->addWidget(m_start);
    range->addWidget(m_end);
    layout->addLayout(range);
    m_planStatus = new QLabel(
        tr("Entscheidungen sind ein Entwurf. Vor der Ausgabe Plan prüfen und Vergleich berechnen."),
        this);
    m_planStatus->setWordWrap(true);
    layout->addWidget(m_planStatus);
    auto actions = new QHBoxLayout;
    for (const auto pair : {qMakePair(tr("Einzelbildvergleich berechnen"), QString("frame-view")),
                            qMakePair(tr("Entscheidungen prüfen"), QString("timeline-plan")),
                            qMakePair(tr("Testbereich berechnen"), QString("vfr-preview")),
                            qMakePair(tr("Datei erzeugen…"), QString("vfr-repair"))}) {
        auto b = new QPushButton(pair.first, this);
        b->setObjectName("inspector-" + pair.second);
        actions->addWidget(b);
        if (pair.second == "vfr-preview")
            b->setToolTip(tr("Start, Länge und Auflösung unter „Kurzer Testbereich“ im "
                             "Cleanup-Fenster wählen."));
        m_actions.append(b);
        connect(b, &QPushButton::clicked, this, [this, pair] { emit requested(pair.second); });
    }
    auto cancel = new QPushButton(tr("Verarbeitung abbrechen"), this);
    cancel->setObjectName("inspectorCancel");
    actions->addWidget(cancel);
    connect(cancel, &QPushButton::clicked, this, [this] { emit requested("cancel"); });
    auto close = new QPushButton(tr("Schließen"), this);
    actions->addWidget(close);
    layout->addLayout(actions);
    connect(close, &QPushButton::clicked, this, &QDialog::hide);
    connect(prev, &QPushButton::clicked, this, [this] { select(currentFrame() - 1); });
    connect(next, &QPushButton::clicked, this, [this] { select(currentFrame() + 1); });
    connect(m_index, &QSpinBox::valueChanged, this, [this](int i) { select(i); });
    connect(sections, &QComboBox::activated, this, [this, sections](int i) {
        if (sections->itemData(i).toInt() >= 0)
            select(sections->itemData(i).toInt());
    });
    connect(m_table->selectionModel(),
            &QItemSelectionModel::currentRowChanged,
            this,
            [this](const QModelIndex &i) {
                if (i.isValid()) {
                    m_index->setValue(i.row());
                    refresh();
                }
            });
    connect(keep, &QPushButton::clicked, this, [this] { mark("keep"); });
    connect(drop, &QPushButton::clicked, this, [this] { mark("drop"); });
    connect(reset, &QPushButton::clicked, this, [this] {
        const auto old = m_decisions;
        m_undo->push(new DecisionCommand([this] { apply({}); }, [this, old] { apply(old); }));
    });
    connect(undo, &QPushButton::clicked, m_undo, &QUndoStack::undo);
    connect(redo, &QPushButton::clicked, m_undo, &QUndoStack::redo);
    connect(m_range, &QCheckBox::toggled, this, [this] { refresh(); });
    for (auto s : {m_start, m_end})
        connect(s, &QDoubleSpinBox::valueChanged, this, [this] { refresh(); });
    connect(m_experimental, &QCheckBox::toggled, this, [this](bool checked) {
        emit experimentalChanged(checked);
        refresh();
    });
    select(0);
    refresh();
    setBusy(false);
}
int FrameInspectorDialog::currentFrame() const
{
    return m_index->value();
}
bool FrameInspectorDialog::experimental() const
{
    return m_experimental->isChecked();
}
void FrameInspectorDialog::select(int i)
{
    i = qBound(0, i, int(m_model->rows.size()) - 1);
    m_index->setValue(i);
    m_table->selectRow(i);
    m_table->scrollTo(m_model->index(i, 0), QAbstractItemView::PositionAtCenter);
    QTimer::singleShot(0, this, [this] {
        m_table->scrollTo(m_model->index(currentFrame(), 0), QAbstractItemView::PositionAtCenter);
    });
    refresh();
}
void FrameInspectorDialog::mark(const QString &decision)
{
    const int i = currentFrame();
    if (decision == "drop"
        && (i == 0 || i == m_model->rows.size() - 1
            || (!m_model->rows[i].toObject()["exact"].toBool() && !experimental()))) {
        m_planStatus->setText(tr("Zeitanker bleiben erhalten. Für unterschiedliche Bilder zuerst "
                                 "den experimentellen Modus aktivieren."));
        return;
    }
    const auto old = m_decisions;
    auto next = old;
    next.insert(QString::number(i), decision);
    m_undo->push(new DecisionCommand([this, next] { apply(next); }, [this, old] { apply(old); }));
}
void FrameInspectorDialog::apply(const QJsonObject &decisions)
{
    m_decisions = decisions;
    refresh();
}
QJsonObject FrameInspectorDialog::plan() const
{
    return {{"source_sha256", m_report["source_sha256"]},
            {"accept_suggestion", true},
            {"decisions", m_decisions},
            {"start",
             m_range->isChecked() ? QString::number(m_start->value(), 'f', 6) : QString("0")},
            {"end",
             m_range->isChecked() && m_end->value() < m_end->maximum()
                 ? QString::number(m_end->value(), 'f', 6)
                 : m_report["duration"].toString()}};
}
void FrameInspectorDialog::refresh()
{
    m_model->decisions = m_decisions;
    m_model->range = m_range->isChecked();
    m_model->start = m_start->value();
    m_model->end = m_end->value();
    m_model->changed();
    const int i = currentFrame();
    if (m_model->rows.isEmpty())
        return;
    const auto row = m_model->rows[i].toObject();
    m_reason->setText(tr("Bild %1, PTS %2 s (%3 s): %4\n%5")
                          .arg(i)
                          .arg(row["pts"].toString())
                          .arg(seconds(row["pts"].toString()), 0, 'f', 6)
                          .arg(row["confidence"].toString(), row["reason"].toString()));
    QStringList original, proposed;
    for (int k = qMax(0, i - 4); k < qMin(int(m_model->rows.size()), i + 5); ++k) {
        auto text = QString::number(k) + ":" + m_model->rows[k].toObject()["group"].toString();
        original << text;
        if (m_model->decision(k) != "drop")
            proposed << text;
    }
    m_sequence->setText(
        tr("Original: %1\nEntwurf:   %2").arg(original.join(" "), proposed.join(" ")));
    m_original->clear();
    m_original->setText(tr("Original: Vergleich ausdrücklich berechnen"));
    m_proposed->clear();
    m_proposed->setText(tr("Entwurf: Vergleich ausdrücklich berechnen"));
    m_planStatus->setText(tr("Ungeprüfter Entwurf; Änderungen werden erst nach ausdrücklichem "
                             "Start verarbeitet. Erstes/letztes Bild bleiben Zeitanker."));
}
void FrameInspectorDialog::showFrame(const QJsonObject &frame)
{
    if (frame["index"].toInt() != currentFrame())
        return;
    for (const auto pair :
         {qMakePair(m_original, QString("original")), qMakePair(m_proposed, QString("proposed"))}) {
        QPixmap image(frame[pair.second].toString());
        pair.first->setPixmap(image.scaled(470, 210, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        pair.first->setToolTip(frame[pair.second].toString());
    }
    m_planStatus->setText(tr("Positionssynchron bei PTS %1 s: Originalbild %2 / gehaltenes "
                             "Variantenbild %3. Bilder aus verifiziertem Cache.")
                              .arg(frame["pts"].toString())
                              .arg(frame["index"].toInt())
                              .arg(frame["previous_kept"].toInt()));
}
void FrameInspectorDialog::showPlan(const QJsonObject &plan)
{
    m_planStatus->setText(
        tr("Plan geprüft: %1 behalten, %2 entfernen. Davon %3 unterschiedliche Bilder "
           "(experimentell). Original-PTS und Ton bleiben erhalten; keine Interpolation.")
            .arg(plan["kept"].toArray().size())
            .arg(plan["removed"].toArray().size())
            .arg(plan["unsafe_removed"].toArray().size()));
}
void FrameInspectorDialog::setExperimental(bool enabled)
{
    m_experimental->setChecked(enabled);
}
void FrameInspectorDialog::setBusy(bool busy)
{
    findChild<QPushButton *>("inspectorCancel")->setEnabled(busy);
    for (auto b : m_actions)
        b->setEnabled(!busy
                      && (m_report["timeline_eligible"].toBool()
                          || b->objectName() == "inspector-frame-view"));
    for (auto w : QList<QWidget *>{m_table, m_index, m_range, m_start, m_end, m_experimental})
        w->setEnabled(!busy);
}
} // namespace Extensions
