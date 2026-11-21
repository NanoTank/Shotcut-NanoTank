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
#include <QAbstractButton>
#include <QColorDialog>
#include <QComboBox>
#include <QLineEdit>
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
#include <QSpinBox>
#include <MltFrame.h>
#include <QImage>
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

static void checkWhiteTransition(MainWindow *window, const QString &speedProject, int track)
{
    auto dock = window->timelineDock();
    auto model = dock->model();
    dock->setSelection({QPoint(1, track)});
    auto properties = [&]() {
        auto info = model->getClipInfo(track, 1);
        require(info && info->producer, "find white transition clip");
        auto widget = qobject_cast<LumaMixTransition *>(window->loadProducerWidget(info->producer));
        require(widget, "white transition properties");
        return widget;
    };
    auto service = [&]() {
        auto info = model->getClipInfo(track, 1);
        require(info && info->producer, "find white transition service");
        auto parent = info->producer->parent();
        return Extensions::readState(parent).service;
    };

    auto widget = properties();
    auto list = widget->findChild<QListWidget *>("lumaCombo");
    auto crossfade = widget->findChild<QAbstractButton *>("crossfadeRadioButton");
    require(crossfade, "audio crossfade control");
    crossfade->click();
    const auto rows = list->findItems(widget->tr("Fade Through Color"), Qt::MatchExactly);
    require(rows.size() == 1 && (rows.first()->flags() & Qt::ItemIsEnabled), "white list entry");
    list->setCurrentItem(rows.first());
    require(service() == "fade_through_white", "select white transition");
    require(widget->findChild<QWidget *>("speedZoomPanel")->isHidden(), "hide SpeedZoom controls");
    require(!widget->findChild<QWidget *>("softnessSlider")->isEnabled(), "disable wipe softness");
    require(crossfade->isChecked(), "audio crossfade still selected");
    window->undoStack()->undo();
    require(service() == "speedzoom_transition", "undo white selection");
    window->undoStack()->redo();
    require(service() == "fade_through_white" && list->currentItem() == rows.first(),
            "redo white selection");
    list->setCurrentRow(0);
    require(service() == "luma", "switch white to Dissolve");
    window->undoStack()->undo();
    require(service() == "fade_through_white", "undo Dissolve selection");
    auto hex = widget->findChild<QLineEdit *>("fadeColorHex");
    auto picker = widget->findChild<QAbstractButton *>("fadeColorPicker");
    require(hex && picker && hex->text() == "#FEFEFE", "new transition color default");
    auto editHex = [&](const QString &value) {
        hex->setText(value);
        require(QMetaObject::invokeMethod(hex, "editingFinished", Qt::DirectConnection),
                "commit hex input");
    };
    editHex("#ff0000");
    require(hex->text() == "#FF0000", "canonical hex input");
    const int undoIndex = window->undoStack()->index();
    editHex("#00123456");
    require(hex->text() == "#FF0000" && window->undoStack()->index() == undoIndex,
            "reject hex with alpha");
    picker->click();
    auto dialog = widget->findChild<QColorDialog *>();
    require(dialog && dialog->currentColor() == QColor("#FF0000")
                && !dialog->testOption(QColorDialog::ShowAlphaChannel),
            "picker uses hex color without alpha");
    dialog->setCurrentColor(QColor("#4287D2"));
    dialog->accept();
    require(hex->text() == "#4287D2", "picker and hex sync");
    window->undoStack()->undo();
    require(hex->text() == "#FF0000", "undo fade color");
    window->undoStack()->redo();
    require(hex->text() == "#4287D2", "redo fade color");
    window->undoStack()->push(new Timeline::ResizeTransitionCommand(*model, track, 1, 2));
    require(service() == "fade_through_white" && model->getClipInfo(track, 1)->frame_count == 21,
            "resize the color transition");
    require(hex->text() == "#4287D2", "resize preserves color");
    window->undoStack()->undo();
    require(model->getClipInfo(track, 1)->frame_count == 25, "undo white resize");
    require(dock->trimClipIn(track, 2, 2, -25, false, false), "trim out white transition");
    dock->commitTrimCommand();
    window->undoStack()->undo();
    require(service() == "fade_through_white", "restore white transition after right trim");
    require(dock->trimClipOut(track, 0, -25, false, false), "trim out white from left");
    dock->commitTrimCommand();
    window->undoStack()->undo();
    require(service() == "fade_through_white", "restore white transition after left trim");

    widget = properties();
    Settings.setTimelinePreviewTransition(true);
    require(QMetaObject::invokeMethod(widget, "startPreview", Qt::DirectConnection),
            "white properties preview");
    widget->stopPreview();
    const auto file = speedProject + ".white.mlt";
    require(window->saveXML(file, false), "save white project");
    window->setWindowModified(false);
    require(window->open(file), "open white project");
    QTimer::singleShot(500, window, [window, speedProject, track]() {
        try {
            auto info = window->timelineDock()->model()->getClipInfo(track, 1);
            require(info && info->producer && info->frame_count == 25, "reopen white mix region");
            auto parent = info->producer->parent();
            require(Extensions::readState(parent).service == "fade_through_white",
                    "reopen white service");
            auto widget = qobject_cast<LumaMixTransition *>(window->loadProducerWidget(info->producer));
            require(widget, "reopened white properties");
            auto list = widget->findChild<QListWidget *>("lumaCombo");
            require(list->currentItem()->text() == widget->tr("Fade Through Color"),
                    "restore white list selection");
            require(widget->findChild<QLineEdit *>("fadeColorHex")->text() == "#4287D2",
                    "restore the saved fade color");
            qInfo("PASS: Fade Through Color properties, audio crossfade setting, undo/redo, "
                  "resize, both trim restorations, preview and save/reopen");
            window->setWindowModified(false);
            queueExportTests(window, speedProject);
        } catch (const std::exception &error) {
            qCritical("Fade Through Color selftest failed after reopen: %s", error.what());
            window->setWindowModified(false);
            QCoreApplication::exit(2);
        }
    });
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
            require(!widget->findChild<QComboBox *>("warpStyle"), "no version selector");
            auto presets = widget->findChild<QComboBox *>("warpPreset");
            require(presets && presets->currentIndex() == 1, "reference default preset");
            for (int index : {0, 2, 1}) {
                const auto before = state();
                require(QMetaObject::invokeMethod(presets,
                                                  "activated",
                                                  Qt::DirectConnection,
                                                  Q_ARG(int, index)),
                        "choose preset");
                const auto after = state();
                require(after.properties.value("warp_a_end").toDouble()
                            == (index == 0   ? 1.8
                                : index == 2 ? 8
                                             : 3),
                        "preset A geometry");
                require(after.properties.value("warp_b_start").toDouble()
                            == (index == 0   ? .65
                                : index == 2 ? .125
                                             : .25),
                        "preset B geometry");
                require(after.properties.value("switch_point").toDouble() == .2,
                        "preset keeps overlap switch");
                window->undoStack()->undo();
                require(state().properties == before.properties, "atomic preset undo");
                window->undoStack()->redo();
                require(state().properties == after.properties, "atomic preset redo");
            }
            auto blend = widget->findChild<QSpinBox *>("warp_blend_frames");
            require(blend && blend->minimum() == 0 && blend->maximum() == 20
                        && blend->value() == 0, "blend range and disabled default");
            const auto beforeBlend = state();
            blend->setValue(5);
            require(state().properties.value("warp_blend_frames").toInt() == 5
                        && presets->currentIndex() == 3, "blend stored as Custom");
            window->undoStack()->undo();
            require(state().properties == beforeBlend.properties && blend->value() == 0,
                    "blend undo restores complete state");
            window->undoStack()->redo();
            require(blend->value() == 5, "blend redo");
            QMetaObject::invokeMethod(presets, "activated", Qt::DirectConnection, Q_ARG(int, 2));
            require(blend->value() == 0 && state().properties.value("warp_a_end").toDouble() == 8,
                    "preset restores approved unblended appearance");
            window->undoStack()->undo();
            require(blend->value() == 5, "preset undo restores blend");
            window->undoStack()->undo();
            require(state().properties == beforeBlend.properties, "restore baseline for existing tests");
            auto zoom = widget->findChild<QDoubleSpinBox *>("warp_a_end");
            require(zoom && zoom->value() == 3.0, "default zoom");
            zoom->setValue(4.5);
            require(QMetaObject::invokeMethod(zoom, "editingFinished", Qt::DirectConnection),
                    "edit zoom");
            require(state().properties.value("warp_a_end").toDouble() == 4.5, "zoom persisted");
            window->undoStack()->undo();
            require(state().properties.value("warp_a_end").toDouble() == 3.0, "undo zoom");
            window->undoStack()->redo();
            require(state().properties.value("warp_a_end").toDouble() == 4.5, "redo zoom");
            auto blur = widget->findChild<QDoubleSpinBox *>("warp_blur");
            require(blur && blur->value() == 1.0, "default motion blur");
            blur->setValue(.85);
            require(QMetaObject::invokeMethod(blur, "editingFinished", Qt::DirectConnection),
                    "edit blur");
            require(state().properties.value("warp_blur").toDouble() == 0.85, "blur persisted");
            window->undoStack()->undo();
            require(state().properties.value("warp_blur").toDouble() == 1.0, "undo blur");
            window->undoStack()->redo();
            require(state().properties.value("warp_blur").toDouble() == 0.85, "redo blur");
            if (qEnvironmentVariableIsSet("SPEEDZOOM_WARP_SELFTEST")) {
                require(!widget->findChild<QComboBox *>("warpStyle"), "no version selector");
                require(!widget->findChild<QDoubleSpinBox *>("speedZoomFactor")
                            && !widget->findChild<QDoubleSpinBox *>("speedZoomBlur"),
                        "no legacy controls");
                auto preset = widget->findChild<QComboBox *>("warpPreset");
                auto aEnd = widget->findChild<QDoubleSpinBox *>("warp_a_end");
                require(preset && aEnd, "warp properties controls");
                require(state().properties.value("warp_style") == "ae-warp-v2",
                        "only warp algorithm");
                for (int index : {0, 2, 1}) {
                    QMetaObject::invokeMethod(preset,
                                              "activated",
                                              Qt::DirectConnection,
                                              Q_ARG(int, index));
                    require(state().properties.value("warp_a_end").toDouble()
                                == (index == 0   ? 1.8
                                    : index == 2 ? 8
                                                 : 3),
                            "preset geometry");
                    require(state().properties.value("switch_point").toDouble() == .2,
                            "preset preserves switch");
                }
                aEnd->setValue(4.25);
                require(state().properties.value("warp_a_end").toDouble() == 4.25,
                        "immediate custom parameter");
                require(preset->currentIndex() == 3, "custom indicator");
                window->undoStack()->undo();
                require(aEnd->value() == 3 && preset->currentIndex() == 1, "undo restores preset");
                window->undoStack()->redo();
                require(aEnd->value() == 4.25, "redo restores custom");
                if (qEnvironmentVariableIsSet("SPEEDZOOM_BLEND_SELFTEST"))
                    widget->findChild<QSpinBox *>("warp_blend_frames")->setValue(5);
                const auto file = qEnvironmentVariable("SPEEDZOOM_SELFTEST_OUTPUT");
                require(!file.isEmpty() && window->saveXML(file, false), "save warp project");
                window->setWindowModified(false);
                require(window->open(file), "reopen warp project");
                QTimer::singleShot(500, window, [window, file, track]() {
                    try {
                        auto info = window->timelineDock()->model()->getClipInfo(track, 1);
                        require(info && info->producer, "reopened warp transition");
                        auto parent = info->producer->parent();
                        const auto state = Extensions::readState(parent);
                        require(state.properties.value("warp_style") == "ae-warp-v2"
                                    && state.properties.value("warp_a_end").toDouble() == 4.25
                                    && state.properties.value("warp_preset") == "custom",
                                "warp XML round trip");
                        auto widget = qobject_cast<LumaMixTransition *>(
                            window->loadProducerWidget(info->producer));
                        require(widget, "reopened warp properties");
                        require(widget->findChild<QDoubleSpinBox *>("warp_a_end")->value() == 4.25,
                                "reopened warp UI");
                        if (qEnvironmentVariableIsSet("SPEEDZOOM_BLEND_SELFTEST")) {
                            require(state.properties.value("warp_blend_frames").toInt() == 5
                                        && widget->findChild<QSpinBox *>("warp_blend_frames")->value() == 5,
                                    "blend XML and UI round trip");
                            // The embedded preview uses this same XML clone and
                            // requests RGB images. Keep samples for export parity.
                            Mlt::Producer preview(MLT.profile(), "xml-string",
                                                  MLT.XML(info->producer).toUtf8().constData());
                            require(preview.is_valid(), "preview XML clone");
                            QFile clone(file + ".preview.mlt");
                            require(clone.open(QIODevice::WriteOnly), "save preview graph");
                            clone.write(MLT.XML(info->producer, true).toUtf8());
                            clone.close();
                            for (int n : {0, 3, 4, 5, 6, 7, 24}) {
                                preview.seek(n);
                                std::unique_ptr<Mlt::Frame> frame(preview.get_frame());
                                frame->set("rescale.interp", "bilinear");
                                int w = 320, h = 180;
                                mlt_image_format format = mlt_image_rgb;
                                auto data = frame->get_image(format, w, h);
                                require(data && w == 320 && h == 180, "preview frame dimensions");
                                QImage image(data, w, h, QImage::Format_RGB888);
                                require(image.save(file + QString(".preview-%1.png").arg(n)),
                                        "save preview frame");
                            }
                        }
                        Settings.setTimelinePreviewTransition(true);
                        require(QMetaObject::invokeMethod(widget,
                                                          "startPreview",
                                                          Qt::DirectConnection),
                                "warp preview starts");
                        widget->stopPreview();
                        QFile marker(file + ".warp-passed");
                        require(marker.open(QIODevice::WriteOnly), "warp success marker");
                        marker.write(
                            "PASS: native warp properties/presets/custom/undo/XML/preview\n");
                        qInfo("PASS: focused native warp UI integration");
                        window->setWindowModified(false);
                        if (qEnvironmentVariableIsSet("SPEEDZOOM_BLEND_SELFTEST"))
                            checkWhiteTransition(window, file, track);
                        else
                            QCoreApplication::exit(0);
                    } catch (const std::exception &error) {
                        qCritical("Warp selftest failed: %s", error.what());
                        window->setWindowModified(false);
                        QCoreApplication::exit(2);
                    }
                });
                return;
            }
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
                    require(state.properties.value("warp_a_end").toDouble() == 4.5, "reopened zoom");
                    require(state.properties.value("warp_preset") == "custom"
                                && state.properties.value("warp_style") == "ae-warp-v2",
                            "reopened custom preset and algorithm");
                    require(state.properties.value("warp_blur").toDouble() == 0.85, "reopened blur");
                    window->setWindowModified(false);
                    checkWhiteTransition(window, file, track);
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
