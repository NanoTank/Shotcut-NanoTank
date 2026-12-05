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

#ifndef ENCODEDOCK_H
#define ENCODEDOCK_H

#include "settings.h"

#include <MltProperties.h>
#include <QDockWidget>
#include <QDomElement>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QStringList>
#include <atomic>
#include <memory>

class QTreeWidgetItem;
class QTemporaryFile;
namespace Ui {
class EncodeDock;
}
namespace MultiAudio {
class Editor;
}
class AbstractJob;
class MeltJob;
namespace Mlt {
class Service;
class Producer;
class Filter;
} // namespace Mlt

class PresetsProxyModel : public QSortFilterProxyModel
{
protected:
    bool filterAcceptsRow(int source_row, const QModelIndex &source_parent) const;
};

class QCheckBox;
class QComboBox;
class QLabel;
class QTimer;
class QFileSystemWatcher;

class EncodeDock : public QDockWidget
{
    Q_OBJECT

public:
    explicit EncodeDock(QWidget *parent = 0);
    ~EncodeDock();

    void loadPresetFromProperties(Mlt::Properties &, bool isDefault = false);
    bool isExportInProgress() const;

signals:
    void captureStateChanged(bool);
    void createOrEditFilterOnOutput(Mlt::Filter *, const QStringList & = {});

public slots:
    void onAudioChannelsChanged();
    void onProducerOpened();
    void onProfileChanged();
    void onReframeChanged();
    void on_hwencodeButton_clicked();
    bool detectHardwareEncoders();

private slots:
    void on_presetsTree_clicked(const QModelIndex &index);
    void on_presetsTree_activated(const QModelIndex &index);

    void on_encodeButton_clicked();

    void on_streamButton_clicked();

    void on_addPresetButton_clicked();

    void on_removePresetButton_clicked();

    void onFinished(AbstractJob *, bool isSuccess);

    void on_stopCaptureButton_clicked();

    void on_videoRateControlCombo_activated(int index);

    void on_audioRateControlCombo_activated(int index);

    void on_scanModeCombo_currentIndexChanged(int index);

    void on_presetsSearch_textChanged(const QString &search);

    void on_resetButton_clicked();

    void openCaptureFile();

    void on_formatCombo_currentIndexChanged(int index);

    void on_videoBufferDurationChanged();

    void on_gopSpinner_valueChanged(int value);

    void on_fromCombo_currentIndexChanged(int index);

    void on_videoCodecCombo_currentIndexChanged(int index);

    void on_audioCodecCombo_currentIndexChanged(int index);

    void setAudioChannels(int channels);

    void on_widthSpinner_editingFinished();

    void on_heightSpinner_editingFinished();

    void on_advancedButton_clicked(bool checked);

    void on_hwencodeCheckBox_clicked(bool checked);

    void on_hwdecodeCheckBox_clicked(bool checked);

    void on_advancedCheckBox_clicked(bool checked);

    void on_fpsSpinner_editingFinished();

    void on_fpsComboBox_activated(int arg1);

    void on_videoQualitySpinner_valueChanged(int vq);

    void on_audioQualitySpinner_valueChanged(int aq);

    void on_parallelCheckbox_clicked(bool checked);

    void on_resolutionComboBox_activated(int arg1);

    void on_reframeButton_clicked();

    void on_aspectNumSpinner_valueChanged(int value);

    void on_aspectDenSpinner_valueChanged(int value);

    void on_coverArtButton_clicked();

