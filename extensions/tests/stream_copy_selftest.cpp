/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#include "commands/timelinecommands.h"
#include "docks/encodedock.h"
#include "docks/timelinedock.h"
#include "jobqueue.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "multiaudio.h"

#include <MltChain.h>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QEventLoop>
#include <QFileDialog>
#include <QMessageBox>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <QUndoStack>
#include <stdexcept>

namespace {
void check(bool condition, const QString &message)
{
    if (!condition)
        throw std::runtime_error(message.toStdString());
}
}

void streamCopySelfTest(MainWindow *window)
{
    QTimer::singleShot(500, window, [window] {
        try {
            const auto work = qEnvironmentVariable("NANOTANK_INTEGRATION_WORK");
            const auto timeline = window->timelineDock();
            auto model = timeline->model();
            check(QMetaObject::invokeMethod(timeline, "load", Qt::DirectConnection, Q_ARG(bool, false)),
                  "load timeline");
            MLT.profile().set_width(160);
            MLT.profile().set_height(90);
            model->createIfNeeded();
            const auto append = [&](int row, const QString &file, int video, int audio,
                                    int delay = 0) {
                Mlt::Chain clip(MLT.profile(), "avformat", qUtf8Printable(work + '/' + file));
                check(clip.is_valid(), file);
                clip.set("video_index", video);
                clip.set("audio_index", audio);
                clip.set("vstream", video);
                clip.set("astream", file == "source.mkv" && audio >= 0 ? audio - 1 : audio);
                const auto index = delay ? model->insertClip(row, clip, delay, false, false)
                                         : model->appendClip(row, clip, false);
                check(index >= 0, "append source");
            };
            append(model->bottomVideoTrackIndex(), "source.mkv", 0, -1);
            append(model->addAudioTrack(), "source.mkv", -1, 1);
            append(model->addAudioTrack(), "source.mkv", -1, 2);
            append(model->addAudioTrack(), "external.flac", -1, 0, 5);

            auto markers = timeline->markersModel();
            markers->append({"Second chapter", 25, 25, Qt::red});
            auto marker = markers->getMarker(0);
            marker.chapter = true;
            markers->update(0, marker);

            auto stack = window->undoStack();
            stack->push(new Timeline::AddTrackCommand(*model, false));
            const auto temporaryTrack = MultiAudio::outputs(*model, true).last().id;
            check(!temporaryTrack.isEmpty(), "new audio output gets its stable identity");
            stack->undo();
            stack->redo();
            check(MultiAudio::outputs(*model, true).last().id == temporaryTrack,
                  "undo and redo preserve identity of a newly added audio track");
            stack->undo();

            const auto project = work + "/project.mlt";
            check(window->saveXML(project), "save test project");
            window->setWindowModified(false);
            check(window->open(project, nullptr, false, true), "reopen test project");
            QEventLoop settle;
            QTimer::singleShot(300, &settle, &QEventLoop::quit);
            settle.exec();

            auto encode = window->findChild<EncodeDock *>();
            encode->show();
            auto format = encode->findChild<QComboBox *>("formatCombo");
            auto from = encode->findChild<QComboBox *>("fromCombo");
            auto videoCopy = encode->findChild<QCheckBox *>("videoStreamCopy");
            auto audioMode = encode->findChild<QComboBox *>("audioEncodingMode");
            auto videoCodec = encode->findChild<QComboBox *>("videoCodecCombo");
            auto audioCodec = encode->findChild<QComboBox *>("audioCodecCombo");
            auto chapters = encode->findChild<QCheckBox *>("embedChaptersCheckBox");
            auto start = encode->findChild<QPushButton *>("encodeButton");
            check(format && from && videoCopy && audioMode && videoCodec && audioCodec && chapters && start,
                  "export controls");
            format->setCurrentText("matroska");
            from->setCurrentIndex(from->findData("timeline"));
            videoCodec->setCurrentText("libx264");
            audioCodec->setCurrentText("aac");
            chapters->setChecked(true);

            const auto run = [&](const QString &name, bool reject = false, bool cancel = false) {
                const auto target = work + '/' + name;
                QEventLoop loop;
                bool finished = false;
                bool success = false;
                QString rejection;
                QObject::connect(&JOBS, &JobQueue::jobAdded, &loop, [&] {
                    auto job = JOBS.jobFromIndex(JOBS.index(JOBS.rowCount() - 1, 0));
                    if (!job || job->objectName() != target)
                        return;
                    QObject::connect(job, &AbstractJob::finished, &loop,
                                     [&](AbstractJob *result, bool ok, const QString &) {
                        QFile log(target + ".log");
                        if (log.open(QIODevice::WriteOnly))
                            log.write(result->log().toUtf8());
                        finished = true;
                        success = ok;
                        loop.quit();
                    });
                    if (cancel)
                        QObject::connect(job, &QProcess::started, job, &AbstractJob::stop);
                });
                QTimer dialogTimer;
                QObject::connect(&dialogTimer, &QTimer::timeout, &loop, [&] {
                    if (auto file = qobject_cast<QFileDialog *>(QApplication::activeModalWidget())) {
                        file->selectFile(target);
                        if (auto nameField = file->findChild<QLineEdit *>("fileNameEdit"))
                            nameField->setText(target);
                        QMetaObject::invokeMethod(file, "accept");
                    } else if (auto message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                        rejection = message->text();
                        message->accept();
                        loop.quit();
                    }
                });
                dialogTimer.start(30);
                start->click();
                if (!finished && rejection.isEmpty()) {
                    QTimer::singleShot(25000, &loop, &QEventLoop::quit);
                    loop.exec();
                }
                check(reject ? (!finished && (rejection.contains("volume", Qt::CaseInsensitive) || rejection.contains("gain", Qt::CaseInsensitive)))
                             : (finished && success != cancel),
                      name + ' ' + rejection);
                check(QFile::exists(target) == (!reject && !cancel), name + " result publication");
            };
            videoCopy->setChecked(true);
            audioMode->setCurrentIndex(1);
            run("remux.mkv");
            run("cancelled.mkv", false, true);
            videoCopy->setChecked(false);
            run("video-encoded.mkv");

            videoCopy->setChecked(true);
            audioMode->setCurrentIndex(0);
            format->setCurrentText("mov");
            run("audio-encoded.mov");
            format->setCurrentText("mp4");
            run("audio-encoded.mp4");
            format->setCurrentText("matroska");
            audioMode->setCurrentIndex(1);

            auto outputs = MultiAudio::outputs(*model, true);
            check(outputs.size() == 3, "one audio output per source track");
            for (auto &output : outputs)
                output.codec = "copy";
            const auto row = 2;
            const auto entry = model->trackList().at(row);
            const std::unique_ptr<Mlt::Producer> filtered(model->tractor()->track(entry.mlt_index));
            const auto id = QString::fromUtf8(filtered->get(MultiAudio::trackId));
            int filteredOutput = -1;
            for (int index = 0; index < outputs.size(); ++index) {
                if (outputs[index].tracks.contains(id)) {
                    filteredOutput = index;
                    outputs[index].codec = "aac";
                    outputs[index].name = "Audio commentary";
                    outputs[index].editedName = true;
                    outputs[index].language = "eng";
                    outputs[index].disposition = "comment";
                }
            }
            check(filteredOutput == 1, "filter follows timeline output order");
            MultiAudio::setOutputs(*model, outputs);
            Mlt::Filter gain(MLT.profile(), "volume");
            gain.set("level", "-6dB");
            filtered->attach(gain);

            videoCopy->setChecked(true);
            run("rejected.mkv", true);
            audioMode->setCurrentIndex(2);
            const auto title = encode->findChild<QLineEdit *>("metaTitleLineEdit");
            title->setText("Overridden title");
            run("mixed.mkv");
            title->clear();
            QMetaObject::invokeMethod(audioMode, "activated", Q_ARG(int, 2));
            check(window->saveXML(project), "save individual audio options");
            window->setWindowModified(false);
            check(window->open(project, nullptr, false, true), "reopen individual audio options");
            QTimer::singleShot(300, &settle, &QEventLoop::quit);
            settle.exec();
            const auto reloaded = MultiAudio::outputs(*model, true);
            check(reloaded.size() == 3 && reloaded[filteredOutput].codec == "aac"
                      && reloaded[filteredOutput].tracks.contains(id)
                      && reloaded[filteredOutput].name == "Audio commentary"
                      && videoCopy->isChecked() && audioMode->currentIndex() == 2,
                  "individual settings, metadata and source identity survive reopening");

            const auto remove = new Timeline::RemoveTrackCommand(*model, row);
            window->undoStack()->push(remove);
            check(MultiAudio::outputs(*model, true).size() == 2, "removed source disappears from export");
            window->undoStack()->undo();
            check(MultiAudio::outputs(*model, true)[filteredOutput].tracks.contains(id),
                  "undo restores the original route");
            window->undoStack()->redo();
            window->undoStack()->push(new Timeline::MoveTrackCommand(*model, 2, 1));
            const auto reordered = MultiAudio::outputs(*model, true);
            check(reordered.size() == 2 && reordered[0].id == outputs[2].id
                      && reordered[1].id == outputs[0].id, "order follows the timeline");
            from->setCurrentIndex(from->findData("timeline"));
            chapters->setChecked(false);
            run("reordered.mkv");
            QFile passed(work + "/passed");
            check(passed.open(QIODevice::WriteOnly), "write result");
            passed.write("passed\n");
            passed.close();
            window->undoStack()->setClean();
            window->setWindowModified(false);
            window->close();
        } catch (const std::exception &error) {
            qCritical("%s", error.what());
            QCoreApplication::exit(1);
        }
    });
}
