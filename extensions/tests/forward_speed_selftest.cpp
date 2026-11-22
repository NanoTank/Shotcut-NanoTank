// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include "src/controllers/filtercontroller.h"
#include "src/docks/filtersdock.h"
#include "src/docks/timelinedock.h"
#include "src/mainwindow.h"
#include "src/mltcontroller.h"
#include "src/settings.h"
#include "src/videowidget.h"

#include <MltChain.h>
#include <QEventLoop>
#include <QFile>
#include <QQuickItem>
#include <QTimer>
#include <QUndoStack>
#include <cmath>
#include <stdexcept>

namespace {
void require(bool condition, const char *message)
{
    if (!condition)
        throw std::runtime_error(message);
}

QQuickItem *findItem(QQuickItem *root, const QString &name)
{
    if (!root || root->objectName() == name)
        return root;
    for (auto child : root->childItems()) {
        if (auto found = findItem(child, name))
            return found;
    }
    return nullptr;
}
void sourceRampTest(MainWindow *window, const QString &work)
{
    const double fps = MLT.profile().fps();
    const int cutIn = qRound(10 * fps);
    const int cutOut = qRound(50 * fps);
    const int phase = qRound(5 * fps);
    auto dock = window->timelineDock();
    dock->show();
    require(QMetaObject::invokeMethod(dock, "load", Q_ARG(bool, false)), "load timeline");
    auto model = dock->model();
    model->createIfNeeded();
    const int track = model->bottomVideoTrackIndex();
    Mlt::Chain source(MLT.profile(), "avformat", qUtf8Printable(work + "/source.mkv"));
    require(source.is_valid() && source.get_length() == qRound(60 * fps), "60-second source");
    require(model->appendClip(track, source, false) == 0, "append source");
    model->splitClip(track, 0, cutIn);
    model->splitClip(track, 1, cutOut);
    require(window->saveXML(work + "/cuts.mlt"), "save initial cuts");
    window->setWindowModified(false);
    require(window->open(work + "/cuts.mlt", nullptr, false, true), "open initial cuts");

    auto panel = window->findChild<FiltersDock *>();
    require(panel, "Filters dock");
    panel->show();
    panel->raise();
    auto controller = window->filterController();
    const auto wait = [] {
        QEventLoop eventLoop;
        QTimer::singleShot(200, &eventLoop, &QEventLoop::quit);
        eventLoop.exec();
    };
    const auto select = [&] {
        dock->setSelection({QPoint(1, track)});
        wait();
        controller->setCurrentFilter(0);
        QCoreApplication::processEvents();
    };
    select();
    auto meta = controller->metadata("speedForward");
    require(meta && controller->attachedModel()->add(meta) == 0, "add Forward Only");
    select();
    const auto apply = [&](double peak) {
        auto f = controller->currentFilter();
        require(f, "selected middle filter");
        const auto error = f->applySourceSpeedRamp(1, peak, phase, phase, 1);
        if (!error.isEmpty())
            qCritical("Source ramp error: %s", qPrintable(error));
        require(error.isEmpty(), "apply source-time ramp");
        select();
    };
    const auto expectedFrames = [&](double peak) {
        return qRound(2 * phase * std::log(peak) / (peak - 1)
                      + (cutOut - cutIn - 2 * phase) / peak);
    };
    const auto checkTimeline = [&](int frames) {
        auto first = model->getClipInfo(track, 0);
        auto middle = model->getClipInfo(track, 1);
        auto gap = model->getClipInfo(track, 2);
        auto last = model->getClipInfo(track, 3);
        require(first && first->frame_count == cutIn && middle && middle->frame_in == cutIn
                    && middle->start == cutIn && middle->frame_count == frames
                    && gap && gap->cut->is_blank() && gap->frame_count == cutOut - cutIn - frames
                    && last && last->start == cutOut && last->frame_in == cutOut,
                "resize leaves the exact gap and preserves source cuts");
    };

    // The explicit gap policy also applies when normal timeline ripple is enabled.
    Settings.setTimelineRipple(true);
    // Exercise the actual default QML mode and its button for the first application.
    auto view = panel->findChild<QQuickWidget *>();
    require(view, "filter view");
    auto tab = findItem(view->rootObject(), "forwardSpeedRampTab");
    auto basis = findItem(view->rootObject(), "forwardSpeedRampBasis");
    auto applyButton = findItem(view->rootObject(), "applyForwardSpeedRamp");
    require(tab && basis && applyButton && basis->property("currentIndex").toInt() == 0,
            "default source-time UI");
    tab->setProperty("checked", true);
    require(QMetaObject::invokeMethod(applyButton, "clicked"), "apply via QML");
    select();

    const int frames = expectedFrames(20);
    checkTimeline(frames);
    const auto checkCurve = [&] {
        auto filter = controller->currentFilter();
        require(filter && filter->sourceSpeedRampParameters().value("source").toInt() == cutOut - cutIn,
                "persist original source extent");
        require(filter->duration() == frames && filter->getDouble("speed_map", 0) == 1
                    && filter->getDouble("speed_map", frames - 1) == 1,
                "exact 1× endpoints");
        long double position = cutIn;
        QFile samples(work + "/source-positions.txt");
        require(samples.open(QIODevice::WriteOnly), "write source frame positions");
        bool reachedPeak = false;
        for (int i = 0; i < frames; ++i) {
            require(position < cutOut, "no read into the next clip");
            samples.write(QByteArray::number(double(position), 'g', 17) + "\n");
            const auto speed = filter->getDouble("speed_map", i);
            require(speed >= 1 && speed <= 20, "bounded forward speed");
            reachedPeak |= speed == 20;
            position += speed;
        }
        require(reachedPeak && std::abs(position - cutOut) < 1e-8, "exact total source traversal");
    };
    checkCurve();
    window->undoStack()->undo();
    select();
    require(model->getClipInfo(track, 1)->frame_count == cutOut - cutIn
                && model->getClipInfo(track, 2)->start == cutOut,
            "undo duration and gap");
    window->undoStack()->redo();
    select();
    checkTimeline(frames);
    checkCurve();
    require(window->saveXML(work + "/source-ramp.mlt"), "save resized source project");
    window->setWindowModified(false);
    require(window->open(work + "/source-ramp.mlt", nullptr, false, true), "reopen resized source project");
    select();
    checkTimeline(frames);
    checkCurve();
    apply(30);
    checkTimeline(expectedFrames(30));
    apply(10);
    checkTimeline(expectedFrames(10));
    apply(20);
    checkTimeline(frames);
    checkCurve();
    model->removeClip(track, 2, false); // Simulate removing the deliberate gap before export.
    require(model->getClipInfo(track, 2)->start == cutIn + frames, "after manual ripple delete");
    select();
    const int undoCount = window->undoStack()->count();
    require(!controller->currentFilter()->applySourceSpeedRamp(1, 10, phase, phase, 1).isEmpty()
                && model->getClipInfo(track, 1)->frame_count == frames
                && model->getClipInfo(track, 2)->frame_in == cutOut
                && window->undoStack()->count() == undoCount,
            "extension into a following clip is rejected atomically");
    require(window->saveXML(work + "/ramp.mlt"), "save contiguous export project");
}

}

