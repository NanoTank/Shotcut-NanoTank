// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
// Minimal real application test; no SpeedZoom test hooks or state are reused.
#include "mainwindow.h"
#include "jobqueue.h"
#include "jobs/encodejob.h"
#include "settings.h"
#include "shotcut_mlt_properties.h"
#include <QDomDocument>
#include <QFileInfo>
#include "openotherdialog.h"
#include "mltcontroller.h"
#include "videowidget.h"
#include "docks/timelinedock.h"
#include "models/multitrackmodel.h"
#include "extensions/scrolltext/scrolltextproducerwidget.h"
#include <QApplication>
#include <QLabel>
#include <QMimeData>
#include <QClipboard>
#include <QCheckBox>
#include <QComboBox>
#include <QColorDialog>
#include <QTextEdit>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextLayout>
#include <QDoubleSpinBox>
#include <QFontComboBox>
#include <QUndoStack>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QFile>
#include <QTimer>
#include <QTreeWidget>
#include <QQuickWidget>
#include <QQuickItem>
#include <QEventLoop>
#include <stdexcept>
#include <cmath>

static void require(bool value, const char *message)
{
    if (!value) throw std::runtime_error(message);
}
static void click(QWidget *widget, const QPoint &point)
{
    const QPointF global = widget->mapToGlobal(point);
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(point), global,
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(widget, &press);
    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(point), global,
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(widget, &release);
    QApplication::processEvents();
}
static void exportProject(MainWindow *window, const QString &path)
{
    QFile input(path);
    require(input.open(QIODevice::ReadOnly), "read project for export");
    QDomDocument xml;
    require(bool(xml.setContent(input.readAll())), "export XML");
    const QString output = path + ".queued.mkv";
    auto consumer = xml.createElement("consumer");
    consumer.setAttribute("mlt_service", "avformat");
    consumer.setAttribute("target", output);
    consumer.setAttribute("vcodec", "ffv1");
    consumer.setAttribute("pix_fmt", "bgra");
    consumer.setAttribute("acodec", "pcm_s16le");
    consumer.setAttribute("real_time", "-1");
    consumer.setAttribute("threads", "1");
    xml.documentElement().insertAfter(consumer, xml.elementsByTagName("profile").at(0));
    auto *job = new EncodeJob(output, xml.toString(), 25, 1, QThread::NormalPriority);
    QObject::connect(job, qOverload<AbstractJob *, bool, QString>(&AbstractJob::finished),
                     window, [window, path, job, output](AbstractJob *, bool success, const QString &) {
        QFile log(path + ".job.log");
        if (log.open(QIODevice::WriteOnly)) log.write(job->log().toUtf8());
        QFile marker(path + ".passed");
        if (!success || job->exitCode() || job->exitStatus() != QProcess::NormalExit
            || !QFileInfo(output).isFile() || !marker.open(QIODevice::WriteOnly)) {
            qCritical("ScrollText: queued export failed");
            QApplication::exit(1);
            return;
        }
        marker.write("PASS: Generate mouse click/source/Open Other/native properties/two tracks/split/trim/save/reopen/preview/EncodeJob export\n");
        marker.close();
        window->setWindowModified(false);
        // Use Shotcut's normal close path. QApplication::exit bypasses its
        // consumer shutdown and can destroy the UI while audio is still live.
        QTimer::singleShot(0, window, [window] { window->close(); });
    });
    JOBS.add(job);
    JOBS.resume();
}
static QByteArray sourceImage(Mlt::Producer &source, int position = 50)
{
    source.seek(position);
    std::unique_ptr<Mlt::Frame> frame(source.get_frame());
    mlt_image_format format = mlt_image_rgba;
    int width = 320, height = 180;
    const auto *image = frame->get_image(format, width, height);
    require(image && format == mlt_image_rgba, "properties preview RGBA frame");
    return QByteArray(reinterpret_cast<const char *>(image), width * height * 4);
}
static void editableProperties(MainWindow *window, ScrollTextProducerWidget *widget, Mlt::Producer &producer)
{
    auto parent = producer.parent();
    const QString before = QString::fromUtf8(parent.get("scrolltext.html"));
    const int beforeOut = producer.get_out();
    const auto beforeImage = sourceImage(parent);
    auto *editor = widget->findChild<QTextEdit *>("scrolltextEditor");
    auto *speed = widget->findChild<QDoubleSpinBox *>("scrolltextSpeed");
    require(editor && speed && !editor->isUndoRedoEnabled(), "editable properties with project undo");
    const auto path = qEnvironmentVariable("SCROLLTEXT_SELFTEST_HTML");
    QString error;
    const int oldCount = window->undoStack()->count();
    qInfo("ScrollText HTML: importing accepted template");
    require(widget->importFile(path, &error), "HTML file import");
    require(window->undoStack()->count() == oldCount + 1, "HTML import is one atomic command");
    const QString imported = QString::fromUtf8(parent.get("scrolltext.html"));
    require(imported.contains("Serif") && imported.contains("#ff8000"), "formatted HTML embedded");
    const auto importedImage = sourceImage(parent);
    require(importedImage != beforeImage, "HTML import changes actual rendered preview immediately");
    window->undoStack()->undo();
    require(QString::fromUtf8(parent.get("scrolltext.html")) == before, "import undo restores Phase 1A HTML exactly");
    window->undoStack()->redo();
    require(QString::fromUtf8(parent.get("scrolltext.html")) == imported, "import redo");
    speed->setValue(60);
    require(parent.get_double("scrolltext.speed") == 60 && producer.get_out() == beforeOut,
            "speed updates immediately without resizing clip");
    require(sourceImage(parent) != importedImage, "speed changes actual rendered preview immediately");
    window->undoStack()->undo();
    require(parent.get_double("scrolltext.speed") == 80 && speed->value() == 80, "speed undo and widget sync");
    window->undoStack()->redo();
    require(parent.get_double("scrolltext.speed") == 60, "speed redo");
    speed->setValue(80);
    editor->selectAll();
    auto *font = widget->findChild<QFontComboBox *>("scrolltextFont");
    require(font, "font control");
    font->setCurrentFont(QFont("DejaVu Sans Mono"));
    require(QString::fromUtf8(parent.get("scrolltext.html")).contains("DejaVu Sans Mono"), "font control edits selection");
    window->undoStack()->undo();
    editor->selectAll();
    auto *bold = widget->findChild<QAction *>("scrolltextBold");
    require(bold, "bold action");
    bold->trigger();
    require(editor->textCursor().charFormat().fontWeight() >= QFont::Bold, "bold formats selection");
    window->undoStack()->undo();
    auto *size = widget->findChild<QDoubleSpinBox *>("scrolltextFontSize");
    size->setValue(30);
    require(editor->textCursor().charFormat().fontPointSize() == 30, "font size formats selection");
    window->undoStack()->undo();
    // Edit with actual key events, and use the editor's Ctrl+Z/Redo routing.
    auto cursor = editor->textCursor(); cursor.movePosition(QTextCursor::End);
    editor->setTextCursor(cursor);
    QKeyEvent type(QEvent::KeyPress, Qt::Key_X, Qt::NoModifier, "x");
    QApplication::sendEvent(editor, &type);
    const int typingCount = window->undoStack()->count();
    QKeyEvent typeAgain(QEvent::KeyPress, Qt::Key_Y, Qt::NoModifier, "y");
    QApplication::sendEvent(editor, &typeAgain);
    require(window->undoStack()->count() == typingCount, "adjacent typing merges into one command");
    require(editor->toPlainText().endsWith("xy"), "typing updates visual editor");
    require(QString::fromUtf8(parent.get("scrolltext.html")) == editor->toHtml(), "typing updates native source immediately");
    QKeyEvent undo(QEvent::KeyPress, Qt::Key_Z, Qt::ControlModifier);
    QApplication::sendEvent(editor, &undo);
    require(!editor->toPlainText().endsWith("xy"), "editor shortcut uses project undo");
    window->undoStack()->redo();
    require(editor->toPlainText().endsWith("xy"), "typing redo");
    window->undoStack()->undo();
    widget->grab().save(path + ".properties.png");
    const auto exported = path + ".export.html";
    require(widget->exportFile(exported, &error), "UTF-8 HTML export");
    QFile file(exported);
    require(file.open(QIODevice::ReadOnly) && QString::fromUtf8(file.readAll()).contains("Grüße"), "HTML export contains Unicode");
    ScrollTextProducerWidget roundtrip(window);
    require(roundtrip.importFile(exported, &error), "reimport exported HTML");
    std::unique_ptr<Mlt::Producer> importedSource(roundtrip.newProducer(MLT.profile()));
    require(sourceImage(*importedSource) == sourceImage(parent), "HTML export/reimport preserves rendered formatting");
    if (qEnvironmentVariableIsSet("SCROLLTEXT_SELFTEST_HTML_OPTIMIZATION")) {
        qInfo("ScrollText HTML: testing import diagnostics and retained original");
        auto *notice = widget->findChild<QLabel *>("scrolltextImportNotice");
        auto *originalButton = widget->findChild<QPushButton *>("scrolltextExportOriginal");
        require(notice && originalButton && originalButton->isEnabled(), "original HTML export UI");
        require(!notice->text().contains("Hinweise zum letzten HTML-Import"), "supported HTML has no import warning");
        QFile original(path); require(original.open(QIODevice::ReadOnly), "read original template");
        const auto raw = original.readAll();
        { QFile expected(path + ".expected-original.bin"); require(expected.open(QIODevice::WriteOnly)
            && expected.write(raw) == raw.size(), "save expected original bytes for reopen"); }
        const auto originalPath = path + ".original.html";
        require(widget->exportOriginalFile(originalPath, &error), "export retained original HTML");
        QFile saved(originalPath); require(saved.open(QIODevice::ReadOnly) && saved.readAll() == raw, "original source byte exact");
        const auto current = QString::fromUtf8(parent.get("scrolltext.html"));
        const QString lossesPath = path + ".losses.html";
        const QByteArray losses = "<meta charset='windows-1252'><p style='font-size:24px;color:#ff8000;text-shadow:2px 3px black;letter-spacing:4px'>Gr\374\337e <mark>MARK</mark> <del>Alt</del> <ins>Neu</ins></p>";
        { QFile file(lossesPath); require(file.open(QIODevice::WriteOnly) && file.write(losses) == losses.size(), "write encoded HTML"); }
        require(widget->importFile(lossesPath, &error), "import Windows-1252 with semantic formatting");
        qInfo("ScrollText HTML: Windows-1252 imported");
        require(notice->text().contains("text-shadow") && !notice->text().contains("letter-spacing"), "concrete notices exclude preserved letter spacing");
        require(QString::fromUtf8(parent.get("scrolltext.html")).contains("letter-spacing:4px"), "letter spacing retained in native source");
        const auto spacedExport = lossesPath + ".export.html";
        require(widget->exportFile(spacedExport, &error), "export letter spacing");
        ScrollTextProducerWidget spacedRoundtrip(window);
        require(spacedRoundtrip.importFile(spacedExport, &error), "reimport letter spacing");
        std::unique_ptr<Mlt::Producer> spacedProducer(spacedRoundtrip.newProducer(MLT.profile()));
        require(sourceImage(*spacedProducer) == sourceImage(parent), "letter spacing export/reimport pixel exact");
        require(editor->toPlainText().contains("Grüße"), "declared non-UTF8 correctly decoded");
        require(widget->exportOriginalFile(originalPath, &error), "export original non-UTF8");
        { QFile file(originalPath); require(file.open(QIODevice::ReadOnly) && file.readAll() == losses, "original non-UTF8 byte exact"); }
        require(QByteArray::fromBase64(parent.get("scrolltext.import.bytes")) == losses, "original bytes in producer");
        window->undoStack()->undo();
        require(QString::fromUtf8(parent.get("scrolltext.html")) == current
                && QByteArray::fromBase64(parent.get("scrolltext.import.bytes")) == raw, "import undo restores HTML and provenance");
        window->undoStack()->redo();
        require(notice->text().contains("text-shadow") && QByteArray::fromBase64(parent.get("scrolltext.import.bytes")) == losses, "redo restores import report and original");
        window->undoStack()->undo();
        { QFile file(lossesPath); require(file.open(QIODevice::WriteOnly), "write invalid UTF8"); file.write("<meta charset='utf-8'><p>\xff</p>"); }
        require(!widget->importFile(lossesPath, &error) && QString::fromUtf8(parent.get("scrolltext.html")) == current,
                "invalid encoding rejected without text loss");
        qInfo("ScrollText HTML: importing clipboard HTML");
        auto *mime = new QMimeData; mime->setHtml("<p style='opacity:0.4'><mark>Paste Ω</mark></p>");
        QApplication::clipboard()->setMimeData(mime);
        editor->moveCursor(QTextCursor::End); editor->paste();
        require(notice->text().contains("opacity") && editor->toPlainText().contains("Paste Ω"), "rich paste follows same import report path");
        window->undoStack()->undo();
        require(QString::fromUtf8(parent.get("scrolltext.html")) == current
                && QByteArray::fromBase64(parent.get("scrolltext.import.bytes")) == raw, "paste undo restores full state");
        qInfo("PASS: HTML loss notices/original bytes/encoding/semantic styles/paste/atomic undo-redo");
    }
    const auto unchanged = editor->toHtml();
    require(!widget->importFile(path + ".missing", &error) && editor->toHtml() == unchanged,
            "failed import preserves document");
    require(QFile::remove(path), "original HTML file removed before project reopen");
    require(window->isWindowModified(), "properties edit marks project modified");
    qInfo("PASS: HTML import/export, project undo/redo, fonts, typing, live properties, source file removal");
}
static void shadowProperties(MainWindow *window, ScrollTextProducerWidget *widget, Mlt::Producer &producer)
{
    auto parent = producer.parent();
    const auto original = sourceImage(parent);
    auto *enabled = widget->findChild<QCheckBox *>("scrolltextShadowEnabled");
    auto *opacity = widget->findChild<QDoubleSpinBox *>("scrolltextShadowOpacity");
    auto *x = widget->findChild<QDoubleSpinBox *>("scrolltextShadowX");
    auto *y = widget->findChild<QDoubleSpinBox *>("scrolltextShadowY");
    auto *blur = widget->findChild<QDoubleSpinBox *>("scrolltextShadowBlur");
    auto *color = widget->findChild<QPushButton *>("scrolltextShadowColor");
    require(enabled && opacity && x && y && blur && color, "all shadow controls");
    require(!enabled->isChecked() && !opacity->isEnabled() && color->text() == "#000000",
            "legacy source defaults to disabled black shadow");
    enabled->click();
    require(parent.get_int("scrolltext.shadow.enabled") && opacity->isEnabled(), "shadow checkbox updates source");
    require(sourceImage(parent) != original, "shadow visible in native preview");
    window->undoStack()->undo();
    require(!enabled->isChecked() && sourceImage(parent) == original, "shadow undo restores original pixels");
    window->undoStack()->redo();
    bool colorChosen = false;
    QTimer::singleShot(50, window, [&colorChosen] {
        for (auto *top : QApplication::topLevelWidgets()) {
            if (auto *dialog = qobject_cast<QColorDialog *>(top)) {
                dialog->setCurrentColor(QColor("#2030c0"));
                colorChosen = true;
                dialog->accept();
            }
        }
    });
    color->click();
    require(colorChosen && QString::fromUtf8(parent.get("scrolltext.shadow.color")) == "#2030c0",
            "shadow color dialog and persistence");
    window->undoStack()->undo();
    require(color->text() == "#000000", "color undo updates properties");
    opacity->setValue(0);
    require(sourceImage(parent) == original, "zero opacity is pixel-identical");
    opacity->setValue(60);
    x->setValue(-8); y->setValue(5); blur->setValue(0);
    const auto hard = sourceImage(parent);
    blur->setValue(4);
    require(sourceImage(parent) != hard, "soft shadow preview");
    window->undoStack()->undo();
    require(blur->value() == 0 && sourceImage(parent) == hard, "blur undo");
    window->undoStack()->redo();
    require(blur->value() == 4 && parent.get_double("scrolltext.shadow.offset_x") == -8,
            "blur redo and signed offset");
    std::unique_ptr<Mlt::Producer> created(widget->newProducer(MLT.profile()));
    const double required = (MLT.profile().height()
        + ScrollText::textHeight(QString::fromUtf8(parent.get("scrolltext.html")), MLT.profile().width())
        + 9) / parent.get_double("scrolltext.speed"); // +5 vertical offset, +4 blur radius.
    require(created->get_out() == int(std::ceil(required * MLT.profile().fps())),
            "new clip duration includes full shadow tail");
    widget->grab().save(qEnvironmentVariable("SCROLLTEXT_SELFTEST_OUTPUT") + ".shadow-properties.png");
    qInfo("PASS: shadow controls/color/opacity/signed offsets/blur/live preview/undo/redo");
}
static void motionProperties(MainWindow *window, ScrollTextProducerWidget *widget, Mlt::Producer &producer)
{
    auto parent = producer.parent();
    const QString html = QString::fromUtf8(parent.get("scrolltext.html"));
    const auto shadow = ScrollText::readShadow(parent.get_properties());
    const auto initialImage = sourceImage(parent);
    auto *direction = widget->findChild<QComboBox *>("scrolltextDirection");
    auto *loop = widget->findChild<QCheckBox *>("scrolltextLoop");
    auto *gap = widget->findChild<QDoubleSpinBox *>("scrolltextGap");
    auto *credits = widget->findChild<QPushButton *>("scrolltextCreditsPreset");
    auto *ticker = widget->findChild<QPushButton *>("scrolltextTickerPreset");
    require(direction && loop && gap && credits && ticker, "motion properties and two presets");
    require(direction->currentData() == "up" && !loop->isChecked() && !gap->isEnabled(), "legacy motion defaults");
    for (const auto &value : {"down", "left", "right", "up"}) {
        direction->setCurrentIndex(direction->findData(value));
        require(QString::fromUtf8(parent.get("scrolltext.direction")) == value, "direction control updates source");
        require(QString::fromUtf8(parent.get("scrolltext.html")) == html, "direction change preserves exact original HTML");
    }
    const int count = window->undoStack()->count();
    ticker->click();
    require(window->undoStack()->count() == count + 1 && direction->currentData() == "left" && loop->isChecked(),
            "ticker preset is one command");
    require(sourceImage(parent) != initialImage, "ticker changes actual preview layout");
    window->undoStack()->undo();
    require(direction->currentData() == "up" && !loop->isChecked() && sourceImage(parent) == initialImage,
            "preset undo restores exact vertical preview");
    window->undoStack()->redo();
    gap->setValue(40);
    require(parent.get_double("scrolltext.gap") == 40, "repeat gap in project");
    loop->click();
    require(!gap->isEnabled() && !parent.get_int("scrolltext.loop"), "loop checkbox disables repeat gap");
    window->undoStack()->undo();
    require(loop->isChecked() && gap->isEnabled() && gap->value() == 40, "loop undo retains gap");
    credits->click();
    require(direction->currentData() == "up" && !loop->isChecked() && sourceImage(parent) == initialImage,
            "credits preset restores accepted vertical image");
    window->undoStack()->undo();
    require(direction->currentData() == "left" && loop->isChecked(), "credits preset undo");
    require(QString::fromUtf8(parent.get("scrolltext.html")) == html
            && ScrollText::readShadow(parent.get_properties()) == shadow, "presets preserve HTML and approved shadow");
    std::unique_ptr<Mlt::Producer> created(widget->newProducer(MLT.profile()));
    require(ScrollText::readMotion(created->get_properties()) == ScrollText::readMotion(parent.get_properties()),
            "generator creation uses motion settings");
    widget->grab().save(qEnvironmentVariable("SCROLLTEXT_SELFTEST_OUTPUT") + ".motion-properties.png");
    qInfo("PASS: directions/loop/gap/two atomic presets/exact HTML and shadow preservation/undo/preview");
}
static void typeSize(QDoubleSpinBox *size, int points)
{
    size->setFocus();
    QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier);
    QApplication::sendEvent(size, &select);
    for (const auto &character : QString::number(points)) {
        QKeyEvent key(QEvent::KeyPress, Qt::Key_0 + character.digitValue(), Qt::NoModifier, QString(character));
        QApplication::sendEvent(size, &key);
    }
    QKeyEvent commit(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QApplication::sendEvent(size, &commit);
    QApplication::processEvents();
}
static void checkResolvedSize(QTextDocument &document, int points)
{
    for (auto block = document.begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto fragment = it.fragment();
            if (fragment.text().trimmed().isEmpty()) continue;
            const auto format = fragment.charFormat();
            if (std::abs(format.font().pointSizeF() - points) > .01)
                qCritical("Font size mismatch: requested %d, nominal %.2f, resolved %.2f, relative adjustment %d",
                          points, format.fontPointSize(), format.font().pointSizeF(),
                          format.intProperty(QTextFormat::FontSizeAdjustment));
            require(std::abs(format.font().pointSizeF() - points) < .01, "actual resolved font size matches control");
        }
    }
}
static void fontSizeProperties(MainWindow *window, ScrollTextProducerWidget *widget, Mlt::Producer &producer)
{
    auto parent = producer.parent();
    const auto before = QString::fromUtf8(parent.get("scrolltext.html"));
    const auto shadow = ScrollText::readShadow(parent.get_properties());
    const auto motion = ScrollText::readMotion(parent.get_properties());
    const int history = window->undoStack()->index();
    const QString path = qEnvironmentVariable("SCROLLTEXT_SELFTEST_OUTPUT") + ".size-input.html";
    QFile fixture(path); require(fixture.open(QIODevice::WriteOnly), "font size fixture");
    fixture.write("<body style='font-size:20px;color:#ff8000'><h1 align='center'>"
                  "<b style='font-family:DejaVu Sans'>HDR</b> "
                  "<i style='font-family:DejaVu Serif;color:#80ff80'>ABC</i></h1>"
                  "<p style='font-size:small'><u>small</u></p></body>");
    fixture.close();
    QString error;
    require(widget->importFile(path, &error), "import relative heading and CSS size");
    auto *editor = widget->findChild<QTextEdit *>("scrolltextEditor");
    auto *size = widget->findChild<QDoubleSpinBox *>("scrolltextFontSize");
    require(editor && size && motion.horizontal() && motion.loop && shadow.enabled, "size test in ticker/loop/shadow context");
    double previousWidth = 0, previousHeight = 0;
    QByteArray firstImage, previousImage;
    int previousInkHeight = 0;
    QJsonArray measurements;
    for (int points : {20, 80, 150, 20}) {
        editor->setFocus();
        QKeyEvent select(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier);
        QApplication::sendEvent(editor, &select);
        require(editor->textCursor().selectedText().contains("HDR"), "real editor select-all");
        typeSize(size, points);
        require(size->value() == points, "point control commits keyboard input");
        checkResolvedSize(*editor->document(), points);
        const auto html = QString::fromUtf8(parent.get("scrolltext.html"));
        require(html == editor->toHtml() && html.contains(QString("font-size:%1pt").arg(points)), "absolute size stored in native HTML");
        ScrollText::Document reloaded;
        reloaded.setHtml(html);
        checkResolvedSize(reloaded, points);
        QImage device(1, 1, QImage::Format_RGBA8888); ScrollText::setupDevice(device);
        ScrollText::Document ticker; ticker.documentLayout()->setPaintDevice(&device);
        ScrollText::layoutDocument(ticker, html, 320, true);
        checkResolvedSize(ticker, points);
        require(ticker.blockCount() == 1 && ticker.begin().layout()->lineCount() == 1, "large ticker stays one line");
        const double width = ticker.size().width();
        const double height = editor->document()->begin().layout()->lineAt(0).height();
        Mlt::Producer fresh(MLT.profile(), "nanotank_scrolltext");
        fresh.set("scrolltext.html", html.toUtf8().constData());
        fresh.set("scrolltext.speed", parent.get_double("scrolltext.speed"));
        ScrollText::writeMotion(fresh.get_properties(), motion);
        ScrollText::writeShadow(fresh.get_properties(), shadow);
        require(sourceImage(parent, 250) == sourceImage(fresh, 250),
                "cached loop extent/phase matches a fresh producer after resizing");
        const auto rendered = sourceImage(parent);
        if (points == 150) {
            const auto output = qEnvironmentVariable("SCROLLTEXT_SELFTEST_OUTPUT");
            require(window->saveXML(output + ".size-150.mlt", false), "save real 150pt timeline");
            QFile expected(output + ".size-150.rgba");
            require(expected.open(QIODevice::WriteOnly), "150pt composite reference");
            expected.write(sourceImage(*window->multitrack()));
        }
        int top = 180, bottom = -1;
        for (int y = 0; y < 180; ++y) for (int x = 0; x < 320; ++x)
            if (static_cast<unsigned char>(rendered[(y * 320 + x) * 4 + 3]) >= 200) {
                top = qMin(top, y); bottom = qMax(bottom, y);
            }
        require(bottom >= top, "visible native text pixels at selected size");
        if (points == 20 && firstImage.isEmpty()) firstImage = rendered;
        else if (points == 20) require(rendered == firstImage, "return to 20 pt invalidates layout cache correctly");
        else require(width > previousWidth * 1.6 && height > previousHeight * 1.6
                     && rendered != previousImage && bottom - top + 1 > previousInkHeight + 10,
                     "actual editor and ticker dimensions/rendering grow with font size");
        measurements.append(QJsonObject{{"points", points}, {"editor_line_height", height}, {"ticker_width", width},
                                        {"loop_period_pixels", width + motion.gap}, {"native_ink_height", bottom - top + 1}});
        QImage frame(reinterpret_cast<const uchar *>(rendered.constData()), 320, 180, QImage::Format_RGBA8888);
        frame.save(path + QString(".%1.png").arg(points));
        editor->grab().save(path + QString(".%1.editor.png").arg(points));
        require(ScrollText::readMotion(parent.get_properties()) == motion
                && ScrollText::readShadow(parent.get_properties()) == shadow, "size change retains loop/gap/shadow");
        previousWidth = width; previousHeight = height;
        previousImage = rendered; previousInkHeight = bottom - top + 1;
    }
    // A partial selection must keep different sizes, colors and font styles.
    auto cursor = editor->textCursor(); cursor.setPosition(0); cursor.setPosition(3, QTextCursor::KeepAnchor);
    editor->setTextCursor(cursor); typeSize(size, 80);
    bool small = false, large = false, bold = false, italic = false, underline = false, orange = false, green = false;
    for (auto block = editor->document()->begin(); block.isValid(); block = block.next())
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto f = it.fragment().charFormat();
            small |= f.font().pointSizeF() == 20; large |= f.font().pointSizeF() == 80;
            bold |= f.fontWeight() >= QFont::Bold; italic |= f.fontItalic(); underline |= f.fontUnderline();
            orange |= f.foreground().color() == QColor("#ff8000"); green |= f.foreground().color() == QColor("#80ff80");
        }
    require(small && large && bold && italic && underline && orange && green, "mixed sizes retain colors/styles");
    const auto mixed = sourceImage(parent);
    Mlt::Consumer xml(MLT.profile(), "xml", "string"); xml.set("store", "shotcut"); xml.connect(parent); xml.start();
    Mlt::Producer loaded(MLT.profile(), "xml-string", xml.get("string"));
    require(loaded.is_valid() && sourceImage(loaded) == mixed, "mixed-size HTML project roundtrip renders identically");
    window->undoStack()->undo(); require(sourceImage(parent) == firstImage, "size undo restores rendered output");
    window->undoStack()->redo(); require(sourceImage(parent) == mixed, "size redo restores mixed rendered output");
    QFile result(path + ".json"); require(result.open(QIODevice::WriteOnly), "size measurements file");
    result.write(QJsonDocument(measurements).toJson()); result.close();
    window->undoStack()->setIndex(history);
    require(QString::fromUtf8(parent.get("scrolltext.html")) == before, "size test restores original HTML");
    qInfo("PASS: keyboard-driven 20/80/150pt selection, resolved sizes, HTML reload, ticker width/period, native images, cache, mixed formats and undo/XML");
}
static void settleTimeline(int milliseconds = 80)
{
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}
static QQuickItem *lengthClip(QQuickItem *root)
{
    if (!root) return nullptr;
    if (root->property("mltService").toString() == "nanotank_scrolltext"
        && root->property("clipStart").toInt() == 0) return root;
    for (auto *child : root->childItems()) if (auto *found = lengthClip(child)) return found;
    return nullptr;
}
static void dragLength(MainWindow *window, int track, int frames)
{
    auto *dock = window->timelineDock();
    auto *view = dock->findChild<QQuickWidget *>();
    require(view && view->rootObject(), "real timeline QML view");
    auto *clip = lengthClip(view->rootObject());
    require(clip && !clip->property("elided").toBool(), "visible native timeline clip edge");
    const QPointF start = clip->mapToScene(QPointF(clip->width() - 2, clip->height() / 2));
    const QPointF end = clip->mapToScene(QPointF(frames * dock->model()->scaleFactor() - 2, clip->height() / 2));
    require(end.x() > 0 && end.x() < view->width() && end.y() < view->height(), "drag target within visible timeline");
    auto send = [view](QEvent::Type type, QPointF point, Qt::MouseButton button, Qt::MouseButtons buttons) {
        QMouseEvent event(type, point, QPointF(view->mapToGlobal(point.toPoint())), button, buttons, Qt::NoModifier);
        QApplication::sendEvent(view, &event);
        QApplication::processEvents();
    };
    send(QEvent::MouseMove, start, Qt::NoButton, Qt::NoButton);
    send(QEvent::MouseButtonPress, start, Qt::LeftButton, Qt::LeftButton);
    const double sign = end.x() >= start.x() ? 1 : -1;
    send(QEvent::MouseMove, start + QPointF(sign * 20, 0), Qt::NoButton, Qt::LeftButton);
    QPointF target = end;
    send(QEvent::MouseMove, target, Qt::NoButton, Qt::LeftButton);
    // QQuick's drag threshold can consume the initial movement. Continue the
    // actual mouse drag until the real model reports the exact target duration.
    for (int attempt = 0; attempt < 3; ++attempt) {
        auto current = dock->model()->getClipInfo(track, 0);
        if (!current || current->frame_count == frames) break;
        target += QPointF((frames - current->frame_count) * dock->model()->scaleFactor(), 0);
        send(QEvent::MouseMove, target, Qt::NoButton, Qt::LeftButton);
    }
    send(QEvent::MouseButtonRelease, target, Qt::LeftButton, Qt::NoButton);
    settleTimeline();
    MLT.pause(); MLT.stop();
    auto info = dock->model()->getClipInfo(track, 0);
    if (!info || info->frame_count != frames)
        qCritical("Timeline edge drag: wanted %d, got %d, source length %d", frames,
                  info ? info->frame_count : -1, info ? info->length : -1);
    require(info && info->frame_count == frames && info->frame_in == 0, "actual edge drag reaches requested duration without changing In");
}
static void scrolltextLengthSelfTest(MainWindow *window)
{
    QTimer::singleShot(600, window, [window] {
        try {
            MLT.setProfile("atsc_1080p_25"); MLT.profile().set_width(320); MLT.profile().set_height(180);
            MLT.profile().set_explicit(true); MLT.updatePreviewProfile();
            Settings.setTimelineSnap(false); Settings.setTimelineDragScrub(false);
            Settings.setTimelineRipple(false); Settings.setTimelineAllowTransitions(false);
            window->resize(1600, 1000);
            auto *dock = window->timelineDock(); dock->show(); dock->setMinimumHeight(300);
            require(QMetaObject::invokeMethod(dock, "load", Qt::DirectConnection, Q_ARG(bool, false)), "timeline load");
            MLT.pause(); MLT.stop();
            auto *model = dock->model(); model->createIfNeeded();
            Mlt::Producer seed(MLT.profile(), "nanotank_scrolltext");
            seed.set("scrolltext.html", "<p style='font-size:24px;color:white'><b>ABC</b> <i style='color:#ff8000'>Ticker</i></p>");
            ScrollText::Motion motion; motion.direction = "left"; motion.loop = true; motion.gap = 20;
            ScrollText::writeMotion(seed.get_properties(), motion);
            auto shadow = ScrollText::readShadow(seed.get_properties()); shadow.enabled = true;
            ScrollText::writeShadow(seed.get_properties(), shadow);
            Mlt::Consumer serializer(MLT.profile(), "xml", "string");
            serializer.set("store", "shotcut"); serializer.connect(seed); serializer.start();
            QDomDocument legacy; require(bool(legacy.setContent(QByteArray(serializer.get("string")))), "legacy XML fixture");
            const auto producers = legacy.elementsByTagName("producer");
            require(producers.size() == 1, "single native source fixture");
            auto sourceNode = producers.at(0).toElement();
            sourceNode.setAttribute("in", "0"); sourceNode.setAttribute("out", "374");
            for (const auto &entry : {qMakePair(QString("length"), QString("375")),
                                      qMakePair(QString("ignore_points"), QString("0"))}) {
                QDomElement property;
                for (auto node = sourceNode.firstChildElement("property"); !node.isNull(); node = node.nextSiblingElement("property"))
                    if (node.attribute("name") == entry.first) { property = node; break; }
                if (property.isNull()) { property = legacy.createElement("property"); property.setAttribute("name", entry.first); sourceNode.appendChild(property); }
                while (!property.firstChild().isNull()) property.removeChild(property.firstChild());
                property.appendChild(legacy.createTextNode(entry.second));
            }
            Mlt::Producer source(MLT.profile(), "xml-string", legacy.toString().toUtf8().constData());
            require(source.is_valid() && source.get_playtime() == 375, "old 15-second source opens without resizing selected range");
            const auto phase = sourceImage(source, 250);
            const auto html = QString::fromUtf8(source.get("scrolltext.html"));
            Mlt::Producer background(MLT.profile(), "avformat", qgetenv("SCROLLTEXT_SELFTEST_BACKGROUND").constData());
            require(background.is_valid(), "120-second background");
            background.set_in_and_out(0, 2999);
            int lower = model->bottomVideoTrackIndex();
            require(model->appendClip(lower, background, false, false) == 0, "long background on V1");
            const int upper = model->addVideoTrack();
            require(model->appendClip(upper, source, false, false) == 0, "15-second ticker on V2");
            model->setScaleFactor(.2); dock->setSelection({QPoint(0, upper)});
            settleTimeline(250); model->setScaleFactor(.2); settleTimeline();
            auto initial = model->getClipInfo(upper, 0);
            require(initial && initial->frame_count == 375, "timeline initially 15 seconds");
            const int history = window->undoStack()->index();
            dragLength(window, upper, 3000);
            require(window->undoStack()->index() == history + 1, "edge drag creates one normal trim undo command");
            window->undoStack()->undo(); require(model->getClipInfo(upper, 0)->frame_count == 375, "extension undo to 15 seconds");
            window->undoStack()->redo(); require(model->getClipInfo(upper, 0)->frame_count == 3000, "extension redo to 120 seconds");
            settleTimeline(); dragLength(window, upper, 750); // 30 seconds, same real edge.
            // Shotcut merges consecutive trims of the same edge, including
            // opposite directions, until a save/other command creates a boundary.
            require(window->undoStack()->index() == history + 1, "consecutive edge trims merge normally");
            window->undoStack()->undo(); require(model->getClipInfo(upper, 0)->frame_count == 375, "merged trim undo restores original 15 seconds");
            window->undoStack()->redo(); require(model->getClipInfo(upper, 0)->frame_count == 750, "merged trim redo restores 30 seconds");
            const auto checkpoint = qEnvironmentVariable("SCROLLTEXT_SELFTEST_OUTPUT") + ".trim-checkpoint.mlt";
            require(window->saveXML(checkpoint, false), "save 30-second trim checkpoint");
            window->undoStack()->setClean(); // MainWindow's normal successful-save boundary.
            settleTimeline(); dragLength(window, upper, 3000);
            require(window->undoStack()->index() == history + 2, "saved checkpoint separates trim commands");
            window->undoStack()->undo(); require(model->getClipInfo(upper, 0)->frame_count == 750, "post-save extension undo restores 30 seconds");
            window->undoStack()->redo(); require(model->getClipInfo(upper, 0)->frame_count == 3000, "post-save extension redo restores 120 seconds");
            qInfo("PASS: real edge drags 15/120/30/120 seconds; normal merged and saved-boundary undo/redo");
            auto info = model->getClipInfo(upper, 0); auto parent = info->producer->parent();
            require(parent.get_double("scrolltext.speed") == 80 && QString::fromUtf8(parent.get("scrolltext.html")) == html
                    && ScrollText::readMotion(parent.get_properties()) == motion, "trims preserve content/speed/motion");
            require(sourceImage(parent, 250) == phase, "trim preserves existing absolute animation phase");
            const auto late = sourceImage(parent, 2975);
            const auto next = sourceImage(parent, 2976);
            require(late != next && std::any_of(late.begin(), late.end(), [](char value) { return value != 0; }), "loop still moves at 119 seconds");
            const auto output = qEnvironmentVariable("SCROLLTEXT_SELFTEST_OUTPUT");
            require(window->saveXML(output, false), "save 120-second project");
            window->setWindowModified(false); MLT.pause(); MLT.closeConsumer();
            require(window->open(output), "reopen extended project");
            QTimer::singleShot(500, window, [window, upper, output, late, motion] {
                try {
                    MLT.pause(); MLT.stop();
                    auto *model = window->timelineDock()->model();
                    auto info = model->getClipInfo(upper, 0);
                    require(info && info->frame_count == 3000, "reopened 120-second clip");
                    auto parent = info->producer->parent();
                    require(sourceImage(parent, 2975) == late, "late phase survives save/reopen");
                    require(!parent.get_data(kAudioLevelsProperty), "no waveform materialization for silent ScrollText source");
                    QFile expected(output + ".late.rgba"); require(expected.open(QIODevice::WriteOnly), "late preview reference");
                    for (int frame : {2950, 2999}) expected.write(sourceImage(*window->multitrack(), frame));
                    expected.close();
                    auto *widget = qobject_cast<ScrollTextProducerWidget *>(window->loadProducerWidget(info->producer));
                    auto *loop = widget->findChild<QCheckBox *>("scrolltextLoop");
                    loop->click();
                    const auto clear = sourceImage(parent, 2975);
                    require(std::all_of(clear.begin(), clear.end(), [](char value) { return value == 0; }), "non-loop tail transparent at 119 seconds");
                    require(window->saveXML(output + ".once.mlt", false), "save extended non-loop project");
                    window->undoStack()->undo();
                    require(ScrollText::readMotion(parent.get_properties()) == motion && sourceImage(parent, 2975) == late,
                            "loop undo returns identical late animation");
                    require(window->saveXML(output, false), "save final extended looping project");
                    QFile report(output + ".length.json"); require(report.open(QIODevice::WriteOnly), "length report");
                    report.write(QJsonDocument(QJsonObject{{"initial_frames", 375}, {"extended_frames", 3000},
                        {"source_capacity", parent.get_length()}, {"real_edge_drag", true}, {"undo_redo", true},
                        {"late_seek", 2975}, {"non_loop_transparent", true}, {"reopened", true}}).toJson()); report.close();
                    window->timelineDock()->grab().save(output + ".timeline.png");
                    MLT.seek(2975); MLT.play();
                    QTimer::singleShot(350, window, [window, output] {
                        MLT.pause();
                        try { exportProject(window, output); }
                        catch (const std::exception &error) { qCritical("Length export: %s", error.what()); QApplication::exit(1); }
                    });
                } catch (const std::exception &error) { qCritical("Length reopen: %s", error.what()); QApplication::exit(1); }
            });
        } catch (const std::exception &error) { qCritical("Length UI test: %s", error.what()); QApplication::exit(1); }
    });
}

