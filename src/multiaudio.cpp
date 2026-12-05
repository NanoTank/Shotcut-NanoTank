/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#include "multiaudio.h"

#include "mainwindow.h"
#include "mltcontroller.h"
#include "models/multitrackmodel.h"
#include "shotcut_mlt_properties.h"

#include <QCoreApplication>
#include <QDomDocument>
#include <QJsonArray>
#include <MltPlaylist.h>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <memory>
#include <QUndoStack>
#include <QUuid>

namespace MultiAudio {
namespace {
QString tr(const char *text)
{
    return QCoreApplication::translate("MultiAudio", text);
}

class EditCommand : public QUndoCommand
{
public:
    EditCommand(MultitrackModel &model, QByteArray value)
        : QUndoCommand(tr("Edit audio output tracks"))
        , m_model(model)
        , m_before(model.tractor()->get(configuration))
        , m_after(std::move(value))
    {}

    void redo() override { apply(m_after); }
    void undo() override { apply(m_before); }

private:
    void apply(const QByteArray &value)
    {
        if (m_model.tractor()) {
            m_model.tractor()->set(configuration, value.isEmpty() ? nullptr : value.constData());
            emit m_model.modified();
        }
    }

    MultitrackModel &m_model;
    QByteArray m_before;
    QByteArray m_after;
};


QByteArray serialize(const Outputs &outputs)
{
    QJsonArray array;
    for (const auto &output : outputs) {
        QJsonArray ids;
        auto sorted = output.tracks.values();
        sorted.sort();
        for (const auto &id : sorted)
            ids.append(id);
        QJsonObject entry{{"name", output.name},
                                 {"language", output.language},
                                 {"automatic", output.automatic},
                                 {"default", output.isDefault},
                                 {"tracks", ids},
                                 {"shutter", output.shutter},
                                 {"id", output.id},
                                 {"export", output.exportEnabled},
                                 {"codec", output.codec},
                                 {"bitrate", output.bitrate},
                                 {"channels", output.channels},
                                 {"layout", output.layout},
                                 {"disposition", output.disposition},
                                 {"sourceTitle", output.sourceTitle},
                                 {"imported", output.imported},
                                 {"editedName", output.editedName},
                                 {"editedLanguage", output.editedLanguage},
                                 {"editedDisposition", output.editedDisposition},
                                 {"editedDefault", output.editedDefault},
                                 {"derived", output.derived}};
        if (!output.savedEncoder.isEmpty())
            entry.insert("savedEncoder", output.savedEncoder);
        array.append(entry);
    }
    return isStandard(outputs) ? QByteArray() : QJsonDocument(array).toJson(QJsonDocument::Compact);
}

void makeExplicit(MultitrackModel &model, Outputs &list)
{
    if (isStandard(list))
        return;
    for (auto &output : list) {
        if (output.id.isEmpty())
            output.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        if (!output.automatic)
            continue;
        output.automatic = false;
        for (const auto &track : tracks(model, true)) {
            if (!track.muted)
                output.tracks.insert(track.id);
        }
    }
}
QString property(const QDomElement &element, const QString &name)
{
    for (auto child = element.firstChildElement("property"); !child.isNull();
         child = child.nextSiblingElement("property")) {
        if (child.attribute("name") == name)
            return child.text();
    }
    return {};
}
}

void setOutputs(MultitrackModel &model, Outputs list)
{
    if (!model.tractor())
        return;
    makeExplicit(model, list);
    const auto value = serialize(list);
    if (value != QByteArray(model.tractor()->get(configuration)))
        MAIN.undoStack()->push(new EditCommand(model, value));
}

void upgradeProject(MultitrackModel &model)
{
    auto tractor = model.tractor();
    tractor->Mlt::Properties::clear("shotcut:multiAudioImportPreview");
    auto list = outputs(model);
    if (!isStandard(list)) {
        makeExplicit(model, list);
        tractor->set(configuration, serialize(list).constData());
    }
}

Outputs outputs(MultitrackModel &model, bool separate, bool includeUnrouted)
{
    Outputs result;
    if (model.tractor()) {
        const auto json = QJsonDocument::fromJson(QByteArray(model.tractor()->get(configuration))).array();
        for (const auto &item : json) {
            const auto object = item.toObject();
            Output output;
            output.name = object.value("name").toString();
            output.language = object.value("language").toString();
            output.automatic = object.value("automatic").toBool();
            output.isDefault = object.value("default").toBool();
            output.shutter = object.value("shutter").toBool(true);
            output.id = object.value("id").toString();
            output.exportEnabled = object.value("export").toBool(true);
            output.codec = object.value("codec").toString();
            output.savedEncoder = object.value("savedEncoder").toString();
            output.bitrate = object.value("bitrate").toString();
            output.channels = object.value("channels").toInt();
            output.layout = object.value("layout").toString();
            output.disposition = object.value("disposition").toString();
            output.sourceTitle = object.value("sourceTitle").toString();
            output.imported = object.value("imported").toBool();
            output.editedName = object.value("editedName").toBool();
            output.editedLanguage = object.value("editedLanguage").toBool();
            output.editedDisposition = object.value("editedDisposition").toBool();
            output.editedDefault = object.value("editedDefault").toBool();
            output.derived = object.value("derived").toBool();
            for (const auto &id : object.value("tracks").toArray())
                output.tracks.insert(id.toString());
            result.append(output);
        }
    }
    if (separate && model.tractor()) {
        if (!includeUnrouted)
            result.removeIf([](const Output &output) {
                return !output.automatic && output.tracks.isEmpty() && !output.id.isEmpty();
            });
        const auto sources = tracks(model, true);
        if (isStandard(result))
            result.clear();
        QSet<QString> assigned;
        for (const auto &output : result)
            assigned.unite(output.tracks);
        for (int i = 0; i < sources.size(); ++i) {
            const auto &source = sources[i];
            if (assigned.contains(source.id))
                continue;
            std::unique_ptr<Mlt::Producer> producer(model.tractor()->track(model.trackList()[i].mlt_index));
            Mlt::Playlist playlist(*producer);
            bool audio = producer->get_int("shotcut:audio");
            for (int clip = 0; !audio && clip < playlist.count(); ++clip) {
                const std::unique_ptr<Mlt::ClipInfo> info(playlist.clip_info(clip));
                audio = info && info->producer && info->producer->get("audio_index")
                        && info->producer->get_int("audio_index") >= 0;
            }
            if (audio) {
                Output output;
                output.id = source.id;
                output.derived = true;
                output.name = source.name;
                output.tracks.insert(source.id);
                output.isDefault = result.isEmpty();
                result.append(output);
            }
        }
        const auto order = [&sources](const Output &output) {
            for (int i = 0; i < sources.size(); ++i)
                if (output.tracks.contains(sources[i].id))
                    return i;
            return int(sources.size());
        };
        std::stable_sort(result.begin(), result.end(), [&](const Output &a, const Output &b) {
            return order(a) < order(b);
        });
        return result;
    }
    if (result.isEmpty()) {
        Output standard;
        standard.automatic = standard.isDefault = true;
        result.append(standard);
    }
    return result;
}

QList<Track> tracks(MultitrackModel &model, bool assignIds, bool sourceInfo)
{
    QList<Track> result;
    if (!model.tractor())
        return result;
    QSet<QString> seen;
    for (const auto &entry : model.trackList()) {
        const std::unique_ptr<Mlt::Producer> track(model.tractor()->track(entry.mlt_index));
        if (!track)
            continue;
        auto id = QString::fromUtf8(track->get(trackId));
        if (assignIds && (id.isEmpty() || seen.contains(id))) {
            // AddTrackCommand and InsertTrackCommand keep the producer UUID across redo.
            id = MLT.ensureHasUuid(*track).toString(QUuid::WithoutBraces);
            if (seen.contains(id))
                id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            track->set(trackId, qUtf8Printable(id));
        }
        seen.insert(id);
        QJsonObject source;
        if (assignIds || sourceInfo) {
            Mlt::Playlist playlist(*track);
            bool foundClip = false;
            for (int clip = 0; clip < playlist.count(); ++clip) {
                if (playlist.is_blank(clip))
                    continue;
                if (foundClip) {
                    source = {};
                    break;
                }
                foundClip = true;
                const std::unique_ptr<Mlt::ClipInfo> info(playlist.clip_info(clip));
                if (info && info->producer) {
                    auto &producer = *info->producer;
                    source = QJsonDocument::fromJson(producer.get("shotcut:sourceStream")).object();
                    if (source.isEmpty() && producer.get("audio_index") && producer.get_int("audio_index") >= 0) {
                        const auto prefix = QStringLiteral("meta.media.%1.")
                                                .arg(producer.get_int("audio_index"));
                        const auto codec = QString::fromUtf8(producer.get(qUtf8Printable(prefix + "codec.name")));
                        if (!codec.isEmpty()) {
                            source.insert("codec_name", codec);
                            const auto rate = producer.get_int(qUtf8Printable(prefix + "codec.sample_rate"));
                            if (rate > 0)
                                source.insert("sample_rate", QString::number(rate));
                            const auto channels = producer.get_int(qUtf8Printable(prefix + "codec.channels"));
                            if (channels > 0)
                                source.insert("channels", channels);
                            const auto bitrate = producer.get_int64(qUtf8Printable(prefix + "codec.bit_rate"));
                            if (bitrate > 0)
                                source.insert("bit_rate", QString::number(bitrate));
                        }
                    }
                }
            }
        }
        result.append({id, QString::fromUtf8(track->get(kTrackNameProperty)),
                       bool(track->get_int("hide") & 2), source,
                       reinterpret_cast<quintptr>(track->get_producer())});
    }
    return result;
}

QString label(const Output &output, int index)
{
    const auto number = tr("Track %1").arg(index + 1);
    return output.name.isEmpty() ? number : QStringLiteral("%1 – %2").arg(number, output.name);
}

bool isStandard(const Outputs &list)
{
    return list.size() == 1 && list.front().automatic && list.front().isDefault
           && list.front().shutter && list.front().name.isEmpty() && list.front().language.isEmpty()
           && list.front().exportEnabled && list.front().codec.isEmpty()
           && list.front().bitrate.isEmpty() && list.front().channels == 0
           && list.front().layout.isEmpty() && list.front().disposition.isEmpty();
}

bool hasSources(const Output &output, const QList<Track> &list)
{
    return std::any_of(list.begin(), list.end(), [&](const Track &track) {
        return output.automatic ? !track.muted : output.tracks.contains(track.id);
    });
}

void remove(MultitrackModel &model, int index)
{
    auto list = outputs(model);
    if (list.size() <= 1 || index < 0 || index >= list.size())
        return;
    const bool wasDefault = list.takeAt(index).isDefault;
    if (wasDefault)
        list.front().isDefault = true;
    setOutputs(model, list);
}

void forgetTrack(MultitrackModel &model, const QString &id)
{
    auto tractor = model.tractor();
    if (!tractor || id.isEmpty() || !tractor->get(configuration))
        return;
    auto list = QJsonDocument::fromJson(tractor->get(configuration)).array();
    bool changed = false;
    for (int i = list.size() - 1; i >= 0; --i) {
        auto output = list[i].toObject();
        auto ids = output.value("tracks").toArray();
        const auto before = ids.size();
        for (int j = ids.size() - 1; j >= 0; --j) {
            if (ids[j].toString() == id)
                ids.removeAt(j);
        }
        if (ids.size() == before)
            continue;
        changed = true;
        if (ids.isEmpty() && (output.value("derived").toBool() || output.value("imported").toBool())) {
            list.removeAt(i);
        } else {
            output["tracks"] = ids;
            list[i] = output;
        }
    }
    if (changed)
        tractor->set(configuration, QJsonDocument(list).toJson(QJsonDocument::Compact).constData());
}

void route(QDomDocument &document, const Output &output)
{
    const auto root = document.documentElement();
    QDomElement timeline;
    QHash<QString, QString> ids;
    for (auto node = root.firstChildElement(); !node.isNull(); node = node.nextSiblingElement()) {
        const auto id = property(node, trackId);
        if (!id.isEmpty())
            ids.insert(node.attribute("id"), id);
        if (node.tagName() == "tractor")
            timeline = node;
    }
    if (!output.automatic) {
        for (auto track = timeline.firstChildElement("track"); !track.isNull();
             track = track.nextSiblingElement("track")) {
            const auto id = ids.value(track.attribute("producer"));
            const auto hide = track.attribute("hide");
            const bool videoHidden = hide == "video" || hide == "both";
            if (!output.tracks.contains(id))
                track.setAttribute("hide", videoHidden ? "both" : "audio");
            else if (videoHidden)
                track.setAttribute("hide", "video");
            else
                track.removeAttribute("hide");
        }
    }
    if (!output.shutter) {
        for (auto filter = timeline.firstChildElement("filter"); !filter.isNull();
             filter = filter.nextSiblingElement("filter")) {
            if (property(filter, "mlt_service") == "nanotank_camera_flash") {
                for (auto child = filter.firstChildElement("property"); !child.isNull();
                     child = child.nextSiblingElement("property")) {
                    if (child.attribute("name") == "shutter") {
                        filter.removeChild(child);
                        break;
                    }
                }
                auto shutter = document.createElement("property");
                shutter.setAttribute("name", "shutter");
                shutter.appendChild(document.createTextNode("0"));
                filter.appendChild(shutter);
            }
        }
    }
}
}