void forwardSpeedSelfTest(MainWindow *window)
{
    QTimer::singleShot(800, window, [window] {
        try {
            const auto work = qEnvironmentVariable("NANOTANK_FORWARD_SPEED_SELFTEST");
            if (qEnvironmentVariableIsSet("NANOTANK_SOURCE_SPEED_TEST")) {
                sourceRampTest(window, work);
                QFile marker(work + "/passed.txt");
                require(marker.open(QIODevice::WriteOnly), "source ramp success marker");
                marker.write("Source-time mapping, clip resize, gap, undo/redo and XML roundtrip passed\n");
                window->undoStack()->setClean();
                window->setWindowModified(false);
                window->close();
                return;
            }
            const auto source = work + "/source.mkv";
            const int phase = qRound(5 * MLT.profile().fps());
            require(phase == 125 || phase == 150, "unexpected project FPS");
            auto dock = window->timelineDock();
            dock->show();
            require(QMetaObject::invokeMethod(dock, "load", Q_ARG(bool, false)), "timeline QML");
            auto model = dock->model();
            model->createIfNeeded();
            const int track = model->bottomVideoTrackIndex();
            Mlt::Chain clip(MLT.profile(), "avformat", qUtf8Printable(source));
            require(clip.is_valid() && clip.get_length() > 7200, "long input clip");
            clip.set_in_and_out(11, 361);
            require(model->appendClip(track, clip, false) == 0, "append input clip");
            Mlt::Producer next(MLT.profile(), "color", "white");
            next.set_in_and_out(0, 11);
            require(model->appendClip(track, next, false) == 1, "append neighbor");
            auto panel = window->findChild<FiltersDock *>();
            require(panel, "Filters dock");
            panel->show();
            panel->raise();
            auto controller = window->filterController();
            auto select = [&] {
                dock->setSelection({QPoint(0, track)});
                // Timeline selection is intentionally debounced before setting filter in/out.
                QEventLoop wait;
                QTimer::singleShot(180, &wait, &QEventLoop::quit);
                wait.exec();
                auto info = model->getClipInfo(track, 0);
                require(info && info->frame_in == 11 && info->frame_count == 351, "clip bounds");
                auto neighbor = model->getClipInfo(track, 1);
                require(neighbor && neighbor->start == 351 && neighbor->frame_count == 12,
                        "neighbor bounds");
                require(controller->attachedModel()->producer()
                            && controller->attachedModel()->producer()->get_producer()
                                   == info->producer->get_producer(),
                        "timeline selection reaches filter controller");
            };
            select();
            auto meta = controller->metadata("speedForward");
            require(meta && controller->attachedModel()->add(meta) == 0, "add Forward Only");
            controller->setCurrentFilter(0);
            QCoreApplication::processEvents();
            require(controller->currentFilter() && controller->currentFilter()->duration() == 351
                        && controller->currentFilter()->in() == 11,
                    "current Forward Only uses clip time");
            auto filter = [&] { return controller->currentFilter(); };
            auto map = [&] { return filter()->get("speed_map"); };
            auto value = [&](int frame) { return filter()->getDouble("speed_map", frame); };
            auto item = [&](const QString &name) {
                auto view = panel->findChild<QQuickWidget *>();
                auto result = view ? findItem(view->rootObject(), name) : nullptr;
                if (!result)
                    qCritical("Missing QML item: %s", qPrintable(name));
                require(result, "numeric controls loaded in filter dock");
                return result;
            };
            auto button = [&](const QString &name, bool checkable = false) {
                auto control = item(name);
                if (checkable)
                    control->setProperty("checked", true);
                require(control->isVisible() && control->isEnabled(), "numeric control operable");
                require(QMetaObject::invokeMethod(control, "clicked"), "click numeric button");
                QCoreApplication::processEvents();
            };

            const auto legacyPath = work + "/legacy.mlt";
            filter()->set("speed_map", QStringLiteral("0=1;125=10;225=10;350=1"));
            require(window->saveXML(legacyPath), "save legacy curve");
            window->setWindowModified(false);
            require(window->open(legacyPath, nullptr, false, true), "reopen legacy curve");
            select();
            controller->setCurrentFilter(0);
            QCoreApplication::processEvents();
            require(filter() && value(125) == 10 && value(225) == 10 && value(350) == 1,
                    "legacy curve preserved");
            const auto legacy = map();

            button("forwardSpeedRampTab", true);
            item("forwardSpeedRampBasis")->setProperty("currentIndex", 1);
            button("applyForwardSpeedRamp");
            if (value(phase) != 20)
                qCritical("Ramp error: %s", qPrintable(item("forwardSpeedEditor")->property("errorText").toString()));
            require(filter()->keyframeCount("speed_map") == 4 && value(0) == 1
                        && value(phase) == 20 && value(350 - phase) == 20 && value(350) == 1,
                    "default 1–20–1 curve and exact output-frame endpoints");
            const auto ramp = map();
            for (int frame = 1; frame <= 350; ++frame) {
                require(value(frame) >= 1 && value(frame) <= 20, "no overshoot");
                if (frame <= phase)
                    require(value(frame) > value(frame - 1), "monotonic acceleration");
                if (frame > 350 - phase)
                    require(value(frame) < value(frame - 1), "monotonic braking");
            }
            window->undoStack()->undo();
            QCoreApplication::processEvents();
            require(map() == legacy, "undo ramp");
            window->undoStack()->redo();
            QCoreApplication::processEvents();
            require(map() == ramp, "redo ramp");

            button("forwardSpeedRampTab", true);
            item("forwardSpeedPeak")->setProperty("text", QStringLiteral("30,0"));
            item("forwardSpeedRampBasis")->setProperty("currentIndex", 1);
            button("applyForwardSpeedRamp");
            require(value(phase) == 30 && value(350) == 1, "30× and comma input");
            window->undoStack()->undo();
            QCoreApplication::processEvents();
            require(map() == ramp, "undo second Apply independently");

            const auto stable = map();
            require(!filter()->applyForwardSpeedRamp(1, 30.001, phase, phase, 1).isEmpty()
                        && !filter()->applyForwardSpeedRamp(1, 20, 200, 200, 1).isEmpty()
                        && !filter()->editForwardSpeedKeyframe(0, phase, 1).isEmpty()
                        && !filter()->editForwardSpeedKeyframe(0, 350, 1).isEmpty()
                        && map() == stable,
                    "invalid speed, short clip and occupied frame rejected atomically");

            button("forwardSpeedKeyTab", true);
            item("forwardSpeedKeyTime")->setProperty("text", QStringLiteral("00:00:00,200"));
            item("forwardSpeedKeyValue")->setProperty("text", QStringLiteral("1,23456789012345"));
            button("applyForwardSpeedKey");
            const int editedFrame = qRound(.2 * MLT.profile().fps());
            const auto edited = map();
            require(edited != stable && value(editedFrame) == 1.23456789012345
                        && value(350) == 1 && filter()->forwardSpeedKeyframes().first().toMap()
                                                    .value("frame").toInt() == editedFrame,
                    "numeric move and full precision");
            window->undoStack()->undo();
            QCoreApplication::processEvents();
            require(map() == stable, "undo numeric keyframe edit");
            window->undoStack()->redo();
            QCoreApplication::processEvents();
            require(map() == edited, "redo numeric keyframe edit");
            require(window->saveXML(work + "/precision.mlt"), "save numeric keyframe");
            window->setWindowModified(false);
            require(window->open(work + "/precision.mlt", nullptr, false, true), "reopen numeric keyframe");
            select();
            controller->setCurrentFilter(0);
            QCoreApplication::processEvents();
            require(value(editedFrame) == 1.23456789012345 && value(350) == 1, "XML keyframe roundtrip");
            require(!filter()->applyForwardSpeedRamp(1, 30, 1, 1, 1).isEmpty()
                        && value(editedFrame) == 1.23456789012345,
                    "source overrun rejected without mutation");
            require(filter()->applyForwardSpeedRamp(1, 20, phase, phase, 1).isEmpty(), "restore export curve");
            require(window->saveXML(work + "/ramp.mlt"), "save export project");

            if (phase == 125) {
                QFile mapping(work + "/source-frames.txt");
                require(mapping.open(QIODevice::WriteOnly), "write mapping oracle");
                long double sourcePosition = 11;
                for (int frame = 0; frame <= 350; ++frame) {
                    mapping.write(QByteArray::number(int(std::floor(sourcePosition))) + "\n");
                    sourcePosition += value(frame);
                }
            }

            auto video = qobject_cast<Mlt::VideoWidget *>(MLT.videoWidget());
            require(video, "preview widget");
            auto presented = std::make_shared<int>(0);
            QObject::connect(video, &Mlt::VideoWidget::frameDisplayed, window,
                    [presented](const SharedFrame &) { ++*presented; });
            MLT.seek(120);
            MLT.play();
            QTimer::singleShot(1400, window, [=] {
                MLT.pause();
                if (*presented < 2) {
                    qCritical("SpeedRamp preview did not present frames");
                    QCoreApplication::exit(1);
                    return;
                }
                QFile marker(work + "/passed.txt");
                if (marker.open(QIODevice::WriteOnly))
                    marker.write("QML controls, undo/redo, bounds, XML roundtrip and preview passed\n");
                window->undoStack()->setClean();
                window->setWindowModified(false);
                window->close();
            });
        } catch (const std::exception &e) {
            qCritical("SpeedRamp selftest: %s", e.what());
            QCoreApplication::exit(1);
        }
    });
}
