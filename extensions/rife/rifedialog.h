// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#ifndef RIFEDIALOG_H
#define RIFEDIALOG_H

#include <MltProducer.h>
#include <QDialog>
#include <QProcess>
#include <QTemporaryDir>
#include <QUuid>

class MainWindow;
#ifdef RIFE_ENABLE_SELFTEST
void rifeSelfTest(MainWindow *window);
#endif
class QSpinBox;
class QCheckBox;
class QLineEdit;
class QComboBox;
class QLabel;
class QProgressBar;
class QPushButton;

namespace Extensions {
class RifeDialog : public QDialog
{
    Q_OBJECT
#ifdef RIFE_ENABLE_SELFTEST
    friend void ::rifeSelfTest(MainWindow *window);
#endif
public:
    static void openForSelection(MainWindow *window);
    ~RifeDialog() override;
signals:
    void completed(const QString &path, bool reused);

protected:
    void reject() override;

private:
    RifeDialog(MainWindow *window, const QString &source, int in, int frames, int num, int den);
    bool validateTarget(int outputFrames, int &track, int &clip);
    void start();
    void cancel();
    void readOutput();
    void finish(int code, QProcess::ExitStatus status);
    MainWindow *m_window;
    Mlt::Producer m_project, m_targetTrack;
    QString m_source, m_start, m_duration, m_result, m_error;
    bool m_reused = false, m_cancelled = false;
    QLineEdit *m_directory, *m_binary, *m_model;
    QComboBox *m_factor;
    QSpinBox *m_brake, *m_accelerate;
    QCheckBox *m_pitch;
    QUuid m_uuid;
    int m_in, m_frames, m_position, m_fpsNum, m_fpsDen, m_outputFrames = 0;
    QString m_speedMap, m_originalXml;
    QLabel *m_status;
    QProgressBar *m_progress;
    QPushButton *m_startButton, *m_cancelButton;
    QProcess m_process;
    QTemporaryDir m_scripts;
    QByteArray m_pending;
};
} // namespace Extensions
#endif
