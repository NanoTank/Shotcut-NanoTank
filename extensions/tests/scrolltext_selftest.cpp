// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
// Minimal real application test; no SpeedZoom test hooks or state are reused.
#include "mainwindow.h"
#include "jobqueue.h"
#include "jobs/encodejob.h"
#include "settings.h"
#include <QDomDocument>
#include <QFileInfo>
#include "openotherdialog.h"
#include "mltcontroller.h"
#include "videowidget.h"
#include "docks/timelinedock.h"
#include "models/multitrackmodel.h"
#include "extensions/scrolltext/scrolltextproducerwidget.h"
#include <QApplication>
#include <QFile>
#include <QTimer>
#include <QTreeWidget>
#include <stdexcept>

static void require(bool value, const char *message)
{
    if (!value) throw std::runtime_error(message);
}
static void exportProject(MainWindow *window, const QString &path)
{
    QFile input(path);
    require(input.open(QIODevice::ReadOnly), "read project for export");
    QDomDocument xml;
    require(bool(xml.setContent(input.readAll())), "export XML");
    const QString output = path + ".queued.mkv";
    auto consumer = xml.createElement("consumer");
    consumer.setAttribute("mlt_service", "avformat");
    consumer.setAttribute("target", output);
    consumer.setAttribute("vcodec", "ffv1");
    consumer.setAttribute("pix_fmt", "bgra");
    consumer.setAttribute("acodec", "pcm_s16le");
    consumer.setAttribute("real_time", "-1");
    consumer.setAttribute("threads", "1");
    xml.documentElement().insertAfter(consumer, xml.elementsByTagName("profile").at(0));
    auto *job = new EncodeJob(output, xml.toString(), 25, 1, QThread::NormalPriority);
    QObject::connect(job, qOverload<AbstractJob *, bool, QString>(&AbstractJob::finished),
                     window, [window, path, job, output](AbstractJob *, bool success, const QString &) {
        QFile log(path + ".job.log");
        if (log.open(QIODevice::WriteOnly)) log.write(job->log().toUtf8());
        QFile marker(path + ".passed");
        if (!success || job->exitCode() || job->exitStatus() != QProcess::NormalExit
            || !QFileInfo(output).isFile() || !marker.open(QIODevice::WriteOnly)) {
            qCritical("ScrollText: queued export failed");
            QApplication::exit(1);
            return;
        }
        marker.write("PASS: Open Other/native properties/two tracks/split/trim/save/reopen/preview/EncodeJob export\n");
        window->setWindowModified(false);
        QApplication::exit(0);
    });
    JOBS.add(job);
    JOBS.resume();
}
void scrolltextSelfTest(MainWindow *window)
{
    QTimer::singleShot(500, window, [window] {
        try {
            MLT.setProfile("atsc_1080p_25");
            MLT.profile().set_width(320);
            MLT.profile().set_height(180);
            MLT.updatePreviewProfile();
            OpenOtherDialog dialog(window);
            auto *tree = dialog.findChild<QTreeWidget *>("treeWidget");
            require(tree, "generator tree");
            const auto entries = tree->findItems("ScrollText", Qt::MatchExactly | Qt::MatchRecursive);
            require(entries.size() == 1, "ScrollText registered in Open Other");
            tree->setCurrentItem(entries.first());
            require(qobject_cast<ScrollTextProducerWidget *>(dialog.currentWidget()), "own source widget");
            std::unique_ptr<Mlt::Producer> text(dialog.newProducer(MLT.profile()));
            require(text && text->is_valid(), "dialog creates native source");
            auto dock = window->timelineDock();
            dock->show();
            require(QMetaObject::invokeMethod(dock, "load", Qt::DirectConnection, Q_ARG(bool, false)),
                    "timeline view");
            auto model = dock->model();
            model->createIfNeeded();
            int lower = model->bottomVideoTrackIndex();
            const QByteArray background = qgetenv("SCROLLTEXT_SELFTEST_BACKGROUND");
            Mlt::Producer video(MLT.profile(), "avformat", background.constData());
            require(video.is_valid(), "background video");
            video.set_in_and_out(0, 99);
            require(model->appendClip(lower, video, false) == 0, "video on lower track");
            const int upper = model->addVideoTrack();
            text->set_in_and_out(0, 99);
            require(model->appendClip(upper, *text, false) == 0, "native clip on upper track");
            model->splitClip(upper, 0, 50);
            auto right = model->getClipInfo(upper, 1);
            require(right && right->frame_in == 50, "split retains source In");
            require(model->trimClipIn(upper, 1, 5, false, false) >= 0, "trim right cut");
            right = model->getClipInfo(upper, 2);
            require(right && right->frame_in == 55, "trim retains source phase");
            require(model->trimClipIn(upper, 2, -5, false, false) >= 0, "restore trim");
            right = model->getClipInfo(upper, 1);
            require(right && right->frame_in == 50, "restored phase");
            require(qobject_cast<ScrollTextProducerWidget *>(window->loadProducerWidget(right->producer)),
                    "native properties dispatch");
            const QString output = qEnvironmentVariable("SCROLLTEXT_SELFTEST_OUTPUT");
            require(!output.isEmpty() && window->saveXML(output, false), "save normal Shotcut project");
            window->setWindowModified(false);
            require(window->open(output), "reopen normal project");
            QTimer::singleShot(500, window, [window, upper, output] {
                try {
                    auto info = window->timelineDock()->model()->getClipInfo(upper, 1);
                    require(info && info->producer && info->frame_in == 50, "reopened split phase");
                    require(qobject_cast<ScrollTextProducerWidget *>(window->loadProducerWidget(info->producer)),
                            "reopened properties");
                    auto count = std::make_shared<int>(0);
                    auto *videoWidget = qobject_cast<Mlt::VideoWidget *>(MLT.videoWidget());
                    require(videoWidget, "video preview widget");
                    QObject::connect(videoWidget, &Mlt::VideoWidget::frameDisplayed, window,
                                     [count](const SharedFrame &) { ++*count; });
                    MLT.seek(50);
                    MLT.play();
                    QTimer::singleShot(800, window, [window, output, count] {
                        MLT.pause();
                        if (*count == 0) {
                            qCritical("ScrollText: preview delivered no frames");
                            QApplication::exit(1);
                            return;
                        }
                        try {
                            exportProject(window, output);
                        } catch (const std::exception &e) {
                            qCritical("ScrollText queued export: %s", e.what());
                            QApplication::exit(1);
                        }
                    });
                } catch (const std::exception &e) {
                    qCritical("ScrollText application test: %s", e.what());
                    QApplication::exit(1);
                }
            });
        } catch (const std::exception &e) {
            qCritical("ScrollText application test: %s", e.what());
            QApplication::exit(1);
        }
    });
}
