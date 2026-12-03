// Copyright (C) 2026 NanoTank.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "docks/timelinedock.h"
#include "mainwindow.h"
#include "mltcontroller.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickItem>
#include <QQuickWidget>
#include <QRandomGenerator>
#include <QSet>
#include <QTextStream>
#include <QThreadPool>
#include <QTimer>
#include <QUndoStack>
#include <algorithm>
#include <cstdint>
#include <dlfcn.h>
#include <stdexcept>
#include <unistd.h>

namespace {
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
    window->resize(1280, 900);
    dock->show();
    require(QMetaObject::invokeMethod(dock, "load", Qt::DirectConnection, Q_ARG(bool, false)),
            "load Timeline");
    const int dwell = qEnvironmentVariableIntValue("NANOTANK_TIMELINE_DWELL");
    int checkpoint = 0;
    QElapsedTimer operationClock;
    qint64 commitTime = -1;
    QObject lifetime;
    QObject::connect(undo, &QUndoStack::indexChanged, &lifetime, [&](int) {
        if (operationClock.isValid() && commitTime < 0)
            commitTime = operationClock.nsecsElapsed();
    });
    const auto measure = [&](const QString &name, const auto &operation) {
        write({{"begin", name}, {"checkpoint", checkpoint}});
        lastTick = clock.elapsed();
        maxGap = 0;
        commitTime = -1;
        operationClock.start();
        operation();
        const auto dispatch = operationClock.nsecsElapsed();
        pump(dwell);
        QJsonObject sample{{"operation", name},
               {"checkpoint", checkpoint},
               {"qt_pool_active", QThreadPool::globalInstance()->activeThreadCount()},
               {"dispatch_ms", dispatch / 1e6},
               {"observed_ms", operationClock.nsecsElapsed() / 1e6},
               {"gui_gap_ms", double(maxGap)}};
        if (commitTime >= 0)
            sample.insert("commit_ms", commitTime / 1e6);
        operationClock.invalidate();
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
    int clips = 0;
    for (int track = 0; track < model->rowCount(); ++track) {
        const auto parent = model->index(track, 0);
        auto &tracks = parent.data(MultitrackModel::IsAudioRole).toBool() ? audioTracks : videoTracks;
        tracks.append(track);
        for (int row = 0; row < model->rowCount(parent); ++row)
            clips += !model->index(row, 0, parent).data(MultitrackModel::IsBlankRole).toBool();
    }
    require(clips == expectedClips, "project clip count");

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

    auto *view = dock->findChild<QQuickWidget *>();
    require(view && view->rootObject(), "timeline QML");
    auto *flickable = view->rootObject()->findChild<QQuickItem *>("timelineTracksFlickable");
    require(flickable, "timeline scroll view");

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
            if (!model->index(row, 0, parent).data(MultitrackModel::IsBlankRole).toBool())
                candidates.append(row);
        }
        const int row = candidates.at(random.bounded(candidates.size()));
        const auto clip = model->index(row, 0, parent);
        const int start = clip.data(MultitrackModel::StartRole).toInt();
        const int duration = clip.data(MultitrackModel::DurationRole).toInt();
        const int history = undo->index();
        const int target = start + duration + 2;
        write({{"target", kind}, {"track", track}, {"row", row}, {"start", start}, {"frame", target}});
        measure(kind, [&] {
            if (kind == "split") {
                require(dock->split(track, row, start + duration / 2), "split rejected");
            } else if (kind.startsWith("move_")) {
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
        if (kind.startsWith("move_")) {
            const int moved = dock->clipIndexAtPosition(track, target);
            const auto result = model->index(moved, 0, parent);
            require(result.isValid() && !result.data(MultitrackModel::IsBlankRole).toBool()
                        && result.data(MultitrackModel::StartRole).toInt() == target,
                    "clip moved to unexpected frame");
        }
        measure("undo", [&] { undo->undo(); });
        require(undo->index() == history, "undo failed");
        if (exerciseHistory) {
            measure("redo", [&] { undo->redo(); });
            require(undo->index() == history + 1, "redo failed");
            undo->undo();
            pump(dwell);
        }
        if (kind.startsWith("move_")) {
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
        measure("seek", [&] { dock->setPosition(5 + repetition % 8); });
        measure("play", [&] { MLT.play(); });
        measure("pause", [&] { MLT.pause(); });
        measure("save", [&] { require(window->saveXML(work + "/saved.mlt"), "save XML"); });
    }
    for (int index = 0; index < stress; ++index)
        edit(edits.at(random.bounded(edits.size())), index % 3 == 0);

    require(undo->isClean(), "fixture dirty after undo");
    window->setWindowModified(false);
    open("open_again", work + "/warm.mlt");
    require(model->rowCount() == expectedTracks, "reopen track count");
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
