/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#include "multiaudioimport.h"

#include "commands/timelinecommands.h"
#include "docks/timelinedock.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "multiaudio.h"
#include "shotcut_mlt_properties.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QGridLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QProcess>
#include <QScrollArea>
#include <QStandardPaths>
#include <QUndoStack>
#include <QUuid>
#include <MltChain.h>
#include <algorithm>
#include <cmath>
#include <memory>

namespace MultiAudio {
namespace {
constexpr auto importedProperty = "shotcut:multiAudioImported";
constexpr auto streamLanguage = "shotcut:multiAudioLanguage";

QString tr(const char *text)
{
    return QCoreApplication::translate("MultiAudioImport", text);
}

struct Stream
{
    int number;
    int ordinal;
    QString name;
    QString language;
    QString codec;
    int channels;
    bool isDefault;
    double start;
    double end;
};

double seconds(const QJsonValue &value, double fallback)
{
    bool valid = false;
    const double number = value.toString().toDouble(&valid);
    return valid && std::isfinite(number) ? number : fallback;
}

QString tag(const QJsonObject &stream, const QString &name)
{
    const auto tags = stream.value("tags").toObject();
    for (auto it = tags.begin(); it != tags.end(); ++it) {
        if (it.key().compare(name, Qt::CaseInsensitive) == 0)
            return it.value().toString();
    }
    return {};
}

QString languageCode(const QString &tag)
{
    const auto code = tag.toLower();
    const auto language = QLocale::codeToLanguage(code);
    const auto normalized = QLocale::languageToCode(language, QLocale::ISO639Part2T);
    return normalized.isEmpty() && code.size() == 3 ? code : normalized;
}

QJsonArray readStreams(const QString &path)
{
    QString program = QDir(QCoreApplication::applicationDirPath()).filePath("ffprobe");
#ifdef Q_OS_WIN
    program += ".exe";
#endif
    if (!QFileInfo(program).isExecutable())
        program = QStandardPaths::findExecutable("ffprobe");
    if (program.isEmpty())
        return {};
    QProcess probe;
    probe.start(program, {"-v", "error", "-show_streams", "-of", "json", path});
    if (!probe.waitForFinished(2000)) {
        if (probe.state() != QProcess::NotRunning) {
            probe.kill();
            probe.waitForFinished();
        }
        return {};
    }
    if (probe.exitStatus() != QProcess::NormalExit || probe.exitCode())
        return {};
    return QJsonDocument::fromJson(probe.readAllStandardOutput()).object().value("streams").toArray();
}

QList<Stream> audioStreams(const QJsonArray &streams, int videoIndex)
{
    double origin = 0;
    for (const auto &entry : streams) {
        const auto stream = entry.toObject();
        if (stream.value("index").toInt(-1) == videoIndex)
            origin = seconds(stream.value("start_time"), 0);
    }

    QList<Stream> result;
    for (const auto &entry : streams) {
        const auto stream = entry.toObject();
        if (stream.value("codec_type") != "audio")
            continue;
        const auto disposition = stream.value("disposition").toObject();
        const auto language = languageCode(tag(stream, "language"));
        const double start = seconds(stream.value("start_time"), origin);
        double end = start + seconds(stream.value("duration"), INFINITY);
        const auto durationTag = tag(stream, "DURATION").split(':');
        if (!std::isfinite(end) && durationTag.size() == 3) {
            end = durationTag[0].toDouble() * 3600 + durationTag[1].toDouble() * 60
                  + durationTag[2].toDouble();
            if (end <= start)
                end = INFINITY;
        }

        auto name = tag(stream, "title");
        if (name.isEmpty())
            name = tag(stream, "handler_name");
        if (name.isEmpty() || name == "SoundHandler")
            name = language.isEmpty() || language == "und"
                       ? tr("Audio stream %1").arg(result.size() + 1)
                       : QLocale::languageToString(QLocale::codeToLanguage(language));
        result.append({stream.value("index").toInt(), int(result.size()), name, language,
                       stream.value("codec_name").toString(), stream.value("channels").toInt(),
                       disposition.value("default").toInt() != 0, start - origin, end - origin});
    }
    return result;
}

class ImportTrack : public Timeline::AddTrackCommand
{
public:
    ImportTrack(MultitrackModel &model, bool video, QString name = {}, QString language = {})
        : AddTrackCommand(model, video)
        , m_model(model)
        , m_name(std::move(name))
        , m_language(std::move(language))
        , id(QUuid::createUuid().toString(QUuid::WithoutBraces))
    {}

