// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/cleanup/cleanupdialog.h"
#include "extensions/cleanup/frameinspectordialog.h"
#include "extensions/cleanup/framerepairwidget.h"
#include "src/docks/timelinedock.h"
#include "src/mainwindow.h"
#include "src/mltcontroller.h"
#include "src/player.h"
#include "src/settings.h"
#include "src/util.h"
#include <stdexcept>
#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableView>
#include <QTimer>
#include <QTreeWidget>
#include <QMouseEvent>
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
            check(QFile::copy(":/nanotank-cleanup/framerepair_vfr.py", work + "/framerepair_vfr.py"),
                  "extract tested companion");
            auto dock = window->timelineDock();
            check(QMetaObject::invokeMethod(dock, "load", Qt::DirectConnection, Q_ARG(bool, false)),
                  "timeline load");
            auto model = dock->model();
            model->createIfNeeded();
            const int track = model->bottomVideoTrackIndex();
            Mlt::Producer sourceProducer(MLT.profile(), "avformat", source.toUtf8().constData());
            const auto adaptive = qEnvironmentVariable("NANOTANK_FRAMEREPAIR_ADAPTIVE");
            const int clipIndex = adaptive.isEmpty() ? 0 : 1;
            if (clipIndex) {
                sourceProducer.set_in_and_out(0, 9);
                check(model->appendClip(track, sourceProducer, false) == 0, "append lead-in");
            }
            sourceProducer.set_in_and_out(clipIndex ? 3 : 0, 24);
            check(model->appendClip(track, sourceProducer, false) == clipIndex, "append source");
            dock->setSelection({QPoint(clipIndex, track)});
            const auto projectPath = work + "/framerepair-review.mlt";
            check(window->saveXML(projectPath), "save manual original project");
            if (!adaptive.isEmpty()) {
                window->undoStack()->setClean();
                window->setWindowModified(false);
                check(window->open(projectPath, nullptr, false, true), "open adaptive project");
                dock->setSelection({QPoint(clipIndex, track)});
            }
            const int undoCount = window->undoStack()->count();
            const auto originalClipXml = MLT.XML(model->getClipInfo(track, clipIndex)->producer);
            Extensions::CleanupDialog::openForSelection(window);
            auto cleanup = window->findChild<Extensions::CleanupDialog *>();
            check(cleanup, "cleanup");
            auto panel = cleanup->findChild<Extensions::FrameRepairWidget *>();
            check(panel, "FrameRepair panel integrated");
            cleanup->findChild<QTabWidget *>()->setCurrentWidget(panel);
            check(panel->m_method->currentData().toBool(), "adaptive method is the default");
            auto wait = [&] {
                QElapsedTimer timer;
                timer.start();
                while (panel->busy() && timer.elapsed() < 90000)
                    QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
                check(!panel->busy(), "worker timeout");
            };
            if (!adaptive.isEmpty()) {
                panel->m_analyze->click();
                check(panel->m_cancel->isEnabled(), "adaptive cancellation enabled");
                panel->m_cancel->click();
                wait();
                check(panel->m_analysis.isEmpty(), "cancelled report not published");
                panel->m_analyze->click();
                wait();
                check(panel->m_analysis["method"] == "adaptive",
                      qPrintable(panel->m_status->toPlainText()));
                const auto initial = panel->m_analysis;
                check(initial["visual"].toInt() > 0, "adaptive visual findings");
                panel->m_maxPeriod->setValue(149);
                panel->m_analyze->click();
                wait();
                check(panel->m_analysis["reused"].toBool()
                          && panel->m_analysis["marks"] == initial["marks"],
                      "changing search parameter reuses identical measurements");
                panel->m_cadenceMarks->click();
                QCoreApplication::processEvents();
                auto tree = panel->findChild<QTreeWidget *>("adaptiveCadenceMarks");
                check(tree && tree->topLevelItemCount() > 0, "adaptive findings open");
                const auto clipInfo = model->getClipInfo(track, clipIndex);
                bool clicked = false, predicted = false;
                for (int row = 0; row < tree->topLevelItemCount(); ++row) {
                    auto item = tree->topLevelItem(row);
                    predicted |= item->text(2).startsWith("◇");
                    if (clicked || !item->text(2).startsWith("●"))
                        continue;
                    const int frame = qRound(item->data(0, Qt::UserRole).toDouble()
                                             * MLT.profile().fps());
                    if (frame < clipInfo->frame_in || frame > clipInfo->frame_out)
                        continue;
                    tree->scrollToItem(item);
                    const auto point = QPoint(tree->visualItemRect(item).left() + 20,
                                              tree->visualItemRect(item).center().y());
                    check(tree->itemAt(point) == item, "target mark rendered at click point");
                    int requested = -1;
                    const auto connection = QObject::connect(dock, &TimelineDock::seeked,
                                                             [&requested](int position) { requested = position; });
                    const auto global = tree->viewport()->mapToGlobal(point);
                    QMouseEvent press(QEvent::MouseButtonPress, point, global,
                                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                    QApplication::sendEvent(tree->viewport(), &press);
                    QMouseEvent release(QEvent::MouseButtonRelease, point, global,
                                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                    QApplication::sendEvent(tree->viewport(), &release);
                    const int expected = clipInfo->start + frame - clipInfo->frame_in;
                    QElapsedTimer seekTimer;
                    seekTimer.start();
                    while (window->player()->position() != expected && seekTimer.elapsed() < 2500)
                        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
                    QObject::disconnect(connection);
                    check(requested == expected && dock->position() == expected,
                          qPrintable(QString("Trimmed seek expected %1, requested %2, timeline %3, player %4")
                                         .arg(expected).arg(requested).arg(dock->position())
                                         .arg(window->player()->position())));
                    clicked = true;
                }
                check(clicked, "clicked at least one visible visual finding");
                panel->m_cadenceViewer->hide();
                auto report = QJsonObject{{"worker_sha256", workerHash},
                                          {"adaptive", panel->m_analysis}, {"trimmed_seek", clicked},
                                          {"prediction_symbol", predicted}};
                if (adaptive == "repair") {
                    check(panel->m_autoClean->isEnabled(), qPrintable(panel->m_summary->text()));
                    panel->m_autoClean->click();
                    wait();
                    check(panel->m_adopt->isEnabled(), qPrintable(panel->m_outcome->text()));
                    check(window->undoStack()->count() == undoCount, "no implicit adoption");
                    panel->m_viewResult->click();
                    wait();
                    check(panel->m_resultBefore->pixmap().width() > 0
                              && panel->m_resultAfter->pixmap().width() > 0, "real result viewer");
                    panel->m_resultViewer->hide();
                    report.insert("compatibility", panel->m_repairData["compatibility"]);
                    report.insert("output", panel->m_repairData["output"]);
                    panel->m_adopt->click();
                    wait();
                    check(window->undoStack()->count() == undoCount + 1, "undoable adoption");
                    check(model->getClipInfo(track, clipIndex)->frame_in == 3, "repair preserves trim");
                    window->undoStack()->undo();
                    check(Util::GetFilenameFromProducer(
                              &model->getClipInfo(track, clipIndex)->producer->parent(), true) == source,
                          "undo restores the original clip");
                    window->undoStack()->redo();
                    check(Util::GetFilenameFromProducer(
                              &model->getClipInfo(track, clipIndex)->producer->parent(), true)
                              == report["output"].toString(), "redo restores the repaired clip");
                } else {
                    check(predicted && !panel->m_autoClean->isEnabled(),
                          "predictions are distinct and diagnosis-only");
                }
                QFile result(work + "/frame-gui.json");
                check(result.open(QIODevice::WriteOnly), "adaptive GUI result report");
                result.write(QJsonDocument(report).toJson());
                result.close();
                window->undoStack()->setClean();
                window->setWindowModified(false);
                window->close();
                return;
            }
            panel->m_method->setCurrentIndex(1); // Run the existing classic regressions unchanged.
            if (qEnvironmentVariableIsSet("NANOTANK_FRAMEREPAIR_PHASE2C")) {
                const auto mode = qEnvironmentVariable("NANOTANK_FRAMEREPAIR_PHASE2C");
                check(!panel->m_advanced->isVisible(), "advanced settings initially hidden");
                check(!panel->m_autoClean->isEnabled(), "automatic disabled before analysis");
                panel->m_analyze->click();
                wait();
                check(!panel->m_analysis.isEmpty(), qPrintable(panel->m_status->toPlainText()));
                panel->grab().save(work + "/cleanup-standard.png");
                panel->m_advancedButton->click();
                check(panel->m_advanced->isVisible(), "advanced accessible");
                check(panel->m_inspect->isEnabled(), "full inspector retained");
                panel->m_advancedButton->click();
                check(!panel->m_advanced->isVisible(), "advanced collapsible");
                if (mode == "clean") {
                    check(!panel->m_autoClean->isEnabled(),
                          "no automatic processing without recommendation");
                } else {
                    check(panel->m_autoClean->isEnabled(), "single automatic action enabled");
                    if (mode == "cfr") {
                        panel->m_experimental->setChecked(true);
                        panel->m_pattern->setCurrentIndex(1);
                        panel->m_phase->setValue(3);
                    } else {
                        panel->openInspector();
                        auto inspector = panel->m_inspector;
                        inspector->findChild<QSpinBox *>("inspectorIndex")->setValue(11);
                        inspector->findChild<QPushButton *>("inspectorKeep")->click();
                        inspector->hide();
                    }
                    bool defaultNo = false;
                    if (mode == "vfr") {
                        QTimer::singleShot(0, panel, [&defaultNo] {
                            if (auto box = qobject_cast<QMessageBox *>(
                                    QApplication::activeModalWidget())) {
                                defaultNo = box->standardButton(box->defaultButton())
                                            == QMessageBox::No;
                                box->reject();
                            }
                        });
                        panel->m_autoClean->click();
                        check(defaultNo && !panel->busy() && panel->m_repairData.isEmpty(),
                              "experimental cancellation creates no result");
                        QTimer::singleShot(0, panel, [] {
                            if (auto box = qobject_cast<QMessageBox *>(
                                    QApplication::activeModalWidget()))
                                box->button(QMessageBox::Yes)->click();
                        });
                    }
                    panel->m_autoClean->click();
                    wait();
                    check(!panel->m_repairData.isEmpty(),
                          qPrintable(panel->m_status->toPlainText()));
                    if (mode == "vfr")
                        check(panel->m_repairData["plan"].toObject()["removed"].toArray().size()
                                  == panel->m_analysis["suggested_drop"].toArray().size(),
                              "automatic ignores advanced draft decisions");
                    const auto compatibility = panel->m_repairData["compatibility"].toObject();
                    check(!compatibility.isEmpty(), qPrintable(panel->m_outcome->text()));
                    check(window->undoStack()->count() == undoCount,
                          "no automatic project adoption");
                    panel->grab().save(work + "/cleanup-result.png");
                    panel->m_viewResult->click();
                    wait();
                    check(panel->m_resultViewer && panel->m_resultBefore->pixmap().width() > 0
                              && panel->m_resultAfter->pixmap().width() > 0,
                          "actual result comparison decodes both images");
                    panel->m_resultViewer->grab().save(work + "/cleanup-result-comparison.png");
                    panel->m_resultViewer->hide();
                    QFile proof(work + "/compatibility.json");
                    check(proof.open(QIODevice::WriteOnly), "compatibility proof");
                    proof.write(QJsonDocument(compatibility).toJson());
                    proof.close();
                    if (mode == "vfr") {
                        check(!panel->m_adopt->isEnabled()
                                  && !compatibility["timeline_allowed"].toBool(),
                              "VFR adoption blocked regardless of matching sample positions");
                        panel->m_discard->click();
                        check(panel->m_repairData.isEmpty()
                                  && window->undoStack()->count() == undoCount,
                              "discard does not change project");
                    } else {
                        check(panel->m_adopt->isEnabled(),
                              qPrintable(QString::fromUtf8(QJsonDocument(compatibility).toJson())));
                        const auto previousOutput = panel->m_repairData["output"].toString();
                        panel->start("repair", previousOutput);
                        wait();
                        check(panel->m_repairData.isEmpty() && !panel->m_adopt->isEnabled(),
                              "failed new job cannot expose previous candidate");
                        panel->m_autoClean->click();
                        wait();
                        check(!panel->m_repairData.isEmpty() && panel->m_adopt->isEnabled(),
                              "automatic retry creates new candidate");
                        const auto output = panel->m_repairData["output"].toString();
                        if (compatibility["requires_confirmation"].toBool())
                            QTimer::singleShot(0, panel, [] {
                                if (auto box = qobject_cast<QMessageBox *>(
                                        QApplication::activeModalWidget()))
                                    box->button(QMessageBox::Yes)->click();
                            });
                        panel->m_adopt->click();
                        panel->cancel();
                        wait();
                        check(!panel->m_adopted && window->undoStack()->count() == undoCount,
                              "cancelled adoption cannot apply late result");
                        panel->startCompatibility();
                        wait();
                        check(panel->m_adopt->isEnabled(), "recheck after cancelled adoption");
                        if (compatibility["requires_confirmation"].toBool()) {
                            QTimer::singleShot(0, panel, [] {
                                if (auto box = qobject_cast<QMessageBox *>(
                                        QApplication::activeModalWidget()))
                                    box->reject();
                            });
                            panel->m_adopt->click();
                            check(window->undoStack()->count() == undoCount,
                                  "seek warning cancellation keeps original");
                            QTimer::singleShot(0, panel, [] {
                                if (auto box = qobject_cast<QMessageBox *>(
                                        QApplication::activeModalWidget()))
                                    box->button(QMessageBox::Yes)->click();
                            });
                        }
                        panel->m_adopt->click();
                        wait();
                        check(panel->m_adopted && window->undoStack()->count() == undoCount + 1,
                              "explicit undoable adoption");
                        auto clip = model->getClipInfo(track, 0);
                        check(clip->frame_in == 0 && clip->frame_count == 25, "trim preserved");
                        check(Util::GetFilenameFromProducer(&clip->producer->parent(), true)
                                  == output,
                              "selected clip uses repaired resource");
                        window->undoStack()->undo();
                        clip = model->getClipInfo(track, 0);
                        check(Util::GetFilenameFromProducer(&clip->producer->parent(), true)
                                  == source,
                              "adoption undo restores original");
                        window->undoStack()->redo();
                        clip = model->getClipInfo(track, 0);
                        check(Util::GetFilenameFromProducer(&clip->producer->parent(), true)
                                  == output,
                              "adoption redo");
                        check(window->saveXML(work + "/adopted.mlt"), "save adopted project");
                        window->undoStack()->setClean();
                        window->setWindowModified(false);
                        check(window->open(work + "/adopted.mlt", nullptr, false, true),
                              "reopen adopted project");
                        clip = dock->model()->getClipInfo(track, 0);
                        check(clip
                                  && Util::GetFilenameFromProducer(&clip->producer->parent(), true)
                                         == output,
                              "reopened repair resource");
                        check(clip->frame_in == 0 && clip->frame_count == 25, "reopened trim");
                        auto hashAt = [&](Mlt::Producer &p, int n) {
                            p.seek(n);
                            std::unique_ptr<Mlt::Frame> f(p.get_frame());
                            mlt_image_format format = mlt_image_rgb;
                            // Compare the original raster; codec-specific display scaling
                            // can differ by a rounding unit even with identical native pixels.
                            const auto video = panel->m_analysis["video"].toObject();
                            int width = video["width"].toInt(), height = video["height"].toInt();
                            const auto data = f->get_image(format, width, height);
                            check(data, "adopted image");
                            return QCryptographicHash::hash(
                                QByteArray::fromRawData(reinterpret_cast<const char *>(data),
                                                        width * height * 3),
                                QCryptographicHash::Sha256);
                        };
                        Mlt::Producer originalCut(MLT.profile(),
                                                  "xml-string",
                                                  originalClipXml.toUtf8().constData());
                        for (int n : {0, 5, 20})
                            check(hashAt(*clip->producer, n) == hashAt(originalCut, n),
                                  "reopened adopted clip frame identity");
                        MLT.seek(0);
                        MLT.play();
                        QElapsedTimer playback;
                        playback.start();
                        while (playback.elapsed() < 650)
                            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
                        MLT.pause();
                        check(MLT.producer()->position() > 0, "adopted project playback");
                    }
                }
                QFile report(work + "/frame-gui.json");
                check(report.open(QIODevice::WriteOnly), "2C report");
                report.write(
                    QJsonDocument(
                        QJsonObject{{"phase", "2C"},
                                    {"mode", mode},
                                    {"output",
                                     panel->m_analysis["last_output"].toObject()["output"]},
                                    {"compatibility",
                                     panel->m_analysis["last_output"].toObject()["compatibility"]},
                                    {"worker_sha256", workerHash},
                                    {"standard_workflow", true},
                                    {"advanced_retained", true},
                                    {"automatic_no_adoption", true},
                                    {"cancelled_adoption_safe", mode == "cfr"},
                                    {"result_review", mode != "clean"},
                                    {"explicit_adoption_undo_save_load", mode == "cfr"},
                                    {"vfr_gate", mode == "vfr"}})
                        .toJson());
                report.close();
                window->undoStack()->setClean();
                window->setWindowModified(false);
                window->close();
                return;
            }
            if (qEnvironmentVariableIsSet("NANOTANK_FRAMEREPAIR_PHASE2B")) {
                panel->m_analyze->click();
                wait();
                check(panel->m_analysis["phase"] == "2B",
                      qPrintable(panel->m_status->toPlainText()));
                check(panel->m_analysis["timeline_eligible"].toBool(), "VFR eligible AAC");
                panel->m_inspect->click();
                auto inspector = panel->m_inspector;
                check(inspector, "inspector opens");
                auto table = inspector->findChild<QTableView *>("inspectorFrames");
                check(table && table->model()->rowCount() == 120, "virtual original frame table");
                auto index = inspector->findChild<QSpinBox *>("inspectorIndex");
                index->setValue(11);
                auto button = [&](const char *name) {
                    auto b = inspector->findChild<QPushButton *>(name);
                    check(b, "inspector control");
                    b->click();
                };
                button("inspectorDrop");
                check(inspector->plan()["decisions"].toObject()["11"] == "drop",
                      "confirm duplicate");
                button("inspectorUndo");
                check(!inspector->plan()["decisions"].toObject().contains("11"), "local undo");
                button("inspectorRedo");
                check(inspector->plan()["decisions"].toObject()["11"] == "drop", "local redo");
                button("inspectorKeep");
                check(inspector->plan()["decisions"].toObject()["11"] == "keep", "reject duplicate");
                button("inspectorReset");
                check(inspector->plan()["decisions"].toObject().isEmpty(), "discard decisions");
                button("inspectorDrop");
                inspector->findChild<QCheckBox *>("inspectorRange")->setChecked(true);
                inspector->findChild<QDoubleSpinBox *>("inspectorStart")->setValue(.3);
                inspector->findChild<QDoubleSpinBox *>("inspectorEnd")->setValue(.6);
                button("inspector-timeline-plan");
                wait();
                check(panel->m_analysis["last_plan"].toObject()["removed"].toArray().contains(11),
                      qPrintable(panel->m_status->toPlainText()));
                button("inspector-frame-view");
                wait();
                inspector->grab().save(work + "/frame-inspector.png");
                button("inspector-vfr-preview");
                wait();
                check(!panel->m_previewData.isEmpty(), qPrintable(panel->m_status->toPlainText()));
                const auto output = work + "/gui-vfr-repaired.mp4";
                panel->start("vfr-repair", output);
                wait();
                check(QFile::exists(output), qPrintable(panel->m_status->toPlainText()));
                check(panel->m_repairData["audio_packets_identical"].toBool(),
                      "AAC packets and priming preserved");
                check(window->undoStack()->count() == undoCount,
                      "inspector decisions do not mutate project");
                Mlt::Producer originalFull(MLT.profile(), "avformat", source.toUtf8().constData());
                Mlt::Producer reopened(MLT.profile(), "avformat", output.toUtf8().constData());
                check(reopened.is_valid(), "reopen VFR through MLT");
                QJsonArray mltGridDifferences;
                for (int position : {0, 9, 10, 11, 12, 24, 49, 74, 98}) {
                    reopened.seek(position);
                    std::unique_ptr<Mlt::Frame> frame(reopened.get_frame());
                    check(frame && frame->is_valid(), "seek reopened VFR");
                    mlt_image_format format = mlt_image_rgb;
                    int width = 32, height = 24;
                    const auto pixels = frame->get_image(format, width, height);
                    check(pixels != nullptr, "decode seeked VFR image");
                    const auto actual = QCryptographicHash::hash(
                        QByteArray::fromRawData(reinterpret_cast<const char *>(pixels),
                                                width * height * 3),
                        QCryptographicHash::Sha256);
                    originalFull.seek(position);
                    std::unique_ptr<Mlt::Frame> originalFrame(originalFull.get_frame());
                    format = mlt_image_rgb;
                    width = 32;
                    height = 24;
                    const auto expectedPixels = originalFrame->get_image(format, width, height);
                    check(expectedPixels != nullptr, "decode reopened original comparison");
                    const bool same = actual
                                      == QCryptographicHash::hash(
                                          QByteArray::fromRawData(reinterpret_cast<const char *>(
                                                                      expectedPixels),
                                                                  width * height * 3),
                                          QCryptographicHash::Sha256);
                    if (!same)
                        mltGridDifferences.append(position);
                }
                reopened.set_in_and_out(10, 34);
                check(reopened.get_playtime() == 25, "trim reopened VFR");
                inspector->findChild<QCheckBox *>("inspectorExperimental")->setChecked(true);
                bool defaultNo = false;
                QTimer::singleShot(0, panel, [&defaultNo] {
                    if (auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                        defaultNo = box->standardButton(box->defaultButton()) == QMessageBox::No;
                        box->reject();
                    }
                });
                check(!panel->confirmExperimental() && defaultNo,
                      "2B explicit experimental consent");
                panel->m_threshold->setValue(.002);
                panel->requestTimeline("timeline-plan");
                check(!panel->busy() && panel->m_status->toPlainText().contains("Schwelle geändert"),
                      "stale threshold requires fresh analysis");
                panel->m_threshold->setValue(.001);
                inspector->findChild<QCheckBox *>("inspectorExperimental")->setChecked(false);
                button("inspector-frame-view");
                button("inspectorCancel");
                wait();
                check(panel->m_cancelled, "inspector processing cancellation");
                QFile report(work + "/frame-gui.json");
                check(report.open(QIODevice::WriteOnly), "2B report");
                report.write(
                    QJsonDocument(QJsonObject{{"phase", "2B"},
                                              {"result", output},
                                              {"worker_sha256", workerHash},
                                              {"inspector", true},
                                              {"cancellation", true},
                                              {"threshold_guard", true},
                                              {"experimental_consent", true},
                                              {"decisions_undo_redo_discard", true},
                                              {"range", true},
                                              {"preview", true},
                                              {"aac_repair", true},
                                              {"mlt_seek_trim_reopen", true},
                                              {"mlt_grid_image_differences", mltGridDifferences},
                                              {"mlt_exact_vfr_presentation_supported", false},
                                              {"project_unchanged", true}})
                        .toJson());
                report.close();
                inspector->close();
                window->undoStack()->setClean();
                window->setWindowModified(false);
                window->close();
                return;
            }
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
