/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once

#include <QGroupBox>

class QLabel;
class QPushButton;
class QVBoxLayout;
class MultitrackModel;

namespace MultiAudio {
class Editor : public QGroupBox
{
public:
    explicit Editor(MultitrackModel &model, QWidget *parent);
    void updateTracks();
    void setEncoders(const QStringList &names) { m_encoders = names; }
    void setExportMode(bool copy, bool separate)
    {
        m_copy = copy;
        m_separate = separate;
    }

private:
    class Row;
    MultitrackModel &m_model;
    QVBoxLayout *m_rowsLayout;
    QLabel *m_unassigned;
    QLabel *m_empty;
    QPushButton *m_add;
    QList<Row *> m_rows;
    QStringList m_encoders;
    bool m_copy = false;
    bool m_separate = false;
};
}
