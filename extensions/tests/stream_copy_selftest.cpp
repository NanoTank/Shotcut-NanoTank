/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#include "commands/timelinecommands.h"
#include "docks/encodedock.h"
#include "docks/timelinedock.h"
#include "jobqueue.h"
#include "mainwindow.h"
#include "dialogs/addencodepresetdialog.h"
#include "dialogs/listselectiondialog.h"
#include "jobs/meltjob.h"
#include "widgets/codeccombo.h"
#include "mltcontroller.h"
#include "multiaudio.h"
#include "qmltypes/qmlapplication.h"

#include <MltChain.h>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QEventLoop>
#include <QGridLayout>
#include <QKeyEvent>
#include <QListWidget>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QTabWidget>
#include <QFileDialog>
#include <QMessageBox>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QToolButton>
#include <QTranslator>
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

            model->tractor()->set("shotcut:audioExportMode", 1);
            const auto project = work + "/project.mlt";
            check(window->saveXML(project), "save test project");
            window->setWindowModified(false);
            check(window->open(project, nullptr, false, true), "reopen test project");
            QEventLoop settle;
            QTimer::singleShot(300, &settle, &QEventLoop::quit);
            settle.exec();

            auto encode = window->findChild<EncodeDock *>();
            encode->show();
            auto format = encode->findChild<CodecCombo *>("formatCombo");
            auto from = encode->findChild<QComboBox *>("fromCombo");
            auto videoCopy = encode->findChild<QCheckBox *>("videoStreamCopy");
            auto audioCopy = encode->findChild<QCheckBox *>("audioStreamCopy");
            auto videoCodec = encode->findChild<CodecCombo *>("videoCodecCombo");
            auto audioCodec = encode->findChild<CodecCombo *>("audioCodecCombo");
            auto chapters = encode->findChild<QCheckBox *>("embedChaptersCheckBox");
            auto start = encode->findChild<QPushButton *>("encodeButton");
            check(format && from && videoCopy && audioCopy && videoCodec && audioCodec && chapters && start,
                  "export controls");
            check(videoCopy->text() == audioCopy->text()
                      && !encode->findChild<QComboBox *>("audioEncodingMode"),
                  "matching stream-copy checkboxes replace the global dropdown");
            QTranslator german;
            check(german.load("shotcut_de", QmlApplication::dataDir().filePath("shotcut/translations"))
                      && german.translate("EncodeDock", qUtf8Printable(videoCopy->text()))
                             == QStringLiteral("Unverändert übernehmen (Stream-Copy)"),
                  "shared German checkbox translation");
            for (auto box : {videoCopy, audioCopy}) {
                const auto grid = qobject_cast<QGridLayout *>(box->parentWidget()->layout());
                check(grid && grid->itemAtPosition(0, 0)->widget() == box, "checkbox at the top");
            }
            check(audioCopy->isChecked(), "legacy global copy project loads as checked");
            Mlt::Properties legacyPreset;
            legacyPreset.set("meta.preset.audio_mode", 1);
            encode->loadPresetFromProperties(legacyPreset);
            check(audioCopy->isChecked(), "legacy global copy preset loads as checked");
            legacyPreset.set("meta.preset.audio_mode", 2);
            encode->loadPresetFromProperties(legacyPreset);
            check(!audioCopy->isChecked() && MultiAudio::outputs(*model, true).size() == 3,
                  "legacy individual preset leaves global copy unchecked");
            legacyPreset.set("meta.preset.audio_mode", 0);
            encode->loadPresetFromProperties(legacyPreset);
            check(!audioCopy->isChecked(), "legacy regular preset leaves global copy unchecked");
            format->setCurrentIndex(format->findData("matroska"));
            from->setCurrentIndex(from->findData("timeline"));
            legacyPreset.set("f", "matroska");
            legacyPreset.set("vcodec", "libx264");
            legacyPreset.set("acodec", "aac");
            encode->loadPresetFromProperties(legacyPreset);
            check(videoCodec->currentData() == "libx264" && audioCodec->currentData() == "aac",
                  "legacy preset uses the technical IDs");
            const auto setTab = [&](const char *name) {
                if (auto tabs = encode->findChild<QTabWidget *>("tabWidget"))
                    tabs->setCurrentWidget(encode->findChild<QWidget *>(name));
            };
            const auto startSearch = [&](CodecCombo *codec) -> QMenu * {
                codec->showPopup();
                for (auto menu : codec->findChildren<QMenu *>("codecSearchPopup"))
                    if (menu->isVisible())
                        return menu;
                throw std::runtime_error(("search dropdown opens: " + codec->objectName()).toStdString());
            };
            const auto search = [&](QMenu *menu, const QString &query, QComboBox *codec,
                                    const QString &id) -> QListWidgetItem * {
                menu->findChild<QLineEdit *>("codecSearch")->setText(query);
                auto list = menu->findChild<QListWidget *>("codecSearchResults");
                for (int row = 0; row < list->count(); ++row)
                    if (codec->itemData(list->item(row)->data(Qt::UserRole).toInt()) == id)
                        return list->item(row);
                throw std::runtime_error(("search missing " + id + ": " + query).toStdString());
            };
            const auto advance = [&] {
                QEventLoop loop;
                QTimer::singleShot(20, &loop, &QEventLoop::quit);
                loop.exec();
            };
            for (auto codec : {videoCodec, audioCodec}) {
                QString family;
                for (int row = 1; row < codec->count(); ++row) {
                    const auto current = codec->itemData(row, Qt::UserRole + 2).toString();
                    check(!current.isEmpty() && family.compare(current, Qt::CaseInsensitive) <= 0,
                          "encoder families sorted alphabetically");
                    check(codec->itemText(row).contains(codec->itemData(row).toString())
                              && !codec->itemData(row, Qt::ToolTipRole).toString().isEmpty(),
                          "technical ID and description are visible");
                    family = current;
                }
            }
            check(videoCodec->currentText() == QStringLiteral("H.264 – x264 (libx264)")
                      && audioCodec->currentText() == "AAC (aac)", "friendly labels");
            if (const auto cinepak = videoCodec->findData("cinepak"); cinepak >= 0)
                check(videoCodec->itemText(cinepak).contains("Cinepak"), "automatic FFmpeg label");
            auto tabs = encode->findChild<QTabWidget *>("tabWidget");
            if (!tabs->isVisible())
                encode->findChild<QPushButton *>("advancedButton")->click();
            check(format->currentData() == "matroska"
                      && format->currentText() == QStringLiteral("Matroska – MKV (matroska)"),
                  "container alias preserves preset ID");
            auto menu = startSearch(format);
            search(menu, "quicktime", format, "mov");
            search(menu, "matroska", format, "matroska");
            format->hidePopup();
            advance();
            bool hardwareSearch = false;
            QTimer::singleShot(0, encode, [&] {
                auto dialog = qobject_cast<ListSelectionDialog *>(QApplication::activeModalWidget());
                if (!dialog)
                    return;
                const auto search = dialog->findChild<QLineEdit *>("listSelectionSearch");
                const auto list = dialog->findChild<QListWidget *>();
                if (search && list && list->count()) {
                    auto choice = list->item(0);
                    const auto id = choice->data(Qt::UserRole).toString();
                    search->setText(id);
                    hardwareSearch = !choice->isHidden() && !id.isEmpty() && choice->text() != id;
                    search->setText(choice->text().section(" (", 0, 0));
                    hardwareSearch = hardwareSearch && !choice->isHidden();
                    dialog->setSelection({id});
                    hardwareSearch = hardwareSearch && dialog->selection() == QStringList{id};
                }
                dialog->reject();
            });
            QMetaObject::invokeMethod(encode, "on_hwencodeButton_clicked");
            check(hardwareSearch, "hardware configuration searches labels and preserves encoder IDs");
            setTab("videoTab");
            menu = startSearch(videoCodec);
            search(menu, "aVc", videoCodec, "libx264");
            search(menu, "HEVC", videoCodec, "libx265");
            search(menu, "265", videoCodec, "libx265");
            if (videoCodec->findData("h264_nvenc") >= 0)
                search(menu, "nvidia nvenc", videoCodec, "h264_nvenc");
            menu->findChild<QLineEdit *>("codecSearch")->setText("invalid encoder name");
            check(menu->findChild<QListWidget *>("codecSearchResults")->count() == 0,
                  "invalid input is not a selectable encoder");
            videoCodec->hidePopup();
            advance();
            check(videoCodec->currentData() == "libx264", "closing a search preserves selection");
            setTab("audioTab");
            menu = startSearch(audioCodec);
            auto item = search(menu, "libopus", audioCodec, "libopus");
            auto list = menu->findChild<QListWidget *>("codecSearchResults");
            const auto position = list->visualItemRect(item).center();
            const auto global = list->viewport()->mapToGlobal(position);
            QMouseEvent press(QEvent::MouseButtonPress, position, global, Qt::LeftButton,
                              Qt::LeftButton, Qt::NoModifier);
            QMouseEvent release(QEvent::MouseButtonRelease, position, global, Qt::LeftButton,
                                Qt::NoButton, Qt::NoModifier);
            // Activation may run handlers that process deferred deletions. The
            // result view must survive the mouse event before those handlers run.
            const QPointer<QListWidget> results(list);
            bool activated = false;
            const auto activation = QObject::connect(audioCodec, &QComboBox::activated,
                                                      encode, [&](int) {
                activated = true;
                QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            });
            QApplication::sendEvent(list->viewport(), &press);
            QApplication::sendEvent(list->viewport(), &release);
            check(!activated && results && results->isVisible(),
                  "mouse release finishes before the codec popup is torn down");
            advance();
            QObject::disconnect(activation);
            check(activated && !results && audioCodec->currentData() == "libopus",
                  "queued mouse selection applies the technical ID and closes the popup");
            audioCodec->setCurrentIndex(audioCodec->findData("aac"));
            setTab("videoTab");
            menu = startSearch(videoCodec);
            item = search(menu, "svt", videoCodec, "libsvtav1");
            list = menu->findChild<QListWidget *>("codecSearchResults");
            list->setCurrentItem(item);
            QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
            QApplication::sendEvent(menu->findChild<QLineEdit *>("codecSearch"), &enter);
            advance();
            check(videoCodec->currentData() == "libsvtav1"
                      && videoCodec->currentText() == QStringLiteral("AV1 – SVT (libsvtav1)"),
                  "keyboard selects SVT");
            auto quality = encode->findChild<QSpinBox *>("videoQualitySpinner");
            quality->setValue(70);
            check(encode->findChild<QLabel *>("videoQualitySuffixLabel")->text().contains("crf="),
                  "SVT retains codec-specific quality behavior");
            QTimer::singleShot(0, encode, [] {
                auto dialog = qobject_cast<AddEncodePresetDialog *>(QApplication::activeModalWidget());
                if (dialog) {
                    dialog->findChild<QLineEdit *>("nameEdit")->setText("CodecPickerTest");
                    dialog->accept();
                }
            });
            QMetaObject::invokeMethod(encode, "on_addPresetButton_clicked");
            Mlt::Properties savedCodecPreset;
            savedCodecPreset.load(qUtf8Printable(Settings.appDataLocation()
                                                 + "/presets/encode/CodecPickerTest"));
            check(QString::fromUtf8(savedCodecPreset.get("vcodec")) == "libsvtav1"
                      && QString::fromUtf8(savedCodecPreset.get("acodec")) == "aac",
                  "saved preset stores technical encoder IDs");
            videoCodec->setCurrentIndex(videoCodec->findData("libx264"));
            encode->loadPresetFromProperties(savedCodecPreset);
            check(videoCodec->currentData() == "libsvtav1", "saved encoder loads back");

            const auto validation = encode->findChild<QLabel *>("exportValidationStatus");
            const auto summary = encode->findChild<QLabel *>("exportSummary");
            const auto containerValue = encode->findChild<QLabel *>("exportSummaryContainer");
            const auto videoValue = encode->findChild<QLabel *>("exportSummaryVideo");
            const auto audioValue = encode->findChild<QLabel *>("exportSummaryAudio");
            const auto chapterValue = encode->findChild<QLabel *>("exportSummaryChapters");
            const auto icon = encode->findChild<QLabel *>("exportValidationIcon");
            const auto detail = encode->findChild<QLabel *>("exportValidationDetail");
            const auto summaryText = [&] { return summary->text(); };
            const auto waitForValidation = [&](const QString &expected) {
                for (int i = 0; i < 400 && !validation->text().contains(expected); ++i)
                    advance();
                check(validation->text().contains(expected), validation->text());
            };
            check(validation && summary && containerValue && videoValue && audioValue && chapterValue
                      && icon && detail, "validation and output summary");
            check(german.translate("EncodeDock", "No conflicts found in the preflight check")
                      == QStringLiteral("Keine Konflikte bei der Vorabprüfung"),
                  "short German success status");
            chapters->setChecked(true);

            const auto run = [&](const QString &name, bool reject = false, bool cancel = false,
                                 const QString &expectReason = {}) {
                const auto target = work + '/' + name;
                QEventLoop loop;
                bool finished = false;
                bool success = false;
                QString rejection;
                QObject::connect(&JOBS, &JobQueue::jobAdded, &loop, [&] {
                    auto job = JOBS.jobFromIndex(JOBS.index(JOBS.rowCount() - 1, 0));
                    if (!job || job->objectName() != target)
                        return;
                    if (name == "svt.mkv") {
                        auto melt = qobject_cast<MeltJob *>(job);
                        check(melt && melt->xml().contains("vcodec=\"libsvtav1\""),
                              "actual renderer receives the technical SVT ID");
                    }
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
                check(reject ? (!finished && (expectReason.isEmpty()
                                              ? (rejection.contains("volume", Qt::CaseInsensitive)
                                                 || rejection.contains("gain", Qt::CaseInsensitive))
                                              : rejection.contains(expectReason)))
                             : (finished && success != cancel),
                      name + ' ' + rejection);
                check(QFile::exists(target) == (!reject && !cancel), name + " result publication");
            };
            run("svt.mkv");
            videoCodec->setCurrentIndex(videoCodec->findData("libx264"));
            waitForValidation("No conflicts found");
            check(summaryText().contains("Normal timeline mix") && audioValue->text() == "1"
                      && !icon->pixmap().isNull() && !detail->isVisible(),
                  "compact summary and success status");
            run("regular.mkv");
            auto disableVideo = encode->findChild<QCheckBox *>("disableVideoCheckbox");
            format->setCurrentIndex(format->findData("mp3"));
            audioCodec->setCurrentIndex(audioCodec->findData("libmp3lame"));
            check(validation->text().contains("pending"), "format change invalidates previous success");
            waitForValidation("does not support a regular video track");
            check(!disableVideo->isChecked() && validation->text().contains("disable-video")
                      && !icon->pixmap().isNull() && !detail->isVisible(),
                  "MP3 conflict shows its own status and offers an explicit action");
            run("conflict.mp3", true, false, "does not support a regular video track");
            QMetaObject::invokeMethod(validation, "linkActivated", Q_ARG(QString, "disable-video"));
            check(disableVideo->isChecked() && validation->text().contains("pending"),
                  "quick fix changes video setting and restarts validation");
            waitForValidation("Chapter markers will be omitted");
            run("audio-only.mp3");
            auto disableAudio = encode->findChild<QCheckBox *>("disableAudioCheckbox");
            disableAudio->setChecked(true);
            waitForValidation("Select at least one video or audio stream");
            disableAudio->setChecked(false);
            disableVideo->setChecked(false);
            audioCodec->setCurrentIndex(audioCodec->findData("aac"));
            format->setCurrentIndex(format->findData("matroska"));
            chapters->setChecked(true);
            videoCopy->setChecked(true);
            audioCopy->setChecked(true);
            auto width = encode->findChild<QSpinBox *>("widthSpinner");
            auto audioChannels = encode->findChild<QComboBox *>("audioChannelsCombo");
            const auto originalWidth = width->value();
            check(!width->isEnabled() && !videoCodec->isEnabled() && !audioCodec->isEnabled()
                      && !audioChannels->isEnabled(), "both global encoding panels are disabled");
            waitForValidation("No conflicts found");
            model->setTrackMute(1, !MultiAudio::tracks(*model).at(1).muted);
            check(validation->text().contains("pending"), "timeline invalidates successful validation synchronously");
            model->setTrackMute(1, !MultiAudio::tracks(*model).at(1).muted);
            waitForValidation("No conflicts found");
            run("remux.mkv");
            run("cancelled.mkv", false, true);
            videoCopy->setChecked(false);
            check(width->isEnabled() && width->value() == originalWidth
                      && videoCodec->isEnabled() && videoCodec->currentData().toString() == "libx264",
                  "video options are restored");
            run("video-encoded.mkv");

            videoCopy->setChecked(true);
            audioCopy->setChecked(false);
            check(audioCodec->isEnabled() && audioCodec->currentData().toString() == "aac"
                      && audioChannels->isEnabled(), "global audio options are restored");
            format->setCurrentIndex(format->findData("mov"));
            run("audio-encoded.mov");
            format->setCurrentIndex(format->findData("mp4"));
            run("audio-encoded.mp4");
            format->setCurrentIndex(format->findData("matroska"));
            audioCopy->setChecked(true);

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
                    outputs[index].bitrate = "128k";
                    outputs[index].channels = 2;
                    outputs[index].layout = "stereo";
                }
            }
            check(filteredOutput == 1, "filter follows timeline output order");
            MultiAudio::setOutputs(*model, outputs);
            Mlt::Filter gain(MLT.profile(), "volume");
            gain.set("level", "-6dB");
            filtered->attach(gain);

            videoCopy->setChecked(true);
            const auto audioRow = [&] {
                return encode->findChild<QWidget *>(QStringLiteral("audioOutputRow%1").arg(filteredOutput));
            };
            const auto settleEditor = [&] {
                QTimer::singleShot(20, &settle, &QEventLoop::quit);
                settle.exec();
            };
            settleEditor();
            const auto openAudioRow = [&] {
                setTab("audioOutputsGroup");
                audioRow()->findChild<QPushButton *>("audioOutputEdit")->click();
                auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                check(dialog && dialog->objectName() == "audioOutputDialog", "modal track editor");
                return dialog;
            };
            auto rowWidget = openAudioRow();
            auto rowCodec = rowWidget->findChild<CodecCombo *>("audioOutputCodec");
            auto rowBitrate = rowWidget->findChild<QLineEdit *>("audioOutputBitrate");
            auto rowChannels = rowWidget->findChild<QSpinBox *>("audioOutputChannels");
            auto rowLayout = rowWidget->findChild<QLineEdit *>("audioOutputLayout");
            auto include = rowWidget->findChild<QRadioButton *>("audioOutputExclude");
            auto copyTrack = rowWidget->findChild<QRadioButton *>("audioOutputCopy");
            auto defaultTrack = rowWidget->findChild<QCheckBox *>("audioOutputDefault");
            check(copyTrack->isChecked() && !rowCodec->isVisible()
                      && !rowBitrate->isVisible() && !rowChannels->isVisible()
                      && !rowLayout->isVisible() && include->isEnabled() && defaultTrack->isEnabled(),
                  "global copy forces copy and leaves selection and metadata enabled");
            const auto setMetadata = [&](const char *objectName, const QString &value) {
                auto field = rowWidget->findChild<QLineEdit *>(objectName);
                check(field && field->isEnabled(), objectName);
                field->setText(value);
            };
            setMetadata("audioOutputName", "Audio commentary");
            setMetadata("audioOutputLanguage", "eng");
            setMetadata("audioOutputDisposition", "comment");
            defaultTrack->click();
            rowWidget->findChild<QPushButton *>("audioOutputApply")->click();
            settleEditor();
            waitForValidation("Cannot copy audio output");
            check(validation->text().contains("audio:")
                      && audioRow()->findChild<QLabel *>("audioOutputSummaryValues")->text().contains("Export conflict"),
                  "copy conflict links to the affected output");
            run("rejected.mkv", true);
            auto enabled = audioRow()->findChild<QCheckBox *>("audioOutputEnabled");
            enabled->click();
            settleEditor();
            run("excluded.mkv");
            enabled->click();
            settleEditor();
            audioCopy->setChecked(false);
            rowWidget = openAudioRow();
            rowCodec = rowWidget->findChild<CodecCombo *>("audioOutputCodec");
            rowBitrate = rowWidget->findChild<QLineEdit *>("audioOutputBitrate");
            rowChannels = rowWidget->findChild<QSpinBox *>("audioOutputChannels");
            rowLayout = rowWidget->findChild<QLineEdit *>("audioOutputLayout");
            check(rowCodec->isEnabled() && rowCodec->currentData() == "aac"
                      && rowBitrate->isEnabled() && rowBitrate->text() == "128k"
                      && rowChannels->isEnabled() && rowChannels->value() == 2
                      && rowLayout->text() == "stereo",
                  "individual encoding settings are restored after global copy");
            menu = startSearch(rowCodec);
            search(menu, "libopus", rowCodec, "libopus");
            search(menu, "Opus", rowCodec, "libopus");
            rowCodec->hidePopup();
            advance();
            check(rowCodec->currentData() == "aac", "individual search preserves restored AAC");
            rowWidget->findChild<QPushButton *>("audioOutputCancel")->click();
            const auto title = encode->findChild<QLineEdit *>("metaTitleLineEdit");
            title->setText("Overridden title");
            run("mixed.mkv");
            const auto beforeMixed = MultiAudio::outputs(*model, true);
            auto mixed = beforeMixed;
            mixed[2].codec = "libopus";
            mixed[2].bitrate = "96k";
            auto omitted = mixed[2];
            omitted.id = "test-excluded-audio-output";
            omitted.name = "Excluded commentary";
            omitted.derived = false;
            omitted.exportEnabled = false;
            mixed.append(omitted);
            MultiAudio::setOutputs(*model, mixed);
            waitForValidation("No conflicts found");
            const auto overview = summaryText();
            check(containerValue->text().contains("Matroska") && videoValue->text() == "Copy without encoding"
                      && audioValue->text() == "3" && overview.contains("AAC")
                      && overview.contains("Opus") && overview.contains("96k")
                      && overview.contains("Excluded commentary") && overview.contains("Will not be exported")
                      && chapterValue->text() == "Embed", "mixed export overview");
            run("mixed-overview.mkv");
            MultiAudio::setOutputs(*model, beforeMixed);
            title->clear();
            QMetaObject::invokeMethod(audioCopy, "clicked", Q_ARG(bool, false));
            check(window->saveXML(project), "save individual audio options");
            window->setWindowModified(false);
            check(window->open(project, nullptr, false, true), "reopen individual audio options");
            QTimer::singleShot(300, &settle, &QEventLoop::quit);
            settle.exec();
            const auto reloaded = MultiAudio::outputs(*model, true);
            check(reloaded.size() == 3 && reloaded[filteredOutput].codec == "aac"
                      && reloaded[filteredOutput].tracks.contains(id)
                      && reloaded[filteredOutput].name == "Audio commentary"
                      && videoCopy->isChecked() && !audioCopy->isChecked(),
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
            chapters->click();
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
