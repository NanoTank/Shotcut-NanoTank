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
signals:
    void diagnosisReady(const QJsonObject &report);

private:
    void start(const QString &command, const QString &output = {});
    void read();
    void finish(int code, QProcess::ExitStatus status);
    void updateControls();
    void openInspector();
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
    bool m_cancelled = false;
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
