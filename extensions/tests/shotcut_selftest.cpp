// Copyright (C) 2026 NanoTank.
// SPDX-License-Identifier: GPL-3.0-or-later
// Compiled only with SPEEDZOOM_ENABLE_SELFTEST. Runs inside the real Shotcut app.
#include "commands/timelinecommands.h"
#include "docks/timelinedock.h"
#include "extensions/transitions/videotransition.h"
#include "jobqueue.h"
#include "jobs/encodejob.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "models/multitrackmodel.h"
#include "settings.h"
#include "widgets/lumamixtransition.h"
#include <memory>
#include <stdexcept>
#ifdef Q_OS_LINUX
#include <cerrno>
#include <sys/resource.h>
#endif
#include <QCoreApplication>
#include <QDomDocument>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QLayout>
#include <QListWidget>
#include <QMouseEvent>
#include <QScrollBar>
#include <QTimer>

static void require(bool ok, const char *message)
{
    if (!ok)
        throw std::runtime_error(message);
}
// Use the actual queue, EncodeJob and its real bundled melt executable. A direct
// melt invocation cannot detect priority-wrapper/library-environment failures.
static void queueExportTests(MainWindow *window, const QString &file)
{
    QFile input(file);
    require(input.open(QIODevice::ReadOnly), "read queued export project");
    const QByteArray xml = input.readAll();
    auto completed = std::make_shared<int>(0);
    auto checked = std::make_shared<int>(0);
    auto failed = std::make_shared<bool>(false);
#ifdef Q_OS_LINUX
    const int parentNice = ::getpriority(PRIO_PROCESS, 0);
#endif
    JOBS.pause();
    for (const auto &priority : {QStringLiteral("normal"), QStringLiteral("low")}) {
        Settings.setJobPriority(priority);
        const QString output = file + "." + priority + ".mkv";
        QDomDocument doc;
        require(bool(doc.setContent(xml)), "parse queued export XML");
        auto consumer = doc.createElement("consumer");
        consumer.setAttribute("mlt_service", "avformat");
        consumer.setAttribute("target", output);
        consumer.setAttribute("vcodec", "ffv1");
        consumer.setAttribute("acodec", "pcm_s16le");
        consumer.setAttribute("real_time", "-1");
        consumer.setAttribute("threads", "1");
        auto profile = doc.elementsByTagName("profile").at(0);
        doc.documentElement().insertAfter(consumer, profile);
        auto job = new EncodeJob(output,
                                 doc.toString(),
                                 MLT.profile().frame_rate_num(),
                                 MLT.profile().frame_rate_den(),
                                 Settings.jobPriority());
        QObject::connect(job, &QProcess::started, window, [=]() {
#ifdef Q_OS_LINUX
            errno = 0;
            const int actual = ::getpriority(PRIO_PROCESS, job->processId());
            const int desired = qMin(19, parentNice + (priority == "low" ? 3 : 0));
            if (errno || actual != desired || !job->program().endsWith("melt-7"))
                *failed = true;
            qInfo("Queue export %s: nice=%d expected=%d", qPrintable(priority), actual, desired);
#endif
            ++*checked;
        });
        QObject::connect(
            job,
            qOverload<AbstractJob *, bool, QString>(&AbstractJob::finished),
            window,
            [=](AbstractJob *, bool success, const QString &) {
                QFile log(file + "." + priority + ".job.log");
                if (log.open(QIODevice::WriteOnly))
                    log.write(job->log().toUtf8());
                if (!success || job->exitCode() != 0 || job->exitStatus() != QProcess::NormalExit
                    || !QFileInfo(output).isFile())
                    *failed = true;
                if (++*completed != 2)
                    return;
                QFile report(file + ".passed");
                if (!*failed && *checked == 2 && report.open(QIODevice::WriteOnly)) {
                    report.write("PASS: normal and low priority EncodeJob queue exports\n");
                    qInfo(
                        "PASS: actual normal/low-priority JobQueue exports and OS priority checks");
                    QCoreApplication::exit(0);
                } else {
                    qCritical("FAIL: actual JobQueue export/priority checks");
                    QCoreApplication::exit(2);
                }
            });
        JOBS.add(job);
    }
    JOBS.resume();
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
            auto zoom = widget->findChild<QDoubleSpinBox *>("speedZoomFactor");
            require(zoom && zoom->value() == 3.0, "default zoom");
            zoom->setValue(4.5);
            require(QMetaObject::invokeMethod(zoom, "editingFinished", Qt::DirectConnection),
                    "edit zoom");
            require(state().properties.value("zoom").toDouble() == 4.5, "zoom persisted");
            window->undoStack()->undo();
            require(state().properties.value("zoom").toDouble() == 3.0, "undo zoom");
            window->undoStack()->redo();
            require(state().properties.value("zoom").toDouble() == 4.5, "redo zoom");
            auto blur = widget->findChild<QDoubleSpinBox *>("speedZoomBlur");
            require(blur && blur->value() == 60.0, "default motion blur");
            blur->setValue(85.0);
            require(QMetaObject::invokeMethod(blur, "editingFinished", Qt::DirectConnection),
                    "edit blur");
            require(state().properties.value("motion_blur").toDouble() == 0.85, "blur persisted");
            window->undoStack()->undo();
            require(state().properties.value("motion_blur").toDouble() == 0.6, "undo blur");
            window->undoStack()->redo();
            require(state().properties.value("motion_blur").toDouble() == 0.85, "redo blur");
            // Exercise real viewport clicks after scrolling, including layout changes
            // and command refreshes. A type change must not move the click target.
            auto panel = widget->findChild<QWidget *>("speedZoomPanel");
            auto heading = widget->findChild<QLabel *>("label_2");
            auto softness = widget->findChild<QWidget *>("softnessSlider");
            auto settleLayout = [&]() {
                QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
                widget->layout()->activate();
            };
            settleLayout();
            require(panel && heading && softness, "layout test controls");
            require(panel->mapTo(widget, QPoint()).y()
                        >= list->mapTo(widget, QPoint(0, list->height())).y(),
                    "SpeedZoom parameters below transition list");
            for (int row : {0, 1, 3, 0, 1, 3}) {
                list->scrollToItem(list->item(row));
                settleLayout();
                const auto listGeometry = list->geometry();
                const auto headingGeometry = heading->geometry();
                const int scroll = list->verticalScrollBar()->value();
                const QPointF position = list->visualItemRect(list->item(row)).center();
                QMouseEvent press(QEvent::MouseButtonPress,
                                  position,
                                  list->viewport()->mapToGlobal(position.toPoint()),
                                  Qt::LeftButton,
                                  Qt::LeftButton,
                                  Qt::NoModifier);
                QCoreApplication::sendEvent(list->viewport(), &press);
                QMouseEvent release(QEvent::MouseButtonRelease,
                                    position,
                                    list->viewport()->mapToGlobal(position.toPoint()),
                                    Qt::LeftButton,
                                    Qt::NoButton,
                                    Qt::NoModifier);
                QCoreApplication::sendEvent(list->viewport(), &release);
                settleLayout();
                require(list->currentRow() == row, "click selects intended transition");
                require(panel->isHidden(), "stock transition hides SpeedZoom parameters");
                require(softness->isEnabled() == (row != 0), "stock parameter availability");
                require(list->geometry() == listGeometry && heading->geometry() == headingGeometry,
                        "type change preserves heading and list geometry");
                require(list->verticalScrollBar()->value() == scroll, "click preserves list scroll");
                window->undoStack()->undo();
                settleLayout();
                require(list->currentRow() == speedRow && !panel->isHidden(),
                        "undo restores SpeedZoom selection and panel");
                require(!softness->isEnabled(), "SpeedZoom disables wipe softness");
                require(list->geometry() == listGeometry && heading->geometry() == headingGeometry,
                        "undo preserves heading and list geometry");
                const int undoScroll = list->verticalScrollBar()->value();
                settleLayout();
                require(list->verticalScrollBar()->value() == undoScroll,
                        "layout causes no additional list scrolling");
                window->undoStack()->redo();
                require(list->currentRow() == row && panel->isHidden(), "redo restores stock UI");
                window->undoStack()->undo();
            }
            qInfo("PASS: transition panel below stable heading/list; viewport clicks, scroll, "
                  "parameter availability and repeated type undo/redo");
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
                    require(state.properties.value("zoom").toDouble() == 4.5, "reopened zoom");
                    require(state.properties.value("motion_blur").toDouble() == 0.85,
                            "reopened blur");
                    window->setWindowModified(false);
                    queueExportTests(window, file);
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
