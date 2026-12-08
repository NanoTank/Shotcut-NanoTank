// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/cleanup/adaptivecadencewidget.h"
#include "extensions/cleanup/cleanupdialog.h"
#include "src/docks/timelinedock.h"
#include "src/mainwindow.h"
#include "src/mltcontroller.h"
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QPushButton>
#include <QTableView>
#include <QTabWidget>
#include <QTimer>
#include <QUndoStack>
#include <cstdio>
#include <stdexcept>

namespace {
void require(bool ok, const char *description)
{
    if (!ok)
        throw std::runtime_error(description);
}
}

void adaptiveCadenceSelfTest(MainWindow *window)
{
    QTimer::singleShot(800, window, [window] {
        try {
            const QDir work(qEnvironmentVariable("NANOTANK_INTEGRATION_WORK"));
            QFile input(work.filePath("cases.json"));
            require(input.open(QIODevice::ReadOnly), "case file");
            const auto cases = QJsonDocument::fromJson(input.readAll()).array();
            auto dock = window->timelineDock();
            require(QMetaObject::invokeMethod(dock, "load", Qt::DirectConnection, Q_ARG(bool, false)),
                    "load timeline");
            auto model = dock->model();
            model->createIfNeeded();
            const auto track = model->bottomVideoTrackIndex();
            QJsonArray rows;
            for (const auto &value : cases) {
                const auto test = value.toObject();
                const auto filename = work.filePath(test["file"].toString());
                Mlt::Producer source(MLT.profile(), "avformat", filename.toUtf8().constData());
                require(source.is_valid(), "valid fixture producer");
                source.set_in_and_out(0, qMin(23, source.get_length()-1));
                const int clip = model->appendClip(track, source, false);
                require(clip >= 0, "append video fixture");
                dock->setSelection({QPoint(clip, track)});
                const auto original = model->getClipInfo(track, clip);
                const auto media = original->producer->parent().get_producer();
                const auto in = original->frame_in;
                const auto out = original->frame_out;
                const auto start = original->start;
                const QString originalResource = QString::fromUtf8(original->producer->parent().get("resource"));
                const auto undoCount = window->undoStack()->count();
                Extensions::CleanupDialog::openForSelection(window);
                auto dialog = window->findChild<Extensions::CleanupDialog *>();
                require(dialog, "cleanup dialog open");
                auto panel = dialog->findChild<Extensions::AdaptiveCadenceWidget *>();
                require(panel && panel->isVisible() && dialog->findChild<QTabWidget *>()->currentWidget() == panel,
                        "visible standard cadence tab");
                auto button = [panel](const char *name) {
                    auto control = panel->findChild<QPushButton *>(QLatin1String(name));
                    require(control, name);
                    return control;
                };
                auto label = [panel](const char *name) {
                    auto control = panel->findChild<QLabel *>(QLatin1String(name));
                    require(control, name);
                    return control;
                };
                auto mode = panel->findChild<QComboBox *>("cadenceMode");
                require(mode && mode->currentData().toInt() == 0, "automatic default");
                mode->setCurrentIndex(mode->findData(test["mode"].toInt()));
                auto verify = button("cadenceVerify");
                auto plan = button("cadenceMakePlan");
                auto approve = button("cadenceApprove");
                require(!verify->isEnabled() && !plan->isEnabled() && !approve->isEnabled(), "initial stages locked");
                QJsonObject diagnosis;
                QObject::connect(panel, &Extensions::AdaptiveCadenceWidget::diagnosisReady,
                                 panel, [&diagnosis](const QJsonObject &report) { diagnosis = report; });
                QElapsedTimer elapsed;
                qint64 first = -1, maxGap = 0, lastHeartbeat = 0;
                int events = 0, evaluated = 0;
                bool requested = false, didCancel = false;
                const auto cancel = button("cadenceCancel");
                QMetaObject::Connection progress = QObject::connect(panel, &Extensions::AdaptiveCadenceWidget::progressChanged,
                    panel, [&](const QJsonObject &event) {
                        if (!elapsed.isValid())
                            return;
                        ++events;
                        evaluated = qMax(evaluated, event["evaluated_frames"].toInt());
                        const auto phase = event["phase"].toString();
                        if (phase == "hypothesis_formed" && first < 0)
                            first = elapsed.elapsed();
                        const auto manual = event["hypothesis"].toObject()["requested_gaps"].toArray();
                        if (!manual.isEmpty() && manual.first().toInt() == test["mode"].toInt())
                            requested = true;
                        if (test["cancel"].toBool() && phase == "decoding" && !didCancel) {
                            didCancel = true;
                            QTimer::singleShot(35, cancel, &QPushButton::click);
                        }
                    });
                QTimer heartbeat;
                heartbeat.setInterval(10);
                QObject::connect(&heartbeat, &QTimer::timeout, &heartbeat, [&] {
                    const auto now = elapsed.elapsed();
                    maxGap = qMax(maxGap, now-lastHeartbeat);
                    lastHeartbeat = now;
                });
                auto runStage = [&](const char *name, const QString &stage, bool success) {
                    auto action = button(name);
                    require(action->isEnabled(), name);
                    QEventLoop loop;
                    bool finished = false, ok = false;
                    const auto listener = QObject::connect(panel, &Extensions::AdaptiveCadenceWidget::stageFinished,
                        &loop, [&](const QString &actualStage, bool status) {
                            if (actualStage == stage) {
                                finished = true;
                                ok = status;
                                loop.quit();
                            }
                        });
                    const auto timer = new QTimer(&loop);
                    timer->setSingleShot(true);
                    QObject::connect(timer, &QTimer::timeout, &loop, &QEventLoop::quit);
                    timer->start(180000);
                    action->click();
                    if (!finished)
                        loop.exec();
                    QObject::disconnect(listener);
                    require(finished && !panel->busy(), "stage did not finish");
                    require(ok == success, "unexpected stage result");
                };
                elapsed.start();
                heartbeat.start();
                runStage("cadenceAnalyze", "quick", !test["cancel"].toBool());
                auto diagnosisLabel = label("cadenceDiagnosis");
                diagnosisLabel->repaint();
                const auto shown = elapsed.elapsed();
                heartbeat.stop();
                QObject::disconnect(progress);
                auto record = QJsonObject{{"case", test["name"]}, {"click_to_hypothesis_ms", first},
                    {"click_to_visible_diagnosis_ms", shown}, {"max_gui_timer_gap_ms", maxGap},
                    {"progress_events", events}, {"evaluated_frames", evaluated}};
                if (test["cancel"].toBool()) {
                    require(didCancel && diagnosis.isEmpty() && !verify->isEnabled() && button("cadenceAnalyze")->isEnabled(),
                            "cancel clears results and re-enables analysis");
                    runStage("cadenceAnalyze", "quick", true);
                    require(!diagnosis.isEmpty(), "restart after cancellation");
                } else {
                    require(diagnosisLabel->isVisible() && !diagnosisLabel->text().isEmpty() && events > 0 && evaluated > 0,
                            "visible diagnosis and measured progress");
                    require(verify->isEnabled() && !plan->isEnabled() && !approve->isEnabled(), "verification is explicit");
                    if (test["mode"].toInt() > 0)
                        require(requested, "manual hypothesis reached the worker");
                    const auto cadence = diagnosis["cadence"].toObject()["models"].toArray();
                    const auto period = test["period"].toString();
                    if (period.isEmpty()) {
                        require(cadence.isEmpty(), "intact or static source produced a cadence");
                    } else {
                        require(!cadence.isEmpty() && cadence.first().toObject()["period"].toString() == period,
                                "incorrect cadence");
                        require(first >= 0, "initial hypothesis event missing");
                        if (test["timed"].toBool())
                            require(first < 5000 && shown < 15000, "click-to-diagnosis performance goal");
                    }
                    require(cadence.size() <= 1, "more than one global cadence");
                    require(diagnosis["hypotheses"].toArray().size() <= 3, "too many cadence attempts");
                    if (test["wrong"].toBool()) {
                        const auto attempts = diagnosis["hypotheses"].toArray();
                        require(attempts.size() >= 2 && attempts.first().toObject()["decision"].toString().contains("contradicted"),
                                "incorrect manual hypothesis was not contradicted first");
                    }
                    if (test["repeat"].toBool()) {
                        const auto before = diagnosis["cadence"];
                        runStage("cadenceAnalyze", "quick", true);
                        require(diagnosis["cadence"] == before && !plan->isEnabled(), "repeat diagnosis consistency");
                    }
                    if (test["workflow"].toBool()) {
                        runStage("cadenceVerify", "verify", true);
                        require(!label("cadenceVerification")->text().isEmpty() && plan->isEnabled() && !approve->isEnabled(),
                                "verified state before planning");
                        runStage("cadenceMakePlan", "plan", true);
                        auto view = panel->findChild<QTableView *>("cadencePlan");
                        require(view && view->model()->rowCount() > 0 && !approve->isEnabled(), "unapproved native plan");
                        const auto index = view->model()->index(0, 0);
                        view->selectionModel()->select(index, QItemSelectionModel::Select | QItemSelectionModel::Rows);
                        runStage("cadenceApprove", "approve", true);
                        require(button("cadenceSave")->isEnabled(), "explicit approval ready to save");
                        record["approved_native_index"] = index.data().toInt();
                        record["proposed_slots"] = view->model()->rowCount();
                    }
                }
                const auto current = model->getClipInfo(track, clip);
                require(window->undoStack()->count() == undoCount && current && current->producer
                        && current->producer->parent().get_producer() == media && current->frame_in == in
                        && current->frame_out == out && current->start == start
                        && QString::fromUtf8(current->producer->parent().get("resource")) == originalResource,
                        "analysis modified timeline clip or its undo history");
                require(maxGap > 0 && maxGap < 500, "GUI event loop stalled during analysis");
                record["diagnosis"] = diagnosis;
                rows.append(record);
                dialog->close();
                QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
                QFile report(work.filePath("app-results.json"));
                require(report.open(QIODevice::WriteOnly | QIODevice::Truncate), "write AppImage test evidence");
                report.write(QJsonDocument(rows).toJson(QJsonDocument::Compact));
            }
            window->undoStack()->setClean();
            window->setWindowModified(false);
            window->close();
        } catch (const std::exception &error) {
            std::fprintf(stderr, "Adaptive cadence GUI test: %s\n", error.what());
            std::fflush(stderr);
            QCoreApplication::exit(2);
        }
    });
}
