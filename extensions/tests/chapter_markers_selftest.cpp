// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 NanoTank.
#include "commands/timelinecommands.h"
#include "controllers/filtercontroller.h"
#include "docks/encodedock.h"
#include "docks/timelinedock.h"
#include "jobqueue.h"
#include "jobs/encodejob.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "qmltypes/qmlfilter.h"
#include <MltChain.h>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <QUndoStack>
#include <stdexcept>

namespace {
void require(bool ok, const char *message)
{
    if (!ok)
        throw std::runtime_error(message);
}

void waitForUi()
{
    QEventLoop loop;
    QTimer::singleShot(150, &loop, &QEventLoop::quit);
    loop.exec();
}
}

void chapterMarkersSelfTest(MainWindow *window)
{
    QTimer::singleShot(500, window, [window] {
        try {
            const auto work = qEnvironmentVariable("NANOTANK_INTEGRATION_WORK");
            const auto source = work + "/source.mkv";
            const auto project = work + "/chapters.mlt";
            auto dock = window->timelineDock();
            auto model = dock->model();
            auto markers = dock->markersModel();
            auto stack = window->undoStack();
            dock->show();
            require(QMetaObject::invokeMethod(dock, "load", Qt::DirectConnection, Q_ARG(bool, false)),
                    "load Timeline");
            model->createIfNeeded();
            int track = model->bottomVideoTrackIndex();
            Mlt::Chain clip(MLT.profile(), "avformat", qUtf8Printable(source));
            require(clip.is_valid(), "source clip");
            clip.set_in_and_out(10, 59);
            require(model->appendClip(track, clip, false) == 0, "append video");

            const auto add = [&](const QString &name, int start, int end, bool chapter, bool bound) {
                const int row = markers->getMarkers().size();
                markers->append({name, start, end, Qt::red});
                auto marker = markers->getMarker(row);
                require(marker.clipBound, "new marker defaults to clip binding");
                marker.chapter = chapter;
                marker.clipBound = bound;
                markers->update(row, marker);
            };
            const auto point = [&](int row, int frame, bool active = true) {
                const auto marker = markers->getMarker(row);
                require(marker.start == frame && marker.active == active, "marker position/activity");
            };
            add("Work", 3, 3, false, false);
            add("Start point", 6, 6, true, true);
            add(QStringLiteral("Übergrößé 東京 #;=\\%1"), 24, 24, true, true);
            add(QStringLiteral("Ω Duplicate"), 24, 24, true, false);
            add("Last", 42, 42, true, false);
            add("Range", 8, 35, false, true);
            add("Skipped source frame", 7, 7, false, true);
            require(!markers->getMarker(0).clipBound, "absolute marker");
            stack->undo();
            stack->redo();

            auto move = new Timeline::MoveClipCommand(*dock, 0, 5, false);
            move->addClip(track, 0);
            stack->push(move);
            point(0, 3);
            point(1, 11);
            require(markers->getMarker(5).end == 40, "range end follows clip move");
            stack->undo();
            point(1, 6);
            stack->redo();
            point(1, 11);
            stack->undo();

            stack->push(new Timeline::TrimClipInCommand(*model, *markers, track, 0, 9, true));
            require(!markers->getMarker(1).active && !markers->getMarker(5).active, "ripple trim deactivates both kinds");
            stack->undo();
            point(1, 6);
            require(markers->getMarker(5).end == 35, "untrim restores full range");

            stack->push(new Timeline::SplitCommand(*model, {track}, {0}, 19));
            point(1, 6);
            point(2, 24);
            require(markers->getMarker(5).active && markers->getMarker(5).end == 35, "range spans split");
            stack->undo();
            stack->redo();
            point(2, 24);
            stack->undo();

            dock->setSelection({QPoint(0, track)});
            dock->copy(track, 0);
            stack->push(new Timeline::AppendCommand(*model, track, QApplication::clipboard()->text()));
            require(markers->getMarkers().size() == 7, "copy leaves project markers with original");
            point(1, 6);
            stack->undo();
            require(model->addVideoTrack() >= 0, "additional track");
            track = model->bottomVideoTrackIndex();
            auto cross = new Timeline::MoveClipCommand(*dock, -1, 0, false);
            cross->addClip(track, 0);
            stack->push(cross);
            point(1, 6);
            stack->undo();

            Mlt::Producer warp(MLT.profile(), "timewarp", qUtf8Printable(QStringLiteral("2:") + source));
            warp.set_in_and_out(5, 29);
            require(dock->applyClipDurationReplacement(track, 0, warp, "Test speed"), "apply constant speed");
            point(1, 3);
            require(!markers->getMarker(6).active, "speed skips odd source frame");
            stack->undo();
            point(6, 7);
            stack->redo();
            point(1, 3);
            stack->undo();

            dock->setSelection({QPoint(0, track)});
            auto controller = window->filterController();
            waitForUi();
            const auto metadata = controller->metadata("speedForward");
            require(metadata && controller->attachedModel()->add(metadata) == 0, "add numeric speed link");
            waitForUi();
            controller->setCurrentFilter(0);
            auto numeric = controller->currentFilter();
            require(numeric && numeric->applySourceSpeedRamp(1, 2, 2, 2, 1).isEmpty(), "numeric speed ramp");
            require(markers->getMarker(1).clipBound, "numeric ramp retains identity");
            stack->undo();
            point(1, 6);

            // Save an unbound range to select in the export dock and a missing
            // clip anchor as a disabled chapter candidate.
            auto range = markers->getMarker(5);
            range.clipBound = false;
            markers->update(5, range);
            auto disabled = markers->getMarker(6);
            disabled.clipId = QStringLiteral("00000000-0000-0000-0000-000000000001");
            disabled.chapter = true;
            disabled.active = false;
            markers->doUpdate(6, disabled);
            auto subtitles = dock->subtitlesModel();
            SubtitlesModel::SubtitleTrack english{"English", "eng"};
            SubtitlesModel::SubtitleTrack spanish{"Spanish", "spa"};
            QList<Subtitles::SubtitleItem> englishCues{{400, 900, "Subtitle test"}};
            QList<Subtitles::SubtitleItem> spanishCues{{500, 950, "Prueba de subtítulos"}};
            subtitles->importSubtitlesToNewTrack(english, englishCues);
            subtitles->importSubtitlesToNewTrack(spanish, spanishCues);
            require(window->saveXML(project), "save chapter markers");
            window->setWindowModified(false);
            require(window->open(project, nullptr, false, true), "round-trip project");
            waitForUi();
            point(1, 6);
            require(markers->getMarker(2).chapter && !markers->getMarker(6).active,
                    "chapter and inactive binding round-trip");

            auto encode = window->findChild<EncodeDock *>();
            require(encode, "export dock");
            encode->show();
            auto format = encode->findChild<QComboBox *>("formatCombo");
            auto from = encode->findChild<QComboBox *>("fromCombo");
            auto video = encode->findChild<QComboBox *>("videoCodecCombo");
            auto audio = encode->findChild<QComboBox *>("audioCodecCombo");
            auto embed = encode->findChild<QCheckBox *>("embedChaptersCheckBox");
            auto button = encode->findChild<QPushButton *>("encodeButton");
            auto title = encode->findChild<QLineEdit *>("metaTitleLineEdit");
            require(format && from && video && audio && embed && button && title, "export controls");
            title->setText("Preserved metadata");
            format->setCurrentIndex(format->findData("avi"));
            require(!embed->isEnabled() && !embed->toolTip().isEmpty(), "unsupported container");

            const auto run = [&](const QString &file, const char *container, const char *vcodec,
                                 const char *acodec, const char *selection) {
                format->setCurrentIndex(format->findData(container));
                video->setCurrentIndex(video->findData(vcodec));
                audio->setCurrentIndex(audio->findData(acodec));
                require(from->findData(selection) >= 0, "source choice exists");
                from->setCurrentIndex(from->findData(selection));
                const bool noMarkers = file == "no-markers.mkv";
                require(embed->isEnabled() != noMarkers && embed->isChecked() != noMarkers,
                        "chapter export follows active markers");

                const auto target = work + '/' + file;
                bool successful = false;
                QEventLoop loop;
                const auto added = QObject::connect(&JOBS, &JobQueue::jobAdded, &loop, [&] {
                    auto job = JOBS.jobFromIndex(JOBS.index(JOBS.rowCount() - 1, 0));
                    if (job && job->objectName() == target) {
                        QObject::connect(job, &AbstractJob::finished, &loop,
                                         [&](AbstractJob *result, bool ok, const QString &) {
                            successful = ok;
                            QFile log(target + ".log");
                            if (log.open(QIODevice::WriteOnly))
                                log.write(result->log().toUtf8());
                            loop.quit();
                        });
                    }
                });
                QTimer::singleShot(0, &loop, [&] {
                    auto dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
                    if (dialog) {
                        dialog->selectFile(target);
                        QMetaObject::invokeMethod(dialog, "accept");
                    }
                });
                button->click();
                QTimer::singleShot(30000, &loop, &QEventLoop::quit);
                loop.exec();
                QObject::disconnect(added);
                require(successful, "export with chapter embedding completed");
            };

            run("full.mkv", "matroska", "ffv1", "pcm_s16le", "timeline");
            run("partial.mp4", "mp4", "libx264", "aac", "marker:5");
            run("full.mov", "mov", "mpeg4", "pcm_s16le", "timeline");
            // This independent job renders a valid file and deliberately asks
            // FFmpeg for an invalid muxer to exercise failure after rendering.
            const auto failurePath = work + "/failed-remux.mkv";
            auto job = new EncodeJob(failurePath,
                QStringLiteral("<mlt><profile width=\"64\" height=\"36\" frame_rate_num=\"25\" frame_rate_den=\"1\" progressive=\"1\" sample_aspect_num=\"1\" sample_aspect_den=\"1\" display_aspect_num=\"16\" display_aspect_den=\"9\" colorspace=\"709\"/>"
                               "<consumer mlt_service=\"avformat\" target=\"%1\" f=\"matroska\" vcodec=\"ffv1\" an=\"1\" real_time=\"-1\"/>"
                               "<producer out=\"5\"><property name=\"mlt_service\">color</property>"
                               "<property name=\"resource\">red</property></producer></mlt>").arg(failurePath),
                25, 1, Settings.jobPriority());
            job->setChapters("invalid_muxer", ";FFMETADATA1\n[CHAPTER]\nTIMEBASE=1/1000\nSTART=0\nEND=240\ntitle=Failure\n");
            QEventLoop failure;
            bool rejected = false;
            QObject::connect(job, &AbstractJob::finished, &failure, [&](AbstractJob *result, bool ok, const QString &) {
                rejected = !ok && result->log().contains("Chapter embedding failed");
                failure.quit();
            });
            JOBS.add(job);
            QTimer::singleShot(30000, &failure, &QEventLoop::quit);
            failure.exec();
            require(rejected && QFile::exists(failurePath), "failure leaves readable original and fails job");

            markers->clear();
            run("no-markers.mkv", "matroska", "ffv1", "pcm_s16le", "timeline");
            QFile passed(work + "/passed");
            require(passed.open(QIODevice::WriteOnly) && passed.write("passed\n") == 7, "pass marker");
            passed.close();
            stack->setClean();
            window->setWindowModified(false);
            window->close();
        } catch (const std::exception &error) {
            qCritical("Chapter markers selftest: %s", error.what());
            QCoreApplication::exit(1);
        }
    });
}
