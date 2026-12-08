// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CLEANUPDIALOG_H
#define CLEANUPDIALOG_H
#include <MltProducer.h>
#include <QDialog>
#include <QJsonObject>
#include <QProcess>
#include <QTemporaryDir>
class MainWindow;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QComboBox;
class QLineEdit;
class QLabel;
class QStackedWidget;
#ifdef NANOTANK_INTEGRATION_SELFTEST
void cleanupSelfTest(MainWindow *window);
#endif
namespace Extensions {
class AdaptiveCadenceWidget;
class FrameRepairWidget;
class CleanupDialog : public QDialog
{
    Q_OBJECT
#ifdef NANOTANK_INTEGRATION_SELFTEST
    friend void ::cleanupSelfTest(MainWindow *window);
#endif
public:
    static void openForSelection(MainWindow *window);
    ~CleanupDialog() override;

protected:
    void reject() override;

private:
    CleanupDialog(MainWindow *window, const QString &source, int track, int clip);
    void analyze();
    void readOutput();
    void finished(int code, QProcess::ExitStatus status);
    void launch(const QString &tool, const QStringList &args);
    void preview();
    void apply();
    void replaceCadenceClip(const QJsonObject &result);
#ifdef NANOTANK_INTEGRATION_SELFTEST
    void adoptFrameResult(const QJsonObject &result);
    FrameRepairWidget *m_frameRepair = nullptr;
#endif
    double targetDar() const;
    void showReport();
    QJsonObject completeReport() const;
    void analyzeTimestamps();
    AdaptiveCadenceWidget *m_cadence = nullptr;
    MainWindow *m_window;
    Mlt::Producer m_project, m_cadenceParent;
    QString m_source, m_snapshot, m_state;
    qint64 m_size, m_modified;
    int m_track, m_clip, m_cadenceStart = 0, m_stage = 0, m_width = 0, m_height = 0, m_video = -1,
                         m_requestedVideo = -1;
    int m_frames = 0, m_missing = 0, m_nonMonotonic = 0, m_missingPts = 0, m_missingDts = 0,
        m_aspectConflicts = 0;
    double m_previous = 0, m_minDelta = 0, m_maxDelta = 0, m_duration = 0;
    bool m_havePrevious = false, m_complete = false, m_cancelled = false;
    QByteArray m_output, m_pending, m_error;
    QJsonObject m_report, m_frameReport;
    QProcess m_process;
    QTemporaryDir m_temp;
    QPlainTextEdit *m_text, *m_details;
    QStackedWidget *m_diagnosis;
    QPushButton *m_detailsButton, *m_rawButton, *m_copyButton;
    QProgressBar *m_progress;
    QPushButton *m_analyze, *m_preview, *m_apply, *m_save, *m_cancel;
    QComboBox *m_aspect;
    QLineEdit *m_custom;
    QLabel *m_before, *m_after;
};
} // namespace Extensions
#endif
