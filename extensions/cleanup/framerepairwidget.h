// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#ifndef FRAMEREPAIRWIDGET_H
#define FRAMEREPAIRWIDGET_H
#include <QJsonObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QWidget>
class MainWindow;
class QPlainTextEdit;
class QPushButton;
class QProgressBar;
class QCheckBox;
class QComboBox;
class QSpinBox;
class QDoubleSpinBox;
class QLabel;
class QDialog;
class QScrollArea;
#ifdef NANOTANK_INTEGRATION_SELFTEST
void frameRepairSelfTest(MainWindow *window);
#endif
namespace Extensions {
class FrameInspectorDialog;
class FrameRepairWidget : public QWidget
{
    Q_OBJECT
#ifdef NANOTANK_INTEGRATION_SELFTEST
    friend void ::frameRepairSelfTest(MainWindow *window);
#endif
public:
    FrameRepairWidget(MainWindow *window, const QString &source, int stream, QWidget *parent);
    ~FrameRepairWidget() override;
    QJsonObject diagnosis() const
    {
        return m_analysis;
    }
    bool busy() const;
    void cancel();
    void adopted();
signals:
    void diagnosisReady(const QJsonObject &report);
    void seekOriginal(double seconds);
    void adoptRequested(const QJsonObject &result);

private:
    void start(const QString &command, const QString &output = {}, bool automatic = false);
    void automaticCleanup();
    void startCompatibility();
    void refreshSummary();
    void showResult();
    void discardResult();
    QString recommendedCommand() const;
    void read();
    void finish(int code, QProcess::ExitStatus status);
    void updateControls();
    void openInspector();
    void showCadenceMarks();
    void clearAnalysis();
    void requestTimeline(const QString &command);
    void stopWorker();
    bool confirmExperimental();
    MainWindow *m_window;
    QString m_source, m_command, m_error, m_output;
    int m_stream;
    QProcess m_process;
    QTemporaryDir m_scripts;
    QByteArray m_pending;
    QJsonObject m_analysis, m_previewData, m_repairData;
    bool m_cancelled = false, m_autoRepair = false, m_chainPending = false, m_adopted = false;
    QLabel *m_summary, *m_outcome;
    QComboBox *m_method;
    QSpinBox *m_maxPeriod;
    QPushButton *m_cadenceMarks;
    QDialog *m_cadenceViewer = nullptr;
    QPushButton *m_autoClean, *m_advancedButton, *m_viewResult, *m_adopt, *m_discard, *m_check;
    QScrollArea *m_advanced;
    QDialog *m_resultViewer = nullptr;
    QSpinBox *m_resultFrame = nullptr;
    QLabel *m_resultBefore = nullptr, *m_resultAfter = nullptr, *m_resultTime = nullptr;
    QPlainTextEdit *m_status;
    QProgressBar *m_progress;
    QPushButton *m_analyze, *m_preview, *m_repair, *m_cancel, *m_openOriginal, *m_openVariant,
        *m_openResult;
    QCheckBox *m_experimental;
    QComboBox *m_pattern, *m_resolution;
    QSpinBox *m_phase;
    QDoubleSpinBox *m_start, *m_duration, *m_threshold;
    FrameInspectorDialog *m_inspector = nullptr;
    QPushButton *m_inspect;
    QLabel *m_before = nullptr, *m_after = nullptr;
};
} // namespace Extensions
#endif
