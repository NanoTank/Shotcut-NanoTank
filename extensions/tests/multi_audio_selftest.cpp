// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 NanoTank.
#include "commands/timelinecommands.h"
#include "controllers/filtercontroller.h"
#include "docks/encodedock.h"
#include "docks/filtersdock.h"
#include "docks/timelinedock.h"
#include "jobqueue.h"
#include "jobs/encodejob.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "multiaudio.h"
#include "qmltypes/qmlapplication.h"
#include "qmltypes/qmlfilter.h"
#include "shotcut_mlt_properties.h"

#include <MltChain.h>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QEventLoop>
#include <QFileDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTimer>
#include <QTranslator>
#include <QUndoStack>

#include <cmath>
#include <stdexcept>

namespace {
void require(bool condition, const char *message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void pump()
{
    QEventLoop loop;
    QTimer::singleShot(160, &loop, &QEventLoop::quit);
    loop.exec();
}

QPushButton *button(QWidget *widget, const QString &text)
{
    for (auto item : widget->findChildren<QPushButton *>()) {
        if (item->text() == text)
            return item;
    }
    throw std::runtime_error("Expected button missing: " + text.toStdString());
}
}

void multiAudioSelfTest(MainWindow *window)
{
    QTimer::singleShot(500, window, [window] {
        try {
            const auto about = window->findChild<QAction *>("actionAbout_Shotcut");
            require(about, "About action");
            const auto checkAbout = [&](const QString &text, const QString &extension) {
                bool verified = false;
                QTimer::singleShot(0, window, [&] {
                    if (auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                        verified = box->windowTitle().contains("Shotcut")
                                   && !box->windowTitle().contains("NanoTank")
                                   && !box->iconPixmap().isNull()
                                   && box->text().contains("NanoTank – Unofficial Build")
                                   && box->text().contains(text)
                                   && box->text().contains(extension)
                                   && box->text().contains("GNU General Public License v3.0")
                                   && box->text().contains("Copyright &copy; 2011-2026");
                        box->accept();
                    }
                });
                about->trigger();
                require(verified, "About dialog text, original title, icon and license");
            };
            checkAbout("This is not an official Shotcut version.", "Multi-Audio Import and Export");
            QTranslator german;
            require(german.load("shotcut_de", QmlApplication::dataDir().filePath("shotcut/translations")),
                    "German translator");
            qApp->installTranslator(&german);
            checkAbout("Es handelt sich nicht um eine offizielle Shotcut-Version.", "Multi-Audio-Import und -Export");
            qApp->removeTranslator(&german);

            const auto work = qEnvironmentVariable("NANOTANK_INTEGRATION_WORK");
            auto dock = window->timelineDock();
            auto model = dock->model();
            auto stack = window->undoStack();
            dock->show();
            require(QMetaObject::invokeMethod(dock, "load", Qt::DirectConnection, Q_ARG(bool, false)),
                    "load timeline");
            MLT.profile().set_width(160);
            MLT.profile().set_height(90);
            model->createIfNeeded();
            const int frames = qRound(2 * MLT.profile().fps());
            const auto append = [&](int row, const QString &file, int length, int delay = 0) {
                Mlt::Chain chain(MLT.profile(), "avformat", qUtf8Printable(work + '/' + file));
                require(chain.is_valid(), "open test clip");
                chain.set_in_and_out(0, length - 1);
                const auto index = delay ? model->insertClip(row, chain, delay, false, false)
                                         : model->appendClip(row, chain, false);
                const auto clip = model->getClipInfo(row, index);
                require(clip && clip->start == delay, "insert test clip at its timeline position");
            };
            append(model->bottomVideoTrackIndex(), "source.mkv", frames);
            for (int i = 1; i <= 4; ++i) {
                const auto delay = i == 2 ? qRound(.4 * MLT.profile().fps()) : 0;
                append(model->addAudioTrack(), QStringLiteral("tone-%1.wav").arg(i), frames - delay, delay);
            }
            const auto playlist = [&](int row) {
                return std::unique_ptr<Mlt::Producer>(model->tractor()->track(model->trackList().at(row).mlt_index));
            };
            Mlt::Filter volume(MLT.profile(), "volume");
            volume.set("level", "-6dB");
            playlist(1)->attach(volume);
            Mlt::Filter sourceGain(MLT.profile(), "volume");
            sourceGain.set("level", "-2dB");
            playlist(0)->attach(sourceGain);
            Mlt::Filter masterGain(MLT.profile(), "volume");
            masterGain.set("level", "-3dB");
            model->tractor()->attach(masterGain);
            Mlt::Filter rnnoise(MLT.profile(), "rnnoise");
            const bool hasRnnoise = rnnoise.is_valid();
            model->setTrackMute(4, true);

            auto markers = dock->markersModel();
            markers->append({"Chapter", 18, 18, Qt::red});
            auto chapter = markers->getMarker(0);
            chapter.clipBound = false;
            chapter.chapter = true;
            markers->update(0, chapter);
            markers->append({"Range", 9, frames - 3, Qt::blue});
            auto range = markers->getMarker(1);
            range.clipBound = false;
            markers->update(1, range);
            Mlt::Filter flash(MLT.profile(), "nanotank_camera_flash");
            require(flash.is_valid(), "camera flash service exists");
            flash.set("peak", 30);
            model->tractor()->attach(flash);
            const auto legacy = work + "/standard.mlt";
            require(window->saveXML(legacy), "save standard project");
            window->setWindowModified(false);
            require(window->open(legacy, nullptr, false, true), "open standard project");
            pump();

            auto encode = window->findChild<EncodeDock *>();
            require(encode, "export dock");
            encode->show();
            auto format = encode->findChild<QComboBox *>("formatCombo");
            auto from = encode->findChild<QComboBox *>("fromCombo");
            auto video = encode->findChild<QComboBox *>("videoCodecCombo");
            auto audio = encode->findChild<QComboBox *>("audioCodecCombo");
            auto embed = encode->findChild<QCheckBox *>("embedChaptersCheckBox");
            auto choose = encode->findChild<QComboBox *>("audioOutputTracks");
            auto preview = dock->findChild<QComboBox *>("multiAudioPreview");
            auto start = encode->findChild<QPushButton *>("encodeButton");
            require(format && from && video && audio && embed && choose && preview && start, "UI controls");
            from->setCurrentIndex(from->findData("timeline"));
            require(choose->count() == 1, "legacy default");

            enum Outcome { Success, Cancelled, Failed };
            const auto run = [&](const QString &file, const char *container, const char *vcodec,
                                 const char *acodec, const char *selection, Outcome outcome = Success) {
                format->setCurrentText(container);
                video->setCurrentText(vcodec);
                audio->setCurrentText(acodec);
                require(from->findData(selection) >= 0, "source choice");
                from->setCurrentIndex(from->findData(selection));
                require(embed->isEnabled(), "chapter option");
                embed->setChecked(true);
                const auto target = work + '/' + file;
                bool finished = false;
                bool success = false;
                bool oneJob = false;
                bool monotonic = true;
                int progress = 0;
                QEventLoop loop;
                QObject::connect(&JOBS, &JobQueue::jobAdded, &loop, [&] {
                    auto job = JOBS.jobFromIndex(JOBS.index(JOBS.rowCount() - 1, 0));
                    if (!job || job->objectName() != target)
                        return;
                    if (oneJob)
                        monotonic = false;
                    oneJob = true;
                    QObject::connect(job, &AbstractJob::progressUpdated, &loop,
                                     [&](QStandardItem *, int percent) {
                        monotonic = monotonic && percent >= progress;
                        progress = percent;
                    });
                    QObject::connect(job, &AbstractJob::finished, &loop,
                                     [&](AbstractJob *result, bool ok, const QString &) {
                        finished = true;
                        success = ok;
                        QFile log(target + ".log");
                        if (log.open(QIODevice::WriteOnly))
                            log.write(result->log().toUtf8());
                        loop.quit();
                    });
                    if (outcome == Cancelled) {
                        QObject::connect(job, &QProcess::started, job,
                                         [job] { QTimer::singleShot(0, job, &AbstractJob::stop); });
                    }
                });
                QTimer::singleShot(0, &loop, [&] {
                    if (auto dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget())) {
                        dialog->selectFile(target);
                        QMetaObject::invokeMethod(dialog, "accept");
                    }
                });
                start->click();
                if (!finished) {
                    QTimer::singleShot(30000, &loop, &QEventLoop::quit);
                    loop.exec();
                }
                require(oneJob && finished && success == (outcome == Success) && monotonic, qUtf8Printable(file));
                require(QFile::exists(target) == (outcome == Success), "only successful export publishes output");
            };

            run("standard.mkv", "matroska", "ffv1", "pcm_s16le", "timeline");
            const auto edit = [&](int index, bool add, const QString &name, const QString &language,
                                  const QList<int> &rows, bool defaultTrack, bool shutter) {
                choose->setCurrentIndex(index);
                bool completed = false;
                QTimer::singleShot(0, window, [&] {
                    auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                    if (!dialog)
                        return;
                    auto fields = dialog->findChildren<QLineEdit *>();
                    if (fields.size() != 2)
                        return;
                    fields[0]->setText(name);
                    fields[1]->setText(language);
                    button(dialog, "Select none")->click();
                    const auto tracks = MultiAudio::tracks(*model);
                    for (auto check : dialog->findChildren<QCheckBox *>()) {
                        if (check->text() == "Default audio track" && check->isEnabled())
                            check->setChecked(defaultTrack);
                        if (check->text() == "Include camera flash shutter sounds")
                            check->setChecked(shutter);
                        for (int row : rows) {
                            if (check->text() == tracks[row].name)
                                check->setChecked(true);
                        }
                    }
                    dialog->accept();
                    completed = true;
                });
                button(encode, add ? "+ Add Audio Track" : "Edit Audio Track…")->click();
                pump();
                require(completed, "audio dialog accepted");
            };
            edit(0, false, "Deutsch", "deu", {0, 1}, true, true);
            require(MultiAudio::outputs(*model)[0].tracks.size() == 2, "custom single output");
            stack->undo();
            require(MultiAudio::isStandard(MultiAudio::outputs(*model)), "undo output edit");
            stack->redo();
            run("single.mkv", "matroska", "ffv1", "pcm_s16le", "timeline");
            edit(0, true, "English", "eng", {0, 2}, true, false);
            require(choose->count() == 2 && !MultiAudio::outputs(*model)[0].isDefault, "unique default");
            const int undoCount = stack->count();
            window->setWindowModified(false);
            preview->setCurrentIndex(2);
            QMetaObject::invokeMethod(preview, "activated", Q_ARG(int, 2));
            const auto excluded = playlist(1);
            bool mutedInPreview = false;
            for (int i = 0; i < excluded->filter_count(); ++i) {
                const std::unique_ptr<Mlt::Filter> filter(excluded->filter(i));
                mutedInPreview |= filter && filter->get_int("_loader")
                                  && filter->get_double("level") == -1000;
            }
            require(mutedInPreview && excluded->get_int("hide") == 1
                        && stack->count() == undoCount && !window->isWindowModified(),
                    "preview is transient and undo-neutral");
            // Read real audio from the live timeline with its normal consumer parked.
            auto consumer = MLT.consumer();
            const int previewPosition = model->tractor()->position();
            if (consumer)
                consumer->stop();
            const auto readPreview = [&] {
                model->tractor()->seek(qRound(.62 * MLT.profile().fps()));
                std::unique_ptr<Mlt::Frame> frame(model->tractor()->get_frame());
                mlt_audio_format format = mlt_audio_f32le;
                int rate = 48000;
                int channels = 2;
                int samples = qRound(rate / MLT.profile().fps());
                auto audio = static_cast<const float *>(frame->get_audio(format, rate, channels, samples));
                require(audio && format == mlt_audio_f32le && samples > 0, "decode preview audio");
                const auto tone = [&](int frequency) {
                    const double step = 6.283185307179586 * frequency / rate;
                    double sine = 0;
                    double cosine = 0;
                    for (int i = 0; i < samples; ++i) {
                        sine += audio[i * channels] * std::sin(i * step);
                        cosine += audio[i * channels] * std::cos(i * step);
                    }
                    return 2 * std::hypot(sine, cosine) / samples;
                };
                return qMakePair(tone(701), tone(1039));
            };
            const auto selected = readPreview();
            preview->setCurrentIndex(0);
            QMetaObject::invokeMethod(preview, "activated", Q_ARG(int, 0));
            const auto normal = readPreview();
            preview->setCurrentIndex(2);
            QMetaObject::invokeMethod(preview, "activated", Q_ARG(int, 2));
            model->tractor()->seek(previewPosition);
            if (consumer)
                consumer->start();
            require(selected.first < .01 && selected.second > .04 && normal.first > .02
                        && normal.second > .04, "preview audio matches the selected mix");
            run("two.mp4", "mp4", "libx264", "aac", "marker:1");
            edit(0, true, "Music", "und", {0, 3}, false, true);
            run("three.mov", "mov", "mpeg4", "pcm_s16le", "timeline");
            edit(0, true, "Original", "und", {0}, false, false);
            edit(0, true, "Music only", "fra", {3}, false, false);
            require(choose->count() == 5, "five output tracks");

            const auto id = MultiAudio::tracks(*model)[1].id;
            model->setTrackName(1, "Renamed");
            model->moveTrack(1, 2);
            require(MultiAudio::outputs(*model)[0].tracks.contains(id)
                        && MultiAudio::tracks(*model)[2].id == id, "stable ID after moving");
            model->addAudioTrack();
            require(MultiAudio::outputs(*model)[0].tracks.size() == 2, "new tracks leave custom mix unchanged");
            stack->push(new Timeline::RemoveTrackCommand(*model, 2));
            require(!MultiAudio::outputs(*model)[0].tracks.contains(id), "removed ID pruned");
            stack->undo();
            require(MultiAudio::outputs(*model)[0].tracks.contains(id)
                        && MultiAudio::tracks(*model)[2].id == id, "undo restores ID and assignment");

            choose->setCurrentIndex(4);
            button(encode, "Remove Audio Track")->click();
            pump();
            require(choose->count() == 4, "remove output");
            stack->undo();
            require(MultiAudio::outputs(*model).size() == 5, "undo remove output");
            const auto project = work + "/multi-audio.mlt";
            require(window->saveXML(project), "save project");
            QFile saved(project);
            require(saved.open(QIODevice::ReadOnly) && !saved.readAll().contains("-1000dB"),
                    "preview is omitted from project");
            saved.close();
            window->setWindowModified(false);
            require(window->open(project, nullptr, false, true), "reopen project");
            pump();
            require(MultiAudio::outputs(*model).size() == 5
                        && MultiAudio::outputs(*model)[0].tracks.contains(id)
                        && preview->currentIndex() == 0, "round trip and cleared preview");
            run("five.mkv", "matroska", "ffv1", "pcm_s16le", "timeline");
            run("cancelled.mkv", "matroska", "ffv1", "pcm_s16le", "timeline", Cancelled);
            auto advanced = encode->findChild<QPlainTextEdit *>("advancedTextEdit");
            advanced->setPlainText("acodec=nanotank_invalid_test_codec");
            run("failed.mkv", "matroska", "ffv1", "pcm_s16le", "timeline", Failed);
            advanced->clear();

            if (hasRnnoise) {
                model->setTrackMute(4, false);
                const auto denoised = playlist(4);
                denoised->attach(rnnoise);
                edit(0, true, "Noise reduction", "und", {4}, false, false);
                run("denoised.mkv", "matroska", "ffv1", "pcm_s16le", "timeline");
                denoised->detach(rnnoise);
                run("dry.mkv", "matroska", "ffv1", "pcm_s16le", "timeline");
            }

            const auto hardwareEncoder = qEnvironmentVariable("NANOTANK_MULTI_AUDIO_HW_ENCODER");
            if (!hardwareEncoder.isEmpty()) {
                require(video->findText(hardwareEncoder) >= 0, "hardware encoder available");
                run("hardware.mp4", "mp4", qUtf8Printable(hardwareEncoder), "aac", "timeline");
            }

            if (qEnvironmentVariableIsSet("NANOTANK_MULTI_AUDIO_PACKAGE")) {
                auto filters = window->findChild<FiltersDock *>();
                require(filters, "Filters dock");
                filters->show();
                filters->raise();
                auto controller = window->filterController();
                const int videoRow = model->bottomVideoTrackIndex();
                dock->setSelection({QPoint(0, videoRow)});
                pump();
                const auto metadata = controller->metadata("speedForward");
                require(metadata && controller->attachedModel()->add(metadata) == 0, "add numeric speed link");
                pump();
                controller->setCurrentFilter(0);
                auto speed = controller->currentFilter();
                require(speed && speed->applySourceSpeedRamp(1, 2, 2, 2, 1).isEmpty(),
                        "apply numeric ramp before multi-audio export");
                const auto clip = model->getClipInfo(videoRow, 0);
                require(clip && clip->frame_count < frames, "numeric ramp shortened clip");
                require(window->saveXML(work + "/speed.mlt"), "save numeric ramp fixture");
                run("speed.mkv", "matroska", "ffv1", "pcm_s16le", "timeline");
            }

            QFile passed(work + "/passed");
            require(passed.open(QIODevice::WriteOnly) && passed.write("passed\n") == 7, "pass marker");
            passed.close();
            stack->setClean();
            window->setWindowModified(false);
            window->close();
        } catch (const std::exception &error) {
            qCritical("Multi-audio selftest: %s", error.what());
            window->setWindowModified(false);
            QCoreApplication::exit(1);
        }
    });
}
