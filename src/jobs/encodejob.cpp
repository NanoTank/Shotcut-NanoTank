/*
 * Copyright (c) 2012-2026 Meltytech, LLC
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "encodejob.h"

#include "dialogs/listselectiondialog.h"
#include "docks/timelinedock.h"
#include "jobqueue.h"
#include "jobs/videoqualityjob.h"
#include "mainwindow.h"
#include "qmltypes/qmlapplication.h"
#include "qmltypes/qmlutilities.h"
#include "settings.h"
#include "spatialmedia/spatialmedia.h"
#include "util.h"
#include "streamcopy.h"

#include <QAction>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QDomDocument>
#include <QFileDialog>
#include <QFileInfo>
#include <QJSEngine>
#include <QLocale>
#include <QSignalBlocker>
#include <QTemporaryFile>
#include <QTextStream>
#include <QUrl>
#include <filesystem>

#include "Logger.h"

EncodeJob::EncodeJob(const QString &name,
                     const QString &xml,
                     int frameRateNum,
                     int frameRateDen,
                     QThread::Priority priority)
    : MeltJob(name, xml, frameRateNum, frameRateDen, priority)
{
    QAction *action = new QAction(tr("Open"), this);
    action->setData("Open");
    action->setToolTip(tr("Open the output file in the Shotcut player"));
    connect(action, SIGNAL(triggered()), this, SLOT(onOpenTiggered()));
    m_successActions << action;

    action = new QAction(tr("Show In Files"), this);
    action->setToolTip(tr("Show In Files"));
    connect(action, SIGNAL(triggered()), this, SLOT(onShowInFilesTriggered()));
    m_successActions << action;

    action = new QAction(tr("Show In Folder"), this);
    action->setToolTip(tr("Show In Folder"));
    connect(action, SIGNAL(triggered()), this, SLOT(onShowFolderTriggered()));
    m_successActions << action;

    action = new QAction(tr("Measure Video Quality..."), this);
    connect(action, SIGNAL(triggered()), this, SLOT(onVideoQualityTriggered()));
    m_successActions << action;

    action = new QAction(tr("Set Equirectangular..."), this);
    connect(action, SIGNAL(triggered()), this, SLOT(onSpatialMediaTriggered()));
    m_successActions << action;

    action = new QAction(tr("Embed Markers as Chapters..."), this);
    connect(action, SIGNAL(triggered()), this, SLOT(onEmbedChapters()));
    m_successActions << action;
    connect(this, &QProcess::readyReadStandardOutput, this, [this] {
        appendToLog(QString::fromLocal8Bit(readAllStandardOutput()));
    });
    connect(this, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        appendToLog(errorString() + '\n');
        if (error != QProcess::FailedToStart)
            return;
        if (m_audioExport)
            finishAudioExport(false);
        else if (m_remuxing)
            finishChapterRemux(1, QProcess::CrashExit);
        else
            AbstractJob::onFinished(1, QProcess::CrashExit);
    });
}

EncodeJob::~EncodeJob()
{
    if (m_audioExport && state() != QProcess::NotRunning) {
        // The queue can destroy a running job during application shutdown.
        // Close process handles before removing the working directory.
        const QSignalBlocker blocker(this);
        kill();
        waitForFinished();
    }
}

QString EncodeJob::chapterContainer(const QString &format, const QString &target)
{
    const auto container = format.isEmpty() ? QFileInfo(target).suffix().toLower() : format;
    if (container == "mkv" || container == "mka" || container == "matroska")
        return "matroska";
    if (container == "mp4" || container == "mov")
        return container;
    return {};
}

bool EncodeJob::setAudioOutputs(const QDomDocument &document, const QDomDocument &videoDocument,
                                const QString &container, const MultiAudio::Outputs &outputs,
                                bool video, qint64 durationUs, const MuxOptions *options)
{
    auto work = std::make_unique<AudioExport>(
        QFileInfo(objectName()).absolutePath() + "/.shotcut-audio-XXXXXX");
    if (!work->directory.isValid() || !m_xml)
        return false;
    work->container = container;
    work->audioCodec = document.documentElement().firstChildElement("consumer").attribute("acodec");
    work->outputs = outputs;
    work->durationUs = durationUs;
    work->video = video;
    work->extended = options != nullptr;
    if (options)
        work->options = *options;
    for (int index = video ? -1 : 0; index < outputs.size(); ++index) {
        const auto source = options ? (index < 0 ? options->video : options->audio.value(index))
                                    : Source{};
        if (!source.path.isEmpty()) {
            work->inputs.append(source);
            continue;
        }
        auto phase = (index < 0 ? videoDocument : document).cloneNode(true).toDocument();
        const auto path = work->directory.filePath(QStringLiteral("stream-%1").arg(index + 1));
        auto consumer = phase.documentElement().firstChildElement("consumer");
        consumer.setAttribute("target", path);
        consumer.setAttribute("f", container);
        consumer.removeAttribute("movflags");
        if (index < 0) {
            consumer.setAttribute("an", 1);
            consumer.setAttribute("audio_off", 1);
        } else {
            MultiAudio::route(phase, outputs[index]);
            consumer.setAttribute("vn", 1);
            consumer.setAttribute("video_off", 1);
            consumer.setAttribute("sn", 1);
            consumer.setAttribute("real_time", -1);
            // Keep the MLT project clock for the audio filters and samples.
            consumer.removeAttribute("r");
            consumer.removeAttribute("frame_rate_num");
            consumer.removeAttribute("frame_rate_den");
        }
        if (options && index >= 0) {
            const auto &output = outputs[index];
            if (!output.codec.isEmpty()) {
                consumer.setAttribute("acodec", output.codec);
                consumer.removeAttribute("aq");
            }
            if (!output.bitrate.isEmpty()) {
                consumer.setAttribute("ab", output.bitrate);
                consumer.removeAttribute("aq");
            }
            if (output.channels > 0) {
                consumer.setAttribute("channels", output.channels);
                consumer.removeAttribute("channel_layout");
            }
            if (!output.layout.isEmpty())
                consumer.setAttribute("channel_layout", output.layout);
        }
        work->inputs.append({path});
        work->renderLabels.append(index < 0 ? tr("Rendering video.")
                                            : tr("Rendering audio output %1.").arg(index + 1));
        work->media.append(path);
        if (work->xml.isEmpty()) {
            if (!m_xml->open())
                return false;
            const auto bytes = phase.toByteArray();
            const bool written = m_xml->resize(0) && m_xml->write(bytes) == bytes.size()
                                 && m_xml->flush();
            m_xml->close();
            if (!written)
                return false;
            work->xml.append(xmlPath());
        } else {
            const auto xmlPath = path + ".mlt";
            QFile file(xmlPath);
            const auto bytes = phase.toByteArray();
            if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.flush())
                return false;
            work->xml.append(xmlPath);
        }
    }
    m_audioExport = std::move(work);
    return true;
}

void EncodeJob::start()
{
    if (m_audioExport) {
        if (m_audioExport->media.isEmpty()) {
            AbstractJob::start();
            startAudioMux();
            return;
        }
        appendToLog(m_audioExport->renderLabels.at(m_audioExport->phase) + '\n');
    }
    MeltJob::start();
}

int EncodeJob::renderProgress(int percent) const
{
    if (!m_audioExport || m_audioExport->media.isEmpty())
        return percent;
    const auto &work = *m_audioExport;
    return (95 * (work.phase * 100 + percent)) / (100 * work.media.size());
}

void EncodeJob::advanceAudioExport(int exitCode, QProcess::ExitStatus status)
{
    if (m_audioExport->muxing) {
        finishAudioExport(exitCode == 0 && status == QProcess::NormalExit);
        return;
    }
    auto &work = *m_audioExport;
    if (stopped() || exitCode != 0 || status != QProcess::NormalExit
        || QFileInfo(work.media[work.phase]).size() <= 0) {
        if (!stopped() && (!work.video || work.phase > 0)) {
            const auto codec = work.audioCodec.isEmpty() ? tr("Automatic") : work.audioCodec;
            appendToLog(tr("Could not encode audio output track %1 with codec %2 in %3.")
                            .arg(work.phase + 1 - int(work.video)).arg(codec, work.container) + '\n');
        }
        finishAudioExport(false);
        return;
    }
    ++work.phase;
    if (work.phase == work.media.size()) {
        startAudioMux();
        return;
    }
    QFile source(work.xml[work.phase]);
    if (!source.open(QIODevice::ReadOnly) || !m_xml->open()) {
        appendToLog(tr("Could not open the render instructions: %1")
                        .arg(source.isOpen() ? m_xml->errorString() : source.errorString()) + '\n');
        finishAudioExport(false);
        return;
    }
    const auto bytes = source.readAll();
    const bool written = m_xml->resize(0) && m_xml->write(bytes) == bytes.size() && m_xml->flush();
    if (!written)
        appendToLog(tr("Could not write the render instructions: %1").arg(m_xml->errorString()) + '\n');
    m_xml->close();
    if (!written) {
        finishAudioExport(false);
        return;
    }
    resetRenderProgress();
    setUseMultiConsumer(false);
    continueJob();
    start();
    emit progressUpdated(m_item, renderProgress(0));
}

void EncodeJob::startAudioMux()
{
    auto &work = *m_audioExport;
    QStringList args{"-hide_banner", "-nostdin", "-progress", "pipe:2", "-nostats"};
    if (work.extended)
        args << "-xerror";
    QList<int> inputSlots;
    QList<QPair<QString, qint64>> openedInputs;
    for (const auto &input : work.inputs) {
        if (input.index >= 0) {
            const QFileInfo source(input.path);
            if (!source.isFile() || source.size() != input.size
                || source.lastModified().toMSecsSinceEpoch() != input.modifiedMs) {
                appendToLog(tr("The source changed after export was queued: %1").arg(input.path) + '\n');
                finishAudioExport(false);
                return;
            }
        }
        const auto key = qMakePair(input.path, input.offsetUs);
        const auto existing = openedInputs.indexOf(key);
        if (existing >= 0) {
            inputSlots.append(existing);
            continue;
        }
        inputSlots.append(openedInputs.size());
        openedInputs.append(key);
        if (input.offsetUs)
            args << "-itsoffset" << QString::number(input.offsetUs / 1000000.0, 'f', 6);
        args << "-i" << input.path;
    }
    int metadataInput = -1;
    if (!work.options.metadataSource.isEmpty()) {
        for (int index = 0; index < openedInputs.size(); ++index) {
            if (openedInputs[index].first == work.options.metadataSource) {
                metadataInput = index;
                break;
            }
        }
        if (metadataInput < 0) {
            metadataInput = openedInputs.size();
            openedInputs.append({work.options.metadataSource, 0});
            args << "-i" << work.options.metadataSource;
        }
    }
    QString chaptersInput = "-1";
    if (!m_chapterMetadata.isEmpty()) {
        const auto metadataPath = work.directory.filePath("chapters.txt");
        QFile file(metadataPath);
        if (!file.open(QIODevice::WriteOnly) || file.write(m_chapterMetadata) != m_chapterMetadata.size()
            || !file.flush()) {
            appendToLog(tr("Could not write chapter metadata: %1").arg(file.errorString()) + '\n');
            finishAudioExport(false);
            return;
        }
        args << "-f" << "ffmetadata" << "-i" << metadataPath;
        chaptersInput = QString::number(openedInputs.size());
    }
    args << "-map_metadata" << (work.extended ? QString::number(metadataInput) : "0")
         << "-map_chapters" << chaptersInput;
    if (work.extended && !work.options.originalMetadata)
        args << "-map_metadata:s" << "-1";
    const auto map = [&work, &inputSlots](int input, const QString &type) {
        const auto index = work.inputs.at(input).index;
        return QStringLiteral("%1:%2").arg(inputSlots.at(input)).arg(index < 0 ? type : QString::number(index));
    };
    if (work.video) {
        args << "-map" << map(0, "v:0");
        if (work.inputs.front().index < 0)
            args << "-map" << "0:s?";
    }
    for (int index = 0; index < work.outputs.size(); ++index) {
        const auto &output = work.outputs[index];
        const int input = index + int(work.video);
        const auto stream = QStringLiteral(":%1").arg(index);
        const auto title = work.extended || !output.name.isEmpty()
                               ? output.name : MultiAudio::label(output, index);
        auto language = work.extended || !output.language.isEmpty()
                            ? output.language : QStringLiteral("und");
        if (work.container == "mov" && !language.isEmpty()) {
            const auto bibliographic = QLocale::languageToCode(
                QLocale::codeToLanguage(language, QLocale::ISO639Part2), QLocale::ISO639Part2B);
            if (!bibliographic.isEmpty())
                language = bibliographic;
        }
        args << "-map" << map(input, "a:0");
        if (!title.isEmpty() || output.editedName)
            args << "-metadata:s:a" + stream << "title=" + title
                 << "-metadata:s:a" + stream << "handler_name=" + title;
        if (!language.isEmpty() || output.editedLanguage)
            args << "-metadata:s:a" + stream << "language=" + language;
        auto flags = output.disposition.isEmpty() && !output.editedDisposition && work.options.originalMetadata
                         ? work.inputs[input].disposition : output.disposition;
        auto dispositions = flags.split('+', Qt::SkipEmptyParts);
        dispositions.removeAll("default");
        dispositions.removeAll("0");
        if (output.isDefault)
            dispositions.prepend("default");
        args << "-disposition:a" + stream
             << (dispositions.isEmpty() ? QStringLiteral("0") : dispositions.join('+'));
    }
    for (auto it = work.options.metadata.cbegin(); it != work.options.metadata.cend(); ++it)
        args << "-metadata" << (it.key() + '=' + it.value());
    if (work.container == "mp4" || work.container == "mov")
        args << "-movflags" << "+faststart";
    args << "-c" << "copy" << "-f" << work.container << work.directory.filePath("result");
    work.muxing = true;
    setReadChannel(QProcess::StandardError);
    emit progressUpdated(m_item, work.media.isEmpty() ? 0 : 95);
    appendToLog(tr("Multiplexing selected streams.") + '\n');
    if (work.extended)
        appendToLog(QStringLiteral("FFmpeg: %1\n").arg(args.join(' ')));
    continueJob();
    AbstractJob::start(StreamCopy::executable("ffmpeg"), args);
}

void EncodeJob::finishAudioExport(bool success)
{
    if (success && !stopped()) {
        const QFileInfo target(objectName());
        const QFileInfo result(m_audioExport->directory.filePath("result"));
        std::error_code error;
        if (result.size() > 0 && !target.isSymLink()) {
            if (target.exists())
                QFile::setPermissions(result.absoluteFilePath(), QFile::permissions(target.absoluteFilePath()));
            std::filesystem::rename(std::filesystem::path(result.absoluteFilePath().toStdU16String()),
                                    std::filesystem::path(target.absoluteFilePath().toStdU16String()),
                                    error);
            success = !error;
        } else {
            success = false;
        }
        if (!success) {
            appendToLog(tr("Could not replace the export destination.") + '\n');
            if (error)
                appendToLog(QString::fromStdString(error.message()) + '\n');
        }
    }
    if (!success && !stopped())
        appendToLog(tr("Exporting audio output tracks failed.") + '\n');
    if (m_audioExport->extended && m_xml)
        m_xml->remove();
    m_audioExport.reset();
    AbstractJob::onFinished(success ? 0 : 1, QProcess::NormalExit);
}

void EncodeJob::setChapters(QString container, QByteArray metadata)
{
    m_chapterContainer = std::move(container);
    m_chapterMetadata = std::move(metadata);
}

static QStringList chapterRemuxArguments(const QString &source, const QString &metadata)
{
    return {"-nostdin", "-i", source, "-f", "ffmetadata", "-i", metadata,
            "-map_metadata", "0", "-map_chapters", "1", "-c", "copy"};
}

void EncodeJob::startChapterRemux()
{
    if (stopped()) {
        MeltJob::onFinished(1, QProcess::NormalExit);
        return;
    }
    const QFileInfo target(objectName());
    m_chapterDirectory = std::make_unique<QTemporaryDir>(
        target.absolutePath() + QStringLiteral("/.shotcut-chapters-XXXXXX"));
    const auto metadataPath = m_chapterDirectory->filePath("chapters.txt");
    QFile metadata(metadataPath);
    m_remuxing = true;
    if (!m_chapterDirectory->isValid() || !target.isFile() || target.isSymLink()
        || !metadata.open(QIODevice::WriteOnly) || metadata.write(m_chapterMetadata) != m_chapterMetadata.size()
        || !metadata.flush()) {
        appendToLog(tr("Could not prepare chapter embedding.") + '\n');
        if (metadata.error() != QFileDevice::NoError)
            appendToLog(metadata.errorString() + '\n');
        metadata.close();
        finishChapterRemux(1, QProcess::NormalExit);
        return;
    }
    metadata.close();
    m_chapterOutput = m_chapterDirectory->filePath("video");
    auto args = chapterRemuxArguments(target.absoluteFilePath(), metadataPath);
    args << "-map" << "0" << "-f" << m_chapterContainer << m_chapterOutput;
    appendToLog(tr("Embedding chapter markers.") + '\n');
    QProcess::start(QDir(qApp->applicationDirPath()).filePath("ffmpeg"), args);
}

void EncodeJob::finishChapterRemux(int exitCode, QProcess::ExitStatus exitStatus)
{
    if (!stopped() && exitCode == 0 && exitStatus == QProcess::NormalExit) {
        const QFileInfo target(objectName());
        std::error_code error;
        if (QFileInfo(m_chapterOutput).size() > 0
            && QFile::setPermissions(m_chapterOutput, QFile::permissions(target.absoluteFilePath()))) {
#ifdef Q_OS_WIN
            std::filesystem::rename(m_chapterOutput.toStdWString(),
                                    target.absoluteFilePath().toStdWString(), error);
#else
            std::filesystem::rename(QFile::encodeName(m_chapterOutput).constData(),
                                    QFile::encodeName(target.absoluteFilePath()).constData(), error);
#endif
        } else {
            error = std::make_error_code(std::errc::io_error);
        }
        if (error) {
            appendToLog(tr("Could not replace the exported file with the chapter version.") + '\n');
            appendToLog(QString::fromStdString(error.message()) + '\n');
            exitCode = 1;
        }
    }
    if (!stopped() && (exitCode != 0 || exitStatus != QProcess::NormalExit))
        appendToLog(tr("Chapter embedding failed. The original export is available.") + '\n');
    m_remuxing = false;
    m_chapterDirectory.reset();
    AbstractJob::onFinished(exitCode, exitStatus);
}

void EncodeJob::onReadyRead()
{
    if (m_audioExport && m_audioExport->muxing) {
        while (canReadLine()) {
            const auto line = readLine();
            if (line.startsWith("out_time_us=") && m_audioExport->durationUs > 0) {
                const auto fraction = line.mid(12).toLongLong() / double(m_audioExport->durationUs);
                const int base = m_audioExport->media.isEmpty() ? 0 : 95;
                emit progressUpdated(m_item, base + qBound(0, int(fraction * (100 - base)), 99 - base));
            } else {
                appendToLog(QString::fromUtf8(line));
            }
        }
    } else if (m_remuxing)
        AbstractJob::onReadyRead();
    else
        MeltJob::onReadyRead();
}

void EncodeJob::onVideoQualityTriggered()
{
    // Get the location and file name for the report.
    QString directory = Settings.encodePath();
    QString caption = tr("Video Quality Report");
    QString nameFilter = tr("Text Documents (*.txt);;All Files (*)");
    QString reportPath = QFileDialog::getSaveFileName(&MAIN,
                                                      caption,
                                                      directory,
                                                      nameFilter,
                                                      nullptr,
                                                      Util::getFileDialogOptions());
    if (!reportPath.isEmpty()) {
        QFileInfo fi(reportPath);
        if (fi.suffix().isEmpty())
            reportPath += ".txt";

        if (Util::warnIfNotWritable(reportPath, &MAIN, caption))
            return;

        // Get temp file for the new XML.
        QScopedPointer<QTemporaryFile> tmp(Util::writableTemporaryFile(reportPath));
        if (!tmp->open()) {
            LOG_ERROR() << "Failed to create temporary file" << tmp->fileName();
            return;
        }

        // Generate the XML for the comparison.
        Mlt::Tractor tractor(MLT.profile());
        Mlt::Producer original(MLT.profile(), xmlPath().toUtf8().constData());
        Mlt::Producer encoded(MLT.profile(), objectName().toUtf8().constData());
        Mlt::Transition vqm(MLT.profile(), "vqm");
        if (original.is_valid() && encoded.is_valid() && vqm.is_valid()) {
            tractor.set_track(original, 0);
            tractor.set_track(encoded, 1);
            tractor.plant_transition(vqm);
            vqm.set("render", 0);
            MLT.saveXML(tmp->fileName(), &tractor, false /* without relative paths */, tmp.data());
            tmp->close();

            // Add consumer element to XML.
            QFile f1(tmp->fileName());
            if (!f1.open(QIODevice::ReadOnly)) {
                LOG_ERROR() << "Failed to open XML file for reading" << tmp->fileName();
                return;
            }
            QDomDocument dom(tmp->fileName());
            dom.setContent(&f1);
            f1.close();

            QDomElement consumerNode = dom.createElement("consumer");
            QDomNodeList profiles = dom.elementsByTagName("profile");
            if (profiles.isEmpty())
                dom.documentElement().insertAfter(consumerNode, dom.documentElement());
            else
                dom.documentElement().insertAfter(consumerNode, profiles.at(profiles.length() - 1));
            consumerNode.setAttribute("mlt_service", "null");
            consumerNode.setAttribute("real_time", -1);
            consumerNode.setAttribute("terminate_on_pause", 1);

            // Create job and add it to the queue.
            JOBS.add(new VideoQualityJob(objectName(),
                                         dom.toString(2),
                                         reportPath,
                                         MLT.profile().frame_rate_num(),
                                         MLT.profile().frame_rate_den()));
        }
    }
}

