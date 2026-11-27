// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 NanoTank.
#include "docks/timelinedock.h"
#include "mainwindow.h"
#include "multiaudio.h"
#include <MltChain.h>
#include "mltcontroller.h"
#include "sharedframe.h"
#include "videowidget.h"

#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDragEnterEvent>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QMimeData>
#include <QProgressDialog>
#include <QPushButton>
#include <QQuickWidget>
#include <QTimer>
#include <QUndoStack>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
void require(bool ok, const char *message)
{
    if (!ok)
        throw std::runtime_error(message);
}

void wait(int milliseconds)
{
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}

void key(QWidget *widget, int code)
{
    QKeyEvent down(QEvent::KeyPress, code, Qt::NoModifier);
    QKeyEvent up(QEvent::KeyRelease, code, Qt::NoModifier);
    QApplication::sendEvent(widget, &down);
    QApplication::sendEvent(widget, &up);
}

constexpr int tones[] = {440, 1451, 947, 1213, 1531, 1877, 2003};
}

void multiAudioPlaybackSelfTest(MainWindow *window)
{
    QTimer::singleShot(600, window, [window] {
        try {
            const auto work = qEnvironmentVariable("NANOTANK_INTEGRATION_WORK");
            const int count = qEnvironmentVariableIntValue("NANOTANK_MULTI_AUDIO_STREAMS");
            require(count == 2 || count == 3 || count == 6, "fixture stream count");
            auto dock = window->timelineDock();
            auto model = dock->model();
            auto view = dock->findChild<QQuickWidget *>();
            require(view && !dock->findChild<QWidget *>("multiAudioPreview"), "original timeline layout");
            window->resize(1000, 740);
            dock->show();
            dock->raise();
            require(QMetaObject::invokeMethod(dock, "load", Qt::DirectConnection, Q_ARG(bool, false)),
                    "timeline loaded");
            MLT.profile().set_width(160);
            MLT.profile().set_height(90);
            wait(200);
            require(model->rowCount() == 0, "empty timeline");

            QMimeData mime;
            mime.setUrls({QUrl::fromLocalFile(work + "/voices.mkv")});
            const QPoint point(view->width() * 3 / 4, view->height() / 2);
            QDragEnterEvent enter(point, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(view, &enter);
            require(enter.isAccepted(), "QML timeline accepted drag-enter");
            QDropEvent drop(point, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(view, &drop);
            require(drop.isAccepted(), "QML timeline accepted file-drop");

            bool sawProgress = false;
            bool picked = false;
            QElapsedTimer time;
            time.start();
            QEventLoop importing;
            QTimer look;
            QObject::connect(&look, &QTimer::timeout, &importing, [&] {
                QDialog *dialog = nullptr;
                QProgressDialog *progress = nullptr;
                for (QWidget *widget : QApplication::topLevelWidgets()) {
                    if (!widget->isVisible())
                        continue;
                    if (auto candidate = qobject_cast<QDialog *>(widget);
                        candidate && candidate->findChild<QComboBox *>("multiAudioImportMode"))
                        dialog = candidate;
                    if (auto candidate = qobject_cast<QProgressDialog *>(widget))
                        progress = candidate;
                }
                if (!dialog)
                    return;
                sawProgress |= progress && progress->windowModality() == Qt::ApplicationModal;
                if (time.elapsed() < 2700)
                    return;
                auto mode = dialog->findChild<QComboBox *>("multiAudioImportMode");
                if (QApplication::activeModalWidget() == dialog) {
                    key(mode, Qt::Key_Down);
                    if (mode->currentIndex() == 1) {
                        auto ok = dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
                        key(ok, Qt::Key_Space);
                        picked = true;
                        importing.quit();
                    }
                } else if (progress) {
                    dialog->reject();
                    importing.quit();
                }
            });
            look.start(40);
            QTimer::singleShot(10000, &importing, &QEventLoop::quit);
            importing.exec();
            look.stop();
            require(picked && !sawProgress, "import dialog independent of progress modality");
            wait(350);
            require(model->rowCount() == count + 1, "separate import onto empty timeline");
            for (int row = 1; row <= count; ++row) {
                const auto clip = model->getClipInfo(row, 0);
                require(clip && clip->producer->get_int("audio_index") == row
                            && clip->producer->get_int("video_index") == -1,
                        "independent stream producer");
                for (int other = 1; other < row; ++other)
                    require(model->getClipInfo(other, 0)->producer->get_producer()
                                != clip->producer->get_producer(), "distinct producer handles");
            }

            const auto waveformsComplete = [&] {
                for (int row = 1; row <= count; ++row) {
                    const auto levels = model->getAudioLevels(row, 0);
                    if (!levels || std::none_of(levels->begin(), levels->end(),
                                               [](char sample) { return quint8(sample) > 10; }))
                        return false;
                }
                return true;
            };
            for (int attempt = 0; attempt < 40 && !waveformsComplete(); ++attempt)
                wait(100);
            require(waveformsComplete(), "each imported waveform contains signal");

            auto player = qobject_cast<Mlt::VideoWidget *>(MLT.videoWidget());
            require(player, "actual player video widget");
            QList<float> pcm;
            int sampleRate = 0;
            int frames = 0;
            QObject captureScope;
            const auto capture = QObject::connect(player, &Mlt::VideoWidget::frameDisplayed, &captureScope,
                [&](const SharedFrame &frame) {
                    if (MLT.isPaused() || !frame.is_valid() || frame.get_audio_samples() <= 0
                        || frame.get_audio_channels() <= 0)
                        return;
                    const auto data = static_cast<const float *>(frame.get_audio(mlt_audio_f32le));
                    if (!data)
                        return;
                    sampleRate = frame.get_audio_frequency();
                    const int channels = frame.get_audio_channels();
                    for (int i = 0; i < frame.get_audio_samples(); ++i)
                        pcm.append(data[i * channels]);
                    ++frames;
                });
            const auto measure = [&] {
                wait(420); // allow SDL's in-flight device period to drain
                pcm.clear();
                frames = 0;
                wait(340);
                require(frames >= 4 && sampleRate > 0 && pcm.size() > 3000, "live player PCM");
                QJsonArray result;
                for (int tone : tones) {
                    double power = 0;
                    for (int start = 0; start + 2000 <= pcm.size(); start += 2000) {
                        double real = 0, imag = 0;
                        for (int i = 0; i < 2000; ++i) {
                            const double phase = 6.283185307179586 * tone * i / sampleRate;
                            real += pcm[start + i] * std::cos(phase);
                            imag += pcm[start + i] * std::sin(phase);
                        }
                        power = qMax(power, 2 * std::hypot(real, imag) / 2000);
                    }
                    result.append(power);
                }
                return result;
            };
            const auto verify = [&](const QJsonArray &levels, int only, double minimum = .04) {
                for (int i = 0; i < count; ++i) {
                    const bool present = only == -1 || only == i;
                    require(present ? levels[i].toDouble() > minimum : levels[i].toDouble() < .02,
                            qUtf8Printable(QStringLiteral("unexpected live mix %1 %2")
                                               .arg(only).arg(QString::fromUtf8(QJsonDocument(levels).toJson(QJsonDocument::Compact)))));
                }
            };

            const bool playingTimeline = MLT.isMultitrack()
                && MLT.producer()->get_producer() == model->tractor()->get_producer();
            qInfo() << "Live consumer project bound" << playingTimeline << "resource" << MLT.resource();
            require(playingTimeline, "player shows the imported Project timeline");
            MLT.play();
            QJsonObject report{{"progress_while_choosing", sawProgress}};
            report["initial_mix"] = measure();
            verify(report["initial_mix"].toArray(), -1);
            dock->toggleTrackMute(1);
            report["muted_first"] = measure();
            auto unmuted = report["muted_first"].toArray();
            require(unmuted[0].toDouble() < .02, "first stream muted during playback");
            for (int i = 1; i < count; ++i)
                require(unmuted[i].toDouble() > .04, "other streams continue playing");
            dock->toggleTrackMute(1);
            verify(measure(), -1);
            QJsonArray solos, meters;
            for (int i = 0; i < count; ++i) {
                for (int row = 1; row <= count; ++row) {
                    const bool muted = model->index(row, 0).data(MultitrackModel::IsMuteRole).toBool();
                    if (muted != (row != i + 1))
                        dock->toggleTrackMute(row);
                }
                auto values = measure();
                verify(values, i);
                solos.append(values);
                QJsonArray readings;
                for (int row = 1; row <= count; ++row) {
                    const double db = model->index(row, 0).data(MultitrackModel::AudioLevelRole).toDouble();
                    readings.append(db);
                    if (model->trackLevelIndicatorSupported())
                        require(row == i + 1 ? db > -45.0 : db < -65.0, "meter follows manual mute");
                }
                meters.append(readings);
            }
            MLT.pause();
            for (int row = 1; row <= count; ++row) {
                if (model->index(row, 0).data(MultitrackModel::IsMuteRole).toBool())
                    dock->toggleTrackMute(row);
                require(dock->changeGain(row, 0, -6.0), "gain filter on each stream");
            }
            const auto prior = MultiAudio::outputs(*model);
            const int newRow = model->addAudioTrack();
            Mlt::Chain added(MLT.profile(), "avformat", qUtf8Printable(work + "/music.wav"));
            require(added.is_valid() && model->appendClip(newRow, added, false) == 0,
                    "add ordinary music track after import");
            const auto after = MultiAudio::outputs(*model);
            require(after.size() == prior.size(), "new timeline track does not create an output");
            for (int i = 0; i < prior.size(); ++i)
                require(after[i].tracks == prior[i].tracks, "existing assignments survive new timeline track");
            model->tractor()->set("shotcut:multiAudioImportPreview", qUtf8Printable(prior.front().id));
            const auto project = work + "/playback.mlt";
            require(window->saveXML(project), "save edited multi-audio project");
            window->setWindowModified(false);
            require(window->open(project, nullptr, false, true), "reopen edited multi-audio project");
            wait(300);
            require(!dock->findChild<QWidget *>("multiAudioPreview"), "legacy preview ignored after reopen");
            MLT.play();
            report["reopened_edited"] = measure();
            verify(report["reopened_edited"].toArray(), -1, .019);
            require(report["reopened_edited"].toArray()[6].toDouble() > .04,
                    "unassigned music plays alongside imported tracks");
            for (int i = 0; i < count; ++i) {
                const double before = solos[i].toArray()[i].toDouble();
                const double after = report["reopened_edited"].toArray()[i].toDouble();
                require(after / before > .35 && after / before < .66, "gain filter isolated and persisted");
            }
            MLT.pause();
            QObject::disconnect(capture);
            report["normal_mix_solos"] = solos;
            report["solo_meters_db"] = meters;
            report["waveforms_complete"] = true;
            QFile json(work + "/playback-report.json");
            require(json.open(QIODevice::WriteOnly), "save playback report");
            json.write(QJsonDocument(report).toJson());
            json.close();
            window->undoStack()->setClean();
            window->setWindowModified(false);
            window->close();
        } catch (const std::exception &error) {
            qCritical("Multi-audio playback selftest: %s", error.what());
            QCoreApplication::exit(1);
        }
    });
}
