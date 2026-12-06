// Copyright (C) 2026 NanoTank.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "docks/timelinedock.h"
#include "dialogs/longuitask.h"
#include "controllers/filtercontroller.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "player.h"
#include "qmltypes/qmlutilities.h"
#include "settings.h"
#include "shotcut_mlt_properties.h"
#include "videowidget.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEvent>
#include <QEventLoop>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJSEngine>
#include <QMouseEvent>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWidget>
#include <QQuickWindow>
#include <QQmlContext>
#include <QQmlEngine>
#include <QSGRendererInterface>
#include <QPushButton>
#include <QPromise>
#include <QRandomGenerator>
#include <QSet>
#include <QTextStream>
#include <QThreadPool>
#include <QTimer>
#include <QUndoStack>
#include <algorithm>
#include <cstdint>
#include <dlfcn.h>
#include <functional>
#include <iterator>
#include <stdexcept>
#include <unistd.h>

namespace {
class TimelineProbeClock : public QObject
{
    Q_OBJECT

public:
    explicit TimelineProbeClock(const QElapsedTimer &clock)
        : m_clock(clock)
    {}

    Q_INVOKABLE double milliseconds() const { return m_clock.nsecsElapsed() / 1e6; }

private:
    const QElapsedTimer &m_clock;
};

void require(bool valid, const char *description)
{
    if (!valid)
        throw std::runtime_error(description);
}

void pump(int ms)
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

void verifyLongUiTask(MainWindow *window, const std::function<void(QJsonObject)> &write)
{
    QPushButton editButton(window);
    int edits = 0;
    QObject::connect(&editButton, &QPushButton::clicked, window, [&] { ++edits; });
    LongUiTask task(QStringLiteral("Media task test"));
    QPromise<int> promise;
    promise.start();
    int tickCount = 0;
    qint64 longestGap = 0;
    QElapsedTimer clock;
    QTimer heartbeat;
    QObject::connect(&heartbeat, &QTimer::timeout, window, [&] {
        longestGap = qMax(longestGap, clock.restart());
        ++tickCount;
    });
    clock.start();
    heartbeat.start(5);
    bool blockedBeforeProgress = false;
    bool showedProgress = false;
    bool progressEnabled = false;
    bool progressIndeterminate = false;
    bool closeRejected = false;
    QTimer::singleShot(40, &task, [&] {
        editButton.click();
        blockedBeforeProgress = !editButton.isEnabled() && !task.isVisible();
        if (blockedBeforeProgress)
            closeRejected = !window->close();
    });
    QTimer::singleShot(2300, &task, [&] {
        showedProgress = task.isVisible();
        progressEnabled = task.isEnabled() && !editButton.isEnabled();
        progressIndeterminate = task.minimum() == 0 && task.maximum() == 0;
        promise.addResult(42);
        promise.finish();
    });
    require(task.wait(QStringLiteral("Processing"), promise.future()) == 42, "media task result");
    heartbeat.stop();
    write({{"operation", "long_ui_task"}, {"gui_gap_ms", double(longestGap)},
           {"heartbeat_ticks", tickCount}, {"progress", showedProgress},
           {"progress_enabled", progressEnabled}, {"progress_indeterminate", progressIndeterminate},
           {"close_rejected", closeRejected}});
    require(blockedBeforeProgress && edits == 0, "edit allowed during media task startup");
    require(showedProgress && progressEnabled && progressIndeterminate,
            "media task progress dialog missing or disabled");
    require(closeRejected && window->isEnabled(), "media task shutdown guard");
    require(tickCount > 30, "media task starved event processing");
    editButton.click();
    require(edits == 1, "edit remained disabled after media task");
    require(task.wait(QStringLiteral("Complete"), promise.future()) == 42, "ready future result");
}

QVariantList trackSignature(MultitrackModel *model, int track)
{
    QVariantList result;
    const auto parent = model->index(track, 0);
    for (int row = 0; row < model->rowCount(parent); ++row) {
        const auto info = model->getClipInfo(track, row);
        require(info && info->producer && info->cut, "signature clip information");
        if (info->cut->is_blank()) {
            // A blank can be rebuilt with a different source offset. Only its
            // timeline position and frame count have editing semantics.
            result.append(QVariant::fromValue(QVariantList{info->start, info->frame_count, true}));
            continue;
        }
        auto service = QString::fromUtf8(info->producer->get("mlt_service"));
        // MLT can reopen the same AVFormat producer with validation disabled.
        if (service == QStringLiteral("avformat-novalidate"))
            service = QStringLiteral("avformat");
        result.append(QVariant::fromValue(QVariantList{
            info->start, info->frame_in, info->frame_out, info->frame_count,
            info->cut->is_blank(), QString::fromUtf8(info->resource),
            service, info->producer->filter_count(),
            info->producer->get_int("audio_index"), info->producer->get_int("video_index"),
            info->cut->get_int(kShotcutGroupProperty),
            QString::fromUtf8(info->producer->get("shotcut:clipAnchorId")),
            QString::fromUtf8(info->producer->get("shotcut:clipAnchorAncestors"))}));
    }
    return result;
}

int verifyClipLayout(QQuickItem *item,
                     const MultitrackModel *model,
                     const QList<QPoint> *selection = nullptr)
{
    int verified = 0;
    if (item->property("hasLaidOutStart").isValid()) {
        const int row = item->property("readonlyClipIndex").toInt();
        const int track = item->property("trackIndex").toInt();
        require(track >= 0 && row >= 0, "layout clip index");
        const auto index = model->makeIndex(track, row);
        require(index.isValid() && item->property("hasLaidOutStart").toBool(), "layout clip row");
        const auto start = item->property("clipStart").toInt();
        const auto duration = item->property("clipDuration").toInt();
        const auto modelStart = index.data(MultitrackModel::StartRole).toInt();
        const auto modelDuration = index.data(MultitrackModel::DurationRole).toInt();
        if (start != modelStart || duration != modelDuration) {
            throw std::runtime_error(
                QStringLiteral("layout clip frame coordinates track %1 row %2 start %3/%4 duration %5/%6")
                    .arg(track).arg(row).arg(start).arg(modelStart).arg(duration).arg(modelDuration)
                    .toStdString());
        }
        if (selection)
            require(item->property("selected").toBool() == selection->contains(QPoint(row, track)),
                    "timeline delegate selection");
        ++verified;
    }
    for (auto *child : item->childItems())
        verified += verifyClipLayout(child, model, selection);
    return verified;
}

QJsonObject verifySnapSearch()
{
    auto path = QmlUtilities::qmlDir();
    QFile file(path.filePath("views/timeline/Track.js"));
    require(file.open(QIODevice::ReadOnly), "snap JavaScript source");
    QJSEngine engine;
    auto loaded = engine.evaluate(QString::fromUtf8(file.readAll()));
    require(!loaded.isError(), "load snap JavaScript");
    auto result = engine.evaluate(QStringLiteral(R"JS(
        var markers = {
            prevMarkerPosition: function() { return -1; },
            nextMarkerPosition: function() { return -1; }
        };
        var settings = {timelineDragScrub: false};
        var timeline = {position: 60};
        var timeScale;
        var seed = 193;
        function random(max) {
            seed = (1664525 * seed + 1013904223) >>> 0;
            return seed % max;
        }
        var linearCalls = 0, orderedCalls = 0, cases = 0;
        for (var scale of [0.05, 0.3, 1, 3.125]) {
            timeScale = scale;
            var frame = 0;
            var items = [];
            for (var index = 0; index < 1000; index++) {
                var duration = 1 + random(125);
                items.push({clipPx: frame * scale, clipPxW: duration * scale,
                            originalTrackIndex: 0});
                frame += duration;
            }
            var calls = 0;
            var repeater = {count: items.length, itemAt: function(i) { calls++; return items[i]; }};
            for (var trial = 0; trial < 1200; trial++) {
                var row = random(items.length);
                var edge = items[row].clipPx + (trial % 2 ? items[row].clipPxW : 0);
                var x = edge + (random(81) - 40) / 2;
                var width = trial % 3 ? (1 + random(120)) * scale : random(40000) * scale;
                var clip = {x: x, width: width, originalTrackIndex: trial % 2,
                            DelegateModel: {itemsIndex: row}};
                calls = 0;
                snapClip(clip, repeater, false);
                var expected = clip.x;
                linearCalls += calls;
                clip.x = x;
                calls = 0;
                snapClip(clip, repeater, true);
                orderedCalls += calls;
                if (clip.x !== expected)
                    throw Error("snap frame mismatch");
                cases++;
            }
        }
        ({cases: cases, linear_calls: linearCalls, ordered_calls: orderedCalls})
    )JS"));
    require(!result.isError(), "indexed snap search changed a clip position");
    return QJsonObject::fromVariantMap(result.toVariant().toMap());
}

QJsonObject resourceSnapshot(MultitrackModel *model)
{
    QSet<mlt_producer> parents;
    QSet<mlt_producer> cuts;
    QSet<QByteArray> sources;
    for (int track = 0; track < model->rowCount(); ++track) {
        const auto trackIndex = model->index(track, 0);
        for (int row = 0; row < model->rowCount(trackIndex); ++row) {
            const auto info = model->getClipInfo(track, row);
            if (!info || !info->cut || info->cut->is_blank())
                continue;
            parents.insert(info->producer->get_producer());
            cuts.insert(info->cut->get_producer());
            const QByteArray resource(info->producer->get("resource"));
            if (!resource.isEmpty())
                sources.insert(resource);
        }
    }
    QFile statm("/proc/self/statm");
    double rss = 0;
    if (statm.open(QIODevice::ReadOnly)) {
        const auto fields = statm.readAll().simplified().split(' ');
        rss = fields.value(1).toDouble() * sysconf(_SC_PAGESIZE) / (1024 * 1024);
    }
    QJsonObject result{{"parents", parents.size()},
            {"cuts", cuts.size()},
            {"sources", sources.size()},
            {"rss_mib", rss},
            {"threads", QDir("/proc/self/task").entryList(QDir::Dirs | QDir::NoDotAndDotDot).size()},
            {"fds", QDir("/proc/self/fd").entryList(QDir::AllEntries | QDir::System
                                                  | QDir::NoDotAndDotDot).size()},
            {"qt_pool_active", QThreadPool::globalInstance()->activeThreadCount()}};
    using CodecCounts = void (*)(uint64_t *, uint64_t *);
    const auto codecCounts = reinterpret_cast<CodecCounts>(
        dlsym(RTLD_DEFAULT, "nanotank_timeline_codec_counts"));
    if (codecCounts) {
        uint64_t allocations = 0;
        uint64_t frees = 0;
        codecCounts(&allocations, &frees);
        result.insert("codec_alloc_calls", double(allocations));
        result.insert("codec_free_calls", double(frees));
    }
    return result;
}

class TimelinePaintObserver : public QObject
{
public:
    QElapsedTimer *operation = nullptr;
    qint64 firstPaint = -1;
    qint64 paintServiced = -1;
    unsigned interval = 0;

protected:
    bool eventFilter(QObject *, QEvent *event) override
    {
        if (event->type() == QEvent::Paint && operation && operation->isValid() && firstPaint < 0) {
            firstPaint = operation->nsecsElapsed();
            const auto recorded = interval;
            QTimer::singleShot(0, this, [this, recorded] {
                if (recorded == interval && operation->isValid())
                    paintServiced = operation->nsecsElapsed();
            });
        }
        return false;
    }
};

void countDelegates(QQuickItem *item, const QRectF &viewport, int &total, int &visible)
{
    if (item->property("hasLaidOutStart").isValid()) {
        ++total;
        if (item->isVisible() && viewport.intersects(item->mapRectToScene(item->boundingRect())))
            ++visible;
    }
    for (auto *child : item->childItems())
        countDelegates(child, viewport, total, visible);
}

QVariantMap layoutCounters(QQuickWidget *view)
{
    const auto *root = view->rootObject();
    return root ? root->property("phase1LayoutProbe").value<QJSValue>().toVariant().toMap()
                : QVariantMap();
}

QQuickItem *clipDelegate(QQuickItem *item, int track, int row)
{
    if (item->property("hasLaidOutStart").isValid()
        && item->property("trackIndex").toInt() == track
        && item->property("readonlyClipIndex").toInt() == row)
        return item;
    for (auto *child : item->childItems()) {
        if (auto *found = clipDelegate(child, track, row))
            return found;
    }
    return nullptr;
}

void audioDragProbe(MainWindow *window, QQuickWidget *view, QQuickItem *flickable,
                    const QVector<int> &audioTracks, const std::function<void(QJsonObject)> &write)
{
    struct Gesture
    {
        const char *name;
        double zoom;
        bool crossTrack;
        bool scroll;
        bool snap;
        bool ripple;
        bool slow;
    };
    const Gesture gestures[]{
        {"same_fast", 4, false, false, false, false, false},
        {"same_snap", 4, false, false, true, false, true},
        {"same_scroll_low", 1, false, true, false, false, true},
        {"same_ripple", 12, false, true, false, true, false},
        {"cross_fast", 4, true, false, false, false, false},
        {"cross_snap_scroll", 4, true, true, true, false, true},
        {"cross_ripple_scroll", 4, true, true, false, true, true},
        {"cross_snap_ripple", 12, true, false, true, true, false},
    };
    require(audioTracks.size() >= 2, "audio drag needs two audio tracks");
    auto *dock = window->timelineDock();
    auto *model = dock->model();
    auto *undo = window->undoStack();
    window->resizeDocks({dock}, {390}, Qt::Vertical);
    model->setTrackHeight(34);
    Settings.setTimelineDragScrub(false);
    Settings.setTimelineRippleAllTracks(false);
    pump(140);

    const auto mouse = [&](QEvent::Type type, QPointF point, Qt::MouseButton trigger,
                           Qt::MouseButtons held) {
        QMouseEvent event(type, point, view->mapToGlobal(point.toPoint()), trigger, held,
                          Qt::NoModifier);
        QCoreApplication::sendEvent(view, &event);
    };
    const auto motion = [&](QPointF point, int delay) {
        mouse(QEvent::MouseMove, point, Qt::NoButton, Qt::LeftButton);
        pump(delay);
    };
    for (int repeat = 0; repeat < 2; ++repeat) {
        for (const auto &gesture : gestures) {
            const int from = audioTracks.at(repeat);
            const int to = gesture.crossTrack ? audioTracks.at(1 - repeat) : from;
            const int row = gesture.scroll ? 14 : 0;
            auto source = model->getClipInfo(from, row);
            require(source && source->producer && source->cut && !source->cut->is_blank(),
                    "audio drag source");
            auto destination = model->getClipInfo(to, row);
            require(destination && destination->cut && !destination->cut->is_blank(),
                    "audio drag destination neighbor");
            const int start = source->start;
            const int desired = destination->start + destination->frame_count
                                + (gesture.snap ? 0 : 2);
            const auto identity = MLT.ensureHasUuid(*source->producer);
            const auto beforeSource = trackSignature(model, from);
            const auto beforeTarget = from == to ? beforeSource : trackSignature(model, to);
            const auto timelineEnd = [](const QVariantList &signature) {
                int frames = 0;
                for (const auto &row : signature) {
                    const auto values = row.toList();
                    frames += values.size() == 3 ? values.at(1).toInt() : values.at(3).toInt();
                }
                return frames;
            };
            const int trackEnd = timelineEnd(beforeTarget);
            Settings.setTimelineSnap(gesture.snap);
            Settings.setTimelineRipple(gesture.ripple);
            dock->setSelection();
            model->setScaleFactor(gesture.zoom);
            pump(60);
            flickable->setProperty("contentY", 0);
            flickable->setProperty("contentX", gesture.scroll ? start * gesture.zoom - 160 : 0);
            pump(45);
            const double scrolled = flickable->property("contentX").toDouble();
            require(!gesture.scroll || scrolled > 0, "audio drag needs horizontal offset");
            QPointer<QQuickItem> item = clipDelegate(view->rootObject(), from, row);
            const auto *target = clipDelegate(view->rootObject(), to, row);
            require(item && target, "audio drag delegates");
            const auto press = item->mapToScene({item->width() * 0.45, item->height() * 0.5});
            const auto targetY = target->mapToScene({0, target->height() * 0.5}).y();
            const auto viewport = flickable->mapRectToScene(flickable->boundingRect());
            require(viewport.contains(press), "audio drag origin outside viewport");
            const int history = undo->index();
            QElapsedTimer elapsed;
            QElapsedTimer heartbeat;
            QTimer tick;
            tick.setTimerType(Qt::PreciseTimer);
            qint64 worstGap = 0;
            heartbeat.start();
            QObject::connect(&tick, &QTimer::timeout, &tick, [&] {
                worstGap = std::max(worstGap, heartbeat.restart());
            });
            tick.start(10);
            elapsed.start();
            mouse(QEvent::MouseButtonPress, press, Qt::LeftButton, Qt::LeftButton);
            pump(8);
            require(dock->selection().contains(QPoint(row, from)), "mouse missed source clip");
            const int delay = gesture.slow ? 20 : 2;
            motion({press.x() + 13, press.y()}, delay);
            motion({press.x() + 22, press.y()}, delay);
            require(item, "audio drag delegate invalidated while pressed");
            const double offset = press.x() + 22 - item->x();
            QPointF release(desired * gesture.zoom + offset, targetY);
            require(viewport.contains(release), "audio drag target outside viewport");
            const int steps = gesture.slow ? 12 : 3;
            const QPointF begin(press.x() + 22, press.y());
            for (int step = 1; step <= steps; ++step)
                motion(begin + (release - begin) * (double(step) / steps), delay);
            require(item, "audio drag delegate invalidated before release");
            const int offered = qRound(item->x() / gesture.zoom);
            const int offeredTrack = item->property("trackIndex").toInt();
            const double gestureMs = elapsed.nsecsElapsed() / 1e6;
            qint64 commitTime = -1;
            qint64 sceneTime = -1;
            QObject connectionOwner;
            const auto commitConnection = QObject::connect(undo, &QUndoStack::indexChanged, &connectionOwner, [&](int) {
                if (commitTime < 0)
                    commitTime = elapsed.nsecsElapsed();
            });
            QObject::connect(view->quickWindow(), &QQuickWindow::afterRendering, &connectionOwner, [&] {
                if (commitTime >= 0 && sceneTime < 0)
                    sceneTime = elapsed.nsecsElapsed();
            });
            elapsed.restart();
            mouse(QEvent::MouseButtonRelease, release, Qt::LeftButton, Qt::NoButton);
            pump(160);
            if (undo->index() == history)
                pump(200);
            int reachedTrack = -1, reachedRow = -1;
            const auto moved = model->findClipByUuid(identity, reachedTrack, reachedRow);
            const int reached = moved ? moved->start : -1;
            QJsonObject sample{{"operation", "audio_drag"}, {"gesture", gesture.name}, {"repeat", repeat + 1},
                   {"zoom", gesture.zoom}, {"scroll_x", scrolled}, {"snap", gesture.snap},
                   {"ripple", gesture.ripple}, {"slow", gesture.slow}, {"from_track", from},
                   {"wanted_track", to}, {"offered_track", offeredTrack}, {"reached_track", reachedTrack},
                   {"start", start}, {"wanted_frame", desired}, {"offered_frame", offered},
                   {"reached_frame", reached}, {"track_end_before", trackEnd},
                   {"end_jump", moved && reached != desired && reached + moved->frame_count >= trackEnd
                                    && desired + source->frame_count < trackEnd},
                   {"gesture_ms", gestureMs}, {"gui_gap_ms", double(worstGap)},
                   {"commit_ms", commitTime < 0 ? -1.0 : commitTime / 1e6}};
            if (sceneTime >= 0)
                sample.insert("first_scene_frame_ms", sceneTime / 1e6);
            write(sample);
            tick.stop();
            require(reachedTrack == to && reached == desired && offeredTrack == to && offered == desired,
                    "drag moved clip away from the requested track or frame");
            QObject::disconnect(commitConnection);
            require(undo->index() == history || undo->index() == history + 1,
                    "audio drag created unexpected command count");
            if (undo->index() != history) {
                undo->undo();
                pump(100);
            }
            require(trackSignature(model, from) == beforeSource && trackSignature(model, to) == beforeTarget,
                    "audio drag undo did not restore both track sequences");
        }
    }
}

void run(MainWindow *window, QTextStream &output, QFile &trace, const QString &work)
{
    const auto write = [&](const QJsonObject &record) {
        output << QJsonDocument(record).toJson(QJsonDocument::Compact) << Qt::endl;
    };
    QElapsedTimer clock;
    clock.start();
    QTimer heartbeat;
    heartbeat.setTimerType(Qt::PreciseTimer);
    qint64 lastTick = clock.elapsed();
    qint64 maxGap = 0;
    QObject::connect(&heartbeat, &QTimer::timeout, &heartbeat, [&] {
        const auto now = clock.elapsed();
        maxGap = std::max(maxGap, now - lastTick);
        lastTick = now;
    });
    heartbeat.start(10);

    write({{"qt", QString::fromLatin1(qVersion())}});

    auto *dock = window->timelineDock();
    auto *model = dock->model();
    auto *undo = window->undoStack();
    const bool phase1 = qEnvironmentVariableIsSet("NANOTANK_TIMELINE_PHASE1");
    const bool openOnly = qEnvironmentVariableIsSet("NANOTANK_TIMELINE_OPEN_ONLY");
    const bool detachView = qEnvironmentVariableIsSet("NANOTANK_TIMELINE_DETACH_VIEW");
    const int testWidth = qEnvironmentVariableIntValue("NANOTANK_TIMELINE_WIDTH");
    const int testHeight = qEnvironmentVariableIntValue("NANOTANK_TIMELINE_HEIGHT");
    window->resize(testWidth > 0 ? testWidth : 1280, testHeight > 0 ? testHeight : 900);
    dock->show();
    require(QMetaObject::invokeMethod(dock, "load", Qt::DirectConnection, Q_ARG(bool, false)),
            "load Timeline");
    auto *view = dock->findChild<QQuickWidget *>();
    require(view != nullptr, "Timeline widget before project open");
    TimelineProbeClock layoutClock(clock);
    if (phase1)
        view->rootContext()->setContextProperty("timelineProbeClock", &layoutClock);
    if (detachView)
        view->setSource(QUrl());
    const int dwell = qEnvironmentVariableIntValue("NANOTANK_TIMELINE_DWELL");
    int checkpoint = 0;
    QElapsedTimer operationClock;
    qint64 commitTime = -1;
    QObject lifetime;
    QJsonObject modelUpdates;
    qint64 firstModelChange = -1;
    qint64 lastModelChange = -1;
    qint64 firstSceneFrame = -1;
    bool dispatched = false;
    TimelinePaintObserver paint;
    if (phase1) {
        paint.operation = &operationClock;
        view->installEventFilter(&paint);
        QObject::connect(view->quickWindow(), &QQuickWindow::afterRendering, &lifetime, [&] {
            if (operationClock.isValid() && dispatched && firstSceneFrame < 0)
                firstSceneFrame = operationClock.nsecsElapsed();
        });
        const auto update = [&](const char *key, int count) {
            if (!operationClock.isValid())
                return;
            lastModelChange = operationClock.nsecsElapsed();
            if (firstModelChange < 0)
                firstModelChange = lastModelChange;
            modelUpdates.insert(key, modelUpdates.value(key).toInt() + count);
        };
        QObject::connect(model, &QAbstractItemModel::modelReset, &lifetime, [update] {
            update("resets", 1);
        });
        QObject::connect(model, &QAbstractItemModel::layoutChanged, &lifetime, [update] {
            update("layouts", 1);
        });
        QObject::connect(model, &QAbstractItemModel::dataChanged, &lifetime,
                         [update](const QModelIndex &first, const QModelIndex &last, const QList<int> &) {
            update("data_signals", 1);
            update("data_rows", last.row() - first.row() + 1);
        });
        QObject::connect(model, &QAbstractItemModel::rowsInserted, &lifetime,
                         [update](const QModelIndex &, int first, int last) {
            update("inserted_rows", last - first + 1);
        });
        QObject::connect(model, &QAbstractItemModel::rowsRemoved, &lifetime,
                         [update](const QModelIndex &, int first, int last) {
            update("removed_rows", last - first + 1);
        });
        QObject::connect(model, &QAbstractItemModel::rowsMoved, &lifetime,
                         [update](const QModelIndex &, int first, int last, const QModelIndex &, int) {
            update("moved_rows", last - first + 1);
        });
    }
    using MltProfile = void (*)(int, uint64_t *, uint64_t *);
    const auto mltProfile = reinterpret_cast<MltProfile>(
        dlsym(RTLD_DEFAULT, "nanotank_timeline_mlt_profile"));
    const QString mltMetrics[] = {"clip_info", "clip", "xml", "xml_read"};
    uint64_t mltCalls[std::size(mltMetrics)] = {};
    uint64_t mltNanos[std::size(mltMetrics)] = {};
    bool profilingMlt = false;
    const auto stopMltProfile = [&] {
        if (profilingMlt) {
            mltProfile(0, mltCalls, mltNanos);
            profilingMlt = false;
        }
    };
    QObject::connect(undo, &QUndoStack::indexChanged, &lifetime, [&](int) {
        if (operationClock.isValid() && commitTime < 0) {
            commitTime = operationClock.nsecsElapsed();
            stopMltProfile();
            firstSceneFrame = -1;
        }
    });
    const auto measure = [&](const QString &name, const auto &operation) {
        write({{"begin", name}, {"checkpoint", checkpoint}});
        const auto layoutBefore = phase1 ? layoutCounters(view) : QVariantMap();
        lastTick = clock.elapsed();
        maxGap = 0;
        commitTime = -1;
        modelUpdates = {};
        firstModelChange = lastModelChange = -1;
        firstSceneFrame = -1;
        dispatched = false;
        ++paint.interval;
        paint.firstPaint = -1;
        paint.paintServiced = -1;
        if (mltProfile) {
            mltProfile(1, nullptr, nullptr);
            profilingMlt = true;
        }
        operationClock.start();
        operation();
        const auto dispatch = operationClock.nsecsElapsed();
        dispatched = true;
        pump(dwell);
        stopMltProfile();
        QJsonObject sample{{"operation", name},
               {"checkpoint", checkpoint},
               {"qt_pool_active", QThreadPool::globalInstance()->activeThreadCount()},
               {"dispatch_ms", dispatch / 1e6},
               {"observed_ms", operationClock.nsecsElapsed() / 1e6},
               {"gui_gap_ms", double(maxGap)}};
        if (commitTime >= 0)
            sample.insert("commit_ms", commitTime / 1e6);
        if (mltProfile) {
            for (std::size_t i = 0; i < std::size(mltMetrics); ++i) {
                sample.insert("mlt_" + mltMetrics[i] + "_calls", double(mltCalls[i]));
                sample.insert("mlt_" + mltMetrics[i] + "_ms", mltNanos[i] / 1e6);
            }
        }
        if (phase1) {
            sample.insert("model", modelUpdates);
            if (firstModelChange >= 0) {
                sample.insert("first_model_ms", firstModelChange / 1e6);
                sample.insert("last_model_ms", lastModelChange / 1e6);
            }
            if (paint.firstPaint >= 0)
                sample.insert("first_paint_ms", paint.firstPaint / 1e6);
            if (paint.paintServiced >= 0)
                sample.insert("paint_serviced_ms", paint.paintServiced / 1e6);
            if (firstSceneFrame >= 0)
                sample.insert("first_scene_frame_ms", firstSceneFrame / 1e6);
        }
        operationClock.invalidate();
        if (!layoutBefore.isEmpty()) {
            QJsonObject counts;
            const auto layoutAfter = layoutCounters(view);
            for (auto it = layoutBefore.constBegin(); it != layoutBefore.constEnd(); ++it) {
                const auto delta = layoutAfter.value(it.key()).toDouble() - it.value().toDouble();
                if (it.key() == "elapsedMs")
                    sample.insert("layout_ms", delta);
                else
                    counts.insert(it.key(), delta);
            }
            sample.insert("layout_probe", counts);
        }
        write(sample);
        trace.flush();
    };

    const auto project = work + "/fixture.mlt";
    const auto open = [&](const QString &name, const QString &path) {
        measure(name, [&] { require(window->open(path, nullptr, false), "open project"); });
    };
    const auto snapshotFile = qEnvironmentVariable("NANOTANK_TIMELINE_SNAPSHOT");
    open("open_first", snapshotFile.isEmpty() ? project : snapshotFile);
    const int expectedTracks = qEnvironmentVariableIntValue("NANOTANK_TIMELINE_TRACKS");
    const int expectedClips = qEnvironmentVariableIntValue("NANOTANK_TIMELINE_CLIPS");
    require(model->rowCount() == expectedTracks, "project track count");
    QVector<int> audioTracks;
    QVector<int> videoTracks;
    const bool realistic = qEnvironmentVariableIsSet("NANOTANK_TIMELINE_REALISTIC");
    int clips = 0;
    int transitions = 0;
    for (int track = 0; track < model->rowCount(); ++track) {
        const auto parent = model->index(track, 0);
        auto &tracks = parent.data(MultitrackModel::IsAudioRole).toBool() ? audioTracks : videoTracks;
        tracks.append(track);
        for (int row = 0; row < model->rowCount(parent); ++row) {
            const auto clip = model->index(row, 0, parent);
            if ((realistic || phase1) && clip.data(MultitrackModel::IsTransitionRole).toBool())
                ++transitions;
            else
                clips += !clip.data(MultitrackModel::IsBlankRole).toBool();
        }
    }
    require(clips == expectedClips, "project clip count");
    if (realistic)
        require(transitions == videoTracks.size(), "realistic fixture mix count");
    if (phase1) {
        require(transitions == qEnvironmentVariableIntValue("NANOTANK_TIMELINE_MIXES"),
                "Phase 1 fixture mix count");
        const auto clip = model->getClipInfo(videoTracks.last(), 0);
        require(clip && clip->producer, "Phase 1 fixture video");
        const bool proxy = qEnvironmentVariableIntValue("NANOTANK_TIMELINE_PROXY") != 0;
        require(bool(clip->producer->get_int(kIsProxyProperty)) == proxy
                    && (!proxy || QFileInfo(QString::fromUtf8(clip->resource)).fileName().startsWith("moving-540-")),
                "Phase 1 effective proxy source");
    }

    const int wait = qEnvironmentVariableIntValue("NANOTANK_TIMELINE_WAIT");
    if (wait)
        pump(wait);

    const int longCuts = qEnvironmentVariableIntValue("NANOTANK_TIMELINE_LONG");
    if (longCuts || !snapshotFile.isEmpty()) {
        require(model->rowCount() == 1, "long fixture track count");
        const auto parent = model->index(0, 0);
        const auto snapshot = [&] {
            auto record = resourceSnapshot(model);
            record.insert("checkpoint", checkpoint);
            write(record);
        };
        const auto probe = [&] {
            const int row = dock->clipIndexAtPosition(0, 150);
            const int limit = undo->undoLimit();
            const int newIndex = limit > 0 ? std::min(undo->index() + 1, limit) : undo->index() + 1;
            measure("probe_split", [&] { require(dock->split(0, row, 150), "probe split"); });
            require(undo->index() == newIndex, "probe split history");
            measure("probe_undo", [&] { undo->undo(); });
            require(undo->index() == newIndex - 1, "probe undo history");
        };
        if (!snapshotFile.isEmpty()) {
            checkpoint = expectedClips - 1;
            snapshot();
            probe();
            require(model->rowCount(parent) == expectedClips, "fresh checkpoint clip count");
        } else {
            snapshot();
            for (int cut = 1; cut <= longCuts; ++cut) {
                checkpoint = ((cut + 9) / 10) * 10;
                const int frame = cut * 295;
                const int row = dock->clipIndexAtPosition(0, frame);
                measure("continuous_split", [&] {
                    require(dock->split(0, row, frame), "continuous split");
                });
                require(model->rowCount(parent) == cut + 1, "continuous split clip count");
                if (cut % 10 == 0) {
                    snapshot();
                    if (qEnvironmentVariableIsSet("NANOTANK_TIMELINE_SAVE_CHECKPOINTS")) {
                        measure("checkpoint_save", [&] {
                            require(window->saveXML(work + QString("/checkpoint-%1.mlt").arg(cut)),
                                    "checkpoint save");
                        });
                    }
                    probe();
                    require(model->rowCount(parent) == cut + 1, "checkpoint probe clip count");
                }
            }
        }
        write({{"passed", true}});
        return;
    }

    auto *root = view->rootObject();
    auto *flickable = root ? root->findChild<QQuickItem *>("timelineTracksFlickable") : nullptr;
    require(detachView ? !root : flickable != nullptr, "timeline view state");
    if (phase1) {
        int delegates = 0;
        int visible = 0;
        if (flickable)
            countDelegates(root, flickable->mapRectToScene(flickable->boundingRect()),
                           delegates, visible);
        auto snapshot = resourceSnapshot(model);
        snapshot.insert("operation", "loaded_graph");
        snapshot.insert("delegates", delegates);
        snapshot.insert("visible_delegates", visible);
        snapshot.insert("width", window->width());
        snapshot.insert("height", window->height());
        snapshot.insert("zoom", model->scaleFactor());
        snapshot.insert("fps", MLT.profile().fps());
        snapshot.insert("graphics_api", int(view->quickWindow()->rendererInterface()->graphicsApi()));
        snapshot.insert("qt_platform", QGuiApplication::platformName());
        write(snapshot);
    }
    if (openOnly) {
        open("open_again", work + "/warm.mlt");
        require(model->rowCount() == expectedTracks && (!detachView || !view->rootObject()),
                "reopen model or view differs");
        write({{"passed", true}});
        return;
    }
    if (qEnvironmentVariableIsSet("NANOTANK_TIMELINE_AUDIO_DRAGS")) {
        audioDragProbe(window, view, flickable, audioTracks, write);
        require(undo->isClean(), "audio drag fixture dirty after undo");
        write({{"passed", true}});
        return;
    }
    const bool verify = qEnvironmentVariableIsSet("NANOTANK_TIMELINE_VERIFY");
    const auto verifyLayout = [&] {
        // A queued edit can spend the entire sampling window inside the commit.
        // Let any posted layout runs finish before checking eventual geometry.
        pump(dwell);
        require(verifyClipLayout(view->rootObject(), model) >= expectedClips,
                "timeline delegates missing");
    };
    if (verify) {
        verifyLayout();
        if (model->rowCount() >= 2 && model->rowCount(model->index(0)) >= 2
            && model->rowCount(model->index(1)) > 0) {
            const auto previous = dock->selection();
            const QList<QPoint> selection{{0, 0}, {1, 0}, {0, 1}};
            dock->setSelection(selection);
            pump(150);
            require(dock->selection() == selection, "multi-track fixture selection");
            verifyClipLayout(view->rootObject(), model, &selection);
            dock->setSelection(previous);
            pump(150);
            verifyClipLayout(view->rootObject(), model, &previous);
        }
        write(verifySnapSearch());
        if (phase1 && !audioTracks.isEmpty()) {
            const int track = audioTracks.first();
            const auto before = trackSignature(model, track);
            const auto last = model->getClipInfo(track, before.size() - 1);
            require(last && !before.isEmpty(), "ripple move fixture");
            const int history = undo->index();
            const int target = last->start + last->frame_count + 5;
            dock->setSelection({QPoint(0, track)}, track);
            measure("verify_ripple_move_to_end", [&] {
                require(dock->moveClip(track, track, 0, target, true), "ripple move to end rejected");
            });
            require(undo->index() == history + 1 && modelUpdates.value("moved_rows").toInt() > 0,
                    "ripple move did not exercise a model row move");
            verifyLayout();
            undo->undo();
            pump(dwell);
            require(undo->index() == history && trackSignature(model, track) == before,
                    "ripple move to end undo changed track");
            verifyLayout();
        }
        if (realistic)
            write(resourceSnapshot(model));
    }
    if (qEnvironmentVariableIsSet("NANOTANK_TIMELINE_VERIFY_TASK"))
        verifyLongUiTask(window, write);

    if (qEnvironmentVariableIsSet("NANOTANK_TIMELINE_VERIFY_SHARED_MOVES")) {
        require(!audioTracks.isEmpty(), "shared-parent fixture needs an audio track");
        const int track = audioTracks.first();
        const auto first = model->getClipInfo(track, 0);
        const auto second = model->getClipInfo(track, 2);
        require(first && first->producer && second && second->producer
                    && first->producer->get_producer() == second->producer->get_producer(),
                "audio cuts must share a parent");
        const auto before = trackSignature(model, track);
        const auto history = undo->index();
        for (const int start : {first->start, second->start}) {
            const int row = dock->clipIndexAtPosition(track, start);
            const auto source = model->getClipInfo(track, row);
            dock->setSelection({QPoint(row, track)}, track);
            require(dock->moveClip(track, track, row, start + 2, false), "audio move rejected");
            pump(dwell);
            const auto moved = model->getClipInfo(track, dock->clipIndexAtPosition(track, start + 2));
            require(moved && moved->start == start + 2 && moved->frame_in == source->frame_in
                        && moved->frame_out == source->frame_out,
                    "wrong cut or frame after moving shared-parent audio");
        }
        require(undo->index() == history + 2, "moves of different cuts merged in history");
        const auto after = trackSignature(model, track);
        undo->undo();
        undo->undo();
        require(trackSignature(model, track) == before, "shared-parent audio undo changed track state");
        undo->redo();
        undo->redo();
        require(trackSignature(model, track) == after, "shared-parent audio redo changed track state");
        undo->undo();
        undo->undo();
        pump(dwell);
        write({{"operation", "shared_parent_audio"},
               {"track", track},
               {"frames", QJsonArray{first->start + 2, second->start + 2}}});
    }

    if (qEnvironmentVariableIsSet("NANOTANK_TIMELINE_VERIFY_CROSS_TRACK")) {
        const auto scale = model->scaleFactor();
        model->setScaleFactor(2.0);
        pump(0);
        auto *engine = view->engine();
        auto snap = engine->evaluate(QStringLiteral(R"JS(
            (function(root, from, to, target, duration) {
                const track = root.trackAt(to);
                const scale = track.timeScale;
                const clip = {
                    x: (target + 2) * scale,
                    width: duration * scale,
                    originalTrackIndex: from,
                    DelegateModel: {itemsIndex: 0}
                };
                track.snapClip(clip);
                return Math.round(clip.x / scale);
            })
        )JS"));
        for (const auto &tracks : {audioTracks, videoTracks}) {
            require(tracks.size() >= 2, "cross-track fixture needs two tracks of each type");
            const int from = tracks[0];
            const int to = tracks[1];
            // Align the moved clip's end with a destination gap's right edge.
            const auto source = model->getClipInfo(from, 0);
            const auto destination = model->index(to, 0);
            const int gapRow = model->rowCount(destination) - 2;
            const auto gap = model->getClipInfo(to, gapRow);
            require(source && gap && gap->cut->is_blank()
                        && gap->frame_count >= source->frame_count,
                    "cross-track fixture needs a destination gap");
            const int target = gap->start + gap->frame_count - source->frame_count;
            const auto snapped = snap.call({engine->newQObject(view->rootObject()), from, to,
                                            target, source->frame_count});
            require(!snapped.isError() && snapped.toInt() == target,
                    "cross-track snap selected unexpected frame");
            const auto fromBefore = trackSignature(model, from);
            const auto toBefore = trackSignature(model, to);
            const auto history = undo->index();
            dock->setSelection({QPoint(0, from)}, from);
            require(dock->moveClip(from, to, 0, snapped.toInt(), false), "cross-track move rejected");
            // A selection update can arrive before the queued drop reaches the undo stack.
            dock->setSelection({QPoint(0, to)}, to);
            pump(dwell);
            require(undo->index() == history + 1, "cross-track move did not commit");
            const auto checkDestination = [&] {
                const auto moved = model->getClipInfo(to, dock->clipIndexAtPosition(to, target));
                require(moved && !moved->cut->is_blank() && moved->start == target
                            && moved->frame_in == source->frame_in && moved->frame_out == source->frame_out,
                        "cross-track move changed position or source range");
            };
            const auto checkUndo = [&] {
                require(undo->index() == history && trackSignature(model, from) == fromBefore
                            && trackSignature(model, to) == toBefore,
                        "cross-track undo changed track state");
            };
            checkDestination();
            undo->undo();
            checkUndo();
            undo->redo();
            checkDestination();
            undo->undo();
            checkUndo();
            pump(dwell);
            verifyLayout();
            write({{"operation", "cross_track"}, {"from", from}, {"to", to}, {"frame", target}});
        }
        model->setScaleFactor(scale);
    }

    QRandomGenerator random(qEnvironmentVariableIntValue("NANOTANK_TIMELINE_SEED"));
    const int repeats = qEnvironmentVariableIntValue("NANOTANK_TIMELINE_REPEATS");
    const int stress = qEnvironmentVariableIntValue("NANOTANK_TIMELINE_STRESS");
    const QStringList edits{"split", "move_video", "move_audio", "trim", "lift", "ripple_delete"};
    const auto edit = [&](const QString &kind, bool exerciseHistory) {
        const int track = kind == "move_audio" ? audioTracks.at(random.bounded(audioTracks.size()))
                                               : videoTracks.at(random.bounded(videoTracks.size()));
        const auto parent = model->index(track, 0);
        QVector<int> candidates;
        for (int row = 0; row < model->rowCount(parent); ++row) {
            const auto clip = model->index(row, 0, parent);
            if (clip.data(MultitrackModel::IsBlankRole).toBool())
                continue;
            // Keep the measured operations on regular clips with room for a
            // controlled move. The loaded graph still contains the mixes.
            if ((realistic || transitions) && row < 3 && videoTracks.contains(track))
                continue;
            candidates.append(row);
        }
        require(!candidates.isEmpty(), "fixture is missing a regular clip");
        const int row = candidates.at(random.bounded(candidates.size()));
        const auto clip = model->index(row, 0, parent);
        const int start = clip.data(MultitrackModel::StartRole).toInt();
        const int duration = clip.data(MultitrackModel::DurationRole).toInt();
        const int frameIn = clip.data(MultitrackModel::InPointRole).toInt();
        const int frameOut = clip.data(MultitrackModel::OutPointRole).toInt();
        const int history = undo->index();
        const int target = start + duration + 2;
        const bool moving = kind.startsWith("move_");
        const bool verifyUndo = verify;
        const auto before = verifyUndo ? trackSignature(model, track) : QVariantList();
        write({{"target", kind}, {"track", track}, {"row", row}, {"start", start}, {"frame", target}});
        measure(kind, [&] {
            if (kind == "split") {
                require(dock->split(track, row, start + duration / 2), "split rejected");
            } else if (moving) {
                dock->setSelection({QPoint(row, track)}, track);
                require(dock->moveClip(track, track, row, target, false), "move rejected");
            } else if (kind == "trim") {
                dock->trimClipOut(track, row, 2, false, false);
                dock->commitTrimCommand();
            } else if (kind == "lift") {
                dock->lift(track, row);
            } else {
                dock->remove(track, row);
            }
        });
        require(undo->index() == history + 1, "edit did not commit exactly one undo command");
        if (verify)
            verifyLayout();
        if (moving) {
            const int moved = dock->clipIndexAtPosition(track, target);
            const auto result = model->index(moved, 0, parent);
            require(result.isValid() && !result.data(MultitrackModel::IsBlankRole).toBool()
                        && result.data(MultitrackModel::StartRole).toInt() == target
                        && result.data(MultitrackModel::InPointRole).toInt() == frameIn
                        && result.data(MultitrackModel::OutPointRole).toInt() == frameOut,
                    "move changed the requested position or source range");
        }
        measure("undo", [&] { undo->undo(); });
        require(undo->index() == history, "undo failed");
        if (verifyUndo) {
            const auto after = trackSignature(model, track);
            if (after != before)
                write({{"undo_before", QJsonArray::fromVariantList(before)},
                       {"undo_after", QJsonArray::fromVariantList(after)}});
            require(after == before, "undo changed track state");
        }
        if (exerciseHistory) {
            measure("redo", [&] { undo->redo(); });
            require(undo->index() == history + 1, "redo failed");
            if (verify)
                verifyLayout();
            undo->undo();
            pump(dwell);
            if (verifyUndo)
                require(trackSignature(model, track) == before, "redo/undo changed track state");
        }
        if (verify)
            verifyLayout();
        if (moving) {
            const int restored = dock->clipIndexAtPosition(track, start);
            const auto result = model->index(restored, 0, parent);
            write({{"restore", kind}, {"row", restored},
               {"start", result.data(MultitrackModel::StartRole).toInt()},
               {"blank", result.data(MultitrackModel::IsBlankRole).toBool()}});
            require(result.isValid() && !result.data(MultitrackModel::IsBlankRole).toBool()
                        && result.data(MultitrackModel::StartRole).toInt() == start,
                    "move undo restored unexpected frame");
        }
    };
    const auto waitForFrame = [&](const QString &name, int target, const auto &action) {
        auto *video = qobject_cast<Mlt::VideoWidget *>(MLT.videoWidget());
        require(video != nullptr, "preview widget");
        QEventLoop frameLoop;
        QElapsedTimer presentation;
        qint64 presentationTime = -1;
        const auto connection = QObject::connect(
            video, &Mlt::VideoWidget::frameDisplayed, &frameLoop, [&](const SharedFrame &frame) {
                if (presentationTime < 0 && frame.is_valid() && frame.get_position() == target) {
                    presentationTime = presentation.nsecsElapsed();
                    frameLoop.quit();
                }
            });
        presentation.start();
        measure(name, action);
        if (presentationTime < 0) {
            QTimer::singleShot(5000, &frameLoop, &QEventLoop::quit);
            frameLoop.exec();
        }
        QObject::disconnect(connection);
        require(presentationTime >= 0 && MLT.isPaused(), "paused preview did not display target");
        write({{"operation", name + "_frame"}, {"frame", target},
               {"presentation_ms", presentationTime / 1e6}});
    };
    const auto playback = [&] {
        auto *video = qobject_cast<Mlt::VideoWidget *>(MLT.videoWidget());
        require(video && MLT.consumer(), "playback consumer");
        QElapsedTimer elapsed;
        int first = -1, last = -1, frames = 0, skipped = 0;
        double startMs = -1;
        QObject lifetime;
        QObject::connect(video, &Mlt::VideoWidget::frameDisplayed, &lifetime,
                         [&](const SharedFrame &frame) {
            if (!frame.is_valid() || frame.get_position() <= last || MLT.isPaused())
                return;
            const int position = frame.get_position();
            if (first < 0) {
                first = position;
                startMs = elapsed.nsecsElapsed() / 1e6;
            } else {
                skipped += position - last - 1;
            }
            last = position;
            ++frames;
        });
        const int dropped = MLT.consumer()->get_int("drop_count");
        elapsed.start();
        measure("play", [&] { window->player()->play(); });
        pump(1500);
        const double seconds = elapsed.nsecsElapsed() / 1e9;
        const int consumerDrops = std::max(0, MLT.consumer()->get_int("drop_count") - dropped);
        measure("pause", [&] { window->player()->pause(); });
        require(MLT.isPaused() && frames > 0, "play or pause did not complete");
        write({{"operation", "playback"}, {"duration_s", seconds}, {"first_frame_ms", startMs},
               {"displayed_frames", frames}, {"displayed_fps", frames / seconds},
               {"missing_positions", skipped}, {"consumer_drops", consumerDrops},
               {"first_position", first}, {"last_position", last}});
    };
    const auto filters = [&] {
        const int track = audioTracks.first();
        dock->setSelection({QPoint(0, track)}, track);
        auto clip = model->getClipInfo(track, 0);
        require(clip && clip->producer, "filter source");
        auto *controller = window->filterController();
        controller->setProducer(clip->producer);
        auto *attached = controller->attachedModel();
        auto *metadata = controller->metadata("audioGain");
        require(metadata, "audio gain metadata");
        const int baseline = attached->rowCount();
        int row = -1;
        measure("filter_add", [&] { row = attached->add(metadata); });
        require(row >= 0 && attached->rowCount() == baseline + 1, "filter add");
        measure("filter_remove", [&] { attached->remove(row); });
        require(attached->rowCount() == baseline, "filter remove");
        undo->undo();
        undo->undo();
        pump(dwell);
        require(attached->rowCount() == baseline && undo->isClean(), "filter history restoration");
    };
    const bool editReference = qEnvironmentVariableIsSet("NANOTANK_TIMELINE_EDIT_REFERENCE");
    if (editReference)
        require(MLT.isPaused(), "paused edit benchmark");
    for (int repetition = 0; repetition < repeats; ++repetition) {
        for (const auto &kind : edits)
            edit(kind, true);
        measure("zoom_in", [&] { dock->zoomIn(); });
        measure("zoom_out", [&] { dock->zoomOut(); });
        for (const auto axis : {"X", "Y"}) {
            const auto sizeProperty = QByteArray("content") + (axis[0] == 'X' ? "Width" : "Height");
            const auto viewport = axis[0] == 'X' ? flickable->width() : flickable->height();
            const auto range = flickable->property(sizeProperty).toDouble() - viewport;
            if (range > 1) {
                const auto offsetProperty = QByteArray("content") + axis;
                measure(QString("scroll_") + axis, [&] {
                    const double offset = flickable->property(offsetProperty).toDouble();
                    require(flickable->setProperty(offsetProperty, offset > 1 ? 0 : range / 2),
                            "scroll property");
                });
            }
        }
        const int target = 5 + repetition % 8;
        if (editReference) {
            continue;
        } else if (phase1) {
            waitForFrame("seek", target, [&] { dock->setPosition(target); });
            waitForFrame("frame_next", target + 1, [&] { window->player()->nextFrame(); });
            waitForFrame("frame_previous", target, [&] { window->player()->previousFrame(); });
            playback();
            filters();
        } else if (realistic) {
            auto *video = qobject_cast<Mlt::VideoWidget *>(MLT.videoWidget());
            require(video && MLT.isPaused(), "paused preview");
            QEventLoop frameLoop;
            QElapsedTimer presentation;
            qint64 presentationTime = -1;
            const auto frameConnection = QObject::connect(
                video, &Mlt::VideoWidget::frameDisplayed, &frameLoop, [&](const SharedFrame &frame) {
                    if (presentationTime < 0 && frame.is_valid() && frame.get_position() == target) {
                        presentationTime = presentation.nsecsElapsed();
                        frameLoop.quit();
                    }
                });
            measure("seek", [&] {
                presentation.start();
                dock->setPosition(target);
            });
            measure("preview_wait", [&] {
                if (presentationTime < 0) {
                    QTimer::singleShot(5000, &frameLoop, &QEventLoop::quit);
                    frameLoop.exec();
                }
            });
            QObject::disconnect(frameConnection);
            require(presentationTime >= 0 && MLT.isPaused(),
                    "displayed frame differs from paused seek target");
            write({{"operation", "seek_to_frame"}, {"frame", target},
                   {"observed_ms", presentationTime / 1e6}});
        } else {
            measure("seek", [&] { dock->setPosition(target); });
            measure("play", [&] { MLT.play(); });
            measure("pause", [&] { MLT.pause(); });
        }
        measure("save", [&] { require(window->saveXML(work + "/saved.mlt"), "save XML"); });
    }
    const auto editMemory = [&](int cycle) {
        auto snapshot = resourceSnapshot(model);
        snapshot.insert("operation", "edit_memory");
        snapshot.insert("cycle", cycle);
        write(snapshot);
    };
    for (int index = 0; index < stress; ++index) {
        if (phase1 && index % 25 == 0)
            editMemory(index);
        edit(edits.at(random.bounded(edits.size())), index % 3 == 0);
    }
    if (phase1 && stress > 0) {
        pump(500);
        editMemory(stress);
    }

    require(undo->isClean(), "fixture dirty after undo");
    window->setWindowModified(false);
    open("open_again", work + "/warm.mlt");
    require(model->rowCount() == expectedTracks, "reopen track count");
#ifdef SHOTCUT_OWN_EXTENSIONS
    if (verify && phase1) {
        const int track = videoTracks.first();
        const int row = dock->clipIndexAtPosition(track, transitions || realistic ? 26 : 0);
        const auto clip = model->getClipInfo(track, row);
        require(clip && clip->cut && !clip->cut->is_blank(), "saved fixture clip");
        const int first = clip->start;
        const int splitFrame = first + clip->frame_count / 2;
        dock->setSelection({QPoint(row, track)}, track);

        auto *markers = dock->markersModel();
        Markers::Marker chapter;
        chapter.text = QStringLiteral("Chapter");
        chapter.color = Qt::blue;
        chapter.start = splitFrame + 1;
        chapter.end = chapter.start;
        chapter.chapter = true;
        chapter.clipBound = true;
        markers->append(chapter);
        Markers::Marker marker;
        marker.text = QStringLiteral("Timeline marker");
        marker.color = Qt::red;
        marker.start = 2;
        marker.end = 6;
        markers->append(marker);
        require(dock->split(track, row, splitFrame), "save round-trip split");
        pump(dwell);
        const auto left = model->getClipInfo(track, row);
        const auto right = model->getClipInfo(track, row + 1);
        require(left && right && left->start == first && right->start == splitFrame
                    && left->frame_in == clip->frame_in && left->frame_out + 1 == right->frame_in
                    && right->frame_out == clip->frame_out && left->producer->get_producer()
                           != right->producer->get_producer(),
                "split clip identity or range");
        verifyLayout();
        const auto markerState = [markers] {
            QVariantList state;
            for (const auto &entry : markers->getMarkers()) {
                state.append(QVariant::fromValue(QVariantList{entry.text, entry.start, entry.end,
                    entry.color, entry.chapter, entry.clipBound, entry.active, entry.clipId,
                    entry.sourceStart, entry.sourceEnd}));
            }
            return state;
        };
        const auto modelState = [model] {
            QVariantList state;
            for (int i = 0; i < model->rowCount(); ++i)
                state.append(QVariant::fromValue(trackSignature(model, i)));
            return state;
        };
        const auto beforeMarkers = markerState();
        const auto beforeTracks = modelState();
        const auto anchoredMarkers = markers->getMarkers();
        require(anchoredMarkers.size() == 2
                    && std::any_of(anchoredMarkers.begin(), anchoredMarkers.end(), [](const auto &entry) {
            return entry.chapter && entry.clipBound && entry.active && !entry.clipId.isEmpty();
        }), "save round-trip chapter anchor");
        const auto saved = work + "/verified-save.mlt";
        require(window->saveXML(saved), "save verified edit");
        window->setWindowModified(false);
        open("open_verified_save", saved);
        const auto afterTracks = modelState();
        const auto afterMarkers = markerState();
        require(afterTracks.size() == beforeTracks.size(), "edited track count changed on reopen");
        for (int i = 0; i < beforeTracks.size(); ++i) {
            const auto before = beforeTracks[i].toList();
            const auto after = afterTracks[i].toList();
            if (before == after)
                continue;
            write({{"track", i}, {"before_rows", before.size()}, {"after_rows", after.size()}});
            for (int row = 0; row < qMin(before.size(), after.size()); ++row) {
                if (before[row] != after[row]) {
                    write({{"row", row}, {"before", QJsonValue::fromVariant(before[row])},
                           {"after", QJsonValue::fromVariant(after[row])}});
                    break;
                }
            }
            require(false, "edited track changed on reopen");
        }
        if (afterMarkers != beforeMarkers) {
            write({{"before_markers", QJsonArray::fromVariantList(beforeMarkers)},
                   {"after_markers", QJsonArray::fromVariantList(afterMarkers)}});
            require(false, "markers changed on reopen");
        }
        verifyLayout();
        write({{"operation", "verify_save_reopen"}, {"markers", beforeMarkers.size()},
               {"tracks", expectedTracks}});
    }
#endif
    write({{"passed", true}});
}
}

void timelineDiagnostics(MainWindow *window)
{
    QTimer::singleShot(0, window, [window] {
        const auto work = qEnvironmentVariable("NANOTANK_TIMELINE_DIAGNOSTICS");
        QFile trace(work + "/events.jsonl");
        if (!trace.open(QIODevice::WriteOnly)) {
            QCoreApplication::exit(2);
            return;
        }
        QTextStream output(&trace);
        try {
            run(window, output, trace, work);
            window->setWindowModified(false);
            if (!window->close())
                QCoreApplication::exit(3);
        } catch (const std::exception &error) {
            output << QJsonDocument(QJsonObject{{"error", error.what()}}).toJson(QJsonDocument::Compact)
                   << Qt::endl;
            QCoreApplication::exit(1);
        }
    });
}

#include "timeline_diagnostics.moc"
