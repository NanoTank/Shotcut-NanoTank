// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include "rifedialog.h"
#include "rampplan.h"
#include "src/actions.h"
#include "src/commands/timelinecommands.h"
#include "src/controllers/filtercontroller.h"
#include "src/docks/playlistdock.h"
#include "src/docks/timelinedock.h"
#include "src/mainwindow.h"
#include "src/mltcontroller.h"
#include "src/settings.h"
#include "src/util.h"
#include <MltChain.h>
#include <MltFilter.h>
#include <MltLink.h>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QUndoStack>
#include <QVBoxLayout>

namespace Extensions {
static QString sourceState(Mlt::Producer &producer)
{
    // Decoder metadata and audio-level caches change asynchronously. Compare
    // editing properties, not the volatile serialization of the whole decoder.
    QJsonObject state;
    for (auto key : {"resource",
                     "mlt_service",
                     "video_index",
                     "audio_index",
                     "set.test_audio",
                     "set.test_image",
                     "force_aspect_ratio",
                     "force_progressive",
                     "force_tff",
                     "force_fps",
                     "video_delay",
                     "threads",
                     "shotcut:proxy",
                     "shotcut:producer"})
        state.insert(key, QString::fromUtf8(producer.get(key)));
    if (state.value("mlt_service") == "avformat-novalidate")
        state.insert("mlt_service", "avformat");
    for (int i = 0; i < producer.filter_count(); ++i) {
        std::unique_ptr<Mlt::Filter> filter(producer.filter(i));
        if (Util::isUserFilter(filter.get()))
            state.insert(QString("filter%1").arg(i), true);
    }
    if (producer.type() == mlt_service_chain_type) {
        Mlt::Chain chain(producer);
        for (int i = 0; i < chain.link_count(); ++i) {
            std::unique_ptr<Mlt::Link> link(chain.link(i));
            if (Util::isUserLink(link.get()))
                state.insert(QString("link%1").arg(i), true);
        }
    }
    return QString::fromUtf8(QJsonDocument(state).toJson(QJsonDocument::Compact));
}
void RifeDialog::openForSelection(MainWindow *window)
{
    if (auto existing = window->findChild<RifeDialog *>()) {
        existing->show();
        existing->raise();
        existing->activateWindow();
        return;
    }
    auto selection = window->timelineDock()->selection();
    auto fail = [window](const QString &text) {
        QMessageBox::warning(window, tr("NanoTank RIFE Interpolator"), text);
    };
    if (selection.size() != 1) {
        fail(tr("Bitte genau einen Video-Clip in der Timeline auswählen."));
        return;
    }
    auto info = window->timelineDock()->model()->getClipInfo(selection[0].y(), selection[0].x());
    if (!info || !info->producer || !info->producer->is_valid() || info->producer->is_blank()) {
        fail(tr("Die Auswahl ist kein unterstützter Video-Clip."));
        return;
    }
    auto &parent = info->producer->parent();
    const QString service = QString::fromUtf8(parent.get("mlt_service"));
    bool remapped = service == "timewarp";
    if (parent.type() == mlt_service_chain_type) {
        Mlt::Chain chain(parent);
        for (int i = 0; i < chain.link_count(); ++i) {
            auto link = chain.link(i);
            remapped |= QString::fromUtf8(link->get("mlt_service")) == "timeremap";
            delete link;
        }
    }
    if (remapped) {
        fail(tr("Bitte einen Clip ohne Geschwindigkeitsänderung auswählen. RIFE zuerst anwenden."));
        return;
    }
    const auto source = Util::GetFilenameFromProducer(&parent);
    if ((service != "avformat" && service != "avformat-novalidate" && service != "chain")
        || !QFileInfo(source).isFile() || parent.get_int("video_index") == -1) {
        fail(tr("Unterstützt werden lokale Videoquellen, keine Übergänge, Generatoren oder reinen "
                "Audioclips."));
        return;
    }
    for (int i = 0; i < parent.filter_count(); ++i) {
        std::unique_ptr<Mlt::Filter> filter(parent.filter(i));
        if (Util::isUserFilter(filter.get())) {
            fail(tr("Bitte einen Clip ohne Clipfilter verwenden. Vorhandene Filter werden nicht "
                    "automatisch auf die verlängerte Zeitachse umgerechnet."));
            return;
        }
    }
    if (parent.type() == mlt_service_chain_type) {
        Mlt::Chain chain(parent);
        for (int i = 0; i < chain.link_count(); ++i) {
            std::unique_ptr<Mlt::Link> link(chain.link(i));
            if (Util::isUserLink(link.get())) {
                fail(tr("Bitte einen Clip ohne Zeit- oder Cliplinks verwenden."));
                return;
            }
        }
    }
    auto dialog = new RifeDialog(window,
                                 source,
                                 info->frame_in,
                                 info->frame_count,
                                 MLT.profile().frame_rate_num(),
                                 MLT.profile().frame_rate_den());
    dialog->m_uuid = MLT.ensureHasUuid(*info->producer);
    std::unique_ptr<Mlt::Producer> targetTrack(window->timelineDock()->model()->tractor()->track(
        window->timelineDock()->model()->mltIndexForTrack(selection[0].y())));
    dialog->m_targetTrack = *targetTrack;
    dialog->m_position = info->start;
    dialog->m_originalXml = sourceState(info->producer->parent());
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    // Computation is non-modal. Snapshot the project identity so a result can
    // never be silently appended to another project opened during the job.
    dialog->show();
}

RifeDialog::RifeDialog(
    MainWindow *window, const QString &source, int in, int frames, int num, int den)
    : QDialog(window)
    , m_window(window)
    , m_project(window->multitrack())
    , m_source(source)
    , m_in(in)
    , m_frames(frames)
    , m_fpsNum(num)
    , m_fpsDen(den)
{
    setObjectName("nanotankRifeDialog");
    setWindowTitle(tr("NanoTank RIFE Interpolator"));
    resize(720, 360);
    m_start = QString::number(qint64(in) * den) + '/' + QString::number(num);
    m_duration = QString::number(qint64(frames) * den) + '/' + QString::number(num);
    auto layout = new QVBoxLayout(this);
    auto description
        = new QLabel(tr("%1\nQuellbereich: %2 s bis %3 s · Dauer %4 s\n"
                        "Quellbilder und Originalton; Clipfilter werden nicht eingerechnet.")
                         .arg(source)
                         .arg(double(in) * den / num, 0, 'f', 6)
                         .arg(double(in + frames) * den / num, 0, 'f', 6)
                         .arg(double(frames) * den / num, 0, 'f', 6),
                     this);
    description->setWordWrap(true);
    description->setObjectName("rifeSelection");
    layout->addWidget(description);
    auto form = new QFormLayout;
    layout->addLayout(form);
    m_factor = new QComboBox(this);
    m_factor->setObjectName("rifeFactor");
    for (int value : {2, 4, 8, 16})
        m_factor->addItem(QString::number(value) + QStringLiteral("×"), value);
    m_factor->setCurrentIndex(2);
    form->addRow(tr("Zeitlupe"), m_factor);
    m_brake = new QSpinBox(this);
    m_brake->setObjectName("rifeBrake");
    m_accelerate = new QSpinBox(this);
    m_accelerate->setObjectName("rifeAccelerate");
    for (auto spin : {m_brake, m_accelerate}) {
        spin->setRange(2, 100000);
        spin->setSuffix(tr(" Ausgabe-Frames"));
    }
    m_brake->setValue(20);
    m_accelerate->setValue(25);
    form->addRow(tr("Bremsphase"), m_brake);
    form->addRow(tr("Beschleunigungsphase"), m_accelerate);
    m_pitch = new QCheckBox(tr("Tonhöhenkorrektur"), this);
    m_pitch->setObjectName("rifePitch");
    form->addRow(QString(), m_pitch);
    auto durationHint = new QLabel(
        tr("Die Cliplänge wird beim Berechnen an die Rampe angepasst. Spätere Änderungen "
           "im Keyframe-Editor ändern die Cliplänge nicht; dabei kann Quellinhalt fehlen "
           "oder das letzte Bild stehen bleiben.\n"
           "Für eine neu berechnete Länge zum Originalausschnitt zurückkehren und hier "
           "die Phasen neu einstellen. Identische Interpolation wird wiederverwendet."),
        this);
    durationHint->setObjectName("rifeDurationHint");
    durationHint->setWordWrap(true);
    durationHint->setTextFormat(Qt::PlainText);
    layout->addWidget(durationHint);
    QSettings settings(QDir(Settings.appDataLocation()).filePath("nanotank-rife.ini"),
                       QSettings::IniFormat);
    auto field = [&](const QString &label, const QString &name, const QString &value, bool binary) {
        auto row = new QWidget(this);
        auto box = new QHBoxLayout(row);
        box->setContentsMargins(0, 0, 0, 0);
        auto edit = new QLineEdit(value, row);
        edit->setObjectName(name);
        auto browse = new QPushButton(tr("Auswählen…"), row);
        box->addWidget(edit);
        box->addWidget(browse);
        connect(browse, &QPushButton::clicked, this, [this, edit, binary]() {
            auto path = binary
                            ? QFileDialog::getOpenFileName(this, tr("RIFE-Programm"), edit->text())
                            : QFileDialog::getExistingDirectory(this,
                                                                tr("Verzeichnis auswählen"),
                                                                edit->text());
            if (!path.isEmpty())
                edit->setText(path);
        });
        form->addRow(label, row);
        return edit;
    };
    const QString base = QDir::homePath() + "/Rife/rife/";
    m_directory = field(tr("Ergebnisverzeichnis"),
                        "rifeDirectory",
                        settings
                            .value("nanotank/rife/directory",
                                   QStandardPaths::writableLocation(QStandardPaths::MoviesLocation)
                                       + "/NanoTank RIFE")
                            .toString(),
                        false);
    m_binary = field(tr("RIFE-Programm"),
                     "rifeBinary",
                     settings.value("nanotank/rife/binary", base + "rife-ncnn-vulkan").toString(),
                     true);
    m_model = field(tr("Modellverzeichnis"),
                    "rifeModel",
                    settings.value("nanotank/rife/model", base + "rife-v2.3").toString(),
                    false);
    m_progress = new QProgressBar(this);
    m_progress->setObjectName("rifeProgress");
    layout->addWidget(m_progress);
    m_status = new QLabel(tr("Der ausgewählte Clip wird ersetzt und verlängert (Undo möglich). "
                             "Andere Clips müssen auf derselben Spur Platz lassen.\n"
                             "Ein bereits berechnetes identisches Ergebnis wird wiederverwendet."),
                          this);
    m_status->setWordWrap(true);
    m_status->setTextFormat(Qt::PlainText);
    m_status->setObjectName("rifeStatus");
    layout->addWidget(m_status);
    auto buttons = new QDialogButtonBox(this);
    m_startButton = buttons->addButton(tr("Berechnen"), QDialogButtonBox::ActionRole);
    m_startButton->setObjectName("rifeStart");
    m_cancelButton = buttons->addButton(tr("Schließen"), QDialogButtonBox::RejectRole);
    m_cancelButton->setObjectName("rifeCancel");
    layout->addWidget(buttons);
    connect(m_startButton, &QPushButton::clicked, this, &RifeDialog::start);
    connect(m_cancelButton, &QPushButton::clicked, this, &RifeDialog::reject);
    connect(&m_process, &QProcess::readyReadStandardOutput, this, &RifeDialog::readOutput);
    connect(&m_process, &QProcess::started, this, [this]() {
        if (m_cancelled)
            m_process.terminate();
    });
    connect(&m_process,
            qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            this,
            &RifeDialog::finish);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            m_error = m_process.errorString();
            finish(-1, QProcess::CrashExit);
        }
    });
}

