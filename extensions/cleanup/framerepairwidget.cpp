// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include "framerepairwidget.h"
#include "src/mainwindow.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QMessageBox>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTimer>
#include <QVBoxLayout>
#ifdef Q_OS_UNIX
#include <signal.h>
#include <unistd.h>
#endif
namespace Extensions {
FrameRepairWidget::FrameRepairWidget(MainWindow *window,
                                     const QString &source,
                                     int stream,
                                     QWidget *parent)
    : QWidget(parent)
    , m_window(window)
    , m_source(source)
    , m_stream(stream)
{
    setObjectName("nanotankFrameRepair");
    auto layout = new QVBoxLayout(this);
    auto intro
        = new QLabel(tr("FrameRepair untersucht die gesamte Originaldatei. Exakte Wiederholungen "
                        "und ähnliche Bilder werden getrennt bewertet. Nur durchgehend bestätigte "
                        "Kadenzen sind für die normale Reparatur freigegeben. Ergebnisse werden "
                        "separat gespeichert; das Projekt bleibt unverändert."),
                     this);
    intro->setText(tr("Originaldatei: %1\n%2").arg(QDir::toNativeSeparators(source), intro->text()));
    intro->setTextFormat(Qt::PlainText);
    intro->setWordWrap(true);
    layout->addWidget(intro);
    m_status = new QPlainTextEdit(this);
    m_status->setReadOnly(true);
    m_status->setPlainText(
        tr("Bildfolge: Nicht untersucht. Bitte „Bildfolge analysieren“ wählen.\nQualifizierte "
           "Ausgabe: verlustfreies FFV1/Matroska; PCM-Ton wird unverändert übernommen. Andere "
           "Tonformate zunächst nur Diagnose."));
    layout->addWidget(m_status, 1);
    auto options = new QHBoxLayout;
    m_experimental = new QCheckBox(tr("Experimenteller manueller Modus"), this);
    options->addWidget(m_experimental);
    m_pattern = new QComboBox(this);
    m_pattern->addItem(tr("Jedes zweite Bild"), 2);
    m_pattern->addItem(tr("Ein Bild je fünf"), 5);
    options->addWidget(m_pattern);
    m_phase = new QSpinBox(this);
    m_phase->setRange(1, 1);
    m_phase->setPrefix(tr("Position (ab 0): "));
    options->addWidget(m_phase);
    layout->addLayout(options);
    auto thresholdRow = new QHBoxLayout;
    m_threshold = new QDoubleSpinBox(this);
    m_threshold->setDecimals(4);
    m_threshold->setRange(0, .05);
    m_threshold->setSingleStep(.0005);
    m_threshold->setValue(.001);
    thresholdRow->addWidget(
        new QLabel(tr("Ähnlichkeitsschwelle (nur nach erneuter Analyse wirksam):"), this));
    thresholdRow->addWidget(m_threshold);
    layout->addLayout(thresholdRow);
    auto range = new QHBoxLayout;
    m_start = new QDoubleSpinBox(this);
    m_start->setDecimals(3);
    m_start->setRange(0, 100000);
    m_start->setSuffix(tr(" s Start"));
    m_duration = new QDoubleSpinBox(this);
    m_duration->setRange(.1, 10);
    m_duration->setValue(3);
    m_duration->setDecimals(3);
    m_duration->setSuffix(tr(" s Länge"));
    m_resolution = new QComboBox(this);
    for (int height : {360, 540, 720, 1080})
        m_resolution->addItem(QString::number(height) + "p", height);
    m_resolution->setCurrentIndex(1);
    range->addWidget(new QLabel(tr("Kurzer Testbereich:"), this));
    range->addWidget(m_start);
    range->addWidget(m_duration);
    range->addWidget(m_resolution);
    layout->addLayout(range);
    auto images = new QHBoxLayout;
    for (auto label :
         {tr("Original – fünf Vergleichszeitpunkte"), tr("Bereinigt – dieselben Zeitpunkte")}) {
        auto column = new QVBoxLayout;
        column->addWidget(new QLabel(label, this));
        auto image = new QLabel(this);
        image->setMinimumSize(300, 85);
        image->setAlignment(Qt::AlignCenter);
        column->addWidget(image);
        images->addLayout(column);
        if (!m_before)
            m_before = image;
        else
            m_after = image;
    }
    layout->addLayout(images);
    m_progress = new QProgressBar(this);
    m_progress->setRange(0, 100);
    layout->addWidget(m_progress);
    auto buttons = new QHBoxLayout;
    m_analyze = new QPushButton(tr("Bildfolge analysieren"), this);
    m_preview = new QPushButton(tr("Testbereich berechnen"), this);
    m_repair = new QPushButton(tr("Bereinigte Datei erzeugen…"), this);
    m_cancel = new QPushButton(tr("Abbrechen"), this);
    for (auto button : {m_analyze, m_preview, m_repair, m_cancel})
        buttons->addWidget(button);
    layout->addLayout(buttons);
    auto open = new QHBoxLayout;
    m_openOriginal = new QPushButton(tr("Original-Vorschau öffnen"), this);
    m_openVariant = new QPushButton(tr("Bereinigte Vorschau öffnen"), this);
    m_openResult = new QPushButton(tr("Ergebnis in Shotcut öffnen"), this);
    for (auto button : {m_openOriginal, m_openVariant, m_openResult})
        open->addWidget(button);
    layout->addLayout(open);
    connect(m_analyze, &QPushButton::clicked, this, [this] { start("analyze"); });
    connect(m_preview, &QPushButton::clicked, this, [this] {
        if (confirmExperimental())
            start("preview");
    });
    connect(m_repair, &QPushButton::clicked, this, [this] {
        if (!confirmExperimental())
            return;
        const auto path = QFileDialog::getSaveFileName(this,
                                                       tr("Neue bereinigte Datei speichern"),
                                                       QFileInfo(m_source).completeBaseName()
                                                           + "-bereinigt.mkv",
                                                       tr("Verlustfreies Video (*.mkv)"));
        if (!path.isEmpty())
            start("repair", path);
    });
    connect(m_cancel, &QPushButton::clicked, this, &FrameRepairWidget::cancel);
    connect(m_experimental, &QCheckBox::toggled, this, [this] { updateControls(); });
    connect(m_threshold, &QDoubleSpinBox::valueChanged, this, [this] { updateControls(); });
    connect(m_pattern, &QComboBox::currentIndexChanged, this, [this] {
        m_phase->setMaximum(m_pattern->currentData().toInt() - 1);
        updateControls();
    });
    connect(m_openOriginal, &QPushButton::clicked, this, [this] {
        m_window->open(m_previewData["original"].toString());
    });
    connect(m_openVariant, &QPushButton::clicked, this, [this] {
        m_window->open(m_previewData["repaired"].toString());
    });
    connect(m_openResult, &QPushButton::clicked, this, [this] {
        m_window->open(m_repairData["output"].toString());
    });
    connect(&m_process, &QProcess::readyReadStandardOutput, this, &FrameRepairWidget::read);
    connect(&m_process, &QProcess::readyReadStandardError, this, [this] {
        m_error += QString::fromUtf8(m_process.readAllStandardError());
    });
    connect(&m_process,
            qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            this,
            &FrameRepairWidget::finish);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish(-1, QProcess::CrashExit);
    });
