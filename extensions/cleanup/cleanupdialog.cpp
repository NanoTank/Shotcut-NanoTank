// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include "cleanupdialog.h"
#include "cleanupreport.h"
#include "adaptivecadencewidget.h"
#ifdef NANOTANK_INTEGRATION_SELFTEST
#include "framerepairwidget.h"
#endif
#include "src/commands/timelinecommands.h"
#include "src/docks/timelinedock.h"
#include "src/mainwindow.h"
#include "src/mltcontroller.h"
#include "src/shotcut_mlt_properties.h"
#include "src/util.h"
#include <MltChain.h>
#include <MltLink.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QDomDocument>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QMessageBox>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTimer>
#include <QUndoStack>
#include <QVBoxLayout>

namespace Extensions {
static double timestampTolerance(const QJsonObject &stream)
{
    const auto timeBase = stream["time_base"].toString().split('/');
    const double tick = timeBase.size() == 2 && timeBase[1].toDouble() > 0
                            ? timeBase[0].toDouble() / timeBase[1].toDouble()
                            : 0;
    return qMax(0., tick) + 0.000001;
}
static QString editingState(const QString &xml)
{
    QDomDocument document;
    if (!document.setContent(xml))
        return {};
    auto properties = document.elementsByTagName("property");
    for (int i = properties.count() - 1; i >= 0; --i) {
        const auto node = properties.at(i);
        const auto name = node.toElement().attribute("name");
        if (name.startsWith("meta.media.") || name == "vstream" || name == "astream"
            || name == "aspect_ratio" || name == "format" || name == "shotcut:caption"
            || name == "shotcut:hash")
            node.parentNode().removeChild(node);
    }
    return document.toString(-1);
}
void CleanupDialog::openForSelection(MainWindow *window)
{
    if (auto dialog = window->findChild<CleanupDialog *>()) {
        dialog->show();
        dialog->raise();
        return;
    }
    const auto selection = window->timelineDock()->selection();
    if (selection.size() != 1) {
        QMessageBox::warning(window,
                             tr("NanoTank Cleanup"),
                             tr("Bitte genau einen Videoclip in der Timeline auswählen."));
        return;
    }
    const auto point = selection.first();
    auto info = window->timelineDock()->model()->getClipInfo(point.y(), point.x());
    if (!info || !info->producer || info->producer->is_blank())
        return;
    auto &parent = info->producer->parent();
    const QString service = QString::fromUtf8(parent.get("mlt_service"));
    const auto source = Util::GetFilenameFromProducer(&parent, true);
    if ((service != "avformat" && service != "avformat-novalidate" && service != "chain")
        || !QFileInfo(source).isFile() || parent.get_int("video_index") < 0) {
        QMessageBox::warning(
            window,
            tr("NanoTank Cleanup"),
            tr("Phase 1 unterstützt lokale Videoclips ohne Geschwindigkeitsänderung. Die "
               "Originaldatei muss erreichbar sein."));
        return;
    }
    if (parent.type() == mlt_service_chain_type) {
        Mlt::Chain chain(parent);
        for (int i = 0; i < chain.link_count(); ++i) {
            std::unique_ptr<Mlt::Link> link(chain.link(i));
            if (QString::fromUtf8(link->get("mlt_service")) == "timeremap") {
                QMessageBox::warning(
                    window,
                    tr("NanoTank Cleanup"),
                    tr("Bitte für Phase 1 einen Clip ohne Geschwindigkeitsänderung wählen."));
                return;
            }
        }
    }
    auto dialog = new CleanupDialog(window, source, point.y(), point.x());
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
}

CleanupDialog::CleanupDialog(MainWindow *window, const QString &source, int track, int clip)
    : QDialog(window)
    , m_window(window)
    , m_project(*window->timelineDock()->model()->tractor())
    , m_source(source)
    , m_track(track)
    , m_clip(clip)
{
    setWindowTitle(tr("NanoTank Cleanup"));
    setObjectName("nanotankCleanupDialog");
    resize(980, 780);
    auto info = window->timelineDock()->model()->getClipInfo(track, clip);
    m_requestedVideo = info->producer->parent().get_int("video_index");
    m_cadenceParent = info->producer->parent();
    m_cadenceStart = info->start;
    m_snapshot = MLT.XML(info->producer);
    m_state = editingState(m_snapshot);
    m_size = QFileInfo(source).size();
    m_modified = QFileInfo(source).lastModified().toMSecsSinceEpoch();
    auto rootLayout = new QVBoxLayout(this);
    auto tabs = new QTabWidget(this);
    rootLayout->addWidget(tabs);
    auto aspectPage = new QWidget(tabs);
    tabs->addTab(aspectPage, tr("Analyse / AspectRepair"));
    auto layout = new QVBoxLayout(aspectPage);
    const auto storeDiagnosis = [this](const QJsonObject &report) {
        m_frameReport = report;
        m_rawButton->setEnabled(m_complete || !report.isEmpty());
        m_copyButton->setEnabled(m_complete || !report.isEmpty());
        m_save->setEnabled(m_complete || !report.isEmpty());
    };
#ifdef NANOTANK_INTEGRATION_SELFTEST
    if (qEnvironmentVariableIsSet("NANOTANK_INTEGRATION_SELFTEST")
        && qEnvironmentVariableIsSet("NANOTANK_FRAMEREPAIR_SELFTEST")) {
        m_frameRepair = new FrameRepairWidget(window, source, m_requestedVideo, tabs);
        tabs->insertTab(0, m_frameRepair, tr("Video bereinigen"));
        tabs->setCurrentWidget(m_frameRepair);
        connect(m_frameRepair, &FrameRepairWidget::adoptRequested, this, &CleanupDialog::adoptFrameResult);
        connect(m_frameRepair, &FrameRepairWidget::diagnosisReady, this, storeDiagnosis);
    } else
#endif
    {
        m_cadence = new AdaptiveCadenceWidget(source, m_requestedVideo, tabs);
        tabs->insertTab(0, m_cadence, tr("Video bereinigen"));
        tabs->setCurrentWidget(m_cadence);
        connect(m_cadence, &AdaptiveCadenceWidget::diagnosisReady, this, storeDiagnosis);
        connect(m_cadence, &AdaptiveCadenceWidget::replacementRequested, this, &CleanupDialog::replaceCadenceClip);
    }
    auto intro
        = new QLabel(tr("Originaldatei: %1\nAnalyse verändert weder Datei noch Projekt. "
                        "Seitenverhältnisse sind Hinweise, keine automatische Fehlerentscheidung.")
                         .arg(source),
                     this);
    intro->setWordWrap(true);
    layout->addWidget(intro);
    m_text = new QPlainTextEdit(this);
    m_text->setReadOnly(true);
    m_diagnosis = new QStackedWidget(this);
    m_diagnosis->addWidget(m_text);
    m_details = new QPlainTextEdit(this);
    m_details->setReadOnly(true);
    m_diagnosis->addWidget(m_details);
    layout->addWidget(m_diagnosis, 1);
    auto reportButtons = new QHBoxLayout;
    m_detailsButton = new QPushButton(tr("Details anzeigen"), this);
    m_detailsButton->setCheckable(true);
    m_rawButton = new QPushButton(tr("Rohbericht anzeigen…"), this);
    m_copyButton = new QPushButton(tr("Diagnosebericht kopieren"), this);
    for (auto button : {m_detailsButton, m_rawButton, m_copyButton}) {
        reportButtons->addWidget(button);
        button->setEnabled(false);
    }
    layout->addLayout(reportButtons);
    connect(m_detailsButton, &QPushButton::toggled, this, [this](bool visible) {
        m_diagnosis->setCurrentIndex(visible ? 1 : 0);
        m_detailsButton->setText(visible ? tr("Details ausblenden") : tr("Details anzeigen"));
    });
    connect(m_copyButton, &QPushButton::clicked, this, [this] {
        qApp->clipboard()->setText(QString::fromUtf8(QJsonDocument(completeReport()).toJson()));
    });
    connect(m_rawButton, &QPushButton::clicked, this, [this] {
        auto dialog = new QDialog(this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowTitle(tr("Vollständiger Diagnose-Rohbericht"));
        dialog->resize(800, 540);
        auto rawLayout = new QVBoxLayout(dialog);
        auto raw = new QPlainTextEdit(dialog);
        raw->setObjectName("cleanupRawReport");
        raw->setReadOnly(true);
        raw->setPlainText(QString::fromUtf8(QJsonDocument(completeReport()).toJson()));
        rawLayout->addWidget(raw);
        auto close = new QPushButton(tr("Schließen"), dialog);
        rawLayout->addWidget(close);
        connect(close, &QPushButton::clicked, dialog, &QDialog::close);
        dialog->show();
    });
    m_progress = new QProgressBar(this);
    layout->addWidget(m_progress);
    auto row = new QHBoxLayout;
    m_aspect = new QComboBox(this);
    m_aspect->addItems({"4:3", "16:9", "21:9", tr("Freie Eingabe")});
    m_custom = new QLineEdit("16:9", this);
    m_custom->setPlaceholderText(tr("Breite:Höhe, z. B. 2.39:1"));
    m_custom->setEnabled(false);
    connect(m_aspect, &QComboBox::currentIndexChanged, this, [this](int index) {
        m_custom->setEnabled(index == 3);
    });
    row->addWidget(new QLabel(tr("Ziel-DAR:"), this));
    row->addWidget(m_aspect);
    row->addWidget(m_custom);
    layout->addLayout(row);
    auto images = new QHBoxLayout;
    m_before = new QLabel(tr("Vorher – Original-Metadaten"), this);
    m_after = new QLabel(tr("Nachher – gewähltes DAR"), this);
    for (auto image : {m_before, m_after}) {
        auto column = new QVBoxLayout;
        column->addWidget(
            new QLabel(image == m_before ? tr("Vorher – Original") : tr("Nachher – Ziel-DAR"),
                       this));
        image->setMinimumSize(360, 210);
        image->setAlignment(Qt::AlignCenter);
        column->addWidget(image);
        images->addLayout(column);
    }
    layout->addLayout(images);
    auto buttons = new QHBoxLayout;
    m_analyze = new QPushButton(tr("Original analysieren"), this);
    m_preview = new QPushButton(tr("Vorher/Nachher laden"), this);
    m_apply = new QPushButton(tr("Im Projekt übernehmen"), this);
    m_save = new QPushButton(tr("Diagnose speichern…"), this);
    m_cancel = new QPushButton(tr("Schließen / Abbrechen"), this);
    for (auto button : {m_analyze, m_preview, m_apply, m_save, m_cancel})
        buttons->addWidget(button);
    layout->addLayout(buttons);
    layout->addWidget(
        new QLabel(tr("Diese Ansicht prüft die Geometrie und kann das Seitenverhältnis des Timeline-Clips ändern."),
                   this));
    m_preview->setEnabled(false);
    m_apply->setEnabled(false);
    m_save->setEnabled(false);
    connect(m_analyze, &QPushButton::clicked, this, &CleanupDialog::analyze);
    connect(m_preview, &QPushButton::clicked, this, &CleanupDialog::preview);
    connect(m_apply, &QPushButton::clicked, this, &CleanupDialog::apply);
    connect(m_cancel, &QPushButton::clicked, this, &CleanupDialog::reject);
    connect(m_save, &QPushButton::clicked, this, [this] {
        const auto path
            = QFileDialog::getSaveFileName(this, tr("Diagnose speichern"), {}, "JSON (*.json)");
        if (path.isEmpty())
            return;
        if (QFileInfo(path).canonicalFilePath() == QFileInfo(m_source).canonicalFilePath()) {
            QMessageBox::warning(this,
                                 windowTitle(),
                                 tr("Die Originaldatei darf nicht überschrieben werden."));
            return;
        }
        QSaveFile file(path);
        const auto bytes = QJsonDocument(completeReport()).toJson();
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
            QMessageBox::warning(this,
                                 windowTitle(),
                                 tr("Diagnose konnte nicht gespeichert werden."));
    });
    connect(&m_process, &QProcess::readyReadStandardOutput, this, &CleanupDialog::readOutput);
    connect(&m_process, &QProcess::readyReadStandardError, this, [this] {
        m_error += m_process.readAllStandardError();
        m_error = m_error.left(m_stage == 5 ? 262144 : 16384);
    });
    connect(&m_process,
            qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            this,
            &CleanupDialog::finished);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finished(-1, QProcess::CrashExit);
    });
}
CleanupDialog::~CleanupDialog()
{
    if (m_cadence) {
        m_cadence->disconnect(this);
        delete m_cadence;
    }
#ifdef NANOTANK_INTEGRATION_SELFTEST
    if (m_frameRepair) {
        m_frameRepair->disconnect(this);
        delete m_frameRepair;
    }
#endif
    m_process.kill();
    m_process.waitForFinished(3000);
}
void CleanupDialog::reject()
{
    if (m_cadence && m_cadence->busy()) {
        m_cadence->cancel();
        return;
    }
#ifdef NANOTANK_INTEGRATION_SELFTEST
    if (m_frameRepair && m_frameRepair->busy()) {
        m_frameRepair->cancel();
        return;
    }
#endif
    m_cancelled = true;
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        return;
    }
    QDialog::reject();
}
void CleanupDialog::launch(const QString &tool, const QStringList &args)
{
    m_error.clear();
    m_output.clear();
    m_pending.clear();
    const auto path = QDir(qApp->applicationDirPath()).filePath(tool);
    m_analyze->setEnabled(false);
    m_preview->setEnabled(false);
    m_apply->setEnabled(false);
    m_save->setEnabled(false);
    m_process.start(path, args);
}
void CleanupDialog::analyze()
{
    m_detailsButton->setChecked(false);
    m_details->clear();
    for (auto button : {m_detailsButton, m_rawButton, m_copyButton})
        button->setEnabled(false);
    m_cancelled = false;
    m_complete = false;
    m_stage = 1;
    m_frames = m_missing = m_nonMonotonic = m_missingPts = m_missingDts = m_aspectConflicts = 0;
    m_havePrevious = false;
    m_minDelta = m_maxDelta = 0;
    m_report = {
        {"schema", 1},
        {"source", m_source},
        {"size", m_size},
        {"modified_ms", m_modified},
        {"analyzed_utc", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
        {"scope",
         "Originaldatei; keine Reparatur; keine sichere VFR/CFR- oder Synchronitätsentscheidung"}};
    m_progress->setRange(0, 0);
    m_text->setPlainText(tr("Container und Streams werden untersucht…"));
    launch("ffprobe",
           {"-v",
            "error",
            "-show_program_version",
            "-show_format",
            "-show_streams",
            "-of",
            "json",
            m_source});
}
void CleanupDialog::readOutput()
{
    const auto data = m_process.readAllStandardOutput();
    if (m_stage != 2) {
        m_output += data;
        if (m_output.size() > 8 * 1024 * 1024) {
            m_error = "Diagnose überschreitet 8 MiB.";
            m_process.kill();
        }
        return;
    }
    m_pending += data;
    while (m_pending.contains('\n')) {
        auto end = m_pending.indexOf('\n');
        const auto line = m_pending.left(end).trimmed();
        m_pending.remove(0, end + 1);
        if (line.isEmpty())
            continue;
        QMap<QByteArray, QByteArray> fields;
        for (const auto &field : line.split('|')) {
            const int equal = field.indexOf('=');
            if (equal > 0)
                fields.insert(field.left(equal), field.mid(equal + 1));
        }
        if (!fields.contains("media_type"))
            continue;
        bool ptsOk, dtsOk;
        fields.value("pts_time").toDouble(&ptsOk);
        fields.value("pkt_dts_time").toDouble(&dtsOk);
        if (!ptsOk)
            ++m_missingPts;
        if (!dtsOk)
            ++m_missingDts;
        const auto frameSar = QString::fromUtf8(fields.value("sample_aspect_ratio"));
        const auto streamSar
            = m_report["selected_video"].toObject()["sample_aspect_ratio"].toString();
        if (!frameSar.isEmpty() && frameSar != "N/A" && !streamSar.isEmpty()
            && frameSar != streamSar)
            ++m_aspectConflicts;
        bool ok = false;
        double timestamp = fields.value("best_effort_timestamp_time").toDouble(&ok);
        if (!ok) {
            ++m_missing;
            continue;
        }
        ++m_frames;
        if (m_havePrevious) {
            const double delta = timestamp - m_previous;
            if (delta <= 0)
                ++m_nonMonotonic;
            else {
                if (m_minDelta == 0 || delta < m_minDelta)
                    m_minDelta = delta;
                m_maxDelta = qMax(m_maxDelta, delta);
            }
        }
        if (!m_havePrevious)
            m_report.insert("first_best_effort_timestamp_s", timestamp);
        m_previous = timestamp;
        m_havePrevious = true;
        if (m_duration > 0)
            m_progress->setValue(qBound(0, int(100 * timestamp / m_duration), 99));
    }
    if (m_pending.size() > 65536) {
        m_error = "Ungültige Zeitstempelzeile.";
        m_process.kill();
    }
}
void CleanupDialog::finished(int code, QProcess::ExitStatus status)
{
    readOutput();
    if (m_cancelled) {
        m_text->setPlainText(tr("Abgebrochen. Keine Änderungen vorgenommen."));
        m_complete = false;
    } else if (m_stage == 5) {
        QSet<QString> ratios;
        QStringList evidence;
        int extendedWidth = 0;
        const QList<QPair<int, int>> table = {{0, 0},
                                              {1, 1},
                                              {12, 11},
                                              {10, 11},
                                              {16, 11},
                                              {40, 33},
                                              {24, 11},
                                              {20, 11},
                                              {32, 11},
                                              {80, 33},
                                              {18, 11},
                                              {15, 11},
                                              {64, 33},
                                              {160, 99},
                                              {4, 3},
                                              {3, 2},
                                              {2, 1}};
        const QRegularExpression field("(aspect_ratio_idc|sar_width|sar_height)[^=]*= ([0-9]+)");
        for (const auto &line : QString::fromUtf8(m_error).split('\n')) {
            const auto match = field.match(line);
            if (!match.hasMatch())
                continue;
            evidence << match.captured(0);
            const int value = match.captured(2).toInt();
            if (match.captured(1) == "aspect_ratio_idc" && value > 0 && value < table.size())
                ratios.insert(QString("%1:%2").arg(table[value].first).arg(table[value].second));
            if (match.captured(1) == "sar_width")
                extendedWidth = value;
            if (match.captured(1) == "sar_height" && extendedWidth > 0 && value > 0)
                ratios.insert(QString("%1:%2").arg(extendedWidth).arg(value));
        }
        QStringList ordered = ratios.values();
        ordered.sort();
        m_report.insert("bitstream_aspect",
                        QJsonObject{{"method",
                                     "FFmpeg trace_headers; first video packet and extradata only"},
                                    {"available", code == 0 && !ordered.isEmpty()},
                                    {"sar", QJsonArray::fromStringList(ordered)},
                                    {"evidence", QJsonArray::fromStringList(evidence)},
                                    {"scope_de",
                                     "Nur H.264/HEVC-Headerprobe; spätere Parameterwechsel und "
                                     "andere Codecs nicht vollständig geprüft."}});
        analyzeTimestamps();
        return;
    } else if (code != 0 || status != QProcess::NormalExit) {
        m_text->setPlainText(tr("Analyse/Vorschau fehlgeschlagen: %1\n%2")
                                 .arg(m_process.errorString(), QString::fromUtf8(m_error)));
        m_complete = false;
    } else if (m_stage == 1) {
        QJsonParseError error;
        const auto doc = QJsonDocument::fromJson(m_output, &error);
        m_width = m_height = 0;
        m_video = -1;
        if (error.error == QJsonParseError::NoError) {
            m_report.insert("ffprobe", doc.object());
            m_duration = doc.object()["format"].toObject()["duration"].toString().toDouble();
            for (auto value : doc.object()["streams"].toArray()) {
                auto stream = value.toObject();
                if (stream["codec_type"] == "video" && m_video < 0
                    && stream["index"].toInt() == m_requestedVideo
                    && stream["disposition"].toObject()["attached_pic"].toInt() == 0) {
                    m_width = stream["width"].toInt();
                    m_height = stream["height"].toInt();
                    m_video = stream["index"].toInt();
                    m_report.insert("selected_video", stream);
                }
            }
        }
        if (m_width > 0 && m_height > 0 && m_video >= 0) {
            const auto codec = m_report["selected_video"].toObject()["codec_name"].toString();
            if (codec == "h264" || codec == "hevc") {
                m_stage = 5;
                launch("ffmpeg",
                       {"-v",
                        "verbose",
                        "-i",
                        m_source,
                        "-map",
                        QString("0:%1").arg(m_video),
                        "-frames:v",
                        "1",
                        "-c:v",
                        "copy",
                        "-bsf:v",
                        "trace_headers",
                        "-f",
                        "null",
                        "-"});
            } else
                analyzeTimestamps();
            return;
        }
        m_text->setPlainText(tr("Keine gültige Videodiagnose erhalten."));
    } else if (m_stage == 2) {
        m_complete = m_frames > 0 && QFileInfo(m_source).size() == m_size
                     && QFileInfo(m_source).lastModified().toMSecsSinceEpoch() == m_modified;
        m_report.insert("timestamps",
                        QJsonObject{{"frames", m_frames},
                                    {"last_best_effort_timestamp_s", m_previous},
                                    {"missing", m_missing},
                                    {"missing_pts", m_missingPts},
                                    {"missing_dts", m_missingDts},
                                    {"frame_stream_sar_conflicts", m_aspectConflicts},
                                    {"non_monotonic", m_nonMonotonic},
                                    {"min_delta_s", m_minDelta},
                                    {"time_base_tolerance_s",
                                     timestampTolerance(m_report["selected_video"].toObject())},
                                    {"max_delta_s", m_maxDelta},
                                    {"variable_spacing_indication",
                                     m_maxDelta - m_minDelta > timestampTolerance(
                                         m_report["selected_video"].toObject())},
                                    {"complete", m_complete}});
        showReport();
    } else if (m_stage == 3) {
        QPixmap image(m_temp.filePath("before.png"));
        m_before->setPixmap(image);
        m_stage = 4;
        const double dar = targetDar();
        launch("ffmpeg",
               {"-v",
                "error",
                "-y",
                "-i",
                m_source,
                "-map",
                QString("0:%1").arg(m_video),
                "-frames:v",
                "1",
                "-vf",
                QString("scale=%1:200,setsar=1").arg(qRound(200 * dar)),
                "-threads",
                "1",
                m_temp.filePath("after.png")});
        return;
    } else if (m_stage == 4) {
        QPixmap image(m_temp.filePath("after.png"));
        m_after->setPixmap(image);
        m_text->appendPlainText(tr("Vorschau: erstes dekodiertes Bild der Originaldatei, ohne "
                                   "Projektfilter. Ziel-DAR wird geometrisch dargestellt."));
    }
    m_progress->setRange(0, 100);
    m_progress->setValue(m_complete ? 100 : 0);
    m_aspect->setEnabled(true);
    m_custom->setEnabled(m_aspect->currentIndex() == 3);
    m_analyze->setEnabled(true);
    m_preview->setEnabled(m_complete);
    m_apply->setEnabled(m_complete);
    m_save->setEnabled(m_complete);
}
void CleanupDialog::analyzeTimestamps()
{
    m_stage = 2;
    m_progress->setRange(0, 100);
    m_text->setPlainText(tr("Zeitstempel der Videoframes werden vollständig untersucht…"));
    launch("ffprobe",
           {"-v",
            "error",
            "-select_streams",
            QString::number(m_video),
            "-show_frames",
            "-show_entries",
            "frame=media_type,pts_time,pkt_dts_time,best_effort_timestamp_time,sample_aspect_ratio",
            "-of",
            "compact=p=0:nk=0",
            m_source});
}
QJsonObject CleanupDialog::completeReport() const
{
    auto report = m_report;
    if (!m_frameReport.isEmpty())
        report.insert("frame_repair", m_frameReport);
    return report;
}
void CleanupDialog::showReport()
{
    const auto stream = m_report["selected_video"].toObject();
    QStringList warnings;
    const auto sarText = stream["sample_aspect_ratio"].toString();
    const auto darText = stream["display_aspect_ratio"].toString();
    auto ratio = [](QString text) {
        const auto parts = text.split(':');
        return parts.size() == 2 && parts[1].toDouble() > 0
                   ? parts[0].toDouble() / parts[1].toDouble()
                   : 0.;
    };
    const double sar = ratio(sarText), dar = ratio(darText);
    for (const auto value : m_report["bitstream_aspect"].toObject()["sar"].toArray()) {
        if (sar > 0 && ratio(value.toString()) > 0 && std::abs(ratio(value.toString()) - sar) > .001)
            warnings << tr("Widerspruch: Bitstream-SAR %1 weicht vom effektiven "
                           "Stream-/Container-SAR %2 ab.")
                            .arg(value.toString(), sarText);
    }
    if (stream["r_frame_rate"] != stream["avg_frame_rate"])
        warnings << tr(
            "Gemeldete und durchschnittliche Bildrate weichen ab; kein alleiniger VFR-Beweis.");
    if (sar <= 0 || dar <= 0)
        warnings << tr("SAR oder DAR fehlt/ist ungültig.");
    if (sar > 0 && std::abs(sar - 1) > .001)
        warnings << tr("Anamorphes Signal: kann korrekt sein; Sichtprüfung erforderlich.");
    if (sar > 0 && dar > 0 && std::abs(double(m_width) / m_height * sar - dar) > .01)
        warnings << tr("SAR, DAR und Raster sind widersprüchlich.");
    if (m_aspectConflicts)
        warnings << tr("Abweichende SAR-Angaben zwischen dekodierten Frames und Stream erkannt.");
    if (m_nonMonotonic || m_missing)
        warnings << tr("Fehlende oder nicht steigende Zeitstempel.");
    if (m_maxDelta - m_minDelta > timestampTolerance(stream))
        warnings << tr("Variable Frameabstände: VFR-Indiz, kein Fehlerbeweis.");
    warnings << tr("FFprobe meldet effektive Decoderwerte. Verdeckte "
                   "Container-/Bitstream-Widersprüche sind damit nicht ausgeschlossen.")
             << tr("Audio-Startzeiten und Zeitbasen stehen im Rohbericht; inhaltliche "
                   "Lippen-/Tonsynchronität ist nicht automatisch entscheidbar.")
             << tr("Gleiche Bilder können Standbilder sein. Keine Duplikatentscheidung und keine "
                   "Frame-Löschung.");
    m_report.insert("findings_de", QJsonArray::fromStringList(warnings));
    const auto presentation = cleanupPresentation(m_report);
    m_text->setPlainText(presentation.summary);
    m_details->setPlainText(presentation.details);
    for (auto button : {m_detailsButton, m_rawButton, m_copyButton})
        button->setEnabled(true);
}
double CleanupDialog::targetDar() const
{
    const auto parts
        = (m_aspect->currentIndex() == 3 ? m_custom->text() : m_aspect->currentText()).split(':');
    if (parts.size() != 2)
        return 0;
    bool a, b;
    const double num = parts[0].toDouble(&a), den = parts[1].toDouble(&b);
    const double dar = num / den;
    return a && b && num > 0 && den > 0 && std::isfinite(dar) && dar >= .1 && dar <= 10 ? dar : 0;
}
void CleanupDialog::preview()
{
    if (!m_complete || targetDar() == 0 || !m_temp.isValid()) {
        QMessageBox::warning(this,
                             windowTitle(),
                             tr("Gültiges Seitenverhältnis zwischen 1:10 und 10:1 erforderlich."));
        return;
    }
    m_stage = 3;
    m_cancelled = false;
    m_aspect->setEnabled(false);
    m_custom->setEnabled(false);
    const auto sarText
        = m_report["selected_video"].toObject()["sample_aspect_ratio"].toString().split(':');
    const double sar = sarText.size() == 2 && sarText[1].toDouble() > 0
                           ? sarText[0].toDouble() / sarText[1].toDouble()
                           : 1;
    const double dar = qBound(.1, double(m_width) / m_height * (sar > 0 ? sar : 1), 10.);
    launch("ffmpeg",
           {"-v",
            "error",
            "-y",
            "-i",
            m_source,
            "-map",
            QString("0:%1").arg(m_video),
            "-frames:v",
            "1",
            "-vf",
            QString("scale=%1:200,setsar=1").arg(qRound(200 * dar)),
            "-threads",
            "1",
            m_temp.filePath("before.png")});
}
void CleanupDialog::replaceCadenceClip(const QJsonObject &result)
{
    const auto unavailable = [this] {
        QMessageBox::information(this, windowTitle(),
                                 tr("Der gewählte Clip konnte nicht sicher zugeordnet werden. Die bereinigte Datei ist verfügbar."));
    };
    auto dock = m_window->timelineDock();
    auto model = dock->model();
    const QFileInfo original(m_source), output(result["output"].toString());
    if (!result["timeline_allowed"].toBool() || !model->tractor()
        || model->tractor()->get_producer() != m_project.get_producer()
        || dock->selection() != QList<QPoint>{QPoint(m_clip, m_track)} || dock->isTrackLocked(m_track)
        || original.size() != m_size || original.lastModified().toMSecsSinceEpoch() != m_modified
        || !output.isFile() || output.isSymLink() || output.canonicalFilePath() == original.canonicalFilePath()
        || output.size() != result["output_size"].toVariant().toLongLong()
        || output.lastModified().toMSecsSinceEpoch() != result["output_mtime"].toVariant().toLongLong()) {
        unavailable();
        return;
    }
    auto info = model->getClipInfo(m_track, m_clip);
    if (!info || !info->producer || info->start != m_cadenceStart) {
        unavailable();
        return;
    }
    auto &source = info->producer->parent();
    const auto xml = MLT.XML(info->producer);
    if (source.get_producer() != m_cadenceParent.get_producer() || editingState(xml) != m_state
        || source.get_int(kIsProxyProperty) || source.get("force_fps")) {
        unavailable();
        return;
    }
    if (source.type() == mlt_service_chain_type && Mlt::Chain(source).link_count() != 0) {
        unavailable();
        return;
    }
    int audio = source.get_int("audio_index");
    if (audio >= 0) {
        const auto indices = result["audio_indices"].toArray();
        auto track = std::find(indices.begin(), indices.end(), QJsonValue(audio));
        if (track == indices.end()) {
            unavailable();
            return;
        }
        audio = int(track - indices.begin()) + 1;
    }
    Mlt::Producer opened(MLT.profile(), "avformat", output.absoluteFilePath().toUtf8().constData());
    if (!opened.is_valid() || opened.get_length() <= info->frame_out) {
        unavailable();
        return;
    }
    QDomDocument document;
    if (!document.setContent(xml)) {
        unavailable();
        return;
    }
    auto clip = document.documentElement().firstChildElement("chain");
    if (clip.isNull())
        clip = document.documentElement().firstChildElement("producer");
    if (clip.isNull()) {
        unavailable();
        return;
    }
    for (auto property = clip.firstChildElement("property"); !property.isNull();) {
        auto next = property.nextSiblingElement("property");
        const auto name = property.attribute("name");
        if (name == "resource" || name == "length" || name == "audio_index" || name == "video_index"
            || name == "astream" || name == "vstream" || name.startsWith("meta.media.")
            || name == kOriginalResourceProperty || name == kShotcutHashProperty) {
            clip.removeChild(property);
        }
        property = next;
    }
    const auto append = [&](const QString &key, const QString &value) {
        auto property = document.createElement("property");
        property.setAttribute("name", key);
        property.appendChild(document.createTextNode(value));
        clip.insertBefore(property, clip.firstChild());
    };
    append("resource", output.absoluteFilePath());
    append("length", QString::number(opened.get_length()));
    append("audio_index", QString::number(audio));
    append("video_index", "0");
    clip.setAttribute("out", opened.get_length() - 1);
    Mlt::Producer replacement(MLT.profile(), "xml-string", document.toString(-1).toUtf8().constData());
    if (!replacement.is_valid()) {
        unavailable();
        return;
    }
    replacement.set_in_and_out(info->frame_in, info->frame_out);
    if (!dock->applyClipDurationReplacement(m_track, m_clip, replacement, tr("Bereinigten Clip übernehmen")))
        unavailable();
}

#ifdef NANOTANK_INTEGRATION_SELFTEST
void CleanupDialog::adoptFrameResult(const QJsonObject &result)
{
    const auto compatibility = result["compatibility"].toObject();
    const auto files = result["validated_files"].toObject();
    const auto output = result["output"].toString();
    const QFileInfo generated(output), original(m_source);
    auto info = m_window->timelineDock()->model()->getClipInfo(m_track, m_clip);
    const bool sameProject = m_window->timelineDock()->model()->tractor()
                             && m_window->timelineDock()->model()->tractor()->get_producer()
                                    == m_project.get_producer();
    if (!sameProject || !info || !info->producer || editingState(MLT.XML(info->producer)) != m_state
        || !compatibility["timeline_allowed"].toBool() || compatibility["vfr"].toBool()
        || (compatibility["requires_confirmation"].toBool()
            && !result["seek_audio_consent"].toBool())
        || compatibility["fps_num"].toInt() != MLT.profile().frame_rate_num()
        || compatibility["fps_den"].toInt() != MLT.profile().frame_rate_den()
        || original.size() != m_size || original.lastModified().toMSecsSinceEpoch() != m_modified
        || generated.canonicalFilePath() == original.canonicalFilePath() || !generated.isFile()
        || generated.size() != files["output_size"].toVariant().toLongLong()
        || generated.lastModified().toMSecsSinceEpoch()
               != files["output_mtime_ms"].toVariant().toLongLong()
        || files["output_sha256"] != result["output_sha256"]
        || files["output_sha256"] != compatibility["output_sha256"]) {
        QMessageBox::warning(this,
                             windowTitle(),
                             tr("Projekt, Clip oder Datei wurde geändert oder die Wiedergabe ist "
                                "nicht freigegeben. Keine Übernahme. Cleanup bitte neu öffnen."));
        return;
    }
    auto &sourceParent = info->producer->parent();
    if (sourceParent.get_int(kIsProxyProperty) || sourceParent.get("force_fps")) {
        QMessageBox::warning(this,
                             windowTitle(),
                             tr("Übernahme mit Proxy oder erzwungener Bildrate ist nicht "
                                "freigegeben. Original bleibt im Projekt."));
        return;
    }
    std::unique_ptr<Mlt::Producer> copy(
        new Mlt::Producer(MLT.profile(),
                          "xml-string",
                          MLT.XML(info->producer).toUtf8().constData()));
    if (!copy->is_valid())
        return;
    auto &parent = copy->parent();
    parent.set("resource", output.toUtf8().constData());
    parent.set(kOriginalResourceProperty, nullptr);
    parent.set(kShotcutHashProperty, nullptr);
    QStringList staleMetadata;
    for (int i = 0; i < parent.count(); ++i) {
        const auto name = QString::fromUtf8(parent.get_name(i));
        if (name.startsWith("meta.media."))
            staleMetadata.append(name);
    }
    for (const auto &name : staleMetadata)
        parent.set(name.toUtf8().constData(), nullptr);
    parent.set(kIsProxyProperty, 0);
    parent.set("video_index", 0);
    if (parent.get_int("audio_index") >= 0)
        parent.set("audio_index", 1);
    parent.set("nanotank:cleanup:result", output.toUtf8().constData());
    // Changing an avformat resource can reset out to the full media length.
    // Restore the selected timeline cut only after all source properties change.
    copy->set_in_and_out(info->frame_in, info->frame_out);
    auto command
        = new Timeline::UpdateCommand(*m_window->timelineDock(), m_track, m_clip, info->start);
    command->setText(tr("NanoTank Cleanup: bereinigten Clip übernehmen"));
    command->setXmlAfter(MLT.XML(copy.get()));
    m_window->undoStack()->push(command);
    m_frameRepair->adopted();
}
#endif
void CleanupDialog::apply()
{
    const double dar = targetDar();
    if (!m_complete || dar == 0) {
        QMessageBox::warning(this, windowTitle(), tr("Bitte ein gültiges Ziel-DAR eingeben."));
        return;
    }
    auto info = m_window->timelineDock()->model()->getClipInfo(m_track, m_clip);
    if (!m_window->timelineDock()->model()->tractor()
        || m_window->timelineDock()->model()->tractor()->get_producer() != m_project.get_producer()
        || !info || !info->producer || editingState(MLT.XML(info->producer)) != m_state
        || QFileInfo(m_source).size() != m_size
        || QFileInfo(m_source).lastModified().toMSecsSinceEpoch() != m_modified) {
        QMessageBox::warning(
            this,
            windowTitle(),
            tr("Projekt, Clip oder Originaldatei wurde geändert. Cleanup bitte neu öffnen."));
        return;
    }
    if (info->producer->parent().get_int(kIsProxyProperty)) {
        QMessageBox::warning(this,
                             windowTitle(),
                             tr("Analyse erfolgt am Original. Für die Projektkorrektur bitte den "
                                "Proxy-Modus ausschalten und Cleanup neu öffnen."));
        return;
    }
    std::unique_ptr<Mlt::Producer> copy(
        new Mlt::Producer(MLT.profile(),
                          "xml-string",
                          MLT.XML(info->producer).toUtf8().constData()));
    if (!copy->is_valid())
        return;
    auto &parent = copy->parent();
    parent.set("force_aspect_ratio",
               QString::number(dar * m_height / m_width, 'g', 16).toUtf8().constData());
    parent.set(kAspectRatioNumerator, qRound(dar * 100000));
    parent.set(kAspectRatioDenominator, 100000);
    m_report.insert("project_repair",
                    QJsonObject{{"target_dar", dar},
                                {"mlt_force_aspect_ratio", dar * m_height / m_width},
                                {"original_modified", false}});
    parent.set("nanotank:cleanup:diagnosis",
               QJsonDocument(m_report).toJson(QJsonDocument::Compact).constData());
    auto command
        = new Timeline::UpdateCommand(*m_window->timelineDock(), m_track, m_clip, info->start);
    command->setText(tr("NanoTank Cleanup: Seitenverhältnis"));
    command->setXmlAfter(MLT.XML(copy.get()));
    m_window->undoStack()->push(command);
    m_complete = false;
    m_preview->setEnabled(false);
    m_save->setEnabled(true);
    m_apply->setEnabled(false);
    m_text->appendPlainText(
        tr("Projektkorrektur übernommen. Rückgängig/Wiederholen über Shotcut. Originaldatei "
           "unverändert. Für eine weitere Variante Cleanup neu öffnen."));
}
} // namespace Extensions
