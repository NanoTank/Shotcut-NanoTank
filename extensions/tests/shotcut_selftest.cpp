// SPDX-License-Identifier: GPL-3.0-or-later
// Compiled only with SPEEDZOOM_ENABLE_SELFTEST. Runs inside the real Shotcut app.
#include "commands/timelinecommands.h"
#include "docks/timelinedock.h"
#include "extensions/transitions/videotransition.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "models/multitrackmodel.h"
#include "settings.h"
#include "widgets/lumamixtransition.h"
#include <stdexcept>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFile>
#include <QListWidget>
#include <QTimer>

static void require(bool ok, const char *message)
{
    if (!ok)
        throw std::runtime_error(message);
}
void speedzoomSelfTest(MainWindow *window)
{
    QTimer::singleShot(500, window, [window]() {
        try {
            Settings.setTimelinePreviewTransition(false);
            auto dock = window->timelineDock();
            dock->show();
            require(QMetaObject::invokeMethod(dock, "load", Qt::DirectConnection, Q_ARG(bool, false)),
                    "timeline QML load");
            auto model = dock->model();
            model->createIfNeeded();
            const int track = model->bottomVideoTrackIndex();
            Mlt::Producer a(MLT.profile(), "color", "red"), b(MLT.profile(), "color", "blue");
            a.set("length", 50);
            b.set("length", 50);
            a.set_in_and_out(0, 49);
            b.set_in_and_out(0, 49);
            require(model->appendClip(track, a, false) == 0, "append A");
            require(model->appendClip(track, b, false) == 1, "append B");
            require(model->addTransition(track, 1, 25, false, false) == 1,
                    "normal overlap creation");
            dock->setSelection({QPoint(1, track)});
            auto info = model->getClipInfo(track, 1);
            auto widget = qobject_cast<LumaMixTransition *>(
                window->loadProducerWidget(info->producer));
            require(widget, "normal properties widget");
            auto list = widget->findChild<QListWidget *>("lumaCombo");
            auto point = widget->findChild<QDoubleSpinBox *>("speedZoomPoint");
            require(list && point, "native properties controls");
            const int speedRow = list->count() - 1;
            require(list->item(speedRow)->text() == "SpeedZoom", "SpeedZoom entry");
            require(list->item(speedRow)->flags() & Qt::ItemIsEnabled, "SpeedZoom module loaded");
            list->setCurrentRow(speedRow);
            auto state = [&]() {
                auto current = model->getClipInfo(track, 1);
                auto parent = current->producer->parent();
                return Extensions::readState(parent);
            };
            require(state().service == "speedzoom_transition", "select SpeedZoom");
            point->setValue(20);
            require(QMetaObject::invokeMethod(point, "editingFinished", Qt::DirectConnection),
                    "edit switch point");
            require(state().properties.value("switch_point").toDouble() == 0.2,
                    "switch point persisted");
            window->undoStack()->undo();
            require(state().properties.value("switch_point").toDouble() == 0.5, "undo switch point");
            window->undoStack()->redo();
            require(state().properties.value("switch_point").toDouble() == 0.2, "redo switch point");
            list->setCurrentRow(0);
            require(state().service == "luma", "return to Dissolve");
            window->undoStack()->undo();
            require(state().service == "speedzoom_transition", "undo service exchange");
            // Use Shotcut's actual resize command, not a stand-in.
            window->undoStack()->push(new Timeline::ResizeTransitionCommand(*model, track, 1, 2));
            require(model->getClipInfo(track, 1)->frame_count == 21, "resize transition");
            window->undoStack()->undo();
            require(model->getClipInfo(track, 1)->frame_count == 25, "undo resize");
            require(state().service == "speedzoom_transition", "resize preserves service");
            info = model->getClipInfo(track, 1);
            auto parent = info->producer->parent();
            const auto xml = MLT.XML(&parent);
            require(dock->trimClipIn(track, 2, 2, -25, false, false), "trim out whole transition");
            dock->commitTrimCommand();
            window->undoStack()->undo();
            require(state().service == "speedzoom_transition", "restore removed native transition");
            require(state().properties.value("switch_point").toDouble() == 0.2,
                    "restore native parameters");
            require(dock->trimClipOut(track, 0, -25, false, false),
                    "trim away transition from other side");
            dock->commitTrimCommand();
            window->undoStack()->undo();
            require(state().service == "speedzoom_transition", "restore from left-side trim");
            window->undoStack()->redo();
            window->undoStack()->undo();
            require(state().properties.value("switch_point").toDouble() == 0.2,
                    "repeat trim removal undo/redo");
            // Refresh the properties instance after the graph has been reconstructed.
            info = model->getClipInfo(track, 1);
            widget = qobject_cast<LumaMixTransition *>(window->loadProducerWidget(info->producer));
            require(widget, "properties after restoration");
            Settings.setTimelinePreviewTransition(true);
            require(QMetaObject::invokeMethod(widget, "startPreview", Qt::DirectConnection),
                    "embedded preview");
            widget->stopPreview();
            const auto file = qEnvironmentVariable("SPEEDZOOM_SELFTEST_OUTPUT");
            require(!file.isEmpty() && window->saveXML(file, false), "save project");
            window->setWindowModified(false);
            require(window->open(file), "reopen saved project");
            QTimer::singleShot(500, window, [window, file, track]() {
                try {
                    auto info = window->timelineDock()->model()->getClipInfo(track, 1);
                    require(info && info->producer, "reopened transition");
                    auto parent = info->producer->parent();
                    auto state = Extensions::readState(parent);
                    require(state.service == "speedzoom_transition", "reopened native service");
                    require(state.properties.value("switch_point").toDouble() == 0.2,
                            "reopened native parameters");
                    QFile report(file + ".passed");
                    require(report.open(QIODevice::WriteOnly), "write test report");
                    report.write("PASS\n");
                    report.close();
                    qInfo("PASS: Shotcut overlap, normal properties, switch point, Undo/Redo, "
                          "resize, removal from both sides, preview start/stop, save and reopen");
                    window->setWindowModified(false);
                    QCoreApplication::exit(0);
                } catch (const std::exception &error) {
                    qCritical("SpeedZoom selftest failed after reopening: %s", error.what());
                    window->setWindowModified(false);
                    QCoreApplication::exit(2);
                }
            });
        } catch (const std::exception &error) {
            qCritical("SpeedZoom selftest failed: %s", error.what());
            window->setWindowModified(false);
            QCoreApplication::exit(2);
        }
    });
}
