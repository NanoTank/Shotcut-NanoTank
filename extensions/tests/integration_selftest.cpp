// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
// Shared project smoke: real Qt editors, RIFE worker and native timeline undo.
#include "src/mainwindow.h"
#include "src/mltcontroller.h"
#include "src/docks/timelinedock.h"
#include "src/settings.h"
#include "src/videowidget.h"
#include "src/widgets/lumamixtransition.h"
#include "extensions/transitions/videotransition.h"
#include "extensions/scrolltext/scrolltextproducerwidget.h"
#include "extensions/rife/rifedialog.h"
#include "extensions/rife/rampplan.h"
#include <MltChain.h>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QTextEdit>
#include <QTimer>
#include <QUndoStack>
#include <stdexcept>

static void check(bool ok, const char *message)
{
    if (!ok) throw std::runtime_error(message);
}
static void click(QWidget *widget, QPoint p = {})
{
    if (p.isNull()) p = widget->rect().center();
    const QPointF global = widget->mapToGlobal(p);
    QMouseEvent down(QEvent::MouseButtonPress, p, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QMouseEvent up(QEvent::MouseButtonRelease, p, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(widget, &down);
    QCoreApplication::sendEvent(widget, &up);
}
extern void cleanupSelfTest(MainWindow *window);
extern void frameRepairSelfTest(MainWindow *window);
extern void adaptiveCadenceSelfTest(MainWindow *window);
extern void forwardSpeedSelfTest(MainWindow *window);
extern void chapterMarkersSelfTest(MainWindow *window);
extern void multiAudioSelfTest(MainWindow *window);
extern void streamCopySelfTest(MainWindow *window);
extern void chapterImportSelfTest(MainWindow *window);
extern void multiAudioImportSelfTest(MainWindow *window);
extern void multiAudioPlaybackSelfTest(MainWindow *window);
extern void cameraFlashSelfTest(MainWindow *window);
void integrationSelfTest(MainWindow *window)
{
    if (qEnvironmentVariableIsSet("NANOTANK_CHAPTER_IMPORT_SELFTEST")) {
        chapterImportSelfTest(window);
        return;
    }
    if (qEnvironmentVariableIsSet("NANOTANK_STREAM_COPY_SELFTEST")) {
        streamCopySelfTest(window);
        return;
    }
    if (qEnvironmentVariableIsSet("NANOTANK_MULTI_AUDIO_PLAYBACK_SELFTEST")) {
        multiAudioPlaybackSelfTest(window);
        return;
    }
    if (qEnvironmentVariableIsSet("NANOTANK_MULTI_AUDIO_IMPORT_SELFTEST")) {
        multiAudioImportSelfTest(window);
        return;
    }
    if (qEnvironmentVariableIsSet("NANOTANK_MULTI_AUDIO_SELFTEST")) {
        multiAudioSelfTest(window);
        return;
    }
    if (qEnvironmentVariableIsSet("NANOTANK_CHAPTER_MARKERS_SELFTEST")) {
        chapterMarkersSelfTest(window);
        return;
    }
    if (qEnvironmentVariableIsSet("NANOTANK_CAMERA_FLASH_SELFTEST")) {
        cameraFlashSelfTest(window);
        return;
    }
    if (qEnvironmentVariableIsSet("NANOTANK_FORWARD_SPEED_SELFTEST")) {
        forwardSpeedSelfTest(window);
        return;
    }
    if (qEnvironmentVariableIsSet("NANOTANK_CADENCE_SELFTEST")) {
        adaptiveCadenceSelfTest(window);
        return;
    }
    if (qEnvironmentVariableIsSet("NANOTANK_FRAMEREPAIR_SELFTEST")) {
        frameRepairSelfTest(window);
        return;
    }
    if (qEnvironmentVariableIsSet("NANOTANK_CLEANUP_SELFTEST")) {
        cleanupSelfTest(window);
        return;
    }
    QTimer::singleShot(800, window, [window]() {
        try {
            const auto work = qEnvironmentVariable("NANOTANK_INTEGRATION_WORK");
            const auto source = qEnvironmentVariable("NANOTANK_INTEGRATION_SOURCE");
            const auto playback = qEnvironmentVariable("NANOTANK_PLAYBACK_PROJECT");
            const bool acceptance = qEnvironmentVariableIsSet("NANOTANK_INTEGRATION_ACCEPTANCE");
            if (!playback.isEmpty()) {
                check(window->open(playback, nullptr, false, true), "playback project");
                auto video = qobject_cast<Mlt::VideoWidget *>(MLT.videoWidget());
                check(video, "video widget");
                auto displayed = std::make_shared<int>(0);
                QObject::connect(video, &Mlt::VideoWidget::frameDisplayed, window,
                                 [displayed](const SharedFrame &) { ++*displayed; });
                MLT.seek(120); MLT.play();
                QTimer::singleShot(3000, window, [=]() {
                    const int position = MLT.producer()->position(); MLT.pause();
                    video->grabFramebuffer().save(work + "/video.png");
                    window->grab().save(work + "/window.png");
                    if (acceptance) check(window->saveXML(work + "/reopened.mlt"), "acceptance save after playback");
                    QFile out(work + "/playback.json");
                    if (out.open(QIODevice::WriteOnly)) {
                        out.write(QJsonDocument(QJsonObject{{"legacy",video->oldVideoOutput()},
                                                           {"displayed_frames",*displayed},
                                                           {"position",position}}).toJson()); out.close();
                    }
                    window->undoStack()->setClean(); window->setWindowModified(false); window->close();
                });
                return;
            }
            check(!work.isEmpty() && !source.isEmpty(), "integration inputs");
            Settings.setTimelinePreviewTransition(false);
            auto dock = window->timelineDock(); dock->show();
            check(QMetaObject::invokeMethod(dock, "load", Qt::DirectConnection, Q_ARG(bool, false)), "timeline QML");
            auto model = dock->model(); model->createIfNeeded();
            const int base = model->bottomVideoTrackIndex();
            Mlt::Producer a(MLT.profile(), "avformat", source.toUtf8().constData());
            a.set_in_and_out(0, 49);
            check(model->appendClip(base, a, false) == 0, "first source");
            a.set_in_and_out(50, 99);
            check(model->appendClip(base, a, false) == 1, "second source");
            check(model->addTransition(base, 1, 25, false, false) == 1, "normal overlap");
            dock->setSelection({QPoint(1, base)});
            auto mix = model->getClipInfo(base, 1);
            auto zoom = qobject_cast<LumaMixTransition *>(window->loadProducerWidget(mix->producer));
            check(zoom, "SpeedZoom editor");
            auto list = zoom->findChild<QListWidget *>("lumaCombo");
            list->setCurrentRow(list->count()-1);
            auto presets = zoom->findChild<QComboBox *>("warpPreset");
            check(presets && presets->count() == 4, "Gentle Reference Extreme Custom");
            for (int index : {0, 2, 1}) {
                check(QMetaObject::invokeMethod(presets, "activated", Qt::DirectConnection, Q_ARG(int, index)), "preset edit");
                window->undoStack()->undo(); window->undoStack()->redo();
            }
            auto end = zoom->findChild<QDoubleSpinBox *>("warp_a_end");
            if (acceptance) {
                auto blend = zoom->findChild<QSpinBox *>("warp_blend_frames");
                check(blend && blend->value() == 0, "packaged blend control/default");
                blend->setValue(5);
            }
            end->setValue(4.25);
            QMetaObject::invokeMethod(end, "editingFinished", Qt::DirectConnection);
            auto mixParent = model->getClipInfo(base, 1)->producer->parent();
            const auto expectedZoom = Extensions::readState(mixParent);
            check(expectedZoom.service == "speedzoom_transition" && expectedZoom.properties.value("warp_a_end").toDouble() == 4.25, "custom persisted");
            a.set_in_and_out(39, 88); // 1.56..3.56s on a 25fps project, 30fps source.
            check(model->insertClip(base, a, 100, false, false) >= 0, "RIFE target after overlap");
            const int rampFrames = Extensions::planRamp(50, 8, 20, 25).frames;
            const int total = 100 + rampFrames;
            model->addVideoTrack();
            const int lower = base + 1, upper = 0;
            ScrollTextProducerWidget seed;
            std::unique_ptr<Mlt::Producer> text(seed.newProducer(MLT.profile()));
            text->set_in_and_out(0, total-1);
            model->appendClip(upper, *text, false);
            dock->setSelection({QPoint(0, upper)});
            auto textInfo = model->getClipInfo(upper, 0);
            auto editor = qobject_cast<ScrollTextProducerWidget *>(window->loadProducerWidget(textInfo->producer));
            check(editor, "ScrollText editor");
            editor->findChild<QTextEdit *>("scrolltextEditor")->setHtml("<p style='font-size:20pt;color:white'><b>NanoTank Integration</b> – RIFE / SpeedZoom / Fließtext</p>");
            if (acceptance) {
                QString error;
                check(editor->importFile(work + "/credits.html", &error), "combined formatted HTML import");
                check(!QString::fromUtf8(model->getClipInfo(upper,0)->producer->parent().get("scrolltext.import.original")).isEmpty(), "combined original HTML retained");
            }
            editor->findChild<QPushButton *>("scrolltextTickerPreset")->click();
            window->undoStack()->undo(); window->undoStack()->redo();
            editor->findChild<QCheckBox *>("scrolltextShadowEnabled")->click();
            auto textParent = model->getClipInfo(upper, 0)->producer->parent();
            const QString html = QString::fromUtf8(textParent.get("scrolltext.html"));
            check(QString(textParent.get("scrolltext.direction")) == "left" && textParent.get_int("scrolltext.loop"), "horizontal loop");
            editor->findChild<QPushButton *>("scrolltextCreditsPreset")->click();
            check(QString(textParent.get("scrolltext.direction")) == "up", "credits preset");
            window->undoStack()->undo();
            check(QString(textParent.get("scrolltext.direction")) == "left", "ticker undo");
            if (acceptance) editor->findChild<QPushButton *>("scrolltextCreditsPreset")->click();
            check(window->saveXML(work + "/input.mlt"), "save mixed input fixture");
            window->undoStack()->setClean(); window->setWindowModified(false);
            check(window->open(work + "/input.mlt", nullptr, false, true), "activate shared timeline player");
            check(MLT.isMultitrack(), "shared project player");
            const int target = dock->clipCount(lower)-1;
            dock->setSelection({QPoint(target, lower)});
            auto action = window->findChild<QAction *>("nanotankRifeAction");
            check(action, "RIFE menu action");
            QMenu *menu = nullptr;
            for (auto m : window->findChildren<QMenu *>()) if (m->actions().contains(action)) menu = m;
            check(menu, "RIFE tools menu");
            menu->popup(window->mapToGlobal(QPoint(20, 40))); click(menu, menu->actionGeometry(action).center());
            auto dialog = window->findChild<Extensions::RifeDialog *>();
            check(dialog && dialog->isVisible(), "RIFE dialog via menu mouse event");
            auto factor = dialog->findChild<QComboBox *>("rifeFactor");
            check(factor->count() == 4 && factor->currentData() == 8, "RIFE 2/4/8/16");
            dialog->findChild<QLineEdit *>("rifeDirectory")->setText(work + "/results");
            dialog->findChild<QCheckBox *>("rifePitch")->setChecked(true);
            const int undo = window->undoStack()->index();
            auto verifyOthers = [=]() {
                auto mix = model->getClipInfo(lower, 1)->producer->parent();
                const auto actualZoom = Extensions::readState(mix);
                check(actualZoom.service == expectedZoom.service, "SpeedZoom service preserved");
                // XML adds transient MLT bookkeeping; compare every effect setting.
                for (auto it=expectedZoom.properties.cbegin(); it!=expectedZoom.properties.cend(); ++it)
                    if (it.key().startsWith("warp_") || it.key()=="switch_point" || it.key()=="speedzoom_version")
                        check(actualZoom.properties.value(it.key()) == it.value(), "RIFE preserves SpeedZoom parameters");
                auto p = model->getClipInfo(upper, 0)->producer->parent();
                check(QString::fromUtf8(p.get("scrolltext.html")) == html
                      && QString(p.get("scrolltext.direction")) == (acceptance ? "up" : "left"), "RIFE preserves text");
            };
            QObject::connect(dialog, &Extensions::RifeDialog::completed, window, [=](const QString &result, bool reused) {
                try {
                    const QString resultPath = result; // Signal argument can alias dialog state.
                    check(window->undoStack()->index() == undo+1, "one RIFE undo step");
                    auto info = model->getClipInfo(lower, target);
                    check(info->frame_count == rampFrames && info->start == 100, "extended RIFE clip");
                    Mlt::Chain chain(info->producer->parent());
                    bool native = false;
                    for (int i=0; i<chain.link_count(); ++i) {
                        std::unique_ptr<Mlt::Link> link(chain.link(i));
                        if (QString(link->get("shotcut:filter")) == "speedForward") {
                            native = true;
                            check(link->get_int("pitch") == 1 && QString(link->get("speed_map")) == Extensions::planRamp(50,8,20,25).map, "native editable ramp and pitch");
                        }
                    }
                    check(native, "native speed link"); verifyOthers();
                    window->undoStack()->undo();
                    check(model->getClipInfo(lower,target)->frame_count == 50, "RIFE undo"); verifyOthers();
                    window->undoStack()->redo(); verifyOthers();
                    if (acceptance) {
                        // Real existing editor commands interleaved with the
                        // RIFE replacement, then undone/redone across all three.
                        dock->setSelection({QPoint(1, lower)});
                        auto z = qobject_cast<LumaMixTransition *>(window->loadProducerWidget(model->getClipInfo(lower,1)->producer));
                        z->findChild<QSpinBox *>("warp_blend_frames")->setValue(8);
                        auto edited = model->getClipInfo(lower,1)->producer->parent();
                        check(Extensions::readState(edited).properties.value("warp_blend_frames").toInt() == 8,
                              "selected transition receives blend edit");
                        dock->setSelection({QPoint(0, upper)});
                        auto t = qobject_cast<ScrollTextProducerWidget *>(window->loadProducerWidget(model->getClipInfo(upper,0)->producer));
                        t->findChild<QDoubleSpinBox *>("scrolltextSpeed")->setValue(123);
                        window->undoStack()->undo(); window->undoStack()->undo();
                        verifyOthers();
                        window->undoStack()->undo();
                        check(model->getClipInfo(lower,target)->frame_count == 50, "cross-extension RIFE undo");
                        window->undoStack()->redo(); window->undoStack()->redo(); window->undoStack()->redo();
                        check(model->getClipInfo(upper,0)->producer->parent().get_double("scrolltext.speed") == 123,
                              "cross-extension ScrollText redo");
                        auto p = model->getClipInfo(lower,1)->producer->parent();
                        check(Extensions::readState(p).properties.value("warp_blend_frames").toInt() == 8,
                              "cross-extension blend redo");
                        window->undoStack()->undo(); window->undoStack()->undo(); verifyOthers();
                    }
                    check(window->saveXML(work + "/combined.mlt"), "save shared project");
                    dialog->close();
                    window->undoStack()->setClean(); window->setWindowModified(false);
                    check(window->open(work + "/combined.mlt", nullptr, false, true), "reopen shared project");
                    verifyOthers();
                    check(model->getClipInfo(lower,target)->frame_count == rampFrames, "reopened extended clip");
                    model->setTrackHidden(upper, true);
                    check(window->saveXML(work + "/without-text.mlt"), "audio reference without text");
                    model->setTrackHidden(upper, false);
                    window->grab().save(work + "/combined.png");
                    QFile report(work + "/combined.json"); check(report.open(QIODevice::WriteOnly), "report");
                    report.write(QJsonDocument(QJsonObject{{"speedzoom",true},{"scrolltext",true},{"rife",true},{"undo_redo",true},{"save_reopen",true},{"acceptance",acceptance},{"rife_reused",reused},{"result",resultPath},{"frames",total}}).toJson());
                    report.close();
                    window->undoStack()->setClean(); window->setWindowModified(false);
                    QTimer::singleShot(0, window, [window]() { window->close(); });
                } catch (const std::exception &e) { qCritical("INTEGRATION FAIL: %s",e.what()); QCoreApplication::exit(1); }
            });
            auto timer = new QTimer(dialog); timer->setInterval(100);
            QObject::connect(timer, &QTimer::timeout, dialog, [=]() {
                const auto status = dialog->findChild<QLabel *>("rifeStatus")->text();
                if (status.startsWith("Fehler:")) { qCritical("INTEGRATION FAIL: %s",qPrintable(status)); QCoreApplication::exit(1); }
            }); timer->start();
            click(dialog->findChild<QPushButton *>("rifeStart"));
        } catch (const std::exception &e) { qCritical("INTEGRATION FAIL: %s",e.what()); QCoreApplication::exit(1); }
    });
}
