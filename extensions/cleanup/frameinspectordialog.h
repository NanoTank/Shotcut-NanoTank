// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#ifndef FRAMEINSPECTORDIALOG_H
#define FRAMEINSPECTORDIALOG_H
#include <QDialog>
#include <QJsonObject>
class QTableView;
class QSpinBox;
class QLabel;
class QCheckBox;
class QDoubleSpinBox;
class QPushButton;
class QUndoStack;
namespace Extensions {
class FrameSequenceModel;
class FrameInspectorDialog : public QDialog
{
    Q_OBJECT
public:
    explicit FrameInspectorDialog(const QJsonObject &report, QWidget *parent);
    QJsonObject plan() const;
    int currentFrame() const;
    void showFrame(const QJsonObject &frame);
    void showPlan(const QJsonObject &plan);
    void setBusy(bool busy);
    bool experimental() const;
    void setExperimental(bool enabled);
signals:
    void requested(const QString &command);
    void experimentalChanged(bool enabled);

private:
    void mark(const QString &decision);
    void apply(const QJsonObject &decisions);
    void select(int index);
    void refresh();
    QJsonObject m_report, m_decisions;
    FrameSequenceModel *m_model;
    QTableView *m_table;
    QSpinBox *m_index;
    QCheckBox *m_range, *m_experimental;
    QDoubleSpinBox *m_start, *m_end;
    QLabel *m_sequence, *m_reason, *m_original, *m_proposed, *m_planStatus;
    QUndoStack *m_undo;
    QList<QPushButton *> m_actions;
};
} // namespace Extensions
#endif
