/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#include "streamcopy.h"

#include "controllers/filtercontroller.h"
#include "mainwindow.h"
#include "mltcontroller.h"
#include "qmltypes/qmlmetadata.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDomDocument>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>
#include <memory>

namespace StreamCopy {
namespace {
QString tr(const char *message)
{
    return QCoreApplication::translate("StreamCopy", message);
}

QString property(const QDomElement &element, const QString &name)
{
    for (auto child = element.firstChildElement("property"); !child.isNull();
         child = child.nextSiblingElement("property"))
        if (child.attribute("name") == name)
            return child.text();
    return {};
}

QString activeFilter(const QDomElement &element, bool video, bool shutter)
{
    for (auto child = element.firstChildElement(); !child.isNull();
         child = child.nextSiblingElement()) {
        if ((child.tagName() != "filter" && child.tagName() != "link")
            || property(child, "disable").toInt())
            continue;
        const auto service = property(child, "mlt_service");
        if (service == "audiolevel")
            continue;
        if (service == "timeremap")
            return service;
        if (service == "nanotank_camera_flash") {
            if (video || (shutter && (property(child, "shutter").isEmpty() || property(child, "shutter").toInt())))
                return service;
            continue;
        }
        const auto id = property(child, "shotcut:filter");
        const auto meta = MAIN.filterController()->metadata(id.isEmpty() ? service : id);
        if (meta) {
            if (meta->isAudio() != video)
                return meta->name();
            continue;
        }
        if (child.tagName() == "filter" && !service.isEmpty()) {
            const std::unique_ptr<Mlt::Properties> data(
                MLT.repository()->metadata(mlt_service_filter_type, qUtf8Printable(service)));
            if (data && data->is_valid()) {
                Mlt::Properties tags(data->get_data("tags"));
                bool audioTag = false;
                bool videoTag = false;
                for (int index = 0; tags.is_valid() && index < tags.count(); ++index) {
                    audioTag |= !qstricmp(tags.get(index), "Audio");
                    videoTag |= !qstricmp(tags.get(index), "Video");
                }
                if (video ? (audioTag && !videoTag) : (videoTag && !audioTag))
                    continue;
            }
        }
        return service.isEmpty() ? child.tagName() : service;
    }
    return {};
}

bool wait(QProcess &process, int timeout)
{
    if (process.waitForFinished(timeout))
        return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    if (process.state() != QProcess::NotRunning) {
        process.kill();
        process.waitForFinished();
    }
    return false;
}

double timestamp(const QString &value)
{
    const auto parts = value.split(':');
    if (parts.size() == 3)
        return parts[0].toDouble() * 3600 + parts[1].toDouble() * 60 + parts[2].toDouble();
    return -1;
}
}

QString executable(const QString &name)
{
#ifdef Q_OS_WIN
    const auto binary = name + ".exe";
#else
    const auto &binary = name;
#endif
    const auto bundled = QDir(QCoreApplication::applicationDirPath()).filePath(binary);
    return QFileInfo(bundled).isExecutable() ? bundled : QStandardPaths::findExecutable(binary);
}

QJsonObject probe(const QString &path, bool includeChapters)
{
    const auto program = executable("ffprobe");
    if (program.isEmpty())
        return {};
    QProcess process;
    QStringList arguments{"-v", "error", "-show_streams", "-show_format"};
    if (includeChapters)
        arguments << "-show_chapters";
    arguments << "-of" << "json" << path;
    process.start(program, arguments);
    return wait(process, 3000) ? QJsonDocument::fromJson(process.readAllStandardOutput()).object()
                               : QJsonObject{};
}

QString tag(const QJsonObject &stream, const QString &name)
{
    const auto tags = stream.value("tags").toObject();
    for (auto it = tags.begin(); it != tags.end(); ++it)
        if (it.key().compare(name, Qt::CaseInsensitive) == 0)
            return it.value().toString();
    return {};
}

QString dispositions(const QJsonObject &stream)
{
    const auto flags = stream.value("disposition").toObject();
    QStringList active;
    for (auto it = flags.begin(); it != flags.end(); ++it)
        if (it.value().toInt())
            active << it.key();
    return active.join('+');
}

Inspection::Inspection(const QString &target, const QString &container,
                       double fps)
    : m_target(target), m_container(container), m_fps(fps)
{}

QString Inspection::source(const QDomDocument &document, bool video, bool shutter,
                           EncodeJob::Source &result, QJsonObject &stream)
{
    const auto root = document.documentElement();
    const auto type = video ? QStringLiteral("video") : QStringLiteral("audio");
    const auto indexProperty = video ? QStringLiteral("video_index") : QStringLiteral("audio_index");
    const auto frames = [this](const QString &value) {
        if (value.contains(':'))
            return qRound64(timestamp(value) * m_fps);
        bool ok = false;
        const auto number = value.toLongLong(&ok);
        return ok ? number : qint64(-1);
    };
    const auto filterError = [](const QString &filter) {
        return tr("Active filter: %1.").arg(filter);
    };
    QHash<QString, QDomElement> elements;
    QDomElement timeline;
    QDomElement lastProducer;
    for (auto node = root.firstChildElement(); !node.isNull(); node = node.nextSiblingElement()) {
        if (node.hasAttribute("id"))
            elements.insert(node.attribute("id"), node);
        if (node.tagName() == "tractor")
            timeline = node;
        if (node.tagName() == "chain" || node.tagName() == "producer")
            lastProducer = node;
    }

    struct Clip {
        QDomElement producer;
        qint64 position;
        qint64 in;
        qint64 out;
    };
    QList<Clip> clips;
    const auto candidates = [&](const QDomElement &producer) {
        return property(producer, indexProperty) != "-1";
    };
    if (timeline.isNull()) {
        if (!lastProducer.isNull())
            clips.append({lastProducer, 0, frames(lastProducer.attribute("in", "0")),
                          frames(lastProducer.attribute("out"))});
    } else {
        const auto filter = activeFilter(timeline, video, shutter);
        if (!filter.isEmpty())
            return filterError(filter);
        for (auto track = timeline.firstChildElement("track"); !track.isNull();
             track = track.nextSiblingElement("track")) {
            const auto id = track.attribute("producer");
            const auto hidden = track.attribute("hide");
            if (id == "background" || hidden == type || hidden == "both")
                continue;
            const auto playlist = elements.value(id);
            if (playlist.tagName() != "playlist")
                return tr("The timeline contains an unsupported track or transition.");
            const auto filter = activeFilter(playlist, video, shutter);
            qint64 position = 0;
            for (auto item = playlist.firstChildElement(); !item.isNull();
                 item = item.nextSiblingElement()) {
                if (item.tagName() == "blank") {
                    const auto length = frames(item.attribute("length"));
                    if (length < 0)
                        return tr("The timeline contains an unknown gap duration.");
                    position += length;
                } else if (item.tagName() == "entry") {
                    const auto producer = elements.value(item.attribute("producer"));
                    const auto in = frames(item.attribute("in", "0"));
                    const auto out = frames(item.attribute("out"));
                    if (candidates(producer)) {
                        if (!filter.isEmpty())
                            return filterError(filter);
                        clips.append({producer, position, in, out});
                    }
                    position += out - in + 1;
                }
            }
        }
        for (auto transition = timeline.firstChildElement("transition"); !transition.isNull();
             transition = transition.nextSiblingElement("transition")) {
            if (property(transition, "disable").toInt())
                continue;
            const auto service = property(transition, "mlt_service");
            if (!video && service == "mix" && property(transition, "a_track") == "0"
                && property(transition, "duck_threshold").toDouble() == 0
                && property(transition, "sum").toInt() == 1)
                continue;
            if (video && (service == "mix" || service == "qtblend" || service == "movit.overlay"))
                continue;
            if (!video && (service == "qtblend" || service == "movit.overlay"))
                continue;
            return tr("Active transition: %1.").arg(service);
        }
    }
    if (clips.size() != 1)
        return tr("The output must use exactly one source stream without cuts or mixing.");
    const auto &clip = clips.front();
    const auto service = property(clip.producer, "mlt_service");
    if (service != "avformat" && service != "avformat-novalidate")
        return tr("The source uses a generator, transition or time remapping.");
    const auto filter = activeFilter(clip.producer, video, shutter);
    if (!filter.isEmpty())
        return filterError(filter);
    if (property(clip.producer, "video_delay").toDouble() != 0)
        return tr("The source has an audio/video synchronization adjustment.");
    if (video) {
        for (const auto key : {"force_progressive", "force_tff", "force_aspect_ratio",
                               "force_colorspace", "force_color_trc", "force_full_luma", "rotate"}) {
            if (!property(clip.producer, key).isEmpty())
                return tr("The source video setting %1 was overridden.").arg(key);
        }
    }
    const auto resource = property(clip.producer, "resource");
    const auto original = property(clip.producer, "shotcut:resource");
    if (!original.isEmpty() && original != resource)
        return tr("Turn off proxy or preview-scale export to copy the original stream.");
    const auto path = QFileInfo(QDir(root.attribute("root")).absoluteFilePath(resource)).canonicalFilePath();
    if (path.isEmpty() || !QFileInfo(path).isFile())
        return tr("The original local media file is unavailable.");
    if (path == QFileInfo(m_target).canonicalFilePath())
        return tr("The export destination is an original media file.");
    bool validIndex = false;
    const auto index = property(clip.producer, indexProperty).toInt(&validIndex);
    if (!validIndex || index < 0)
        return tr("The original stream index could not be identified.");
    if (!m_files.contains(path))
        m_files.insert(path, probe(path));
    const auto file = m_files.value(path);
    const auto format = file.value("format").toObject();
    for (const auto &entry : file.value("streams").toArray())
        if (entry.toObject().value("index").toInt(-1) == index)
            stream = entry.toObject();
    if (stream.value("codec_type") != type || stream.value("disposition").toObject()
                                                 .value("attached_pic").toInt())
        return tr("FFprobe could not verify the selected source stream.");
    const auto length = frames(property(clip.producer, "length"));
    const double origin = format.value("start_time").toString().toDouble();
    double offset = clip.position / m_fps;
    if (video && !timeline.isNull())
        offset += origin - stream.value("start_time").toString().toDouble();
    qint64 naturalIn = 0;
    if (!video && property(clip.producer, "video_index") == "-1"
        && property(clip.producer, "shotcut:multiAudioImported").toInt()) {
        const auto videoIndex = property(clip.producer, "shotcut:sourceVideoIndex");
        const auto entries = file.value("streams").toArray();
        for (const auto &value : entries) {
            const auto picture = value.toObject();
            if (picture.value("codec_type") != "video"
                || (!videoIndex.isEmpty() && picture.value("index").toInt(-1) != videoIndex.toInt()))
                continue;
            bool startKnown = false;
            const double start = stream.value("start_time").toString().toDouble(&startKnown);
            const double videoStart = picture.value("start_time").toString().toDouble();
            if (startKnown) {
                naturalIn = qRound64((start - videoStart) * m_fps);
                offset += origin - videoStart - naturalIn / m_fps;
            }
            break;
        }
    }
    if (clip.in != naturalIn || clip.out < 0 || clip.position < 0 || (video && clip.position != 0))
        return tr("The source timing has been changed.");
    if (clip.out + 1 != length) {
        bool validStart = false;
        bool validDuration = false;
        const double start = stream.value("start_time").toString().toDouble(&validStart);
        const double duration = stream.value("duration").toString().toDouble(&validDuration);
        const double taggedEnd = timestamp(tag(stream, "duration"));
        const double end = validStart && validDuration ? start + duration : taggedEnd;
        const double localOrigin = origin + clip.position / m_fps - offset - naturalIn / m_fps;
        if (video || end < 0 || std::abs((end - localOrigin) * m_fps - (clip.out + 1)) > 0.51)
            return tr("The source timing has been changed.");
    }

    if (video && !timeline.isNull() && frames(timeline.attribute("out")) > clip.out)
        return tr("The timeline extends beyond the original video.");
    const auto cacheKey = path + QChar(0) + QString::number(index);
    if (!m_checkedStreams.contains(cacheKey)) {
        QTemporaryDir check;
        if (!check.isValid())
            return tr("Could not create a temporary file for the container check.");
        QProcess process;
        process.start(executable("ffmpeg"),
                      {"-hide_banner", "-loglevel", "error", "-nostdin", "-xerror", "-i", path,
                       "-map", QStringLiteral("0:%1").arg(index), "-c", "copy",
                       "-map_chapters", "-1", "-frames:0", "1", "-f", m_container,
                       check.filePath("check")});
        const bool compatible = wait(process, 4000);
        m_checkedStreams.insert(cacheKey, compatible ? QString{} : tr("Codec %1 cannot be copied to %2. %3")
            .arg(stream.value("codec_name").toString(), m_container,
                 QString::fromLocal8Bit(process.readAllStandardError()).trimmed()));
    }
    const QFileInfo sourceFile(path);
    result = {path, index, qRound64(offset * 1000000.0), dispositions(stream),
              sourceFile.size(), sourceFile.lastModified().toMSecsSinceEpoch()};
    return m_checkedStreams.value(cacheKey);
}
}