    void on_hdrMetaButton_clicked();

protected:
    bool event(QEvent *event) override;

private:
    enum {
        RateControlAverage = 0,
        RateControlConstant,
        RateControlQuality,
        RateControlConstrained
    };
    enum {
        AudioChannels1 = 0,
        AudioChannels2,
        AudioChannels4,
        AudioChannels6,
    };
    bool extendedMux() const;
    int audioExportMode() const;
    bool separateAudioOutputs() const;
    void loadAudioCopySettings(int previousMode, bool copy);
    void updateSharedCopyControls();
    void updateCopyControls();
    void saveCopySettings();
    QCheckBox *m_originalMetadata;
    bool m_separateAudio = false;
    QLabel *m_sourceVideoInfo;
    MultiAudio::Editor *m_audioOutputs = nullptr;
    Ui::EncodeDock *ui;
    Mlt::Properties *m_presets;
    QScopedPointer<MeltJob> m_immediateJob;
    QString m_extension;
    QString configuredContainer() const;
    QString chapterContainer(const QString &target = {}) const;
    void updateAudioOutputs();
    struct ValidationIssue;
    struct MuxPlan;
    ValidationIssue configurationIssue(const QString &target);
    void setValidationWarning(const ValidationIssue &warning, const QString &detail = {});
    ValidationIssue audioOutputsIssue(const QString &target, bool dualPass);
    MuxPlan muxPlan(Mlt::Producer *service, const QDomDocument &document, const QString &target,
                    int pass);
    static ValidationIssue inspectMux(MuxPlan &plan, bool prepareMetadata = true);
    std::unique_ptr<Mlt::Producer> normalizeExportSource(Mlt::Producer *&service);
    QDomDocument exportDocument(Mlt::Producer *service, QTemporaryFile &snapshot);
    int exportPass() const;
    void invalidateExportSummary();
    void updateExportSummary();
    void validateExportSummary();
    void setValidationIssue(const ValidationIssue &issue, const QString &pending = {});
    void showValidationStatus(const QIcon &icon, const QString &text, const QString &detail = {});
    QLabel *m_summaryContainer = nullptr;
    QLabel *m_summaryVideo = nullptr;
    QLabel *m_summaryAudio = nullptr;
    QLabel *m_summaryChapters = nullptr;
    QLabel *m_summaryCaption = nullptr;
    QLabel *m_summary = nullptr;
    QLabel *m_validationStatus = nullptr;
    QLabel *m_validationIcon = nullptr;
    QLabel *m_validationDetail = nullptr;
    QTimer *m_validationTimer = nullptr;
    QFileSystemWatcher *m_mediaWatcher = nullptr;
    bool m_summaryRefreshPending = false;
    bool m_floatingGeometryEnabled = false;
    quint64 m_validationGeneration = 0;
    std::shared_ptr<std::atomic<quint64>> m_validationEpoch =
        std::make_shared<std::atomic<quint64>>(0);
    bool m_validationRunning = false;
    void updateChapterOption();
    QByteArray chapterMetadata(const QString &container, int first, int pastEnd) const;
    Mlt::Properties *m_profiles;
    PresetsProxyModel m_presetsModel;
    QStringList m_outputFilenames;
    bool m_isDefaultSettings;
    double m_fps;
    QStringList m_intraOnlyCodecs;
    QStringList m_losslessVideoCodecs;
    QStringList m_losslessAudioCodecs;
    int m_hdrMaxCll{1000};
    int m_hdrMaxFall{400};
    int m_hdrMasterPreset{0}; // 0=BT.2020, 1=P3-D65
    int m_hdrMaxLuminance{1000};
    double m_hdrMinLuminance{0.01};

    void loadPresets();
    Mlt::Properties *collectProperties(int realtime, bool includeProfile = false);
    void collectProperties(QDomElement &node, int realtime);
    void setSubtitleProperties(QDomElement &node, Mlt::Producer *service);
    QPoint addConsumerElement(
        Mlt::Producer *service, QDomDocument &dom, const QString &target, int realtime, int pass);
    MeltJob *convertReframe(Mlt::Producer *service,
                            QTemporaryFile *tmp,
                            const QString &target,
                            int realtime,
                            int pass,
                            const QThread::Priority priority);
    MeltJob *createMeltJob(Mlt::Producer *service,
                           const QString &target,
                           int realtime,
                           int pass = 0,
                           const QThread::Priority priority = Settings.jobPriority(),
                           bool embedChapters = false);
    void runMelt(const QString &target, int realtime = -1);
    void enqueueAnalysis();
    void enqueueMelt(const QStringList &targets, int realtime);
    void encode(const QString &target);
    void resetOptions();
    Mlt::Producer *fromProducer(bool usePlaylistBin = false) const;
    static void filterCodecParams(const QString &vcodec, QStringList &other);
    void onVideoCodecComboChanged(int index, bool ignorePreset = false, bool resetBframes = true);
    void updateHdrMetaButton();
    bool checkForMissingFiles();
    QString &defaultFormatExtension();
    void initSpecialCodecLists();
    void setReframeEnabled(bool enabled);
    void showResampleWarning(const QString &message);
    void hideResampleWarning(bool hide = true);
    void checkFrameRate();
    void setResolutionAspectFromProfile();
};

#endif // ENCODEDOCK_H