#ifdef Q_OS_UNIX
    m_process.setChildProcessModifier([] { ::setsid(); });
#endif
    connect(window, &MainWindow::aboutToShutDown, this, &FrameRepairWidget::stopWorker);
    updateControls();
}
FrameRepairWidget::~FrameRepairWidget()
{
    stopWorker();
}
void FrameRepairWidget::stopWorker()
{
    if (!busy())
        return;
    m_process.terminate();
    if (!m_process.waitForFinished(5000)) {
#ifdef Q_OS_UNIX
        ::kill(-static_cast<pid_t>(m_process.processId()), SIGKILL);
#endif
        m_process.kill();
        m_process.waitForFinished(3000);
    }
}
bool FrameRepairWidget::busy() const
{
    return m_process.state() != QProcess::NotRunning;
}
void FrameRepairWidget::cancel()
{
    if (!busy())
        return;
    m_cancelled = true;
    m_process.terminate();
    const auto ownedPid = m_process.processId();
    QTimer::singleShot(5000, this, [this, ownedPid] {
        if (m_cancelled && busy() && m_process.processId() == ownedPid) {
#ifdef Q_OS_UNIX
            ::kill(-static_cast<pid_t>(m_process.processId()), SIGKILL);
#endif
            m_process.kill();
        }
    });
}
bool FrameRepairWidget::confirmExperimental()
{
    if (!m_experimental->isChecked())
        return true;
    return QMessageBox::warning(
               this,
               tr("Experimentelle Bildentfernung"),
               tr("Das manuelle Muster kann auch unterschiedliche, bewegte Originalbilder "
                  "entfernen. Die automatische Empfehlung wird bewusst übergangen. Laufzeit- und "
                  "Tonprüfungen bleiben verpflichtend; das Original bleibt erhalten. Diesen "
                  "Versuch ausdrücklich starten?"),
               QMessageBox::Yes | QMessageBox::No,
               QMessageBox::No)
           == QMessageBox::Yes;
}
void FrameRepairWidget::updateControls()
{
    const bool running = busy(), experimental = m_experimental->isChecked();
    const double threshold = experimental ? m_threshold->value() : .001;
    const bool matching = qAbs(m_analysis["threshold"].toDouble(.001) - threshold) < .0000001;
    const bool permitted = matching
                           && (m_analysis["eligible"].toBool()
                               || (experimental && m_analysis["technical_eligible"].toBool()));
    m_analyze->setEnabled(!running);
    m_preview->setEnabled(!running && permitted);
    m_repair->setEnabled(!running && permitted);
    m_cancel->setEnabled(running);
    m_experimental->setEnabled(!running);
    m_pattern->setEnabled(!running && experimental);
    m_phase->setEnabled(!running && experimental);
    m_threshold->setEnabled(!running && experimental);
    for (auto widget : {m_start, m_duration})
        widget->setEnabled(!running);
    m_resolution->setEnabled(!running);
    m_openOriginal->setEnabled(!running && !m_previewData.isEmpty());
    m_openVariant->setEnabled(!running && !m_previewData.isEmpty());
    m_openResult->setEnabled(!running && !m_repairData.isEmpty());
}
void FrameRepairWidget::start(const QString &command, const QString &output)
{
    if (busy())
        return;
    const auto python = QStandardPaths::findExecutable("python3");
    if (python.isEmpty() || !m_scripts.isValid()) {
        m_status->setPlainText(tr("Python 3 oder temporärer Skriptpfad fehlt."));
        return;
    }
    const auto script = m_scripts.filePath("framerepair_worker.py");
    if (!QFileInfo::exists(script)
        && !QFile::copy(":/nanotank-cleanup/framerepair_worker.py", script)) {
        m_status->setPlainText(tr("FrameRepair-Skript fehlt im Paket."));
        return;
    }
    m_command = command;
    m_output = output;
    m_cancelled = false;
    m_error.clear();
    m_pending.clear();
    m_progress->setValue(0);
    if (command == "analyze") {
        m_analysis = {};
        m_previewData = {};
        m_repairData = {};
    }
    const QDir bin(qApp->applicationDirPath());
    QStringList args
        = {script,
           command,
           "--input",
           m_source,
           "--stream",
           QString::number(m_stream),
           "--cache",
           QDir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation))
               .filePath("nanotank-framerepair-v1"),
           "--ffmpeg",
           bin.filePath("ffmpeg"),
           "--ffprobe",
           bin.filePath("ffprobe"),
           "--libdir",
           bin.absoluteFilePath("../lib"),
           "--threshold",
           QString::number(m_experimental->isChecked() ? m_threshold->value() : .001, 'g', 12)};
    if (!output.isEmpty())
        args << "--output" << output;
    if (command != "analyze" && !m_analysis["source_sha256"].toString().isEmpty())
        args << "--expected-source-sha256" << m_analysis["source_sha256"].toString();
    if (m_experimental->isChecked() && command != "analyze")
        args << "--experimental"
             << "--period" << QString::number(m_pattern->currentData().toInt()) << "--phase"
             << QString::number(m_phase->value());
    args << "--start" << QString::number(m_start->value(), 'f', 3) << "--duration"
         << QString::number(m_duration->value(), 'f', 3) << "--height"
         << QString::number(m_resolution->currentData().toInt());
    auto env = QProcessEnvironment::systemEnvironment();
    for (auto key : {"LD_LIBRARY_PATH",
                     "LD_PRELOAD",
                     "PYTHONHOME",
                     "PYTHONPATH",
                     "QT_PLUGIN_PATH",
                     "QML2_IMPORT_PATH"})
        env.remove(key);
    m_process.setProcessEnvironment(env);
    m_process.start(python, args);
    m_status->appendPlainText(tr("Start: %1. Originalidentität prüfen…").arg(command));
    updateControls();
}
void FrameRepairWidget::read()
{
    m_pending += m_process.readAllStandardOutput();
    while (m_pending.contains('\n')) {
        const int end = m_pending.indexOf('\n');
        const auto line = m_pending.left(end);
        m_pending.remove(0, end + 1);
        QJsonParseError error;
        const auto event = QJsonDocument::fromJson(line, &error).object();
        if (error.error != QJsonParseError::NoError) {
            m_error = tr("Ungültige Workerantwort.");
            continue;
        }
        if (event.contains("progress"))
            m_progress->setValue(event["progress"].toInt());
        if (event.contains("status"))
            m_status->appendPlainText(event["status"].toString());
        if (event.contains("error"))
            m_error = event["error"].toString();
        if (!event.contains("result"))
            continue;
        const auto result = event["result"].toObject();
        if (m_command == "analyze") {
            m_analysis = result;
            emit diagnosisReady(result);
            const auto pattern = result["pattern"].toObject();
            const QString movement = pattern.isEmpty()
                                         ? tr("Nicht sicher bestimmbar")
                                         : pattern["output_rate"].toString() + tr(" Bilder/s");
            m_status->setPlainText(
                tr("Gemeldete FPS: %1\nErkannte regelmäßige Bewegungsbildrate: %2\nExakte "
                   "Wiederholungen: %3 von %4 (%5 %)\nNahezu identische Bilder: %6 (keine "
                   "automatische Entfernung)\nZuverlässigkeit: %7\nEmpfehlung: %8\n%9")
                    .arg(result["reported_rate"].toString(), movement)
                    .arg(result["exact_duplicates"].toInt())
                    .arg(result["frames"].toInt())
                    .arg(result["duplicate_fraction"].toDouble() * 100, 0, 'f', 1)
                    .arg(result["near_duplicates"].toInt())
                    .arg(result["confidence"].toString(),
                         result["eligible"].toBool()
                             ? tr("Regelmäßige Kadenz in der Vorschau prüfen; anschließend separat "
                                  "reparierbar.")
                             : tr("Keine sichere Vollreparatur. Markierte Stellen im Rohbericht "
                                  "prüfen."),
                         result["caution"].toString()));
            if (!pattern.isEmpty())
                m_status->appendPlainText(
                    tr("Muster: ein exaktes Wiederholungsbild je %1 Frames, Position %2 (ab 0). ")
                        .arg(pattern["period"].toInt())
                        .arg(pattern["duplicate_phase"].toInt()));
            for (const auto problem : result["problems"].toArray())
                m_status->appendPlainText("• " + problem.toString());
            if (!result["eligible"].toBool()) {
                m_status->appendPlainText(
                    tr("Beispielstellen (Originalbilder; vollständige Liste im Rohbericht):"));
                int shown = 0;
                for (const auto value : result["marked_ranges"].toArray()) {
                    if (shown++ == 8)
                        break;
                    const auto mark = value.toObject();
                    const auto rational = mark["pts"].toString().split('/');
                    const double seconds = rational.size() == 2
                                               ? rational[0].toDouble() / rational[1].toDouble()
                                               : mark["pts"].toString().toDouble();
                    QStringList labels;
                    if (mark["exact"].toBool())
                        labels << tr("exakte Wiederholung");
                    if (mark["near"].toBool())
                        labels << tr("ähnliches Bild");
                    if (mark["scene"].toBool())
                        labels << tr("Szenenwechsel-Indiz");
                    if (mark["timing"].toBool())
                        labels << tr("Zeitstempel prüfen");
                    m_status->appendPlainText(
                        tr("Frame %1 bei %2: %3")
                            .arg(mark["frame"].toInt())
                            .arg(mark["pts"].isNull() ? tr("Zeitpunkt nicht bestimmbar")
                                                      : QString::number(seconds, 'f', 3) + " s")
                            .arg(labels.join(", ")));
                }
            }
        } else if (m_command == "preview") {
            m_previewData = result;
            m_analysis.insert("last_preview", result);
            emit diagnosisReady(m_analysis);
            QPixmap before(result["before"].toString()), after(result["after"].toString());
            m_before->setPixmap(before.scaledToWidth(420, Qt::SmoothTransformation));
            m_after->setPixmap(after.scaledToWidth(420, Qt::SmoothTransformation));
            m_status->appendPlainText(
                tr("Vergleich vorbereitet: Start %1 s, Länge %2 s. Auf volle Musterblöcke "
                   "ausgerichtet. Vorschau ohne Audio; Bildfolgeanalyse bleibt in "
                   "Originalauflösung.")
                    .arg(result["start"].toString(), result["duration"].toString()));
        } else {
            m_repairData = result;
            m_analysis.insert("last_output", result);
            emit diagnosisReady(m_analysis);
            m_status->appendPlainText(
                tr("Maximale lokale Bildzeitverschiebung: %1 s; keine aufsummierte Laufzeit- oder "
                   "Tonverschiebung.")
                    .arg(result["max_frame_time_shift_s"].toDouble(), 0, 'f', 6));
            m_status->appendPlainText(
                tr("Beim späteren Shotcut-Export die vorgeschlagene Bildrate verwenden. Ein "
                   "höheres Projektraster kann erneut Wiederholungen erzeugen."));
            m_status->appendPlainText(
                tr("Geprüfte Datei gespeichert: %1\nFrame-Zuordnung: %1.frames.jsonl\nPrüfbericht: "
                   "%1.framerepair.json\nProjekt unverändert; Datei kann als neue Quelle geöffnet "
                   "werden.")
                    .arg(result["output"].toString()));
        }
    }
}
void FrameRepairWidget::finish(int code, QProcess::ExitStatus status)
{
    read();
    if (m_cancelled)
        m_status->appendPlainText(tr("Abgebrochen. Keine ungeprüfte Ausgabedatei übernommen."));
    else if (code || status != QProcess::NormalExit)
        m_status->appendPlainText(
            tr("Fehler: %1").arg(m_error.isEmpty() ? m_process.errorString() : m_error));
    updateControls();
}
} // namespace Extensions
