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
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QClipboard>
#include <QRadioButton>
#include <QSpinBox>
#include <QLabel>
#include <QLayout>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTabWidget>
#include <QTextBrowser>
#include <QToolButton>
#include <QTimer>
#include <QTranslator>
#include <QUndoStack>

#include <algorithm>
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
                    if (auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                        auto body = dialog->findChild<QTextBrowser *>();
                        const auto labels = dialog->findChildren<QLabel *>();
                        const auto contents = body ? body->toPlainText() : QString();
                        const auto hasLogo = std::any_of(labels.cbegin(), labels.cend(),
                            [](QLabel *label) { return !label->pixmap().isNull(); });
                        const auto hasBuildName = std::any_of(labels.cbegin(), labels.cend(),
                            [](QLabel *label) { return label->text().contains("NanoTank – Unofficial Build"); });
                        verified = dialog->windowTitle().contains("Shotcut")
                                   && !dialog->windowTitle().contains("NanoTank") && hasLogo
                                   && hasBuildName && contents.contains(text)
                                   && contents.contains(extension)
                                   && contents.contains("GNU General Public License v3.0")
                                   && contents.contains("Copyright © 2011-2026");
                        dialog->accept();
                    }
                });
                about->trigger();
                require(verified, "About dialog text, original title, icon and license");
            };
            checkAbout("NanoTank develops these extensions independently",
                       "Multi-audio import and custom output mixes");
            QTranslator german;
            require(german.load("shotcut_de", QmlApplication::dataDir().filePath("shotcut/translations")),
                    "German translator");
            qApp->installTranslator(&german);
            checkAbout("NanoTank entwickelt diese Erweiterungen unabhängig",
                       "Multi-Audio-Import und individuelle Ausgabemischungen");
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
            auto group = encode->findChild<QWidget *>("audioOutputsGroup");
            auto scroll = encode->findChild<QScrollArea *>("scrollArea");
            auto tabs = encode->findChild<QTabWidget *>("tabWidget");
            auto advancedButton = encode->findChild<QPushButton *>("advancedButton");
            auto list = group ? group->findChild<QWidget *>("audioOutputList") : nullptr;
            require(group && scroll && tabs && advancedButton && list
                        && group->findChildren<QAbstractScrollArea *>().isEmpty(),
                    "audio overview uses only the main export scroll area");
            if (!tabs->isVisible())
                advancedButton->click();
            tabs->setCurrentWidget(group);
            encode->setFloating(true);
            encode->resize(650, 620);
            pump();
            const auto savedDockSize = encode->size();
            encode->setFloating(false);
            encode->setFloating(true);
            pump();
            require(encode->size() == savedDockSize, "floating export dock restores its size");
            const auto outputRow = [&](int i) {
                return group->findChild<QWidget *>(QStringLiteral("audioOutputRow%1").arg(i));
            };
            const auto rowCount = [&] { return list->layout()->count(); };
            const auto selectRow = [&](int i, QEvent::Type type = QEvent::MouseButtonPress) {
                auto row = outputRow(i);
                require(row, "output row for mouse event");
                const auto point = row->rect().center();
                QMouseEvent event(type, point, row->mapToGlobal(point), Qt::LeftButton,
                                  Qt::LeftButton, Qt::NoModifier);
                QCoreApplication::sendEvent(row, &event);
            };
            const auto editor = [&] {
                auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                require(dialog && dialog->objectName() == "audioOutputDialog"
                            && dialog->isVisible(), "one modal track dialog");
                return dialog;
            };
            const auto openTrack = [&](int i) {
                auto row = outputRow(i);
                require(row, "editable audio track");
                row->findChild<QPushButton *>("audioOutputEdit")->click();
                return editor();
            };
            const auto applyTrack = [&](QDialog *dialog) {
                dialog->findChild<QPushButton *>("audioOutputApply")->click();
                pump();
                require(!QApplication::activeModalWidget(), "Apply returns to the track overview");
            };
            const auto screenshot = [&](const char *name, QWidget *widget) {
                if (qEnvironmentVariableIsSet("NANOTANK_MULTI_AUDIO_SCREENSHOTS"))
                    require(widget->grab().save(work + '/' + name), "save audio GUI screenshot");
            };
            auto start = encode->findChild<QPushButton *>("encodeButton");
            require(format && from && video && audio && embed && start, "UI controls");
            from->setCurrentIndex(from->findData("timeline"));
            pump();
            require(rowCount() == 1 && outputRow(0)->isVisible()
                        && !group->findChild<QLineEdit *>("audioOutputName"),
                    "standard mix visible without permanent detail controls");
            screenshot("one-output.png", encode);
            const auto beforeCancel = stack->index();
            selectRow(0, QEvent::MouseButtonDblClick);
            auto cancelled = editor();
            cancelled->findChild<QLineEdit *>("audioOutputName")->setText("Discarded draft");
            button(cancelled, "Select none")->click();
            cancelled->findChild<QPushButton *>("audioOutputCancel")->click();
            pump();
            require(stack->index() == beforeCancel && MultiAudio::isStandard(MultiAudio::outputs(*model)),
                    "double-click opens a modal draft and Cancel leaves the implicit mix intact");

            enum Outcome { Success, Cancelled, Failed };
            const auto run = [&](const QString &file, const char *container, const char *vcodec,
                                 const char *acodec, const char *selection, Outcome outcome = Success) {
                format->setCurrentIndex(format->findData(container));
                video->setCurrentIndex(video->findData(vcodec));
                audio->setCurrentIndex(audio->findData(acodec));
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
                if (add) {
                    index = MultiAudio::outputs(*model).size();
                    button(group, "+ Add Audio Track")->click();
                    pump();
                    require(outputRow(index)->autoFillBackground(), "new track selected automatically");
                }
                auto row = openTrack(index);
                auto title = row->findChild<QLineEdit *>("audioOutputName");
                auto code = row->findChild<QLineEdit *>("audioOutputLanguage");
                title->setText(name);
                code->setText(language);
                button(row, "Select none")->click();
                for (int track : rows) {
                    auto source = row->findChild<QCheckBox *>(QStringLiteral("audioOutputSource%1").arg(track));
                    require(source && !source->isChecked(), "explicit track selector");
                    source->click();
                }
                for (auto check : row->findChildren<QCheckBox *>()) {
                    if (check->text() == "Default audio track" && defaultTrack && check->isEnabled())
                        check->click();
                    if (check->text() == "Include camera flash shutter sounds" && check->isChecked() != shutter)
                        check->click();
                }
                applyTrack(row);
            };
            const int beforeEdit = stack->index();
            edit(0, false, "Deutsch", "deu", {0, 1}, true, true);
            require(MultiAudio::outputs(*model)[0].tracks.size() == 2, "custom single output");
            const int afterEdit = stack->index();
            stack->setIndex(beforeEdit);
            require(MultiAudio::isStandard(MultiAudio::outputs(*model)), "undo output edits");
            stack->setIndex(afterEdit);
            pump();
            run("single.mkv", "matroska", "ffv1", "pcm_s16le", "timeline");
            edit(0, true, "English", "eng", {0, 2}, true, false);
            require(rowCount() == 2 && outputRow(0)->isVisible() && outputRow(1)->isVisible()
                        && !MultiAudio::outputs(*model)[0].isDefault
                        && outputRow(1)->findChild<QLabel *>("audioOutputSummaryName")->text().contains("English"),
                    "both tracks are visible and one track is default");
            screenshot("two-outputs.png", encode);
            run("two.mp4", "mp4", "libx264", "aac", "marker:1");
            edit(0, true, "Music", "und", {0, 3}, false, true);
            run("three.mov", "mov", "mpeg4", "pcm_s16le", "timeline");
            edit(0, true, "Original", "und", {0}, false, false);
            edit(0, true, "Music only", "fra", {3}, false, false);
            require(rowCount() == 5, "five output tracks");
            screenshot("five-outputs.png", encode);

            const auto id = MultiAudio::tracks(*model)[1].id;
            model->setTrackName(1, "Renamed");
            model->moveTrack(1, 2);
            require(MultiAudio::outputs(*model)[0].tracks.contains(id)
                        && MultiAudio::tracks(*model)[2].id == id, "stable ID after moving");
            const int musicRow = model->addAudioTrack();
            append(musicRow, "tone-4.wav", frames);
            pump();
            const auto missing = group->findChild<QLabel *>("unassignedAudioSources");
            require(missing && missing->isVisible()
                        && missing->toolTip().contains(MultiAudio::tracks(*model)[musicRow].name),
                    "new track is listed as unassigned");
            require(MultiAudio::outputs(*model)[0].tracks.size() == 2, "new tracks leave custom mix unchanged");
            stack->push(new Timeline::RemoveTrackCommand(*model, 2));
            require(!MultiAudio::outputs(*model)[0].tracks.contains(id), "removed ID pruned");
            stack->undo();
            require(MultiAudio::outputs(*model)[0].tracks.contains(id)
                        && MultiAudio::tracks(*model)[2].id == id, "undo restores ID and assignment");

            selectRow(4);
            button(group, "Remove Audio Track")->click();
            pump();
            require(rowCount() == 4, "remove output");
            stack->undo();
            require(MultiAudio::outputs(*model).size() == 5, "undo remove output");
            const auto project = work + "/multi-audio.mlt";
            require(window->saveXML(project), "save project");
            QFile saved(project);
            require(saved.open(QIODevice::ReadOnly) && !saved.readAll().contains("multiAudioImportPreview"),
                    "project stores only export routing");
            saved.close();
            window->setWindowModified(false);
            require(window->open(project, nullptr, false, true), "reopen project");
            pump();
            tabs->setCurrentWidget(group);
            require(MultiAudio::outputs(*model).size() == 5
                        && MultiAudio::outputs(*model)[0].tracks.contains(id)
                        && outputRow(0)->autoFillBackground() && outputRow(1)->isVisible(),
                    "round trip selects the first output and retains the overview");
            // The German mix keeps this explicit track even when it is muted for editing.
            model->setTrackMute(2, true);
            run("five.mkv", "matroska", "ffv1", "pcm_s16le", "timeline");
            model->setTrackMute(2, false);
            const auto beforeAssign = stack->index();
            for (int output : {0, 3}) {
                auto dialog = openTrack(output);
                auto check = dialog->findChild<QCheckBox *>(
                    QStringLiteral("audioOutputSource%1").arg(musicRow));
                require(check && !check->isChecked(), "new track not assigned automatically");
                check->click();
                applyTrack(dialog);
            }
            run("assigned.mkv", "matroska", "ffv1", "pcm_s16le", "timeline");
            stack->setIndex(beforeAssign);
            pump();
            run("cancelled.mkv", "matroska", "ffv1", "pcm_s16le", "timeline", Cancelled);
            auto advanced = encode->findChild<QPlainTextEdit *>("advancedTextEdit");
            advanced->setPlainText("acodec=nanotank_invalid_test_codec");
            run("failed.mkv", "matroska", "ffv1", "pcm_s16le", "timeline", Failed);
            const auto errorTail = window->findChild<QPlainTextEdit *>("exportErrorTail");
            const auto copyError = window->findChild<QPushButton *>("copyExportErrorDetails");
            require(errorTail && copyError && errorTail->toPlainText().contains("unrecognised"),
                    "failed export shows the original MLT diagnosis");
            copyError->click();
            const auto errorDetails = QGuiApplication::clipboard()->text();
            require(errorDetails.contains("nanotank_invalid_test_codec")
                        && errorDetails.contains("unrecognised") && errorDetails.contains("exit code"),
                    "copy contains the original diagnostic and process result");
            advanced->clear();

            if (hasRnnoise) {
                model->setTrackMute(4, false);
                const auto denoised = playlist(4);
                denoised->attach(rnnoise);
                edit(0, true, "Noise reduction", "und", {4}, false, false);
                require(rowCount() == 6 && outputRow(5)->autoFillBackground()
                            && outputRow(4)->isVisible(),
                        "sixth track selected with the entire list visible");
                run("denoised.mkv", "matroska", "ffv1", "pcm_s16le", "timeline");
                denoised->detach(rnnoise);
                run("dry.mkv", "matroska", "ffv1", "pcm_s16le", "timeline");
            }

            const auto beforeTen = work + "/before-ten.mlt";
            require(window->saveXML(beforeTen), "save settings before the ten-track scenario");
            audio->setCurrentIndex(audio->findData("aac"));
            const auto globalRate = encode->findChild<QComboBox *>("audioBitrateCombo");
            const auto rateControl = encode->findChild<QComboBox *>("audioRateControlCombo");
            const auto globalChannels = encode->findChild<QComboBox *>("audioChannelsCombo");
            require(globalRate && globalRate->isEditable(), "global bitrate control");
            rateControl->setCurrentIndex(0);
            globalChannels->setCurrentIndex(1);
            globalRate->setEditText("128k");
            pump();
            while (rowCount() < 10) {
                const auto i = rowCount();
                button(group, "+ Add Audio Track")->click();
                require(outputRow(i)->autoFillBackground(), "new track selected immediately");
                auto row = openTrack(i);
                auto name = row->findChild<QLineEdit *>("audioOutputName");
                name->setText(QStringLiteral("Output %1").arg(i + 1));
                row->findChild<QLineEdit *>("audioOutputLanguage")->setText("eng");
                auto codec = row->findChild<QComboBox *>("audioOutputCodec");
                auto bitrate = row->findChild<QLineEdit *>("audioOutputBitrate");
                auto channels = row->findChild<QSpinBox *>("audioOutputChannels");
                auto channelLayout = row->findChild<QLineEdit *>("audioOutputLayout");
                require(codec->currentText().contains("AAC") && bitrate->isReadOnly()
                            && bitrate->text().contains("128k") && channels->text().contains("Global")
                            && channelLayout->placeholderText().contains("stereo"),
                        "modal displays the inherited codec, bitrate, channels and layout");
                if (i == 9) {
                    codec->setCurrentIndex(codec->findData("aac"));
                    row->findChild<QCheckBox *>("audioOutputBitrateOverride")->click();
                    bitrate->setText("96k");
                    channels->setValue(1);
                    require(channelLayout->placeholderText().contains("mono"),
                            "channel count override displays the resulting automatic layout");
                }
                row->findChild<QCheckBox *>("audioOutputSource0")->click();
                applyTrack(row);
            }
            const auto savedSettings = QByteArray(model->tractor()->get(MultiAudio::configuration));
            encode->show();
            encode->raise();
            if (!tabs->isVisible())
                advancedButton->click();
            tabs->setCurrentWidget(group);
            encode->resize(520, 510);
            pump();
            scroll->verticalScrollBar()->setValue(0);
            screenshot("ten-outputs-narrow.png", encode);
            require(scroll->verticalScrollBar()->maximum() > 0,
                    "ten tracks require scrolling in the main area");
            require(scroll->horizontalScrollBar()->maximum() == 0,
                    "audio overview fits the narrow dock without horizontal scrolling");
            require(start->isVisible(), "the main export action remains visible at narrow size");
            require(group->findChildren<QAbstractScrollArea *>().isEmpty(),
                    "ten tracks have no nested scroll area");
            const auto summaryToggle = encode->findChild<QToolButton *>("expandExportSummary");
            const auto summary = encode->findChild<QWidget *>("exportSummaryDetails");
            require(summaryToggle && summary && !summary->isVisible(), "summary collapsed by default");
            summaryToggle->click();
            require(summary->isVisible() && start->isVisible(), "summary expands without hiding Export");
            screenshot("ten-outputs-expanded.png", encode);
            summaryToggle->click();
            encode->resize(920, 820);
            pump();
            screenshot("ten-outputs-wide.png", encode);
            auto last = openTrack(9);
            screenshot("edit-output.png", last);
            require(savedSettings == QByteArray(model->tractor()->get(MultiAudio::configuration)),
                    "opening the editor and expanding the summary do not edit the project");
            auto copyMode = last->findChild<QRadioButton *>("audioOutputCopy");
            auto encodeMode = last->findChild<QRadioButton *>("audioOutputEncode");
            auto excludeMode = last->findChild<QRadioButton *>("audioOutputExclude");
            auto codec = last->findChild<QComboBox *>("audioOutputCodec");
            auto bitrate = last->findChild<QLineEdit *>("audioOutputBitrate");
            copyMode->click();
            require(!codec->isVisible() && !bitrate->isVisible(), "copy hides encoding controls");
            excludeMode->click();
            encodeMode->click();
            require(codec->isVisible() && codec->currentData() == "aac" && bitrate->text() == "96k"
                        && savedSettings == QByteArray(model->tractor()->get(MultiAudio::configuration)),
                    "the three draft modes preserve the stored configuration");
            last->findChild<QPushButton *>("audioOutputCancel")->click();
            pump();
            auto enabled = outputRow(9)->findChild<QCheckBox *>("audioOutputEnabled");
            enabled->click();
            auto lastValues = outputRow(9)->findChild<QLabel *>("audioOutputSummaryValues");
            require(!MultiAudio::outputs(*model)[9].exportEnabled
                        && lastValues->text().contains("Will not be exported"),
                    "overview checkbox disables only the tenth track");
            enabled->click();
            require(savedSettings == QByteArray(model->tractor()->get(MultiAudio::configuration))
                        && lastValues->text().contains("96k") && lastValues->text().contains("Mono"),
                    "enabling a track restores its configured effective values");
            const auto ten = work + "/ten-outputs.mlt";
            require(window->saveXML(ten), "save ten output settings");
            window->setWindowModified(false);
            require(window->open(ten, nullptr, false, true), "reload ten output settings");
            pump();
            tabs->setCurrentWidget(group);
            require(rowCount() == 10
                        && savedSettings == QByteArray(model->tractor()->get(MultiAudio::configuration)),
                    "ten output tracks preserve configuration across reopen");
            run("ten.mp4", "mp4", "libx264", "aac", "timeline");
            run("ten.mkv", "matroska", "ffv1", "aac", "timeline");
            QJsonArray display;
            for (int i = 0; i < rowCount(); ++i) {
                auto row = outputRow(i);
                display.append(QJsonObject{
                    {"name", row->findChild<QLabel *>("audioOutputSummaryName")->text()},
                    {"settings", row->findChild<QLabel *>("audioOutputSummaryValues")->text()},
                });
            }
            QFile presentation(work + "/output-presentation.json");
            require(presentation.open(QIODevice::WriteOnly), "write the visible output settings");
            presentation.write(QJsonDocument(display).toJson());
            presentation.close();
            window->setWindowModified(false);
            require(window->open(beforeTen, nullptr, false, true), "restore original test project");
            pump();

            const auto hardwareEncoder = qEnvironmentVariable("NANOTANK_MULTI_AUDIO_HW_ENCODER");
            if (!hardwareEncoder.isEmpty()) {
                require(video->findData(hardwareEncoder) >= 0, "hardware encoder available");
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
            window->close();
            QCoreApplication::exit(1);
        }
    });
}
