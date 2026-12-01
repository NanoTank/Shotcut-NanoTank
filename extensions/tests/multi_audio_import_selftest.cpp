// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 NanoTank.
#include "commands/timelinecommands.h"
#include "docks/encodedock.h"
#include "docks/timelinedock.h"
#include "jobqueue.h"
#include "jobs/encodejob.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "multiaudio.h"
#include "shotcut_mlt_properties.h"

#include <MltChain.h>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QEventLoop>
#include <QFileDialog>
#include <QPushButton>
#include <QTimer>
#include <QUndoStack>

#include <stdexcept>

namespace {
void require(bool condition, const char *message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void waitForUi()
{
    QEventLoop loop;
    QTimer::singleShot(160, &loop, &QEventLoop::quit);
    loop.exec();
}
}

void multiAudioImportSelfTest(MainWindow *window)
{
    QTimer::singleShot(500, window, [window] {
        try {
            const auto work = qEnvironmentVariable("NANOTANK_INTEGRATION_WORK");
            auto dock = window->timelineDock();
            auto model = dock->model();
            auto stack = window->undoStack();
            dock->show();
            require(QMetaObject::invokeMethod(dock, "load", Qt::DirectConnection, Q_ARG(bool, false)),
                    "load timeline");
            MLT.profile().set_width(160);
            MLT.profile().set_height(90);
            const int frames = qRound(2 * MLT.profile().fps());

            const auto import = [&](const QString &filename, int expected, int mode, int position,
                                    QList<int> selected = {}, bool assign = true, bool fileDrop = false,
                                    int existingOutput = -1) {
                const auto path = work + '/' + filename;
                bool dialogOpened = false;
                QEventLoop loop;
                QTimer check;
                check.setInterval(10);
                QObject::connect(&check, &QTimer::timeout, &loop, [&] {
                    auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                    auto combo = dialog ? dialog->findChild<QComboBox *>("multiAudioImportMode") : nullptr;
                    if (!combo)
                        return;
                    combo->setCurrentIndex(mode);
                    bool streamsFound = true;
                    for (int i = 0; i < expected; ++i) {
                        auto box = dialog->findChild<QCheckBox *>(
                            QStringLiteral("multiAudioStream%1").arg(i));
                        streamsFound &= box && box->isChecked();
                        if (box && !selected.isEmpty())
                            box->setChecked(selected.contains(i));
                    }
                    dialog->findChild<QCheckBox *>("multiAudioImportAssign")->setChecked(assign);
                    if (existingOutput >= 0) {
                        auto target = dialog->findChild<QComboBox *>(
                            QStringLiteral("multiAudioDestination%1").arg(selected.front()));
                        target->setCurrentIndex(target->findData(existingOutput));
                    }
                    dialogOpened = streamsFound;
                    dialog->accept();
                    loop.quit();
                });
                check.start();
                if (fileDrop) {
                    dock->handleDrop(-1, position, QUrl::fromLocalFile(path).toString());
                    QTimer::singleShot(15000, &loop, &QEventLoop::quit);
                    loop.exec();
                } else {
                    Mlt::Chain source(MLT.profile(), "avformat", qUtf8Printable(path));
                    require(source.is_valid(), "import fixture");
                    dock->insert(0, position, MLT.XML(&source), false);
                }
                check.stop();
                require(dialogOpened, "import dialog and all streams");
                waitForUi();
            };

            import("three.mov", 3, 1, 0);
            require(model->rowCount() == 4, "one video and three audio tracks");
            auto list = MultiAudio::outputs(*model);
            require(list.size() == 3 && list[1].name == "English" && list[1].language == "eng"
                        && list[1].isDefault && list[0].language == "deu", "round-trip output metadata");
            require(!dock->findChild<QWidget *>("multiAudioPreview"), "original timeline layout");
            const auto checkStreams = [&] {
                require(model->getClipInfo(0, 0)->producer->get_int("audio_index") == -1,
                        "video has no audio");
                const auto video = model->getClipInfo(0, 0);
                const int group = video->cut->get_int(kShotcutGroupProperty);
                require(video->cut->property_exists(kShotcutGroupProperty), "grouped video");
                for (int row = 1; row < 4; ++row) {
                    const auto info = model->getClipInfo(row, 0);
                    require(info && info->start == 0 && info->frame_count == frames
                                && info->producer->get_int("video_index") == -1
                                && info->producer->get_int("audio_index") == row
                                && info->cut->property_exists(kShotcutGroupProperty)
                                && info->cut->get_int(kShotcutGroupProperty) == group,
                            "grouped, aligned, independently bound audio stream");
                }
            };
            checkStreams();
            stack->undo();
            require(model->rowCount() == 0 && MultiAudio::isStandard(MultiAudio::outputs(*model)),
                    "atomic import undo");
            stack->redo();
            waitForUi();
            checkStreams();
            require(MultiAudio::outputs(*model)[1].tracks == list[1].tracks,
                    "atomic import redo restores routing");
            const auto project = work + "/imported.mlt";
            model->tractor()->set("shotcut:multiAudioImportPreview", qUtf8Printable(list[1].id));
            require(window->saveXML(project), "save a project with a legacy preview setting");
            window->setWindowModified(false);
            require(window->open(project, nullptr, false, true), "reopen imported timeline");
            waitForUi();
            checkStreams();
            require(!model->tractor()->get("shotcut:multiAudioImportPreview")
                        && MultiAudio::outputs(*model)[1].tracks == list[1].tracks,
                    "obsolete preview ignored, export routing restored");

            auto move = new Timeline::MoveClipCommand(*dock, 0, 5, false);
            for (int row = 0; row < 4; ++row)
                move->addClip(row, 0);
            stack->push(move);
            for (int row = 0; row < 4; ++row) {
                const auto moved = model->getClipInfo(row, model->clipIndex(row, 5));
                require(moved && !moved->cut->is_blank() && moved->start == 5, "group move");
            }
            stack->undo();
            stack->push(new Timeline::TrimClipInCommand(*model, *dock->markersModel(), 1, 0, 2, false));
            require(model->getClipInfo(1, model->clipIndex(1, 2))->frame_in == 2, "independent trim");
            stack->undo();
            stack->push(new Timeline::SplitCommand(*model, {0, 1, 2, 3}, {0, 0, 0, 0}, frames / 2));
            require(model->getClipInfo(1, 1)->frame_in == frames / 2, "group split preserves source time");
            stack->undo();
            require(dock->changeGain(1, 0, -6), "independent gain for round trip");
            require(window->saveXML(work + "/edited.mlt"), "save edited import");

            auto encode = window->findChild<EncodeDock *>();
            encode->show();
            auto format = encode->findChild<QComboBox *>("formatCombo");
            auto from = encode->findChild<QComboBox *>("fromCombo");
            auto video = encode->findChild<QComboBox *>("videoCodecCombo");
            auto audio = encode->findChild<QComboBox *>("audioCodecCombo");
            auto start = encode->findChild<QPushButton *>("encodeButton");
            const auto render = [&](const QString &name) {
                format->setCurrentIndex(format->findData("matroska"));
                from->setCurrentIndex(from->findData("timeline"));
                video->setCurrentIndex(video->findData("ffv1"));
                audio->setCurrentIndex(audio->findData("pcm_s16le"));
                QEventLoop loop;
                bool success = false;
                const auto path = work + '/' + name;
                QObject::connect(&JOBS, &JobQueue::jobAdded, &loop, [&] {
                    const auto job = JOBS.jobFromIndex(JOBS.index(JOBS.rowCount() - 1, 0));
                    if (!job || job->objectName() != path)
                        return;
                    QObject::connect(job, &AbstractJob::finished, &loop,
                                     [&](AbstractJob *finished, bool ok, const QString &) {
                        success = ok;
                        QFile log(path + ".log");
                        if (log.open(QIODevice::WriteOnly))
                            log.write(finished->log().toUtf8());
                        loop.quit();
                    });
                });
                QTimer::singleShot(0, &loop, [&] {
                    if (auto dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget())) {
                        dialog->selectFile(path);
                        QMetaObject::invokeMethod(dialog, "accept");
                    }
                });
                start->click();
                QTimer::singleShot(30000, &loop, &QEventLoop::quit);
                loop.exec();
                require(success, qUtf8Printable(name));
            };
            render("roundtrip.mkv");

            import("shifted.mkv", 6, 1, frames + 3, {}, true, true);
            require(model->rowCount() == 11, "six-stream file drop into existing project");
            const auto combined = MultiAudio::outputs(*model);
            require(combined.size() == 9 && combined[1].isDefault
                        && combined[1].tracks == list[1].tracks,
                    "existing routing and default preserved");
            const int delayedStart = frames + 3 + qRound(.4 * MLT.profile().fps());
            const auto delayed = model->getClipInfo(6, model->clipIndex(6, delayedStart));
            require(delayed && !delayed->cut->is_blank() && delayed->start == delayedStart,
                    "source timestamp offset");
            require(delayed->frame_count < frames - qRound(.4 * MLT.profile().fps()),
                    "shorter stream ends before the video");
            require(window->saveXML(work + "/shifted.mlt"), "save positioned import");
            render("combined.mkv");
            stack->undo();
            require(model->rowCount() == 4, "undo second import");

            import("two.mp4", 2, 1, frames, {1}, false);
            require(model->rowCount() == 6 && MultiAudio::outputs(*model).size() == 3, "selected stream without routing");
            require(model->getClipInfo(5, model->clipIndex(5, frames))->producer->get_int("audio_index") == 2,
                    "absolute audio-stream index");
            stack->undo();

            import("two.mp4", 2, 1, frames, {0}, true, false, 0);
            auto mapped = MultiAudio::outputs(*model);
            require(mapped.size() == 3 && mapped[0].tracks.size() == 2
                        && mapped[0].name == list[0].name && mapped[1].tracks == list[1].tracks,
                    "explicit assignment to an existing output preserves its metadata");
            stack->undo();
            require(MultiAudio::outputs(*model)[0].tracks == list[0].tracks, "undo existing output assignment");

            import("two.mp4", 2, 0, frames);
            require(model->getClipInfo(0, model->clipIndex(0, frames))->producer->get_int("audio_index") == 2,
                    "standard-stream-only import");
            stack->undo();
            import("two.mp4", 2, 2, frames);
            require(model->getClipInfo(0, model->clipIndex(0, frames))->producer->get_int("audio_index") == -1,
                    "video-only import");

            QFile passed(work + "/passed");
            require(passed.open(QIODevice::WriteOnly) && passed.write("passed\n") == 7, "test passed");
            passed.close();
            stack->setClean();
            window->setWindowModified(false);
            window->close();
        } catch (const std::exception &error) {
            qCritical("Multi-audio import selftest: %s", error.what());
            QCoreApplication::exit(1);
        }
    });
}