    void redo() override
    {
        AddTrackCommand::redo();
        const std::unique_ptr<Mlt::Producer> track(
            m_model.tractor()->track(m_model.trackList().at(trackIndex()).mlt_index));
        track->set(trackId, qUtf8Printable(id));
        if (!m_name.isEmpty())
            m_model.setTrackName(trackIndex(), m_name);
        if (!m_language.isEmpty())
            track->set(streamLanguage, qUtf8Printable(m_language));
    }

    MultitrackModel &m_model;
    QString m_name;
    QString m_language;
    const QString id;
};

QString videoOnly(Mlt::Producer &source)
{
    source.set("audio_index", -1);
    source.set("astream", -1);
    source.set(importedProperty, 1);
    return MLT.XML(&source);
}

struct Clip
{
    Stream stream;
    QString xml;
    int delay;
    int output;
};
}

namespace {
bool isCandidate(Mlt::Producer &source, QString &path)
{
    const QString service = QString::fromUtf8(source.get("mlt_service"));
    if (!source.is_valid() || !service.startsWith("avformat") || source.get_int(importedProperty)
        || source.get_int("video_index") < 0 || source.get_int("audio_index") < 0)
        return false;
    const auto original = QString::fromUtf8(source.get(kOriginalResourceProperty));
    path = original.isEmpty() ? QString::fromUtf8(source.get("resource")) : original;
    if (!QFileInfo(path).isFile())
        return false;
    const int streamCount = source.get_int("meta.media.nb_streams");
    if (streamCount == 0 || !original.isEmpty())
        return true;
    int audioCount = 0;
    for (int index = 0; index < streamCount; ++index) {
        const auto key = QStringLiteral("meta.media.%1.stream.type").arg(index);
        audioCount += QString::fromUtf8(source.get(qUtf8Printable(key))) == "audio";
    }
    return audioCount > 1;
}

enum class Result { Continue, Cancelled, Applied };

Result importClip(TimelineDock &dock, Mlt::Producer &source, QString &xml, int position)
{
    QString path;
    if (!isCandidate(source, path))
        return Result::Continue;

    const auto streams = audioStreams(readStreams(path), source.get_int("video_index"));
    if (streams.size() < 2)
        return Result::Continue;
    auto &model = *dock.model();
    auto previous = outputs(model);
    bool hadTimeline = false;
    for (const auto &entry : model.trackList()) {
        const std::unique_ptr<Mlt::Producer> track(model.tractor()->track(entry.mlt_index));
        Mlt::Playlist playlist(*track);
        for (int i = 0; i < playlist.count(); ++i)
            hadTimeline |= !playlist.is_blank(i);
    }
    const bool keepPrevious = hadTimeline || !isStandard(previous);

    QDialog dialog(&dock);
    dialog.setWindowTitle(tr("Import multiple audio streams"));
    auto layout = new QVBoxLayout(&dialog);
    auto mode = new QComboBox(&dialog);
    mode->setObjectName("multiAudioImportMode");
    mode->addItems({tr("Use default audio stream only"), tr("Import audio streams separately"),
                    tr("Import video only")});
    layout->addWidget(mode);
    auto settings = new QWidget(&dialog);
    auto options = new QVBoxLayout(settings);
    auto group = new QCheckBox(tr("Group video and audio clips"), settings);
    group->setChecked(true);
    options->addWidget(group);
    auto assign = new QCheckBox(tr("Create audio output tracks automatically"), settings);
    assign->setObjectName("multiAudioImportAssign");
    assign->setChecked(true);
    options->addWidget(assign);
    if (keepPrevious) {
        auto description = new QLabel(
            tr("Choose a new or existing output for each stream. Existing automatic mixes keep "
               "their current timeline tracks when new outputs are created."), settings);
        description->setWordWrap(true);
        options->addWidget(description);
    }

    auto scroll = new QScrollArea(settings);
    scroll->setWidgetResizable(true);
    auto entries = new QWidget;
    auto grid = new QGridLayout(entries);
    QList<QCheckBox *> selections;
    QList<QComboBox *> destinations;
    for (int i = 0; i < streams.size(); ++i) {
        const auto &stream = streams[i];
        auto check = new QCheckBox(
            tr("#%1  %2  ·  %3  ·  %4  ·  %5 channels")
                .arg(stream.number).arg(stream.name, stream.language, stream.codec)
                .arg(stream.channels) + (stream.isDefault ? tr("  (Default)") : QString()), entries);
        check->setObjectName(QStringLiteral("multiAudioStream%1").arg(i));
        check->setChecked(true);
        grid->addWidget(check, i, 0);
        selections.append(check);
        auto output = new QComboBox(entries);
        output->setObjectName(QStringLiteral("multiAudioDestination%1").arg(i));
        output->addItem(tr("New audio output track"), -1);
        if (keepPrevious) {
            for (int j = 0; j < previous.size(); ++j)
                output->addItem(label(previous[j], j), j);
        }
        output->addItem(tr("No output assignment"), -2);
        grid->addWidget(output, i, 1);
        destinations.append(output);
        QObject::connect(assign, &QCheckBox::toggled, output, &QWidget::setEnabled);
        QObject::connect(check, &QCheckBox::toggled, output, [=](bool checked) {
            output->setVisible(checked);
        });
    }
    scroll->setWidget(entries);
    options->addWidget(scroll);
    layout->addWidget(settings);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    QObject::connect(mode, &QComboBox::currentIndexChanged, settings,
                     [=](int index) { settings->setVisible(index == 1); });
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    settings->hide();
    if (dialog.exec() != QDialog::Accepted)
        return Result::Cancelled;

    const auto defaultStream = std::find_if(streams.begin(), streams.end(),
        [](const Stream &stream) { return stream.isDefault; });
    if (!mode->currentIndex()) {
        const auto &selected = defaultStream != streams.end() ? *defaultStream : streams.front();
        source.set("audio_index", selected.number);
        source.set("astream", selected.ordinal);
        source.set(importedProperty, 1);
        xml = MLT.XML(&source);
        return Result::Continue;
    }
    if (mode->currentIndex() == 2) {
        xml = videoOnly(source);
        return Result::Continue;
    }

    const int sourceIn = source.get_in();
    const int pastEnd = source.get_out() + 1;
    const auto frame = [](double time) { return qRound(time * MLT.profile().fps()); };
    QList<Clip> clips;
    for (int i = 0; i < streams.size(); ++i) {
        if (!selections[i]->isChecked())
            continue;
        const auto &stream = streams[i];
        const int offset = frame(stream.start);
        const int first = qMax(sourceIn, offset);
        const int end = std::isfinite(stream.end) ? qMin(pastEnd, frame(stream.end)) : pastEnd;
        if (first >= end)
            continue;
        Mlt::Chain audio(MLT.profile(), "avformat", qUtf8Printable(path));
        if (!audio.is_valid())
            return Result::Cancelled;
        audio.set("video_index", -1);
        audio.set("vstream", -1);
        audio.set("audio_index", stream.number);
        audio.set("astream", stream.ordinal);
        audio.set(kDisableProxyProperty, 1);
        audio.set(importedProperty, 1);
        audio.set(kShotcutCaptionProperty, qUtf8Printable(stream.name));
        audio.set(streamLanguage, qUtf8Printable(stream.language));
        // The avformat producer keeps its source clock when video is disabled.
        // Place the clip at the first audible frame and seek to the same source time.
        audio.set_in_and_out(first, end - 1);
        clips.append({stream, MLT.XML(&audio), first - sourceIn,
                      assign->isChecked() ? destinations[i]->currentData().toInt() : -2});
    }
    if (clips.isEmpty()) {
        QMessageBox::warning(&dock, dialog.windowTitle(),
                             tr("Select an audio stream that overlaps the video selection."));
        return Result::Cancelled;
    }

    const bool routed = std::any_of(clips.begin(), clips.end(), [](const Clip &clip) {
        return clip.output != -2;
    });
    auto list = keepPrevious ? previous : Outputs{};
    if (routed && keepPrevious) {
        const auto existing = tracks(model, true);
        for (auto &output : list) {
            if (output.automatic) {
                output.automatic = false;
                for (const auto &track : existing)
                    if (!track.muted)
                        output.tracks.insert(track.id);
            }
        }
    }

    auto stack = MAIN.undoStack();
    stack->beginMacro(tr("Import multiple audio streams"));
    const bool newTimeline = model.rowCount() == 0;
    {
        Mlt::Controller::RefreshBlocker blocker;
        auto videoTrack = new ImportTrack(model, true);
        stack->push(videoTrack);
        const int videoRow = videoTrack->trackIndex();
        stack->push(new Timeline::OverwriteCommand(model, videoRow, position, videoOnly(source), false));
        auto grouping = std::make_unique<Timeline::GroupCommand>(model);
        grouping->addToGroup(videoRow, model.clipIndex(videoRow, position));

        int defaultOutput = -1;
        bool preferred = false;
        for (const auto &clip : clips) {
            auto track = new ImportTrack(model, false, clip.stream.name, clip.stream.language);
            stack->push(track);
            const int row = track->trackIndex();
            const int clipStart = position + clip.delay;
            stack->push(new Timeline::OverwriteCommand(model, row, clipStart, clip.xml, false));
            grouping->addToGroup(row, model.clipIndex(row, clipStart));
            if (clip.output == -2)
                continue;
            int index = clip.output;
            if (index < 0) {
                index = list.size();
                Output output;
                output.name = clip.stream.name;
                output.language = clip.stream.language;
                list.append(output);
            }
            if (list[index].id.isEmpty())
                list[index].id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            list[index].tracks.insert(track->id);
            if (defaultOutput < 0 || (clip.stream.isDefault && !preferred)) {
                defaultOutput = index;
                preferred = clip.stream.isDefault;
            }
        }
        if (group->isChecked())
            stack->push(grouping.release());
        if (defaultOutput >= 0) {
            if (!keepPrevious)
                list[defaultOutput].isDefault = true;
            setOutputs(model, list);
        }
    }
    stack->endMacro();
    if (newTimeline || dock.position() < 0)
        MAIN.openCut(new Mlt::Producer(model.tractor()));
    MLT.refreshConsumer();
    return Result::Applied;
}
}

int appendPosition(TimelineDock &dock, int track)
{
    auto model = dock.model();
    if (track < 0 || track >= model->trackList().size())
        return 0;
    const std::unique_ptr<Mlt::Producer> producer(
        model->tractor()->track(model->trackList().at(track).mlt_index));
    Mlt::Playlist playlist(*producer);
    return playlist.count() == 1 && playlist.is_blank(0) ? 0 : playlist.get_playtime();
}

bool import(TimelineDock &dock, QString &xml, int track, int position, Placement placement)
{
    if (!xml.contains(QStringLiteral("avformat")) || xml.contains(QStringLiteral("<tractor")))
        return false;
    Mlt::Producer source(MLT.profile(), "xml-string", qUtf8Printable(xml));
    if (source.type() != mlt_service_playlist_type)
        return importClip(dock, source, xml, position) != Result::Continue;

    Mlt::Playlist playlist(source);
    if (playlist.count() == 1) {
        if (playlist.is_blank(0))
            return false;
        const std::unique_ptr<Mlt::ClipInfo> info(playlist.clip_info(0));
        Mlt::Producer clip(info->producer);
        clip.set_in_and_out(info->frame_in, info->frame_out);
        return importClip(dock, clip, xml, position) != Result::Continue;
    }

    bool multiple = false;
    for (int i = 0; i < playlist.count() && !multiple; ++i) {
        if (!playlist.is_blank(i)) {
            const std::unique_ptr<Mlt::ClipInfo> info(playlist.clip_info(i));
            QString path;
            multiple = isCandidate(*info->producer, path);
        }
    }
    if (!multiple)
        return false;

    auto model = dock.model();
    auto stack = MAIN.undoStack();
    stack->beginMacro(tr("Import media files"));
    std::unique_ptr<Mlt::Producer> destination;
    if (track >= 0 && track < model->trackList().size())
        destination.reset(model->tractor()->track(model->trackList().at(track).mlt_index));

    for (int i = 0; i < playlist.count(); ++i) {
        if (playlist.is_blank(i)) {
            position += playlist.clip_length(i);
            continue;
        }
        const std::unique_ptr<Mlt::ClipInfo> info(playlist.clip_info(i));
        Mlt::Producer clip(info->producer);
        clip.set_in_and_out(info->frame_in, info->frame_out);
        auto itemXml = MLT.XML(&clip);
        Mlt::Producer item(MLT.profile(), "xml-string", qUtf8Printable(itemXml));
        const auto result = importClip(dock, item, itemXml, position);
        if (result == Result::Cancelled)
            continue;
        if (result == Result::Continue) {
            if (!destination) {
                auto command = new Timeline::AddTrackCommand(*model, true);
                stack->push(command);
                destination.reset(model->tractor()->track(
                    model->trackList().at(command->trackIndex()).mlt_index));
            }
            int row = 0;
            for (; row < model->trackList().size(); ++row) {
                const std::unique_ptr<Mlt::Producer> candidate(
                    model->tractor()->track(model->trackList().at(row).mlt_index));
                if (candidate->get_producer() == destination->get_producer())
                    break;
            }
            if (row < model->rowCount()) {
                if (placement == Placement::Insert)
                    stack->push(new Timeline::InsertCommand(*model, *dock.markersModel(), row,
                                                           position, itemXml, false));
                else
                    stack->push(new Timeline::OverwriteCommand(*model, row, position, itemXml, false));
            }
        }
        position += info->frame_count;
    }
    stack->endMacro();
    if (dock.position() < 0 && model->rowCount() > 0)
        MAIN.openCut(new Mlt::Producer(model->tractor()));
    MLT.refreshConsumer();
    return true;
}
}
