/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once

#include <QHash>
#include <QPointer>
#include <QWidget>
#include "multiaudio.h"

class QDialog;
class QLabel;
class QPushButton;
class QVBoxLayout;
class MultitrackModel;

namespace MultiAudio {
struct EncodingDefaults
{
    QString codec;
    QString formatCodec;
    QString bitrate;
    QString quality;
    QString compression;
    QString layout;
    int channels = 0;
    int sampleRate = 0;
};

class Editor : public QWidget
{
public:
    explicit Editor(MultitrackModel &model, QWidget *parent);
    void updateTracks();
    void setEncoders(const QStringList &names);
    void setDefaults(const EncodingDefaults &defaults, bool originalMetadata);
    QString summary(const Output &output, bool copy) const;
    void setIssue(const QString &id, const QString &message, bool warning = false);
    void selectOutput(const QString &id);
    void setExportMode(bool copy, bool separate)
    {
        m_copy = copy;
        m_separate = separate;
    }

private:
    class Row;
    void selectRow(int index, bool scroll = false);
    void editOutput(int index);
    void enableOutput(int index, bool enabled);
    QString codecLabel(const QString &codec) const;
    MultitrackModel &m_model;
    QVBoxLayout *m_list;
    QLabel *m_count;
    QPushButton *m_remove;
    QLabel *m_unassigned;
    QLabel *m_empty;
    QPushButton *m_add;
    QList<Row *> m_rows;
    QList<Track> m_sources;
    QPointer<QDialog> m_dialog;
    QString m_issueId;
    QString m_issue;
    bool m_warning = false;
    int m_selected = -1;
    QString m_selectedId;
    QStringList m_encoders;
    QHash<QString, QString> m_codecLabels;
    EncodingDefaults m_defaults;
    bool m_originalMetadata = true;
    bool m_copy = false;
    bool m_separate = false;
};
}
