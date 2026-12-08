// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#ifndef ADAPTIVECADENCEWIDGET_H
#define ADAPTIVECADENCEWIDGET_H

#include <QElapsedTimer>
#include <QJsonObject>
#include <QProcess>
#include <QStringList>
#include <QWidget>
#include <memory>

class QLabel;
class QComboBox;
class QSpinBox;
class QPushButton;
class QProgressBar;
class QTableView;
class QTemporaryDir;
class QTimer;

namespace Extensions {
class CadencePlanModel;

class AdaptiveCadenceWidget : public QWidget
{
    Q_OBJECT
public:
    AdaptiveCadenceWidget(const QString &source, int stream, QWidget *parent);
    ~AdaptiveCadenceWidget() override;
    bool busy() const;
    void cancel();

signals:
    void diagnosisReady(const QJsonObject &report);
    void progressChanged(const QJsonObject &progress);
    void stageFinished(const QString &stage, bool ok);
    void replacementRequested(const QJsonObject &result);

private:
    void start(const QString &stage, QStringList options = {});
    void chooseOutput();
    bool publishOutput();
    QString planSummary() const;
    QString errorText() const;
    void read();
    void finish(bool successful);
    void interrupt();
    void refresh();
    void showProgress();
    void showQuickResult();
    void showDetails();
    void saveApproval();
    QString phaseText(const QString &phase) const;
    QString hypothesisText(const QJsonObject &hypothesis) const;

    const QString m_source;
    const int m_stream;
    QString m_python, m_worker, m_tools, m_stage, m_error;
    QProcess m_process;
    std::unique_ptr<QTemporaryDir> m_session, m_exportTemp;
    QString m_destination, m_stagedVideo;
    qint64 m_processId = 0;
    unsigned m_job = 0;
    bool m_cancelled = false;
    QByteArray m_pending;
    QJsonObject m_event, m_result, m_quick, m_verification, m_plan, m_approval, m_exported;
    QElapsedTimer m_elapsed;
    QTimer *m_clock;
    QComboBox *m_mode;
    QSpinBox *m_period, *m_firstGap, *m_secondGap;
    QLabel *m_progressText, *m_quickText, *m_verifiedText, *m_planText, *m_status;
    QProgressBar *m_progress;
    QPushButton *m_analyze, *m_cancel, *m_details, *m_verify, *m_makePlan,
        *m_approve, *m_save, *m_render, *m_replace;
    QTableView *m_rows;
    CadencePlanModel *m_rowsModel;
};
} // namespace Extensions
#endif
