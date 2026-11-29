/*
 * Copyright (c) 2012-2026 Meltytech, LLC
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef ENCODEJOB_H
#define ENCODEJOB_H

#include "meltjob.h"
#include "multiaudio.h"

class QDomDocument;

#include <QThread>
#include <QMap>
#include <QTemporaryDir>
#include <memory>

class EncodeJob : public MeltJob
{
    Q_OBJECT
public:
    EncodeJob(const QString &name,
              const QString &xml,
              int frameRateNum,
              int frameRateDen,
              const QThread::Priority priority);
    ~EncodeJob() override;

    static QString chapterContainer(const QString &format, const QString &target);
    struct Source {
        QString path;
        int index = -1;
        qint64 offsetUs = 0;
        QString disposition;
        qint64 size = 0;
        qint64 modifiedMs = 0;
    };
    struct MuxOptions {
        Source video;
        QList<Source> audio;
        QString metadataSource;
        bool originalMetadata = true;
        QMap<QString, QString> metadata;
    };
    bool setAudioOutputs(const QDomDocument &document, const QDomDocument &videoDocument,
                         const QString &container,
                         const MultiAudio::Outputs &outputs, bool video, qint64 durationUs, const MuxOptions *options = nullptr);
    void setChapters(QString container, QByteArray metadata);
    void start() override;

private slots:
    void onVideoQualityTriggered();
    void onSpatialMediaTriggered();
    void onEmbedChapters();

protected slots:
    void onFinished(int exitCode, QProcess::ExitStatus exitStatus) override;
    void onReadyRead() override;
    int renderProgress(int percent) const override;

private:
    struct AudioExport {
        explicit AudioExport(const QString &path) : directory(path) {}
        QTemporaryDir directory;
        QString container;
        QString audioCodec;
        QStringList media;
        QStringList xml;
        QStringList renderLabels;
        QList<Source> inputs;
        MuxOptions options;
        bool extended = false;
        MultiAudio::Outputs outputs;
        qint64 durationUs = 0;
        int phase = 0;
        bool video = true;
        bool muxing = false;
    };

    void advanceAudioExport(int exitCode, QProcess::ExitStatus status);
    void startAudioMux();
    void finishAudioExport(bool success);

    std::unique_ptr<AudioExport> m_audioExport;
    void startChapterRemux();
    void finishChapterRemux(int exitCode, QProcess::ExitStatus exitStatus);

    QString m_chapterContainer;
    QByteArray m_chapterMetadata;
    std::unique_ptr<QTemporaryDir> m_chapterDirectory;
    QString m_chapterOutput;
    bool m_remuxing = false;
};

#endif // ENCODEJOB_H
