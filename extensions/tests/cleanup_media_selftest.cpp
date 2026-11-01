// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/cleanup/cleanupdialog.h"
#include "extensions/cleanup/cleanupreport.h"
#include "src/docks/timelinedock.h"
#include "src/mainwindow.h"
#include "src/mltcontroller.h"
#include "src/settings.h"
#include <stdexcept>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTimer>
#include <QUndoStack>

void cleanupSelfTest(MainWindow *window)
{
    QTimer::singleShot(800, window, [window] {
        auto require = [](bool ok, const char *message) {
            if (!ok)
                throw std::runtime_error(message);
        };
        try {
            auto modalCloser = new QTimer(window);
            QObject::connect(modalCloser, &QTimer::timeout, window, [] {
                for (auto widget : QApplication::topLevelWidgets())
                    if (auto box = qobject_cast<QMessageBox *>(widget)) {
                        qWarning() << "Test dialog:" << box->text();
                        box->reject();
                    }
            });
            modalCloser->start(100);
            const auto work = qEnvironmentVariable("NANOTANK_INTEGRATION_WORK");
            const auto source = qEnvironmentVariable("NANOTANK_INTEGRATION_SOURCE");
            Settings.setTimelineRipple(false);
            auto dock = window->timelineDock();
            require(QMetaObject::invokeMethod(dock, "load", Qt::DirectConnection, Q_ARG(bool, false)),
                    "timeline load");
            auto model = dock->model();
            model->createIfNeeded();
            const int track = model->bottomVideoTrackIndex();
            Mlt::Producer producer(MLT.profile(), "avformat", source.toUtf8().constData());
            require(producer.is_valid(), "source valid");
            producer.set_in_and_out(0, 24);
            require(model->appendClip(track, producer, false) == 0, "append clip");
            dock->setSelection({QPoint(0, track)});
            Extensions::CleanupDialog::openForSelection(window);
            auto dialog = window->findChild<Extensions::CleanupDialog *>();
            if (dialog)
                dialog->findChild<QTabWidget *>()->setCurrentIndex(1);
            require(dialog, "cleanup dialog");
            qInfo("Cleanup selftest: analyze");
            dialog->analyze();
            auto wait = [&] {
                QElapsedTimer timer;
                timer.start();
                while (!dialog->m_analyze->isEnabled() && timer.elapsed() < 30000)
                    QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
                require(dialog->m_analyze->isEnabled(), "async timeout");
            };
            wait();
            require(dialog->m_complete, "analysis complete");
            require(dialog->m_frames > 0 && dialog->m_video >= 0, "video timestamps");
            const auto unchangedReport = QJsonDocument(dialog->m_report).toJson();
            require(!dialog->m_detailsButton->isChecked()
                        && dialog->m_diagnosis->currentIndex() == 0,
                    "compact view by default");
            require(!dialog->m_text->toPlainText().contains("findings_de")
                        && dialog->m_text->toPlainText().contains("Nicht untersucht"),
                    "compact German summary without JSON");
            const auto initialSize = dialog->size();
            dialog->m_detailsButton->click();
            require(dialog->m_diagnosis->currentIndex() == 1
                        && dialog->m_detailsButton->text() == "Details ausblenden"
                        && dialog->m_details->toPlainText().contains("Zeitstempelmessung"),
                    "details toggle");
            require(dialog->size() == initialSize, "details preserve dialog geometry");
            dialog->grab().save(work + "/details.png");
            dialog->m_copyButton->click();
            require(QJsonDocument::fromJson(qApp->clipboard()->text().toUtf8()).toJson()
                        == unchangedReport,
                    "clipboard preserves complete report");
            dialog->m_rawButton->click();
            auto raw = dialog->findChild<QPlainTextEdit *>("cleanupRawReport");
            require(raw
                        && QJsonDocument::fromJson(raw->toPlainText().toUtf8()).toJson()
                               == unchangedReport,
                    "raw view preserves complete report");
            raw->window()->close();
            dialog->m_detailsButton->click();
            require(dialog->m_diagnosis->currentIndex() == 0
                        && dialog->m_detailsButton->text() == "Details anzeigen",
                    "details collapse");
            require(QJsonDocument(dialog->m_report).toJson() == unchangedReport,
                    "presentation never mutates diagnostics");
            QJsonObject normalVideo{{"width", 1920},
                                    {"height", 1080},
                                    {"sample_aspect_ratio", "1:1"},
                                    {"display_aspect_ratio", "16:9"},
                                    {"r_frame_rate", "25/1"},
                                    {"avg_frame_rate", "25/1"}};
            QJsonObject measured{{"complete", true},
                                 {"non_monotonic", 0},
                                 {"missing", 0},
                                 {"variable_spacing_indication", false}};
            QJsonObject sample{{"selected_video", normalVideo}, {"timestamps", measured}};
            require(Extensions::cleanupPresentation(sample).summary.startsWith(
                        "Untersuchte Messwerte unauffällig"),
                    "normal limited to measured scope");
            measured.insert("non_monotonic", 2);
            sample.insert("timestamps", measured);
            require(Extensions::cleanupPresentation(sample).summary.startsWith("Probleme erkannt")
                        && Extensions::cleanupPresentation(sample).summary.contains(
                            "keine Reparatur"),
                    "timing problem and honest recommendation");
            require(Extensions::cleanupPresentation(QJsonObject())
                        .details.contains("Nicht untersucht"),
                    "missing data not reported healthy");
            dialog->m_aspect->setCurrentIndex(3);
            dialog->m_custom->setText("0:0");
            require(dialog->targetDar() == 0, "invalid DAR");
            dialog->m_custom->setText("2.39:1");
            require(dialog->targetDar() > 2.38, "free DAR");
            dialog->m_aspect->setCurrentIndex(1);
            qInfo("Cleanup selftest: preview");
            dialog->preview();
            wait();
            dialog->grab().save(work + "/comparison.png");
            require(QFile::exists(dialog->m_temp.filePath("before.png"))
                        && QFile::exists(dialog->m_temp.filePath("after.png")),
                    "comparison images");
            auto info = model->getClipInfo(track, 0);
            const int originalIn = info->frame_in, originalCount = info->frame_count;
            const double oldSar = info->producer->parent().get_double("force_aspect_ratio");
            QFile before(work + "/snapshot-before.mlt");
            require(before.open(QIODevice::WriteOnly), "snapshot write");
            before.write(dialog->m_snapshot.toUtf8());
            before.close();
            QFile now(work + "/snapshot-now.mlt");
            require(now.open(QIODevice::WriteOnly), "snapshot write now");
            now.write(MLT.XML(info->producer).toUtf8());
            now.close();
            qInfo("Cleanup selftest: apply");
            dialog->apply();
            qInfo() << "Cleanup apply result:" << dialog->m_text->toPlainText().right(500);
            require(!dialog->m_apply->isEnabled(), "correction applied");
            dialog->m_copyButton->click();
            require(QJsonDocument::fromJson(qApp->clipboard()->text().toUtf8()).toJson()
                        == QJsonDocument(dialog->m_report).toJson(),
                    "clipboard includes project correction");
            info = model->getClipInfo(track, 0);
            const double expected = (16. / 9) * dialog->m_height / dialog->m_width;
            require(qAbs(info->producer->parent().get_double("force_aspect_ratio") - expected)
                        < .000001,
                    "project SAR");
            require(info->frame_in == originalIn && info->frame_count == originalCount,
                    "trim preserved");
            window->undoStack()->undo();
            info = model->getClipInfo(track, 0);
            require(qAbs(info->producer->parent().get_double("force_aspect_ratio") - oldSar)
                        < .000001,
                    "undo");
            window->undoStack()->redo();
            info = model->getClipInfo(track, 0);
            require(qAbs(info->producer->parent().get_double("force_aspect_ratio") - expected)
                        < .000001,
                    "redo");
            require(window->saveXML(work + "/corrected.mlt"), "save project");
            require(window->open(work + "/corrected.mlt", nullptr, false, true), "reopen project");
            info = dock->model()->getClipInfo(track, 0);
            require(info
                        && qAbs(info->producer->parent().get_double("force_aspect_ratio") - expected)
                               < .000001,
                    "reopened SAR");
            MLT.seek(0);
            MLT.play();
            QElapsedTimer playback;
            playback.start();
            while (playback.elapsed() < 650)
                QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            MLT.pause();
            require(MLT.producer()->position() > 0, "playback advances");
            const auto completedReport = dialog->m_report;
            dialog->analyze();
            dialog->reject();
            wait();
            require(!dialog->m_complete && dialog->m_process.state() == QProcess::NotRunning,
                    "cancel stops analysis");
            dialog->m_report = completedReport;
            dialog->m_report.insert("qt_checks",
                                    "analyse, freie Eingabe, Vorschau, Projektkorrektur, Trim, "
                                    "Undo, Redo, Speichern/Laden, Wiedergabe, Abbruch");
            QFile report(work + "/cleanup.json");
            require(report.open(QIODevice::WriteOnly), "report");
            report.write(QJsonDocument(dialog->m_report).toJson());
            report.close();
            window->undoStack()->setClean();
            window->setWindowModified(false);
            window->close();
        } catch (const std::exception &error) {
            qCritical("Cleanup selftest: %s", error.what());
            QCoreApplication::exit(2);
        }
    });
}
