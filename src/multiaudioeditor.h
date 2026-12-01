/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once

#include <QGroupBox>
#include "multiaudio.h"

class QLabel;
class QPushButton;
class QListWidget;
class QScrollArea;
class MultitrackModel;

namespace MultiAudio {
class Editor : public QGroupBox
{
public:
    explicit Editor(MultitrackModel &model, QWidget *parent);
    void updateTracks();
    void setEncoders(const QStringList &names);
    void setDefaults(const QString &codec, const QString &bitrate, int channels);
    QString summary(const Output &output, bool copy, const QString &codec = {},
                    const QString &bitrate = {}, int channels = 0) const;
    void setIssue(const QString &id, const QString &message, bool warning = false);
    void selectOutput(const QString &id);
    void setExportMode(bool copy, bool separate)
    {
        m_copy = copy;
        m_separate = separate;
    }

private:
    class Row;
    MultitrackModel &m_model;
    void showSelected();
    QListWidget *m_list;
    QScrollArea *m_detail;
    QLabel *m_count;
    QPushButton *m_remove;
    QString m_issueId;
    QString m_issue;
    bool m_warning = false;
    QString m_selectedId;
    QLabel *m_unassigned;
    QLabel *m_empty;
    QPushButton *m_add;
    QList<Row *> m_rows;
    QStringList m_encoders;
    QStringList m_labels;
    QStringList m_aliases;
    QString m_defaultCodec;
    QString m_defaultBitrate;
    int m_defaultChannels = 0;
    bool m_copy = false;
    bool m_separate = false;
};
}
