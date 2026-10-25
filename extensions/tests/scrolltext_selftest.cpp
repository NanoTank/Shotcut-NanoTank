// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
// Minimal real application test; no SpeedZoom test hooks or state are reused.
#include "mainwindow.h"
#include "jobqueue.h"
#include "jobs/encodejob.h"
#include "settings.h"
#include <QDomDocument>
#include <QFileInfo>
#include "openotherdialog.h"
#include "mltcontroller.h"
#include "videowidget.h"
#include "docks/timelinedock.h"
#include "models/multitrackmodel.h"
#include "extensions/scrolltext/scrolltextproducerwidget.h"
#include <QApplication>
#include <QCheckBox>
#include <QColorDialog>
#include <QTextEdit>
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
static QByteArray sourceImage(Mlt::Producer &source)
{
    source.seek(50);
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
void scrolltextSelfTest(MainWindow *window)
{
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