void EncodeJob::onSpatialMediaTriggered()
{
    // Get the location and file name for the output file.
    QString caption = tr("Set Equirectangular Projection");
    QFileInfo info(objectName());
    QString directory = QStringLiteral("%1/%2 - ERP.%3")
                            .arg(Settings.encodePath())
                            .arg(info.completeBaseName())
                            .arg(info.suffix());
    QString filePath = QFileDialog::getSaveFileName(&MAIN,
                                                    caption,
                                                    directory,
                                                    QString(),
                                                    nullptr,
                                                    Util::getFileDialogOptions());
    if (!filePath.isEmpty()) {
        if (SpatialMedia::injectSpherical(objectName().toStdString(), filePath.toStdString())) {
            MAIN.showStatusMessage(tr("Successfully wrote %1").arg(QFileInfo(filePath).fileName()));
        } else {
            MAIN.showStatusMessage(tr("An error occurred saving the projection."));
        }
    }
}

void EncodeJob::onEmbedChapters()
{
    // Options dialog
    auto uniqueColors = MAIN.timelineDock()->markersModel()->allColors();
    if (uniqueColors.isEmpty()) {
        return;
    }
    std::sort(uniqueColors.begin(), uniqueColors.end(), [=](const QColor &a, const QColor &b) {
        if (a.hue() == b.hue()) {
            if (a.saturation() == b.saturation()) {
                return a.value() < b.value();
            }
            return a.saturation() < b.saturation();
        }
        return a.hue() < b.hue();
    });
    QStringList colors;
    for (auto &color : uniqueColors) {
        colors << color.name();
    }
    const auto rangesOption = tr("Include ranges (Duration > 1 frame)?");
    QStringList initialOptions;
    for (auto &m : MAIN.timelineDock()->markersModel()->getMarkers()) {
        if (m.end != m.start) {
            initialOptions << rangesOption;
            break;
        }
    }

    ListSelectionDialog dialog(initialOptions, &MAIN);
    dialog.setWindowModality(QmlApplication::dialogModality());
    dialog.setWindowTitle(tr("Choose Markers"));
    if (Settings.exportRangeMarkers()) {
        dialog.setSelection({rangesOption});
    }
    dialog.setColors(colors);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    auto selection = dialog.selection();
    Settings.setExportRangeMarkers(selection.contains(rangesOption));

    // Get the location and file name for the output file.
    QString caption = tr("Embed Chapters");
    QFileInfo info(objectName());
    QString directory = QStringLiteral("%1/%2 - Chapters.%3")
                            .arg(Settings.encodePath(), info.completeBaseName(), info.suffix());
    QString filePath = QFileDialog::getSaveFileName(&MAIN,
                                                    caption,
                                                    directory,
                                                    QString(),
                                                    nullptr,
                                                    Util::getFileDialogOptions());
    if (!filePath.isEmpty()) {
        if (Util::warnIfNotWritable(filePath, &MAIN, caption))
            return;

        // Locate the JavaScript file in the filesystem.
        QDir qmlDir = QmlUtilities::qmlDir();
        qmlDir.cd("export-chapters");
        auto jsFileName = qmlDir.absoluteFilePath("export-chapters.js");
        QFile scriptFile(jsFileName);
        if (scriptFile.open(QIODevice::ReadOnly)) {
            // Read JavaScript into a string.
            QTextStream stream(&scriptFile);
            stream.setEncoding(QStringConverter::Utf8);
            stream.setAutoDetectUnicode(true);
            QString contents = stream.readAll();
            scriptFile.close();

            // Evaluate JavaScript.
            QJSEngine jsEngine;
            QJSValue result = jsEngine.evaluate(contents, jsFileName);
            if (!result.isError()) {
                // Call the JavaScript main function.
                QJSValue options = jsEngine.newObject();
                options.setProperty("ffmetadata", true);
                if (selection.contains(rangesOption)) {
                    options.setProperty("includeRanges", true);
                    selection.removeOne(rangesOption);
                }
                QJSValue array = jsEngine.newArray(selection.size());
                for (int i = 0; i < selection.size(); ++i)
                    array.setProperty(i, selection[i].toUpper());
                options.setProperty("colors", array);
                QJSValueList args;
                args << MLT.XML(0, true, true) << options;
                result = result.call(args);
                if (!result.isError()) {
                    // Save the result with the export file name.
                    auto tempFile = Util::writableTemporaryFile(filePath, "shotcut-XXXXXX.txt");
                    tempFile->write(result.toString().toUtf8());
                    tempFile->close();

                    auto args = chapterRemuxArguments(objectName(), tempFile->fileName());
                    // Keep manual export's stream selection. MOV can expose an
                    // existing QuickTime chapter track as non-remuxable data.
                    args << "-y" << filePath;
                    auto job = new FfmpegJob(filePath, args, false);
                    job->setLabel(filePath);
                    tempFile->setParent(job);
                    JOBS.add(job);
                }
            } else {
                LOG_ERROR() << "Uncaught exception at line" << result.property("lineNumber").toInt()
                            << ":" << result.toString();
                MAIN.showStatusMessage(tr("A JavaScript error occurred during export."));
            }
        } else {
            MAIN.showStatusMessage(tr("Failed to open export-chapters.js"));
        }
    }
}

