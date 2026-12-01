/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once

#include <QList>
#include <QJsonObject>
#include <QSet>
#include <QString>

class QDomDocument;
class MultitrackModel;

namespace MultiAudio {
inline constexpr auto trackId = "shotcut:multiAudioId";
inline constexpr auto configuration = "shotcut:multiAudio";
struct Output
{
    QString name;
    QString language;
    bool automatic = false;
    bool isDefault = false;
    QSet<QString> tracks;
    bool shutter = true;
    QString id;
    bool exportEnabled = true;
    QString codec;
    QString savedEncoder;
    QString bitrate;
    int channels = 0;
    QString layout;
    QString disposition;
    QString sourceTitle;
    bool imported = false;
    bool editedName = false;
    bool editedLanguage = false;
    bool editedDisposition = false;
    bool editedDefault = false;
    bool derived = false;
};
struct Track
{
    QString id;
    QString name;
    bool muted;
    QJsonObject source;
    quintptr identity;
};

using Outputs = QList<Output>;
Outputs outputs(MultitrackModel &model, bool separate = false, bool includeUnrouted = false);
void setOutputs(MultitrackModel &model, Outputs outputs);
void upgradeProject(MultitrackModel &model);
QList<Track> tracks(MultitrackModel &model, bool assignIds = false, bool sourceInfo = false);
QString label(const Output &output, int index);
bool isStandard(const Outputs &outputs);
bool hasSources(const Output &output, const QList<Track> &tracks);
void remove(MultitrackModel &model, int index);
void forgetTrack(MultitrackModel &model, const QString &id);
void route(QDomDocument &document, const Output &output);
}
