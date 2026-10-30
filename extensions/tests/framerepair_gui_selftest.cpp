// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/cleanup/cleanupdialog.h"
#include "extensions/cleanup/framerepairwidget.h"
#include "src/docks/timelinedock.h"
#include "src/mainwindow.h"
#include "src/mltcontroller.h"
#include "src/settings.h"
#include <stdexcept>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCryptographicHash>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QTimer>
#include <QUndoStack>
void frameRepairSelfTest(MainWindow *window)
{
    QTimer::singleShot(800, window, [window] {
        auto check = [](bool ok, const char *text) {
            if (!ok)
                throw std::runtime_error(text);
        };
        try {
            const auto source = qEnvironmentVariable("NANOTANK_INTEGRATION_SOURCE");
            const auto work = qEnvironmentVariable("NANOTANK_INTEGRATION_WORK");
            QFile embedded(":/nanotank-cleanup/framerepair_worker.py");
            check(embedded.open(QIODevice::ReadOnly), "embedded worker");
            const auto workerHash = QString::fromLatin1(
                QCryptographicHash::hash(embedded.readAll(), QCryptographicHash::Sha256).toHex());
            check(QFile::copy(":/nanotank-cleanup/framerepair_worker.py",
                              work + "/tested_worker.py"),
                  "extract tested resource");
            auto dock = window->timelineDock();
            check(QMetaObject::invokeMethod(dock, "load", Qt::DirectConnection, Q_ARG(bool, false)),
                  "timeline load");
            auto model = dock->model();
            model->createIfNeeded();
            const int track = model->bottomVideoTrackIndex();
            Mlt::Producer sourceProducer(MLT.profile(), "avformat", source.toUtf8().constData());
            sourceProducer.set_in_and_out(0, 24);
            check(model->appendClip(track, sourceProducer, false) == 0, "append source");
            dock->setSelection({QPoint(0, track)});
            const int undoCount = window->undoStack()->count();
            check(window->saveXML(work + "/framerepair-review.mlt"), "save manual original project");
            Extensions::CleanupDialog::openForSelection(window);
            auto cleanup = window->findChild<Extensions::CleanupDialog *>();
            check(cleanup, "cleanup");
            auto panel = cleanup->findChild<Extensions::FrameRepairWidget *>();
            check(panel, "FrameRepair panel integrated");
            cleanup->findChild<QTabWidget *>()->setCurrentWidget(panel);
            auto wait = [&] {
                QElapsedTimer timer;
                timer.start();
                while (panel->busy() && timer.elapsed() < 90000)
                    QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
                check(!panel->busy(), "worker timeout");
            };
            check(!panel->m_repair->isEnabled(), "no repair before analysis");
            panel->start("analyze");
            wait();
            check(panel->m_analysis["eligible"].toBool(),
                  qPrintable(panel->m_status->toPlainText()));
            check(panel->m_analysis["pattern"].toObject()["output_rate"] == "30",
                  "detected 60 to 30");
            check(panel->m_repair->isEnabled(), "repair available after validated cadence");
            panel->start("preview");
            wait();
            check(!panel->m_previewData.isEmpty(), "precomputed comparison");
            panel->grab().save(work + "/framerepair.png");
            const auto output = work + "/gui-repaired.mkv";
            panel->start("repair", output);
            wait();
            check(QFile::exists(output) && !panel->m_repairData.isEmpty(),
                  qPrintable(panel->m_status->toPlainText()));
            check(QFile::exists(output + ".frames.jsonl"), "frame mapping");
            check(window->undoStack()->count() == undoCount, "no implicit project mutation");
            auto clip = model->getClipInfo(track, 0);
            check(clip->frame_in == 0 && clip->frame_count == 25, "clip trim unchanged");
            panel->m_experimental->setChecked(true);
            check(panel->m_pattern->isEnabled(), "manual mode controls");
            bool defaultNo = false;
            QTimer::singleShot(0, panel, [&defaultNo] {
                if (auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                    defaultNo = box->standardButton(box->defaultButton()) == QMessageBox::No;
                    box->reject();
                }
            });
            check(!panel->confirmExperimental() && defaultNo,
                  "experimental warning requires explicit consent");
            panel->m_experimental->setChecked(false);
            panel->start("analyze");
            panel->cancel();
            wait();
            check(panel->m_cancelled, "cancel worker");
            QFile report(work + "/frame-gui.json");
            check(report.open(QIODevice::WriteOnly), "report file");
            report.write(QJsonDocument(QJsonObject{{"result", output},
                                                   {"worker_sha256", workerHash},
                                                   {"integrated", true},
                                                   {"analysis", true},
                                                   {"preview", true},
                                                   {"repair", true},
                                                   {"project_unchanged", true},
                                                   {"cancellation", true}})
                             .toJson());
            report.close();
            window->undoStack()->setClean();
            window->setWindowModified(false);
            window->close();
        } catch (const std::exception &error) {
            qCritical("FrameRepair GUI: %s", error.what());
            QCoreApplication::exit(2);
        }
    });
}