void scrolltextSelfTest(MainWindow *window)
{
    if (qEnvironmentVariableIsSet("SCROLLTEXT_SELFTEST_LENGTH")) {
        scrolltextLengthSelfTest(window);
        return;
    }
    QTimer::singleShot(500, window, [window] {
        try {
            MLT.setProfile("atsc_1080p_25");
            MLT.profile().set_width(320);
            MLT.profile().set_height(180);
            MLT.updatePreviewProfile();
            OpenOtherDialog dialog(window);
            auto *tree = dialog.findChild<QTreeWidget *>("treeWidget");
            require(tree, "generator tree");
            const auto entries = tree->findItems("ScrollText", Qt::MatchExactly | Qt::MatchRecursive);
            require(entries.size() == 1, "ScrollText registered in Open Other");
            tree->setCurrentItem(entries.first());
            require(qobject_cast<ScrollTextProducerWidget *>(dialog.currentWidget()), "own source widget");
            std::unique_ptr<Mlt::Producer> text(dialog.newProducer(MLT.profile()));
            require(text && text->is_valid(), "dialog creates native source");
            auto *menu = window->findChild<QMenu *>("menuNew");
            require(menu, "Generate menu exists");
            QAction *action = nullptr;
            for (auto *candidate : menu->actions()) {
                if (candidate->objectName() == "nanotank_scrolltext") {
                    require(!action, "unique ScrollText action");
                    action = candidate;
                }
            }
            require(action && action->isVisible() && action->isEnabled()
                    && action->text() == "ScrollText", "visible enabled Generate ScrollText");
            menu->popup(window->mapToGlobal(QPoint(50, 50)));
            QApplication::processEvents();
            require(menu->isVisible() && !menu->actionGeometry(action).isEmpty(),
                    "ScrollText laid out in open Generate menu");
            click(menu, menu->actionGeometry(action).center());
            QDialog *generator = nullptr;
            for (auto *candidate : window->findChildren<QDialog *>()) {
                if (candidate->isVisible()
                    && candidate->findChild<ScrollTextProducerWidget *>())
                    generator = candidate;
            }
            require(generator, "menu mouse click opens ScrollText dialog");
            auto *buttons = generator->findChild<QDialogButtonBox *>();
            require(buttons && buttons->button(QDialogButtonBox::Open), "Open button");
            auto *open = buttons->button(QDialogButtonBox::Open);
            click(open, open->rect().center());
            require(MLT.producer() && MLT.producer()->is_valid()
                    && QString::fromUtf8(MLT.producer()->get("mlt_service")) == "nanotank_scrolltext",
                    "Generate Open loads native ScrollText in source monitor");
            text.reset(new Mlt::Producer(*MLT.producer()));
            qInfo("PASS: visible Generate ScrollText mouse click/dialog Open/source producer");
            auto dock = window->timelineDock();
            dock->show();
            require(QMetaObject::invokeMethod(dock, "load", Qt::DirectConnection, Q_ARG(bool, false)),
                    "timeline view");
            MLT.pause();
            MLT.stop();
            auto model = dock->model();
            model->createIfNeeded();
            MLT.stop();
            int lower = model->bottomVideoTrackIndex();
            const QByteArray background = qgetenv("SCROLLTEXT_SELFTEST_BACKGROUND");
            Mlt::Producer video(MLT.profile(), "avformat", background.constData());
            require(video.is_valid(), "background video");
            video.set_in_and_out(0, 99);
            require(model->appendClip(lower, video, false, false) == 0, "video on lower track");
            MLT.stop();
            const int upper = model->addVideoTrack();
            text->set_in_and_out(0, 99);
            MLT.stop();
            require(model->appendClip(upper, *text, false, false) == 0, "native clip on upper track");
            MLT.stop();
            model->splitClip(upper, 0, 50);
            auto right = model->getClipInfo(upper, 1);
            require(right && right->frame_in == 50, "split retains source In");
            MLT.stop();
            require(model->trimClipIn(upper, 1, 5, false, false) >= 0, "trim right cut");
            right = model->getClipInfo(upper, 2);
            require(right && right->frame_in == 55, "trim retains source phase");
            MLT.stop();
            require(model->trimClipIn(upper, 2, -5, false, false) >= 0, "restore trim");
            right = model->getClipInfo(upper, 1);
            require(right && right->frame_in == 50, "restored phase");
            require(qobject_cast<ScrollTextProducerWidget *>(window->loadProducerWidget(right->producer)),
                    "native properties dispatch");
            if (qEnvironmentVariableIsSet("SCROLLTEXT_SELFTEST_PHASE1B")) {
                auto *widget = qobject_cast<ScrollTextProducerWidget *>(window->loadProducerWidget(right->producer));
                editableProperties(window, widget, *right->producer);
                auto *speed = widget->findChild<QDoubleSpinBox *>("scrolltextSpeed");
                speed->setValue(60);
                dock->lift(upper, 1);
                window->undoStack()->undo(); // Reconstruct removed clip using UndoHelper.
                window->undoStack()->undo(); // Resolve reconstructed source by UUID.
                right = model->getClipInfo(upper, 1);
                require(right && right->producer && right->producer->parent().get_double("scrolltext.speed") == 80,
                        "speed undo after clip reconstruction targets live source");
                window->undoStack()->redo();
                right = model->getClipInfo(upper, 1);
                require(right->producer->parent().get_double("scrolltext.speed") == 60,
                        "speed redo after clip reconstruction");
                // Export at the original speed, retaining the imported rich text.
                auto *reloaded = qobject_cast<ScrollTextProducerWidget *>(window->loadProducerWidget(right->producer));
                reloaded->findChild<QDoubleSpinBox *>("scrolltextSpeed")->setValue(80);
            }
            if (qEnvironmentVariableIsSet("SCROLLTEXT_SELFTEST_SHADOW")) {
                right = model->getClipInfo(upper, 1);
                auto *widget = qobject_cast<ScrollTextProducerWidget *>(window->loadProducerWidget(right->producer));
                shadowProperties(window, widget, *right->producer);
            }
            if (qEnvironmentVariableIsSet("SCROLLTEXT_SELFTEST_MOTION")) {
                right = model->getClipInfo(upper, 1);
                auto *widget = qobject_cast<ScrollTextProducerWidget *>(window->loadProducerWidget(right->producer));
                motionProperties(window, widget, *right->producer);
            }
            if (qEnvironmentVariableIsSet("SCROLLTEXT_SELFTEST_FONT_SIZE")) {
                right = model->getClipInfo(upper, 1);
                auto *widget = qobject_cast<ScrollTextProducerWidget *>(window->loadProducerWidget(right->producer));
                fontSizeProperties(window, widget, *right->producer);
            }
            const QString output = qEnvironmentVariable("SCROLLTEXT_SELFTEST_OUTPUT");
            require(!output.isEmpty() && window->saveXML(output, false), "save normal Shotcut project");
            window->setWindowModified(false);
            // This test reopens synchronously without the file-dialog event
            // path. Quiesce preview before MainWindow purges MLT's pool.
            MLT.pause();
            MLT.closeConsumer();
            require(window->open(output), "reopen normal project");
            QTimer::singleShot(500, window, [window, upper, output] {
                try {
                    auto info = window->timelineDock()->model()->getClipInfo(upper, 1);
                    require(info && info->producer && info->frame_in == 50, "reopened split phase");
                    require(qobject_cast<ScrollTextProducerWidget *>(window->loadProducerWidget(info->producer)),
                            "reopened properties");
                    if (qEnvironmentVariableIsSet("SCROLLTEXT_SELFTEST_PHASE1B")) {
                        const auto html = QString::fromUtf8(info->producer->parent().get("scrolltext.html"));
                        require(html.contains("Serif") && html.contains("#ff8000")
                                && info->producer->parent().get_double("scrolltext.speed") == 80,
                                "reopened embedded HTML and speed without original file");
                        if (qEnvironmentVariableIsSet("SCROLLTEXT_SELFTEST_HTML_OPTIMIZATION")) {
                            QFile original(qEnvironmentVariable("SCROLLTEXT_SELFTEST_HTML") + ".expected-original.bin");
                            require(!QString::fromUtf8(info->producer->parent().get("scrolltext.import.original")).isEmpty()
                                    && original.open(QIODevice::ReadOnly)
                                    && QByteArray::fromBase64(info->producer->parent().get("scrolltext.import.bytes")) == original.readAll(),
                                    "reopened retained original after source deletion");
                        }
                    }
                    if (qEnvironmentVariableIsSet("SCROLLTEXT_SELFTEST_SHADOW")) {
                        auto parent = info->producer->parent();
                        const auto shadow = ScrollText::readShadow(parent.get_properties());
                        require(shadow.enabled && shadow.color == QColor(Qt::black) && shadow.opacity == .6
                                && shadow.x == -8 && shadow.y == 5 && shadow.blur == 4,
                                "reopened full shadow state");
                        auto *widget = qobject_cast<ScrollTextProducerWidget *>(window->loadProducerWidget(info->producer));
                        require(widget->findChild<QCheckBox *>("scrolltextShadowEnabled")->isChecked(),
                                "reopened shadow properties enabled");
                    }
                    if (qEnvironmentVariableIsSet("SCROLLTEXT_SELFTEST_MOTION")) {
                        auto parent = info->producer->parent();
                        const auto motion = ScrollText::readMotion(parent.get_properties());
                        require(motion.direction == "left" && motion.loop && motion.gap == 40, "reopened motion state");
                        auto *widget = qobject_cast<ScrollTextProducerWidget *>(window->loadProducerWidget(info->producer));
                        require(widget->findChild<QComboBox *>("scrolltextDirection")->currentData() == "left"
                                && widget->findChild<QCheckBox *>("scrolltextLoop")->isChecked(), "reopened motion controls");
                    }
                    auto count = std::make_shared<int>(0);
                    auto *videoWidget = qobject_cast<Mlt::VideoWidget *>(MLT.videoWidget());
                    require(videoWidget, "video preview widget");
                    QObject::connect(videoWidget, &Mlt::VideoWidget::frameDisplayed, window,
                                     [count](const SharedFrame &) { ++*count; });
                    MLT.seek(50);
                    MLT.play();
                    QTimer::singleShot(800, window, [window, output, count] {
                        MLT.pause();
                        if (*count == 0) {
                            qCritical("ScrollText: preview delivered no frames");
                            QApplication::exit(1);
                            return;
                        }
                        try {
                            exportProject(window, output);
                        } catch (const std::exception &e) {
                            qCritical("ScrollText queued export: %s", e.what());
                            QApplication::exit(1);
                        }
                    });
                } catch (const std::exception &e) {
                    qCritical("ScrollText application test: %s", e.what());
                    QApplication::exit(1);
                }
            });
        } catch (const std::exception &e) {
            qCritical("ScrollText application test: %s", e.what());
            QApplication::exit(1);
        }
    });
}
