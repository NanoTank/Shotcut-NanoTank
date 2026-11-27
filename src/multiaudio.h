/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once

#include <QList>
#include <QSet>
#include <QString>

class QComboBox;
class QLabel;
class QWidget;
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
};
struct Track
{
    QString id;
    QString name;
    bool muted;
};

using Outputs = QList<Output>;
Outputs outputs(MultitrackModel &model);
void setOutputs(MultitrackModel &model, const Outputs &outputs, const QString &preview = {});
QList<Track> tracks(MultitrackModel &model, bool assignIds = false);
QString label(const Output &output, int index);
bool isStandard(const Outputs &outputs);
bool hasSources(const Output &output, const QList<Track> &tracks);
void edit(MultitrackModel &model, QWidget *parent, int index, bool append = false);
void remove(MultitrackModel &model, int index);
void forgetTrack(MultitrackModel &model, const QString &id);
void setupPreview(MultitrackModel &model, QComboBox *combo, QWidget *panel, QLabel *status);
void route(QDomDocument &document, const Output &output);
}
