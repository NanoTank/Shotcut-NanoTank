/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#include "commands/timelinecommands.h"
#include "docks/encodedock.h"
#include "docks/timelinedock.h"
#include "extensions/timeline/clipanchor.h"
#include "jobqueue.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "multiaudioimport.h"
#include "settings.h"

#include <MltChain.h>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QEventLoop>
#include <QFileDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>
#include <QUndoStack>
#include <stdexcept>

namespace {
void require(bool condition, const QString &message)
{
    if (!condition)
        throw std::runtime_error(message.toStdString());
}

void settle()
{
    QEventLoop loop;
    QTimer::singleShot(120, &loop, &QEventLoop::quit);
    loop.exec();
}
}

void chapterImportSelfTest(MainWindow *window)
{
    QTimer::singleShot(500, window, [window] {
        try {
            const auto work = qEnvironmentVariable("NANOTANK_INTEGRATION_WORK");
            const auto project = work + "/imported.mlt";
            auto dock = window->timelineDock();
            auto model = dock->model();
            auto markers = dock->markersModel();
            auto stack = window->undoStack();
            dock->show();
            require(QMetaObject::invokeMethod(dock, "load", Qt::DirectConnection, Q_ARG(bool, false)),
                    "load timeline");
            MLT.profile().set_width(160);
            MLT.profile().set_height(90);
            model->createIfNeeded();
            const auto track = model->bottomVideoTrackIndex();
            const auto sourceXml = [&](const QString &name) {
                Mlt::Chain source(MLT.profile(), "avformat", qUtf8Printable(work + '/' + name));
                require(source.is_valid(), name);
                return MLT.XML(&source);
            };
            const auto append = [&](const QString &name) {
                stack->push(new Timeline::AppendCommand(*model, track, sourceXml(name), true));
            };
            append("plain.mkv");
            require(markers->getMarkers().isEmpty(), "no chapters on plain source");
            append("cfr.mp4");
            require(markers->getMarkers().size() == 3 && markers->getMarker(0).start >= 75,
                    "MP4 append maps chapters to clip position");
            stack->undo();
            require(markers->getMarkers().isEmpty(), "undo MP4");
            stack->redo();
            require(markers->getMarkers().size() == 3, "redo MP4");
            stack->undo();
            stack->push(new Timeline::InsertCommand(*model, *markers, track, 0, sourceXml("cfr.mov")));
            require(markers->getMarkers().size() == 3, "MOV insert");
            stack->undo();
            require(markers->getMarkers().isEmpty(), "undo MOV");
            stack->undo();

            const QStringList titles{QStringLiteral("Auftakt – Grüße 東京 #; 100%"),
                                     QStringLiteral("Überblick & Musik"),
                                     QStringLiteral("Schluss – Épilog")};
            append("audio-lead.mkv");
            require(markers->getMarkers().size() == 3 && markers->getMarker(0).text == titles[0]
                        && markers->getMarker(0).start == 0,
                    "chapter retains its title when video starts after audio");
            stack->undo();

            bool selectedStreams = false;
            QTimer importChoice;
            QObject::connect(&importChoice, &QTimer::timeout, window, [&] {
                auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                auto mode = dialog ? dialog->findChild<QComboBox *>("multiAudioImportMode") : nullptr;
                if (!mode)
                    return;
                mode->setCurrentIndex(1);
                dialog->findChild<QCheckBox *>("multiAudioImportAssign")->setChecked(true);
                selectedStreams = true;
                dialog->accept();
            });
            auto xml = sourceXml(qEnvironmentVariable("NANOTANK_CHAPTER_IMPORT_SOURCE"));
            importChoice.start(15);
            require(MultiAudio::import(*dock, xml, track, 0, MultiAudio::Placement::Append)
                        && selectedStreams, "actual multi-audio import");
            importChoice.stop();
            require(markers->getMarkers().size() == 3, "only video carries imported chapters");
            for (const auto &marker : markers->getMarkers())
                require(marker.chapter && marker.clipBound && marker.active && marker.importedChapter
                            && marker.preciseChapterTiming && marker.end == marker.start
                            && marker.color == Settings.markerColor(),
                        "import uses the normal point marker appearance with a clip binding");
            for (int index = 0; index < titles.size(); ++index)
                require(markers->getMarker(index).text == titles[index], "imported Unicode title");
            markers->append({"Manual", 61, 61, Settings.markerColor()});
            auto manual = markers->getMarker(3);
            manual.chapter = true;
            markers->update(3, manual);
            const auto imported = markers->getMarker(0);
            require(manual.color == imported.color && manual.end - manual.start == imported.end - imported.start
                        && manual.clipBound == imported.clipBound && manual.chapter == imported.chapter,
                    "manual and imported chapters share color and point presentation");
            stack->undo();
            stack->undo();
            stack->undo();
            require(markers->getMarkers().isEmpty(), "undo whole multi-audio import");
            stack->redo();
            require(markers->getMarkers().size() == 3, "redo restores chapters once");

            int videoRow = -1;
            const auto chapterClip = markers->getMarker(0).clipId;
            for (int row = 0; row < model->rowCount(); ++row) {
                const auto clip = model->getClipInfo(row, 0);
                if (clip && ClipAnchor::identity(*clip->producer) == chapterClip) {
                    videoRow = row;
                    break;
                }
            }
            require(videoRow >= 0, "locate the imported video by its anchor");
            const auto initialStart = markers->getMarker(0).start;
            auto move = new Timeline::MoveClipCommand(*dock, 0, 4, false);
            move->addClip(videoRow, 0);
            stack->push(move);
            require(markers->getMarker(0).start == initialStart + 4, "chapter moves with video clip");
            stack->undo();
            stack->push(new Timeline::TrimClipInCommand(*model, *markers, videoRow, 0, initialStart + 2, true));
            require(!markers->getMarker(0).active, "trim makes out-of-range chapter inactive");
            stack->undo();
            require(markers->getMarker(0).active, "undo trim restores chapter");
            require(window->saveXML(project), "save imported chapters");
            window->setWindowModified(false);
            require(window->open(project, nullptr, false, true), "open imported project");
            settle();

            auto encode = window->findChild<EncodeDock *>();
            encode->show();
            auto from = encode->findChild<QComboBox *>("fromCombo");
            auto format = encode->findChild<QComboBox *>("formatCombo");
            auto embed = encode->findChild<QCheckBox *>("embedChaptersCheckBox");
            auto button = encode->findChild<QPushButton *>("encodeButton");
            auto videoCopy = encode->findChild<QCheckBox *>("videoStreamCopy");
            auto audioCopy = encode->findChild<QCheckBox *>("audioStreamCopy");
            format->setCurrentIndex(format->findData("matroska"));
            from->setCurrentIndex(from->findData("timeline"));
            require(markers->getMarkers().size() == 3 && embed->isEnabled() && embed->isChecked(),
                    "reopen without duplication, automatically enable chapters");
            videoCopy->setChecked(true);
            audioCopy->setChecked(true);

            const auto run = [&](const QString &file) {
                const auto target = work + '/' + file;
                bool success = false;
                bool finished = false;
                QString rejection;
                QEventLoop loop;
                QObject::connect(&JOBS, &JobQueue::jobAdded, &loop, [&] {
                    auto job = JOBS.jobFromIndex(JOBS.index(JOBS.rowCount() - 1, 0));
                    if (!job || job->objectName() != target)
                        return;
                    QObject::connect(job, &AbstractJob::finished, &loop,
                                     [&](AbstractJob *result, bool ok, const QString &) {
                        finished = true;
                        success = ok;
                        QFile log(target + ".log");
                        if (log.open(QIODevice::WriteOnly))
                            log.write(result->log().toUtf8());
                        loop.quit();
                    });
                });
                QTimer dialogs;
                QObject::connect(&dialogs, &QTimer::timeout, &loop, [&] {
                    if (auto dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget())) {
                        dialog->selectFile(target);
                        if (auto field = dialog->findChild<QLineEdit *>("fileNameEdit"))
                            field->setText(target);
                        QMetaObject::invokeMethod(dialog, "accept");
                    } else if (auto message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                        rejection = message->text();
                        message->accept();
                        loop.quit();
                    }
                });
                dialogs.start(20);
                button->click();
                if (!finished && rejection.isEmpty()) {
                    QTimer::singleShot(25000, &loop, &QEventLoop::quit);
                    loop.exec();
                }
                require(success, file + ' ' + rejection);
            };
            for (int index = 0; index < titles.size(); ++index)
                require(markers->getMarker(index).text == titles[index], "Unicode title after reopening");
            run("unchanged.mkv");
            auto first = markers->getMarker(0);
            first.text = "Renamed";
            markers->update(0, first);
            auto second = markers->getMarker(1);
            markers->move(1, second.start + 2, second.end + 2);
            stack->undo();
            require(markers->getMarker(1).start == second.start, "undo marker move");
            stack->redo();
            require(markers->getMarker(1).start == second.start + 2, "redo marker move");
            markers->remove(2);
            const auto newRow = markers->getMarkers().size();
            markers->append({"New", 60, 60, Qt::red});
            auto added = markers->getMarker(newRow);
            added.chapter = true;
            markers->update(newRow, added);
            run("edited.mkv");

            embed->click();
            require(!embed->isChecked(), "manual chapter export opt-out");
            require(window->saveXML(project), "save edited chapter project");
            window->setWindowModified(false);
            require(window->open(project, nullptr, false, true), "reopen edited project");
            settle();
            from->setCurrentIndex(from->findData("timeline"));
            format->setCurrentIndex(format->findData("matroska"));
            require(markers->getMarkers().size() == 3 && markers->getMarker(0).text == "Renamed"
                        && markers->getMarker(2).text == "New" && !embed->isChecked(),
                    "edited markers and manual opt-out survive project reopening");
            videoCopy->setChecked(true);
            audioCopy->setChecked(true);
            run("disabled.mkv");
            embed->click();
            markers->clear();
            require(!embed->isChecked() && !embed->isEnabled(), "no markers disables chapter export");
            stack->undo();
            require(embed->isChecked(), "restoring chapters re-enables export");
            append("plain.mkv");
            settle();
            require(embed->isChecked() && markers->getMarkers().size() == 3,
                    "clip without chapters leaves other chapters intact");

            QFile passed(work + "/passed");
            require(passed.open(QIODevice::WriteOnly), "write pass marker");
            passed.write("passed\n");
            passed.close();
            stack->setClean();
            window->setWindowModified(false);
            window->close();
        } catch (const std::exception &error) {
            qCritical("Chapter import selftest: %s", error.what());
            QCoreApplication::exit(1);
        }
    });
}
