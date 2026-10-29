// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
// Actual Qt menu/dialog, canonical worker, native timeline undo/redo and links.
#include "extensions/rife/rampplan.h"
#include "extensions/rife/rifedialog.h"
#include "src/controllers/filtercontroller.h"
#include "src/docks/timelinedock.h"
#include "src/mainwindow.h"
#include "src/mltcontroller.h"
#include "src/qmltypes/qmlfilter.h"
#include <MltChain.h>
#include <memory>
#include <stdexcept>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QUndoStack>

static void requireRife(bool ok, const char *message)
{
    if (!ok)
        throw std::runtime_error(message);
}
static void clickRife(QWidget *widget, QPoint point = {})
{
    if (point.isNull())
        point = widget->rect().center();
    const QPointF global = widget->mapToGlobal(point);
    QMouseEvent down(QEvent::MouseButtonPress,
                     point,
                     global,
                     Qt::LeftButton,
                     Qt::LeftButton,
                     Qt::NoModifier);
    QMouseEvent up(QEvent::MouseButtonRelease,
                   point,
                   global,
                   Qt::LeftButton,
                   Qt::NoButton,
                   Qt::NoModifier);
    QCoreApplication::sendEvent(widget, &down);
    QCoreApplication::sendEvent(widget, &up);
}
void rifeSelfTest(MainWindow *window)
{
    QTimer::singleShot(800, window, [window]() {
        try {
            const auto work = qEnvironmentVariable("RIFE_SELFTEST_WORK");
            const auto source = qEnvironmentVariable("RIFE_SELFTEST_SOURCE");
            const auto playback = qEnvironmentVariable("RIFE_SELFTEST_PLAYBACK");
            if (!playback.isEmpty()) {
                requireRife(window->open(playback, nullptr, false, true), "open review project");
                requireRife(MLT.isMultitrack(), "review timeline active");
                MLT.seek(0);
                MLT.play();
                QTimer::singleShot(2500, window, [window, work]() {
                    try {
                        const int position = MLT.producer()->position();
                        MLT.pause();
                        requireRife(position > 0, "timeline playback advances");
                        QFile report(work + "/playback.json");
                        requireRife(report.open(QIODevice::WriteOnly), "playback report");
                        report.write(QJsonDocument(QJsonObject{{"advanced_frames", position},
                                                              {"project_playback", true}}).toJson());
                        report.close();
                        window->undoStack()->setClean();
                        window->setWindowModified(false);
                        window->close();
                    } catch (const std::exception &e) {
                        qCritical("RIFE PLAYBACK FAIL: %s", e.what());
                        QCoreApplication::exit(1);
                    }
                });
                return;
            }

            requireRife(!work.isEmpty() && QFileInfo(source).isFile(), "test inputs");
            for (int factor : {2, 4, 8, 16}) {
                auto plan = Extensions::planRamp(100, factor, 20, 25);
                Mlt::Properties p;
                p.set("speed_map", plan.map.toUtf8().constData());
                double sum = 0;
                for (int f = 0; f < plan.frames; ++f) {
                    double v = p.anim_get_double("speed_map", f, plan.frames);
                    requireRife(v >= 1.0 / factor - 1e-9 && v <= 1 + 1e-9, "bounded native easing");
                    sum += v;
                }
                requireRife(sum >= 100 - 1e-8 && sum - 1.0 / factor < 100,
                            "minimal whole-frame complete source coverage");
                requireRife(p.anim_get_double("speed_map", 0, plan.frames) == 1
                                && p.anim_get_double("speed_map", plan.frames - 1, plan.frames) == 1,
                            "1x endpoints");
            }
            requireRife(Extensions::planRamp(100, 8, 20, 25).frames == 643,
                        "acceptance duration 643 frames");
            bool invalid = false;
            try {
                Extensions::planRamp(10, 8, 20, 25);
            } catch (const std::exception &) {
                invalid = true;
            }
            requireRife(invalid, "too long phases rejected");
            const int sourceIn = qEnvironmentVariableIntValue("RIFE_SELFTEST_IN") > 0
                ? qEnvironmentVariableIntValue("RIFE_SELFTEST_IN") : 125;
            const int sourceFrames = qEnvironmentVariableIntValue("RIFE_SELFTEST_FRAMES") > 0
                ? qEnvironmentVariableIntValue("RIFE_SELFTEST_FRAMES") : 100;
            const int sourceOut = sourceIn + sourceFrames - 1;
            const auto selectedPlan = Extensions::planRamp(sourceFrames, 8, 20, 25);
            auto dock = window->timelineDock();
            dock->show();
            requireRife(QMetaObject::invokeMethod(dock,
                                                  "load",
                                                  Qt::DirectConnection,
                                                  Q_ARG(bool, false)),
                        "timeline QML");
            auto model = dock->model();
            model->createIfNeeded();
            model->addVideoTrack();
            const int track = model->bottomVideoTrackIndex(), other = track == 0 ? 1 : 0;
            requireRife(MLT.profile().fps() == 25, "25fps project");
            Mlt::Producer clip(MLT.profile(), "avformat", source.toUtf8().constData());
            clip.set_in_and_out(sourceIn, sourceOut);
            requireRife(model->appendClip(track, clip, false) == 0, "selected 4s trimmed clip");
            clip.set_in_and_out(0, 24);
            model->appendClip(track, clip, false);
            requireRife(window->saveXML(work + "/fixture.mlt"), "save initial project fixture");
            window->undoStack()->setClean();
            window->setWindowModified(false);
            requireRife(window->open(work + "/fixture.mlt", nullptr, false, true),
                        "open actual timeline project");
            requireRife(MLT.isMultitrack(), "actual project player active");
            dock->setSelection({QPoint(0, track)});
            auto action = window->findChild<QAction *>("nanotankRifeAction");
            requireRife(action, "menu action");
            QMenu *menu = nullptr;
            for (auto m : window->findChildren<QMenu *>())
                if (m->actions().contains(action))
                    menu = m;
            requireRife(menu, "tools menu");
            menu->popup(window->mapToGlobal(QPoint(20, 40)));
            clickRife(menu, menu->actionGeometry(action).center());
            auto dialog = window->findChild<Extensions::RifeDialog *>();
            requireRife(dialog && dialog->isVisible(), "menu dialog");
            auto durationHint = dialog->findChild<QLabel *>("rifeDurationHint");
            requireRife(durationHint && durationHint->isVisible() && durationHint->wordWrap()
                            && durationHint->text().contains("Keyframe-Editor")
                            && durationHint->text().contains("Originalausschnitt"),
                        "persistent duration-editing guidance");
            auto factor = dialog->findChild<QComboBox *>("rifeFactor");
            auto pitch = dialog->findChild<QCheckBox *>("rifePitch");
            auto status = dialog->findChild<QLabel *>("rifeStatus");
            auto start = dialog->findChild<QPushButton *>("rifeStart");
            auto cancel = dialog->findChild<QPushButton *>("rifeCancel");
            requireRife(factor->currentData() == 8 && factor->count() == 4,
                        "all factors and default8");
            requireRife(dialog->findChild<QSpinBox *>("rifeBrake")->value() == 20
                            && dialog->findChild<QSpinBox *>("rifeAccelerate")->value() == 25,
                        "independent phase defaults");
            requireRife(dialog->findChild<QLabel *>("rifeSelection")->text().contains(QString::number(sourceIn / 25.0, 'f', 6)),
                        "source in displayed");
            dialog->findChild<QLineEdit *>("rifeDirectory")->setText(work + "/results");
            auto binary = dialog->findChild<QLineEdit *>("rifeBinary");
            const auto originalBinary = binary->text();
            model->setTrackLock(track, true);
            clickRife(start);
            requireRife(status->text().contains("gesperrt"), "locked track rejected");
            model->setTrackLock(track, false);
            clickRife(start);
            requireRife(status->text().contains("Platz schaffen"),
                        "collision safely rejected before worker");
            model->removeClip(track, 1, false);
            clip.set_in_and_out(0, 24);
            model->insertClip(other, clip, 100, false, false);
            model->setTrackHidden(other, true);
            model->setTrackMute(other, true);
            requireRife(window->saveXML(work + "/input.mlt"), "save manual input fixture");
            const int undoIndex = window->undoStack()->index();
            auto original = [=]() {
                auto a = model->getClipInfo(track, 0), b = model->getClipInfo(other, 1);
                return a && b && a->frame_in == sourceIn && a->frame_out == sourceOut && a->frame_count == sourceFrames
                       && dock->clipCount(track) == 1 && b->start == 100 && b->frame_count == 25;
            };
            requireRife(original(), "fixture other track placement");
            auto ramped = [=](bool compensated) {
                auto a = model->getClipInfo(track, 0), b = model->getClipInfo(other, 1);
                requireRife(a && a->frame_in == 0 && a->frame_out == selectedPlan.frames - 1 && a->frame_count == selectedPlan.frames
                                && dock->clipCount(track) == 1,
                            "single extended clip");
                requireRife(b && b->start == 100 && b->frame_count == 25, "other track unchanged");
                requireRife(a->producer->parent().type() == mlt_service_chain_type, "native chain");
                Mlt::Chain chain(a->producer->parent());
                bool found = false;
                for (int i = 0; i < chain.link_count(); ++i) {
                    std::unique_ptr<Mlt::Link> link(chain.link(i));
                    if (QString(link->get("shotcut:filter")) != "speedForward")
                        continue;
                    found = true;
                    QmlFilter editor(*link, window->filterController()->metadata("speedForward"));
                    requireRife(editor.duration() == selectedPlan.frames && editor.keyframeCount("speed_map") == 4,
                                "Shotcut editor sees full duration and four keys");
                    if (link->get_int("pitch") != int(compensated))
                        qWarning() << "Pitch mismatch" << link->get_int("pitch") << compensated;
                    requireRife(link->get_int("pitch") == int(compensated), "pitch choice");
                    requireRife(QString(link->get("speed_map"))
                                    == selectedPlan.map,
                                "editable four native keys");
                    // Exercise the same setter as the normal speed editor. It
                    // changes source coverage, not the playlist cut or neighbors.
                    // No undo tracking is started on this diagnostic wrapper;
                    // restore its value before the existing timeline undo tests.
                    const double previous = editor.getDouble("speed_map", 19);
                    editor.set("speed_map", previous / 2, 19);
                    requireRife(editor.getDouble("speed_map", 19) == previous / 2,
                                "later keyframe value really changed");
                    auto edited = model->getClipInfo(track, 0);
                    auto neighbor = model->getClipInfo(other, 1);
                    requireRife(editor.duration() == selectedPlan.frames
                                    && edited->frame_count == selectedPlan.frames
                                    && neighbor->start == 100 && neighbor->frame_count == 25,
                                "keyframe edit keeps clip duration and other track intact");
                    editor.set("speed_map", previous, 19);
                    requireRife(QString(link->get("speed_map")) == selectedPlan.map,
                                "restore exact original curve before export and undo tests");
                }
                requireRife(found, "native Speed Forward link");
            };
            auto phase = std::make_shared<int>(0), beats = std::make_shared<int>(0);
            auto result = std::make_shared<QString>();
            QObject::connect(dialog,
                             &Extensions::RifeDialog::completed,
                             window,
                             [=](const QString &path, bool reused) {
                                 try {
                                     requireRife(QFileInfo(path).isFile(), "published result");
                                     requireRife(window->undoStack()->index() == undoIndex + 1,
                                                 "one undo command");
                                     ramped(*phase == 1);
                                     auto a = model->getClipInfo(track, 0);
                                     QFile xml(work + QString("/ramp-pitch%1.mlt").arg(*phase));
                                     requireRife(xml.open(QIODevice::WriteOnly), "save ramp XML");
                                     xml.write(MLT.XML(a->producer, true).toUtf8());
                                     xml.close();
                                     if (*phase == 0) {
                                         *result = path;
                                         window->undoStack()->undo();
                                         requireRife(original(), "undo exact trimmed clip");
                                         window->undoStack()->redo();
                                         ramped(false);
                                         window->undoStack()->undo();
                                         requireRife(original(), "second undo");
                                         pitch->setChecked(true);
                                         *phase = 1;
                                         QTimer::singleShot(0, dialog, [=]() { clickRife(start); });
                                     } else if (*phase == 1) {
                                         requireRife(
                                             reused && path == *result,
                                             "curve/pitch change reuses identical RIFE cache");
                                         window->undoStack()->undo();
                                         requireRife(original(), "pitch variant undo");
                                         window->undoStack()->redo();
                                         ramped(true);
                                         window->undoStack()->undo();
                                         requireRife(original(), "pitch variant second undo");
                                         *phase = 2;
                                         binary->setText(work + "/missing-rife");
                                         QTimer::singleShot(0, dialog, [=]() { clickRife(start); });
                                     } else
                                         requireRife(false, "unexpected success");
                                 } catch (const std::exception &e) {
                                     qCritical("RIFE SELFTEST FAIL: %s", e.what());
                                     QCoreApplication::exit(1);
                                 }
                             });
            auto timer = new QTimer(dialog);
            timer->setInterval(20);
            QObject::connect(timer, &QTimer::timeout, dialog, [=]() {
                try {
                    ++*beats;
                    if ((*phase == 0 || *phase == 1) && start->isEnabled()
                        && status->text().startsWith("Fehler:"))
                        throw std::runtime_error(status->text().toStdString());
                    if (*phase == 2 && start->isEnabled() && status->text().startsWith("Fehler:")) {
                        requireRife(original(), "error preserves timeline");
                        *phase = 3;
                        binary->setText(originalBinary);
                        clickRife(start);
                        model->trimClipOut(track, 0, 1, false, false);
                    } else if (*phase == 3 && start->isEnabled()
                               && status->text().startsWith("Fehler:")) {
                        auto changed = model->getClipInfo(track, 0);
                        requireRife(changed->frame_count == sourceFrames - 1
                                        && window->undoStack()->index() == undoIndex,
                                    "changed target not overwritten by background result");
                        model->trimClipOut(track, 0, -1, false, false);
                        requireRife(original(), "restore changed test fixture");
                        // Deterministic boundary case: the worker already exited successfully
                        // when a user cancellation arrives before its finished event is handled.
                        dialog->m_cancelled = true;
                        dialog->m_result = *result;
                        dialog->finish(0, QProcess::NormalExit);
                        requireRife(original() && window->undoStack()->index() == undoIndex
                                        && status->text().startsWith("Abgebrochen."),
                                    "late cancellation prevents timeline commit even on exit 0");
                        *phase = 4;
                        factor->setCurrentIndex(3);
                        clickRife(start);
                    } else if (*phase == 4 && status->text().startsWith("RIFE ")) {
                        *phase = 5;
                        clickRife(cancel);
                    } else if (*phase == 5 && start->isEnabled()
                               && status->text().startsWith("Abgebrochen.")) {
                        timer->stop();
                        requireRife(*beats > 20, "responsive event loop");
                        requireRife(original(), "cancel preserves timeline");
                        requireRife(QDir(work + "/results")
                                        .entryList({".nanotank-rife-*"},
                                                   QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot)
                                        .isEmpty(),
                                    "cancel cleanup");
                        window->undoStack()->redo();
                        ramped(true);
                        requireRife(window->saveXML(work + "/project.mlt"), "save review project");
                        dialog->grab().save(work + "/dialog.png");
                        QJsonObject report{{"result", *result},
                                           {"heartbeat", *beats},
                                           {"source_in", sourceIn},
                                           {"source_out", sourceOut},
                                           {"factor", 8},
                                           {"output_frames", selectedPlan.frames},
                                           {"output_seconds", selectedPlan.frames / 25.0},
                                           {"undo_redo", true},
                                           {"cache_reuse", true},
                                           {"error_cancel_collision", true},
                                           {"locked_and_changed_target", true},
                                           {"actual_project_player", MLT.isMultitrack()},
                                           {"late_cancel_commit_guard", true}};
                        report.insert("keyframe_edit_keeps_duration", true);
                        report.insert("duration_guidance_visible", true);
                        QFile out(work + "/gui-passed.json");
                        requireRife(out.open(QIODevice::WriteOnly), "report");
                        out.write(QJsonDocument(report).toJson());
                        out.close();
                        window->undoStack()->setClean();
                        window->setWindowModified(false);
                        dialog->close();
                        QTimer::singleShot(0, window, [window, work, ramped]() {
                            try {
                                requireRife(window->open(work + "/project.mlt", nullptr, false, true),
                                            "reopen saved ramp project in actual UI");
                                ramped(true);
                                QFile file(work + "/gui-passed.json");
                                requireRife(file.open(QIODevice::ReadOnly), "read report for reopen audit");
                                auto report = QJsonDocument::fromJson(file.readAll()).object();
                                file.close();
                                report.insert("project_reopened", true);
                                requireRife(file.open(QIODevice::WriteOnly), "record reopen audit");
                                file.write(QJsonDocument(report).toJson());
                                file.close();
                                window->undoStack()->setClean();
                                window->setWindowModified(false);
                                window->close();
                            } catch (const std::exception &e) {
                                qCritical("RIFE REOPEN FAIL: %s", e.what());
                                QCoreApplication::exit(1);
                            }
                        });
                    }
                } catch (const std::exception &e) {
                    qCritical("RIFE SELFTEST FAIL: %s", e.what());
                    QCoreApplication::exit(1);
                }
            });
            timer->start();
            clickRife(start);
        } catch (const std::exception &e) {
            qCritical("RIFE SELFTEST FAIL: %s", e.what());
            QCoreApplication::exit(1);
        }
    });
}