RifeDialog::~RifeDialog()
{
    if (m_process.state() != QProcess::NotRunning) {
        m_process.disconnect(this);
        m_process.terminate();
        m_process.waitForFinished(10000);
    }
}
void RifeDialog::reject()
{
    if (m_process.state() != QProcess::NotRunning) {
        cancel();
        return;
    }
    QDialog::reject();
}
void RifeDialog::cancel()
{
    m_cancelled = true;
    m_status->setText(tr("Abbruch: Prozesse beenden und temporäre Dateien entfernen…"));
    m_cancelButton->setEnabled(false);
    m_process.terminate();
}
bool RifeDialog::validateTarget(int outputFrames, int &track, int &clip)
{
    auto fail = [this](const QString &text) {
        m_status->setText(tr("Fehler: %1").arg(text));
        return false;
    };
    if (!m_window->multitrack()
        || m_window->multitrack()->get_producer() != m_project.get_producer()
        || MLT.profile().frame_rate_num() != m_fpsNum || MLT.profile().frame_rate_den() != m_fpsDen)
        return fail(tr("Das Projekt wurde inzwischen gewechselt."));
    auto model = m_window->timelineDock()->model();
    std::unique_ptr<Mlt::ClipInfo> info;
    // Parent UUIDs survive Shotcut's undo snapshots; cut UUIDs do not. Bind the
    // original track as well, since several cuts can share one source UUID.
    for (track = 0; track < model->trackList().size(); ++track) {
        std::unique_ptr<Mlt::Producer> candidate(
            m_window->timelineDock()->model()->tractor()->track(model->mltIndexForTrack(track)));
        if (candidate->get_producer() != m_targetTrack.get_producer())
            continue;
        for (clip = 0; clip < m_window->timelineDock()->clipCount(track); ++clip) {
            auto candidateInfo = model->getClipInfo(track, clip);
            if (candidateInfo && candidateInfo->start == m_position
                && MLT.uuid(*candidateInfo->producer) == m_uuid) {
                info = std::move(candidateInfo);
                break;
            }
        }
        break;
    }
    if (!info || info->frame_in != m_in || info->frame_count != m_frames
        || info->start != m_position || sourceState(info->producer->parent()) != m_originalXml) {
        if (qEnvironmentVariableIsSet("RIFE_SELFTEST"))
            qWarning() << "RIFE target state" << bool(info) << m_originalXml
                       << (info ? sourceState(info->producer->parent()) : QString());
        return fail(tr("Der ursprüngliche Clip wurde verändert oder ersetzt. Bitte den Dialog "
                       "schließen und den Clip erneut auswählen."));
    }
    if (m_window->timelineDock()->isTrackLocked(track))
        return fail(tr("Die Zielspur ist gesperrt."));
    for (int i = clip + 1; i < m_window->timelineDock()->clipCount(track); ++i) {
        auto next = model->getClipInfo(track, i);
        if (next && !next->producer->is_blank()) {
            if (qint64(m_position) + outputFrames > next->start)
                return fail(tr("Die Rampe benötigt %1 Ausgabe-Frames. Bitte nachfolgende Clips "
                               "selbst auf eine andere Spur verschieben oder Platz schaffen.")
                                .arg(outputFrames));
            break;
        }
    }
    return true;
}
void RifeDialog::start()
{
    if (m_process.state() != QProcess::NotRunning)
        return;
    try {
        const auto plan = planRamp(m_frames,
                                   m_factor->currentData().toInt(),
                                   m_brake->value(),
                                   m_accelerate->value());
        m_outputFrames = plan.frames;
        m_speedMap = plan.map;
    } catch (const std::exception &e) {
        m_status->setText(tr("Fehler: %1").arg(QString::fromUtf8(e.what())));
        return;
    }
    int track, clip;
    if (!validateTarget(m_outputFrames, track, clip))
        return;
    const auto python = QStandardPaths::findExecutable("python3");
    if (python.isEmpty()) {
        m_status->setText(tr("Python 3 fehlt. Bitte Python 3 installieren."));
        return;
    }
    for (auto tool : {"ffmpeg", "ffprobe"}) {
        if (QStandardPaths::findExecutable(tool).isEmpty()) {
            m_status->setText(tr("Benötigtes Programm fehlt: %1").arg(tool));
            return;
        }
    }
    if (!m_scripts.isValid()) {
        m_status->setText(tr("Temporäres Skriptverzeichnis konnte nicht angelegt werden."));
        return;
    }
    for (auto name : {"interpolate.py", "gui_worker.py"}) {
        const auto target = m_scripts.filePath(name);
        if (!QFileInfo::exists(target) && !QFile::copy(QString(":/nanotank-rife/") + name, target)) {
            m_status->setText(tr("RIFE-Skript konnte nicht geladen werden."));
            return;
        }
    }
    m_result.clear();
    m_error.clear();
    m_pending.clear();
    m_reused = false;
    m_cancelled = false;
    QSettings settings(QDir(Settings.appDataLocation()).filePath("nanotank-rife.ini"),
                       QSettings::IniFormat);
    settings.setValue("nanotank/rife/directory", m_directory->text());
    settings.setValue("nanotank/rife/binary", m_binary->text());
    settings.setValue("nanotank/rife/model", m_model->text());
    auto env = QProcessEnvironment::systemEnvironment();
    // Host Python/FFmpeg must not load the portable application's Qt/libstdc++.
    for (auto key :
         {"LD_LIBRARY_PATH", "QT_PLUGIN_PATH", "QML2_IMPORT_PATH", "PYTHONHOME", "PYTHONPATH"})
        env.remove(key);
    m_process.setProcessEnvironment(env);
    m_process.setProgram(python);
    m_process.setArguments({m_scripts.filePath("gui_worker.py"),
                            "--input",
                            m_source,
                            "--start",
                            m_start,
                            "--duration",
                            m_duration,
                            "--factor",
                            m_factor->currentData().toString(),
                            "--directory",
                            m_directory->text(),
                            "--rife-bin",
                            m_binary->text(),
                            "--model",
                            m_model->text()});
    m_startButton->setEnabled(false);
    m_factor->setEnabled(false);
    m_brake->setEnabled(false);
    m_accelerate->setEnabled(false);
    m_pitch->setEnabled(false);
    for (auto edit : {m_directory, m_binary, m_model})
        edit->parentWidget()->setEnabled(false);
    m_cancelButton->setText(tr("Abbrechen"));
    m_progress->setValue(0);
    m_status->setText(tr("Vorbereitung…"));
    m_process.start();
}
void RifeDialog::readOutput()
{
    m_pending += m_process.readAllStandardOutput();
    while (m_pending.contains('\n')) {
        const auto line = m_pending.left(m_pending.indexOf('\n'));
        m_pending.remove(0, line.size() + 1);
        auto obj = QJsonDocument::fromJson(line).object();
        const auto event = obj.value("event").toString();
        if (event == "progress" && !m_cancelled) {
            m_progress->setValue(obj.value("percent").toInt());
            m_status->setText(obj.value("stage").toString());
        } else if (event == "error")
            m_error = obj.value("message").toString();
        else if (event == "result") {
            m_result = obj.value("path").toString();
            m_reused = obj.value("reused").toBool();
        }
    }
}
void RifeDialog::finish(int code, QProcess::ExitStatus status)
{
    readOutput();
    m_startButton->setEnabled(true);
    m_factor->setEnabled(true);
    m_brake->setEnabled(true);
    m_accelerate->setEnabled(true);
    m_pitch->setEnabled(true);
    for (auto edit : {m_directory, m_binary, m_model})
        edit->parentWidget()->setEnabled(true);
    m_cancelButton->setEnabled(true);
    m_cancelButton->setText(tr("Schließen"));
    if (code == 0 && status == QProcess::NormalExit && !m_result.isEmpty() && !m_cancelled) {
        if (!m_window->multitrack()
            || m_window->multitrack()->get_producer() != m_project.get_producer()
            || MLT.profile().frame_rate_num() != m_fpsNum
            || MLT.profile().frame_rate_den() != m_fpsDen) {
            m_progress->setValue(100);
            m_status->setText(tr("Ergebnis gespeichert. Das Projekt wurde inzwischen gewechselt; "
                                 "bitte die Datei manuell öffnen: %1")
                                  .arg(m_result));
            return;
        }
        int track, clip;
        if (!validateTarget(m_outputFrames, track, clip))
            return;
        std::unique_ptr<Mlt::Producer> result(MLT.setupNewProducer(
            new Mlt::Producer(MLT.profile(), "avformat", m_result.toUtf8().constData())));
        if (!result->is_valid() || result->type() != mlt_service_chain_type) {
            m_status->setText(
                tr("Datei gespeichert, aber nicht als Zeitfilter-Quelle lesbar: %1").arg(m_result));
            return;
        }
        Mlt::Chain chain(*result);
        Mlt::Link link("timeremap");
        link.set_profile(MLT.profile());
        if (!link.is_valid() || !m_window->filterController()->metadata("speedForward")) {
            m_status->setText(
                tr("Fehler: Speed: Forward Only ist in dieser Testinstallation nicht verfügbar."));
            return;
        }
        link.set("shotcut:filter", "speedForward");
        link.set("speed_map", m_speedMap.toUtf8().constData());
        link.set("image_mode", "nearest");
        link.set("pitch", int(m_pitch->isChecked()));
        link.set("length", m_outputFrames);
        // Links follow the cut range in Shotcut; do not pin a separate out-point.
        link.set("in", 0);
        chain.attach(link);
        chain.set("length", m_outputFrames);
        chain.set_in_and_out(0, m_outputFrames - 1);
        auto command = new Timeline::OverwriteCommand(*m_window->timelineDock()->model(),
                                                      track,
                                                      m_position,
                                                      MLT.XML(&chain),
                                                      false);
        command->setText(tr("NanoTank RIFE SpeedRamp"));
        m_window->undoStack()->push(command);
        m_window->timelineDock()->setSelection({QPoint(clip, track)});
        m_progress->setValue(100);
        m_status->setText(
            (m_reused ? tr("Vorhandenes Ergebnis wiederverwendet: %1") : tr("Fertig: %1"))
                .arg(m_result));
        emit completed(m_result, m_reused);
    } else if (m_cancelled)
        m_status->setText(tr("Abgebrochen. Temporäre Arbeitsdateien wurden entfernt."));
    else {
        const auto detail = m_error.isEmpty() ? QString::fromUtf8(m_process.readAllStandardError())
                                              : m_error;
        qWarning("NanoTank RIFE: %s", qPrintable(detail));
        m_status->setText(tr("Fehler: %1").arg(detail));
    }
}
} // namespace Extensions
