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

private:
    class Row;
    MultitrackModel &m_model;
    QVBoxLayout *m_rowsLayout;
    QLabel *m_unassigned;
    QLabel *m_empty;
    QPushButton *m_add;
    QList<Row *> m_rows;
};
}