void EncodeJob::onFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    // QProcess resets its output buffers each time a render or mux phase starts.
    // Drain both channels before any retry or transition.
    appendToLog(QString::fromLocal8Bit(readAllStandardOutput()));
    appendToLog(QString::fromLocal8Bit(readAllStandardError()));
    if (m_audioExport) {
        advanceAudioExport(exitCode, exitStatus);
        return;
    }
    if (m_remuxing) {
        finishChapterRemux(exitCode, exitStatus);
        return;
    }
    if (!stopped() && exitStatus == QProcess::NormalExit && exitCode == 0
        && !m_chapterMetadata.isEmpty()) {
        emit progressUpdated(m_item, 99);
        startChapterRemux();
        return;
    }
    if (exitStatus != QProcess::NormalExit && exitCode != 0 && !stopped()) {
        LOG_INFO() << "job failed with" << exitCode;
        appendToLog(QStringLiteral("Failed with exit code %1\n").arg(exitCode));
        bool isParallel = false;
        // Parse the XML.
        if (!m_xml || !m_xml->open()) {
            if (m_xml)
                appendToLog(m_xml->errorString() + '\n');
            AbstractJob::onFinished(exitCode, exitStatus);
            return;
        }
        QDomDocument dom(xmlPath());
        dom.setContent(m_xml.data());
        m_xml->close();

        // Locate the consumer element.
        QDomNodeList consumers = dom.elementsByTagName("consumer");
        for (int i = 0; i < consumers.length(); i++) {
            QDomElement consumer = consumers.at(i).toElement();
            // If real_time is set for parallel.
            if (consumer.attribute("real_time").toInt() < -1) {
                isParallel = true;
                consumer.setAttribute("real_time", "-1");
            }
        }
        if (isParallel) {
            QString message(tr("Export job failed; trying again without Parallel processing."));
            MAIN.showStatusMessage(message);
            appendToLog(message.append("\n"));
            if (!m_xml->open()) {
                appendToLog(m_xml->errorString() + '\n');
                AbstractJob::onFinished(exitCode, exitStatus);
                return;
            }
            QTextStream textStream(m_xml.data());
            dom.save(textStream, 2);
            m_xml->close();
            MeltJob::start();
            return;
        }
    }
    if (m_chapterMetadata.isEmpty())
        MeltJob::onFinished(exitCode, exitStatus);
    else
        AbstractJob::onFinished(exitCode, exitStatus);
}
