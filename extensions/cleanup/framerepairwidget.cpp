// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include "framerepairwidget.h"
#include "frameinspectordialog.h"
#include "src/mainwindow.h"
#include "src/mltcontroller.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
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
#include <QLocale>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTimer>
#include <QTreeWidget>
#include <QHeaderView>
#include <QUuid>
#include <QVBoxLayout>
#ifdef Q_OS_UNIX
#include <signal.h>
#include <unistd.h>
#endif
namespace Extensions {
static QString rateText(const QString &rational)
{
    const auto parts = rational.split('/');
    const double rate = parts.size() == 2 ? parts[0].toDouble() / parts[1].toDouble()
                                          : rational.toDouble();
    return QLocale(QLocale::German).toString(rate, 'f', rate == qRound64(rate) ? 0 : 2);
}
class CadenceOverview : public QWidget
{
public:
    CadenceOverview(const QJsonObject &analysis, QTreeWidget *tree, QWidget *parent)
        : QWidget(parent)
        , m_frames(qMax(1, analysis["frames"].toInt() - 1))
        , m_sections(analysis["sections"].toArray())
        , m_marks(analysis["marks"].toArray())
        , m_tree(tree)
    {
        setObjectName("adaptiveCadenceOverview");
        setFixedHeight(66);
        setAccessibleName(tr("Trefferübersicht nach Quellframe"));
        setToolTip(tr("Kreis: visuell bestätigt · Raute: vorhergesagt · Dreieck: unsicher oder widersprüchlich"));
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), palette().base());
        auto sectionColor = palette().highlight().color();
        sectionColor.setAlpha(50);
        for (const auto &value : m_sections) {
            const auto section = value.toObject();
            const int left = xFor(section["start"].toInt());
            painter.fillRect(left, 4, qMax(1, xFor(section["end"].toInt()) - left), 58,
                             sectionColor);
        }
        for (const auto &value : m_marks) {
            const auto mark = value.toObject();
            const int lane = laneFor(mark);
            const auto color = lane == 0 ? QColor("#007f68") : lane == 1 ? QColor("#a86600")
                                        : palette().text().color();
            painter.setPen(QPen(color, 2));
            const int x = xFor(mark["frame"].toInt());
            painter.drawLine(x, 8 + 18 * lane, x, 20 + 18 * lane);
        }
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        int nearest = -1;
        double distance = 9;
        for (int i = 0; i < m_marks.size(); ++i) {
            if (m_tree->topLevelItem(i)->isDisabled())
                continue;
            const auto mark = m_marks[i].toObject();
            const double dx = qAbs(event->position().x() - xFor(mark["frame"].toInt()));
            const double dy = qAbs(event->position().y() - (14 + 18 * laneFor(mark)));
            if (dx < 9 && dy < 8 && dx < distance) {
                nearest = i;
                distance = dx;
            }
        }
        if (nearest >= 0) {
            auto item = m_tree->topLevelItem(nearest);
            m_tree->setCurrentItem(item);
            m_tree->scrollToItem(item);
            emit m_tree->itemClicked(item, 0);
        }
    }

private:
    int xFor(int frame) const { return 6 + qRound(double(frame) / m_frames * (width() - 12)); }
    static int laneFor(const QJsonObject &mark)
    {
        return mark["classification"] == "visual" ? 0 : mark["classification"] == "predicted" ? 1 : 2;
    }
    const int m_frames;
    const QJsonArray m_sections, m_marks;
    QTreeWidget *m_tree;
};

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
    auto outer = new QVBoxLayout(this);
    m_advanced = new QScrollArea(this);
    m_advanced->setWidgetResizable(true);
    m_advanced->setMaximumHeight(430);
    auto advancedBody = new QWidget(m_advanced);
    m_advanced->setWidget(advancedBody);
    auto layout = new QVBoxLayout(advancedBody);
    auto intro = new QLabel(
        tr("FrameRepair untersucht die gesamte Originaldatei. Exakte Wiederholungen "
           "und ähnliche Bilder werden getrennt bewertet. Regelmäßige und unregelmäßige "
           "Wiederholungen lassen sich im Frame-Inspektor kontrollieren. Ergebnisse werden "
           "separat gespeichert; das Projekt bleibt unverändert."),
        this);
    intro->setText(tr("Originaldatei: %1\n%2").arg(QDir::toNativeSeparators(source), intro->text()));
    intro->setTextFormat(Qt::PlainText);
    intro->setWordWrap(true);
    layout->addWidget(intro);
    m_status = new QPlainTextEdit(this);
    m_status->setReadOnly(true);
    m_status->setPlainText(
        tr("Bildfolge: Nicht untersucht. Bitte „Clip analysieren“ wählen.\nAusgabe mit "
           "Original-PTS: "
           "FFV1/Matroska mit PCM oder verlustfreies H.264/MP4 mit AAC-LC. Audio wird geprüft "
           "und unverändert übernommen; weitere Formate nur Diagnose."));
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
    m_maxPeriod = new QSpinBox(this);
    m_maxPeriod->setRange(2, 1000);
    m_maxPeriod->setValue(150);
    m_maxPeriod->setObjectName("cadenceMaxPeriod");
    auto cadenceOptions = new QFormLayout;
    cadenceOptions->addRow(tr("Maximale Kadenzperiode (Quellframes):"), m_maxPeriod);
    layout->addLayout(cadenceOptions);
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
    m_analyze = new QPushButton(tr("Clip analysieren"), this);
    m_preview = new QPushButton(tr("Testbereich berechnen"), this);
    m_repair = new QPushButton(tr("Regelmäßige Kadenz als CFR reparieren…"), this);
    m_inspect = new QPushButton(tr("Frame-Inspektor / VFR-Reparatur…"), this);
    m_inspect->setObjectName("frameInspectorButton");
    layout->addWidget(m_inspect);
    connect(m_inspect, &QPushButton::clicked, this, &FrameRepairWidget::openInspector);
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
    connect(m_analyze, &QPushButton::clicked, this, [this] { start(m_method->currentData().toBool() ? "adaptive-inspect" : "inspect"); });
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
    m_summary = new QLabel(this);
    m_summary->setObjectName("cleanupSummary");
    m_summary->setTextFormat(Qt::PlainText);
    m_summary->setWordWrap(true);
    auto methodRow = new QFormLayout;
    m_method = new QComboBox(this);
    m_method->setObjectName("frameRepairAnalysisMethod");
    m_method->addItem(tr("Adaptive Kadenzerkennung"), true);
    m_method->addItem(tr("Klassischer Bildvergleich"), false);
    methodRow->addRow(tr("Analyseverfahren:"), m_method);
    outer->addLayout(methodRow);
    outer->addWidget(m_summary);
    m_cadenceMarks = new QPushButton(tr("Kadenztreffer ansehen…"), this);
    m_cadenceMarks->setObjectName("cadenceMarksButton");
    outer->addWidget(m_cadenceMarks);
    connect(m_cadenceMarks, &QPushButton::clicked, this, &FrameRepairWidget::showCadenceMarks);
    connect(m_method, &QComboBox::currentIndexChanged, this, [this] {
        clearAnalysis();
        m_status->clear();
        updateControls();
    });
    connect(m_maxPeriod, &QSpinBox::valueChanged, this, [this] {
        if (m_analysis.value("method") == "adaptive") {
            clearAnalysis();
            updateControls();
        }
    });
    m_autoClean = new QPushButton(tr("Video automatisch bereinigen"), this);
    m_autoClean->setObjectName("cleanupAutomatic");
    m_autoClean->setDefault(true);
    auto simple = new QHBoxLayout;
    buttons->removeWidget(m_analyze);
    buttons->removeWidget(m_cancel);
    for (auto b : {m_analyze, m_autoClean, m_cancel})
        simple->addWidget(b);
    outer->addLayout(simple);
    layout->removeWidget(m_progress);
    outer->addWidget(m_progress);
    m_outcome = new QLabel(this);
    m_outcome->setObjectName("cleanupOutcome");
    m_outcome->setTextFormat(Qt::PlainText);
    m_outcome->setWordWrap(true);
    outer->addWidget(m_outcome);
    auto resultButtons = new QHBoxLayout;
    m_viewResult = new QPushButton(tr("Ergebnis ansehen"), this);
    m_viewResult->setObjectName("cleanupView");
    m_adopt = new QPushButton(tr("Ergebnis übernehmen"), this);
    m_adopt->setObjectName("cleanupAdopt");
    m_discard = new QPushButton(tr("Ergebnis verwerfen"), this);
    m_discard->setObjectName("cleanupDiscard");
    for (auto b : {m_viewResult, m_adopt, m_discard})
        resultButtons->addWidget(b);
    outer->addLayout(resultButtons);
    m_advancedButton = new QPushButton(tr("Erweiterte Einstellungen anzeigen"), this);
    m_advancedButton->setCheckable(true);
    m_advancedButton->setObjectName("cleanupAdvancedToggle");
    outer->addWidget(m_advancedButton);
    outer->addWidget(m_advanced);
    m_advanced->hide();
    outer->addStretch();
    m_check = new QPushButton(tr("Shotcut-Kompatibilität des Ergebnisses prüfen"), advancedBody);
    layout->addWidget(m_check);
    connect(m_advancedButton, &QPushButton::toggled, this, [this](bool on) {
        m_advanced->setVisible(on);
        m_advancedButton->setText(on ? tr("Erweiterte Einstellungen ausblenden")
                                     : tr("Erweiterte Einstellungen anzeigen"));
    });
    connect(m_autoClean, &QPushButton::clicked, this, &FrameRepairWidget::automaticCleanup);
    connect(m_check, &QPushButton::clicked, this, &FrameRepairWidget::startCompatibility);
    connect(m_viewResult, &QPushButton::clicked, this, &FrameRepairWidget::showResult);
    connect(m_adopt, &QPushButton::clicked, this, [this] {
        if (m_repairData["compatibility"].toObject()["timeline_allowed"].toBool()) {
            if (m_repairData["compatibility"].toObject()["requires_confirmation"].toBool()) {
                if (QMessageBox::warning(
                        this,
                        tr("Experimentelle Übernahme bestätigen"),
                        tr("Beim Springen zu einer Stelle unterscheidet sich der Toneinstieg in "
                           "Shotcut. Die vollständigen Dateisamples sind unverändert. Diese "
                           "Übernahme ist experimentell. Trotzdem ausdrücklich übernehmen?"),
                        QMessageBox::Yes | QMessageBox::No,
                        QMessageBox::No)
                    != QMessageBox::Yes)
                    return;
                m_repairData.insert("seek_audio_consent", true);
            }
            start("validate-result", m_repairData["output"].toString());
        }
    });
    connect(m_discard, &QPushButton::clicked, this, &FrameRepairWidget::discardResult);
    refreshSummary();
    updateControls();
}
FrameRepairWidget::~FrameRepairWidget()
{
    stopWorker();
}
void FrameRepairWidget::stopWorker()
{
    m_chainPending = false;
    m_cancelled = true;
    if (m_process.state() == QProcess::NotRunning)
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
    return m_chainPending || m_process.state() != QProcess::NotRunning;
}
void FrameRepairWidget::cancel()
{
    if (!busy())
        return;
    m_cancelled = true;
    m_chainPending = false;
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
    const bool running = busy(), adaptive = m_method->currentData().toBool();
    const bool experimental = m_experimental->isChecked() && !adaptive;
    m_method->setEnabled(!running);
    m_maxPeriod->setEnabled(!running && adaptive);
    m_cadenceMarks->setVisible(adaptive && !m_analysis.value("marks").toArray().isEmpty());
    m_cadenceMarks->setEnabled(!running && !m_analysis.value("marks").toArray().isEmpty());
    const double threshold = experimental ? m_threshold->value() : .001;
    const bool matching = qAbs(m_analysis.value("threshold").toDouble(.001) - threshold) < .0000001;
    const bool permitted = matching
                           && (m_analysis.value("eligible").toBool()
                               || (experimental && m_analysis.value("technical_eligible").toBool()));
    m_analyze->setEnabled(!running);
    m_autoClean->setEnabled(!running && !m_adopted && !recommendedCommand().isEmpty());
    if (m_resultFrame && m_resultViewer)
        m_resultFrame->setEnabled(!running);
    const bool result = !m_repairData.isEmpty();
    m_viewResult->setEnabled(!running && result);
    m_check->setEnabled(!running && result);
    m_adopt->setEnabled(!running && !m_adopted && result
                        && m_repairData["compatibility"].toObject()["timeline_allowed"].toBool());
    m_discard->setEnabled(!running && !m_adopted && result);
    m_preview->setEnabled(!running && permitted);
    m_repair->setEnabled(!running && permitted);
    m_cancel->setEnabled(running);
    m_inspect->setEnabled(!running && matching && m_analysis.contains("inspector"));
    if (m_inspector)
        m_inspector->setBusy(running);
    m_experimental->setEnabled(!running && !adaptive);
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
QString FrameRepairWidget::recommendedCommand() const
{
    if (m_analysis.isEmpty())
        return {};
    if (m_analysis.value("method") == "adaptive")
        return m_analysis.value("repair_pattern").isObject() ? QString("adaptive-repair") : QString();
    if (m_analysis.value("eligible").toBool())
        return "repair";
    if (m_analysis.value("timeline_eligible").toBool()
        && !m_analysis.value("suggested_drop").toArray().isEmpty())
        return "vfr-repair";
    return {};
}
void FrameRepairWidget::refreshSummary()
{
    QString text = tr("%1\n").arg(QFileInfo(m_source).fileName());
    if (m_analysis.isEmpty()) {
        m_summary->setText(text
                           + tr("Noch nicht untersucht. Analysieren Sie den Clip, um mögliche "
                                "Bildwiederholungen und eine passende Korrektur zu finden."));
        return;
    }
    if (m_analysis.value("method") == "adaptive") {
        QStringList descriptions;
        const auto sections = m_analysis.value("sections").toArray();
        for (const auto &value : sections) {
            const auto section = value.toObject();
            QStringList phases;
            for (const auto &phase : section["phases"].toArray())
                phases << QString::number(phase.toInt());
            descriptions << tr("Frames %1–%2 · Periode %3 · Phasen %4 · geschätzt %5 Bilder/s")
                                .arg(section["start"].toInt()).arg(section["end"].toInt())
                                .arg(section["period"].toInt()).arg(phases.join(", "),
                                     section.contains("estimated_original_fps")
                                         ? rateText(section["estimated_original_fps"].toString())
                                         : tr("unbekannt"));
        }
        const auto evidence = tr("%1 Quellframes · %2 visuell bestätigt · %3 durch Kadenz vorhergesagt\n"
                                 "%4 widersprüchlich · %5 unsicher · %6 s Analysezeit")
                                  .arg(m_analysis.value("frames").toInt()).arg(m_analysis.value("visual").toInt())
                                  .arg(m_analysis.value("predicted").toInt()).arg(m_analysis.value("conflicts").toInt())
                                  .arg(m_analysis.value("uncertain").toInt())
                                  .arg(m_analysis.value("analysis_seconds").toDouble(), 0, 'f', 2);
        const auto repair = recommendedCommand().isEmpty()
                                ? tr("Diagnose verfügbar. CFR-Reparatur erfordert eine durchgehende "
                                     "exakte Kadenz; vorhergesagte und ähnliche Bilder werden nicht entfernt.")
                                : tr("Durchgehende exakte Kadenz erkannt. Die CFR-Reparatur prüft "
                                     "Quellbilder, Zeitraster und Audio vor der Wiedergabefreigabe.");
        m_status->setPlainText(evidence + "\n" + descriptions.join("\n") + "\n" + repair);
        m_summary->setText(text + evidence + "\n"
                           + (descriptions.isEmpty() ? tr("Keine regelmäßige Kadenz erkannt.")
                             : descriptions.first()) + "\n"
                           + (descriptions.size() > 1
                                  ? tr("%1 Kadenzabschnitte. Alle Abschnitte unter „Erweiterte Einstellungen“.\n")
                                        .arg(descriptions.size())
                                  : QString()) + repair);
        return;
    }
    const auto video = m_analysis.value("video").toObject();
    text += tr("%1 × %2 · %3 · %4 Bilder/s\n\n")
                .arg(video["width"].toInt())
                .arg(video["height"].toInt())
                .arg(video["codec_name"] == "h264" ? QString("H.264")
                                                   : video["codec_name"].toString().toUpper(),
                     rateText(m_analysis.value("reported_rate").toString()));
    const auto command = recommendedCommand();
    if (command == "repair")
        text += tr("Regelmäßige Bildwiederholungen erkannt: %1 von %2 Bildern.\nEmpfehlung: "
                   "doppelte Bilder entfernen und mit %3 Bildern/s speichern. Laufzeit und Ton "
                   "werden geprüft.")
                    .arg(m_analysis.value("exact_duplicates").toInt())
                    .arg(m_analysis.value("frames").toInt())
                    .arg(rateText(m_analysis.value("pattern").toObject()["output_rate"].toString()));
    else if (command == "vfr-repair")
        text += tr("%1 kurze Bildwiederholungen zur Entfernung vorgeschlagen.\nEmpfehlung: "
                   "separate Datei mit unveränderten Bildzeitpunkten erzeugen. Das ist derzeit "
                   "experimentell: Die VFR-Wiedergabe in Shotcut ist noch nicht freigegeben; keine "
                   "Timeline-Übernahme.")
                    .arg(m_analysis.value("suggested_drop").toArray().size());
    else if (!m_analysis.value("timeline_eligible").toBool() && m_analysis.contains("timeline_eligible"))
        text += tr("Für diese Datei ist keine sichere automatische Bereinigung "
                   "freigegeben.\nEmpfehlung: erkannte Einschränkungen unter „Erweiterte "
                   "Einstellungen“ prüfen. Das ist kein Nachweis eines Videofehlers.");
    else if (m_analysis.value("exact_duplicates").toInt() || m_analysis.value("near_duplicates").toInt())
        text += tr("Wiederholte oder ähnliche Bilder gefunden; ihre Absicht ist nicht sicher "
                   "bestimmbar.\nKeine automatische Änderung empfohlen. Bei Bedarf unter "
                   "„Erweiterte Einstellungen“ kontrollieren.");
    else
        text += tr("Keine verdächtigen Bildwiederholungen erkannt.\nKeine Bereinigung empfohlen. "
                   "Andere mögliche Fehler wurden damit nicht ausgeschlossen.");
    m_summary->setText(text);
}
void FrameRepairWidget::automaticCleanup()
{
    const auto command = recommendedCommand();
    if (busy() || command.isEmpty())
        return;
    if (command == "vfr-repair" || qAbs(m_analysis.value("threshold").toDouble(.001) - .001) > .0000001) {
        if (QMessageBox::warning(
                this,
                tr("Experimentelle Bereinigung bestätigen"),
                command == "vfr-repair"
                    ? tr("Die Empfehlung ist nicht für eine sichere Timeline-Übernahme "
                         "freigegeben. Eine separate Datei wird erzeugt und geprüft. Die "
                         "VFR-Bildauswahl in Shotcut kann abweichen. Original und Timeline bleiben "
                         "unverändert. Diesen Versuch ausdrücklich starten?")
                    : tr("Die Empfehlung beruht auf manuell geänderten Erkennungsschwellen. Eine "
                         "separate Datei wird erzeugt und geprüft. Original und Timeline bleiben "
                         "unverändert. Diesen Versuch ausdrücklich starten?"),
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No)
            != QMessageBox::Yes)
            return;
    }
    const bool aac = command == "vfr-repair" && m_analysis.value("audio_mode") == "aac-copy-mp4";
    const auto directory = QDir(QStandardPaths::writableLocation(
                                    QStandardPaths::AppLocalDataLocation))
                               .filePath("nanotank-cleanup/results/"
                                         + QUuid::createUuid().toString(QUuid::WithoutBraces));
    if (!QDir().mkpath(directory)) {
        m_outcome->setText(tr("Ergebnisordner konnte nicht angelegt werden."));
        return;
    }
    start(command,
          QDir(directory).filePath(QFileInfo(m_source).completeBaseName()
                                   + (aac ? "-bereinigt.mp4" : "-bereinigt.mkv")),
          true);
}
void FrameRepairWidget::startCompatibility()
{
    if (busy() || m_repairData.isEmpty())
        return;
    const auto binary = QDir(qApp->applicationDirPath()).filePath("nanotank-cleanup-verify");
    if (!QFileInfo::exists(binary)) {
        m_outcome->setText(tr("Wiedergabeprüfung nicht verfügbar. Übernahme bleibt gesperrt."));
        return;
    }
    const auto video = m_analysis.value("video").toObject();
    QJsonArray audio;
    for (auto stream : m_analysis.value("streams").toArray())
        if (stream.toObject()["codec_type"] == "audio")
            audio.append(stream);
    const auto firstAudio = audio.isEmpty() ? QJsonObject() : audio[0].toObject();
    QJsonObject spec{{"source", m_source},
                     {"output", m_repairData["output"]},
                     {"source_sha256", m_analysis.value("source_sha256")},
                     {"output_sha256", m_repairData["output_sha256"]},
                     {"fps_num", MLT.profile().frame_rate_num()},
                     {"fps_den", MLT.profile().frame_rate_den()},
                     {"width", video["width"]},
                     {"height", video["height"]},
                     {"stream", m_stream},
                     {"audio_streams", audio.size()},
                     {"audio_rate", firstAudio["sample_rate"].toString().toInt()},
                     {"audio_channels", firstAudio["channels"].toInt()},
                     {"vfr", !m_repairData.contains("output_rate")},
                     {"experimental",
                      m_repairData["plan"].toObject()["experimental"].toBool()
                          || m_repairData["analysis"].toObject()["experimental"].toBool()}};
    QFile file(m_scripts.filePath("compatibility.json"));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    file.write(QJsonDocument(spec).toJson());
    file.close();
    m_repairData.remove("compatibility");
    m_command = "compatibility";
    m_error.clear();
    m_pending.clear();
    m_cancelled = false;
    m_autoRepair = false;
    m_process.setProcessEnvironment(QProcessEnvironment::systemEnvironment());
    m_process.start(binary, {file.fileName()});
    updateControls();
}
void FrameRepairWidget::showResult()
{
    if (busy() || m_repairData.isEmpty())
        return;
    if (!m_resultViewer) {
        m_resultViewer = new QDialog(this);
        m_resultViewer->setWindowTitle(tr("NanoTank Cleanup – Ergebnisvergleich"));
        m_resultViewer->resize(900, 420);
        auto layout = new QVBoxLayout(m_resultViewer);
        auto images = new QHBoxLayout;
        m_resultBefore = new QLabel(tr("Original"), m_resultViewer);
        m_resultAfter = new QLabel(tr("Bereinigte Datei"), m_resultViewer);
        for (auto label : {m_resultBefore, m_resultAfter}) {
            label->setMinimumSize(320, 200);
            label->setAlignment(Qt::AlignCenter);
            auto column = new QVBoxLayout;
            column->addWidget(
                new QLabel(label == m_resultBefore ? tr("Original") : tr("Bereinigte Datei"),
                           m_resultViewer));
            column->addWidget(label);
            images->addLayout(column);
        }
        layout->addLayout(images);
        m_resultTime = new QLabel(m_resultViewer);
        m_resultTime->setWordWrap(true);
        layout->addWidget(m_resultTime);
        auto nav = new QHBoxLayout;
        auto prev = new QPushButton(tr("◀ Einzelbild"), m_resultViewer),
             next = new QPushButton(tr("Einzelbild ▶"), m_resultViewer),
             display = new QPushButton(tr("Bild anzeigen"), m_resultViewer);
        m_resultFrame = new QSpinBox(m_resultViewer);
        m_resultFrame->setRange(0, m_analysis.value("frames").toInt() - 1);
        m_resultFrame->setPrefix(tr("Originalbild: "));
        const auto suggestions = m_analysis.value("suggested_drop").toArray();
        if (!suggestions.isEmpty())
            m_resultFrame->setValue(suggestions[0].toInt());
        for (auto b : {prev, next, display})
            nav->addWidget(b);
        nav->addWidget(m_resultFrame);
        layout->addLayout(nav);
        connect(m_resultFrame, &QSpinBox::valueChanged, m_resultViewer, [this] {
            m_resultBefore->clear();
            m_resultAfter->clear();
            m_resultTime->setText(
                tr("Neue Position gewählt. „Bild anzeigen“ berechnet den Vergleich."));
        });
        auto fetch = [this] {
            if (!busy())
                start("result-view", m_repairData["output"].toString());
        };
        connect(display, &QPushButton::clicked, m_resultViewer, fetch);
        connect(prev, &QPushButton::clicked, m_resultViewer, [this, fetch] {
            if (!busy()) {
                m_resultFrame->setValue(m_resultFrame->value() - 1);
                fetch();
            }
        });
        connect(next, &QPushButton::clicked, m_resultViewer, [this, fetch] {
            if (!busy()) {
                m_resultFrame->setValue(m_resultFrame->value() + 1);
                fetch();
            }
        });
        if (!m_repairData["compatibility"].toObject()["vfr"].toBool()
            && m_repairData["compatibility"].toObject()["images_equal"].toBool()) {
            auto play = new QPushButton(tr("Video im Shotcut-Player öffnen"), m_resultViewer);
            layout->addWidget(play);
            connect(play, &QPushButton::clicked, m_resultViewer, [this] {
                if (!busy()) {
                    m_resultViewer->hide();
                    m_window->open(m_repairData["output"].toString());
                }
            });
        }
        auto close = new QPushButton(tr("Schließen"), m_resultViewer);
        layout->addWidget(close);
        connect(close, &QPushButton::clicked, m_resultViewer, &QDialog::hide);
    }
    m_resultViewer->show();
    m_resultViewer->raise();
    start("result-view", m_repairData["output"].toString());
}
void FrameRepairWidget::discardResult()
{
    if (busy() || m_adopted)
        return;
    auto saved = m_repairData;
    saved.insert("disposition", "discarded");
    m_analysis.insert("last_output", saved);
    emit diagnosisReady(m_analysis);
    m_repairData = {};
    delete m_resultViewer;
    m_resultViewer = nullptr;
    m_outcome->setText(tr("Ergebnis verworfen. Original und Timeline bleiben unverändert. Die "
                          "separate Prüfdatei bleibt zur Nachvollziehbarkeit gespeichert."));
    updateControls();
}
void FrameRepairWidget::adopted()
{
    m_adopted = true;
    m_repairData.insert("disposition", "adopted");
    m_analysis.insert("last_output", m_repairData);
    emit diagnosisReady(m_analysis);
    m_outcome->setText(tr("Ergebnis in den ausgewählten Clip übernommen. Rückgängig/Wiederholen "
                          "ist über Shotcut möglich. Das Original bleibt erhalten."));
    updateControls();
}
void FrameRepairWidget::clearAnalysis()
{
    delete m_cadenceViewer;
    m_cadenceViewer = nullptr;
    delete m_inspector;
    m_inspector = nullptr;
    delete m_resultViewer;
    m_resultViewer = nullptr;
    m_analysis = {};
    m_previewData = {};
    m_repairData = {};
    m_outcome->clear();
    m_adopted = false;
    refreshSummary();
}

void FrameRepairWidget::showCadenceMarks()
{
    if (!m_cadenceViewer) {
        m_cadenceViewer = new QDialog(this);
        m_cadenceViewer->setWindowTitle(tr("Kadenztreffer · Originalframes"));
        m_cadenceViewer->resize(730, 480);
        auto layout = new QVBoxLayout(m_cadenceViewer);
        auto hint = new QLabel(tr("Klicken Sie auf einen Treffer, um zur Stelle im gewählten "
                                  "Timeline-Clip zu springen. Grau markierte Zeitpunkte fehlen."), m_cadenceViewer);
        hint->setWordWrap(true);
        layout->addWidget(hint);
        auto tree = new QTreeWidget(m_cadenceViewer);
        tree->setObjectName("adaptiveCadenceMarks");
        tree->setUniformRowHeights(true);
        tree->setRootIsDecorated(false);
        tree->setHeaderLabels({tr("Quellframe"), tr("Quellzeit"), tr("Befund"), tr("Abschnitt")});
        layout->addWidget(new CadenceOverview(m_analysis, tree, m_cadenceViewer));
        layout->addWidget(tree);
        const auto origin = m_analysis.value("origin");
        for (const auto &value : m_analysis.value("marks").toArray()) {
            const auto mark = value.toObject();
            const auto kind = mark["classification"].toString();
            const auto pts = mark["timestamp"];
            const auto time = pts.isDouble() && origin.isDouble();
            const auto label = kind == "visual" ? tr("Visuell bestätigt")
                               : kind == "predicted" ? tr("Durch Kadenz vorhergesagt")
                               : kind == "conflict" ? tr("Widerspruch") : tr("Unsicher");
            const auto display = QString("%1 %2").arg(kind == "visual" ? "●"
                                                       : kind == "predicted" ? "◇" : "△", label);
            auto item = new QTreeWidgetItem(tree, {QString::number(mark["frame"].toInt()),
                                                  time ? QString::number(pts.toDouble(), 'f', 3) + " s" : tr("Unbekannt"),
                                                  display,
                                                  mark["section"].isDouble()
                                                      ? QString::number(mark["section"].toInt()) : QString()});
            item->setToolTip(2, mark["reason"].toString());
            if (time)
                item->setData(0, Qt::UserRole, pts.toDouble() - origin.toDouble());
            else
                item->setDisabled(true);
        }
        tree->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
        connect(tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item) {
            const auto time = item->data(0, Qt::UserRole);
            if (time.isValid())
                emit seekOriginal(time.toDouble());
        });
    }
    m_cadenceViewer->show();
    m_cadenceViewer->raise();
}

void FrameRepairWidget::openInspector()
{
    if (!m_analysis.contains("inspector") || busy())
        return;
    if (!m_inspector) {
        m_inspector = new FrameInspectorDialog(m_analysis, this);
        m_inspector->setExperimental(m_experimental->isChecked());
        connect(m_experimental,
                &QCheckBox::toggled,
                m_inspector,
                &FrameInspectorDialog::setExperimental);
        connect(m_inspector,
                &FrameInspectorDialog::requested,
                this,
                &FrameRepairWidget::requestTimeline);
        connect(m_inspector,
                &FrameInspectorDialog::experimentalChanged,
                m_experimental,
                &QCheckBox::setChecked);
    }
    m_inspector->show();
    m_inspector->raise();
    m_inspector->activateWindow();
}
void FrameRepairWidget::requestTimeline(const QString &command)
{
    if (command == "cancel") {
        cancel();
        return;
    }
    if (!m_inspector || busy())
        return;
    const double threshold = m_experimental->isChecked() ? m_threshold->value() : .001;
    if (qAbs(m_analysis.value("threshold").toDouble(.001) - threshold) > .0000001) {
        m_status->appendPlainText(
            tr("Schwelle geändert. Vor der Verarbeitung erneut analysieren."));
        return;
    }
    if (command == "vfr-repair") {
        if (!confirmExperimental())
            return;
        const bool aac = m_analysis.value("audio_mode") == "aac-copy-mp4";
        const auto path
            = QFileDialog::getSaveFileName(m_inspector,
                                           tr("Neue VFR-Reparatur speichern"),
                                           QFileInfo(m_source).completeBaseName()
                                               + (aac ? "-vfr-bereinigt.mp4" : "-vfr-bereinigt.mkv"),
                                           aac ? tr("Verlustfreies H.264 mit AAC (*.mp4)")
                                               : tr("Verlustfreies FFV1 mit PCM (*.mkv)"));
        if (!path.isEmpty())
            start(command, path);
    } else {
        if (command == "vfr-preview" && !confirmExperimental())
            return;
        start(command);
    }
}
void FrameRepairWidget::start(const QString &command, const QString &output, bool automatic)
{
    if (busy())
        return;
    const QDir bin(qApp->applicationDirPath());
    const auto bundledPython = bin.absoluteFilePath("../frame-repair-python/bin/python3");
    const auto python = QFileInfo(bundledPython).isExecutable()
                            ? bundledPython
                            : QStandardPaths::findExecutable("python3");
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
    const auto companion = m_scripts.filePath("framerepair_vfr.py");
    if (!QFileInfo::exists(companion)
        && !QFile::copy(":/nanotank-cleanup/framerepair_vfr.py", companion)) {
        m_status->setPlainText(tr("Phase-2B-Skript fehlt im Paket."));
        return;
    }
    const bool adaptive = command.startsWith("adaptive-");
    if (adaptive) {
        for (const auto &name : {"adaptive_framerepair.py", "analyze.py", "cadence.py", "review.py"}) {
            const auto dest = m_scripts.filePath(name);
            if (!QFileInfo::exists(dest) && !QFile::copy(":/nanotank-cleanup/" + QString(name), dest)) {
                m_outcome->setText(tr("Adaptives Analyseskript fehlt im Paket."));
                return;
            }
        }
    }
    m_command = command;
    m_autoRepair = automatic;
    m_output = output;
    m_cancelled = false;
    m_error.clear();
    m_pending.clear();
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    if (command == "repair" || command == "vfr-repair" || command == "adaptive-repair") {
        if (!m_repairData.isEmpty()) {
            auto previous = m_repairData;
            previous.insert("disposition", "superseded");
            m_analysis.insert("last_output", previous);
            emit diagnosisReady(m_analysis);
        }
        m_repairData = {};
        m_adopted = false;
        delete m_resultViewer;
        m_resultViewer = nullptr;
        m_outcome->setText(tr("Bereinigung läuft. Noch kein neues geprüftes Ergebnis verfügbar."));
    }
    const bool inspecting = command == "analyze" || command.endsWith("inspect");
    if (inspecting)
        clearAnalysis();
    QStringList args = {script,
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
                        QString::number(automatic ? m_analysis.value("threshold").toDouble(.001)
                                        : m_experimental->isChecked() ? m_threshold->value()
                                                                      : .001,
                                        'g',
                                        12)};
    if (adaptive)
        args << "--adaptive-cache" << m_scripts.filePath("cadence-metrics.json") << "--max-period"
             << QString::number(m_maxPeriod->value());
    if (!output.isEmpty())
        args << "--output" << output;
    if (!inspecting
        && !m_analysis.value("source_sha256").toString().isEmpty())
        args << "--expected-source-sha256" << m_analysis.value("source_sha256").toString();
    if (!automatic && !adaptive && !inspecting && m_experimental->isChecked())
        args << "--experimental"
             << "--period" << QString::number(m_pattern->currentData().toInt()) << "--phase"
             << QString::number(m_phase->value());
    if (automatic && command == "vfr-repair") {
        QFile plan(m_scripts.filePath("automatic-plan.json"));
        if (!plan.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            m_outcome->setText(tr("Bereinigung konnte nicht vorbereitet werden."));
            return;
        }
        plan.write(QJsonDocument(QJsonObject{{"source_sha256", m_analysis.value("source_sha256")},
                                             {"accept_suggestion", true}})
                       .toJson());
        plan.close();
        args << "--plan" << plan.fileName();
    }
    if (!automatic && m_inspector
        && (command.startsWith("vfr-") || command == "frame-view" || command == "timeline-plan")) {
        QFile plan(m_scripts.filePath("plan.json"));
        if (!plan.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            m_status->appendPlainText(tr("Entscheidungsentwurf kann nicht gespeichert werden."));
            return;
        }
        plan.write(QJsonDocument(m_inspector->plan()).toJson());
        plan.close();
        args << "--plan" << plan.fileName() << "--frame"
             << QString::number(m_inspector->currentFrame());
    }
    args << "--start" << QString::number(m_start->value(), 'f', 3) << "--duration"
         << QString::number(m_duration->value(), 'f', 3) << "--height"
         << QString::number(m_resolution->currentData().toInt());
    if (command == "result-view" && m_resultFrame)
        args << "--frame" << QString::number(m_resultFrame->value());
    auto env = QProcessEnvironment::systemEnvironment();
    for (auto key : {"LD_LIBRARY_PATH",
                     "LD_PRELOAD",
                     "PYTHONHOME",
                     "PYTHONPATH",
                     "QT_PLUGIN_PATH",
                     "QML2_IMPORT_PATH"})
        env.remove(key);
    env.insert("PYTHONNOUSERSITE", "1");
    env.insert("PYTHONDONTWRITEBYTECODE", "1");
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
        if (event.contains("progress")) {
            const int progress = event["progress"].toInt();
            m_progress->setRange(0, progress < 0 ? 0 : 100);
            if (progress >= 0)
                m_progress->setValue(progress);
        }
        if (event.contains("status"))
            m_status->appendPlainText(event["status"].toString());
        if (event.contains("error"))
            m_error = event["error"].toString();
        if (!event.contains("result") || m_cancelled)
            continue;
        const auto result = event["result"].toObject();
        if (m_command == "adaptive-inspect") {
            m_analysis = result;
            emit diagnosisReady(result);
            refreshSummary();
        } else if (m_command == "analyze" || m_command == "inspect") {
            m_analysis = result;
            emit diagnosisReady(result);
            refreshSummary();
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
                         (m_command == "inspect" && result["timeline_eligible"].toBool())
                             ? tr("Im Frame-Inspektor Vorschläge und Zeitbereiche kontrollieren; "
                                  "VFR-Ausgabe erhält Original-PTS.")
                         : result["eligible"].toBool()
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
            for (const auto problem : (m_command == "inspect" ? result["timeline_blockers"].toArray()
                                                              : result["problems"].toArray()))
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
            if (m_command == "inspect") {
                m_status->appendPlainText(
                    tr("Frame-Inspektor: %1 auffällige Abschnitte, %2 vorgeschlagene Entfernungen. "
                       "Pixelidentität ist messbar; Absicht bleibt unklar. VFR erhält Original-PTS "
                       "und Haltezeiten.")
                        .arg(result["sections"].toArray().size())
                        .arg(result["suggested_drop"].toArray().size()));
                for (const auto value : result["timeline_blockers"].toArray())
                    m_status->appendPlainText(
                        tr("VFR derzeit nicht unterstützt: %1").arg(value.toString()));
            }
        } else if (m_command == "validate-result") {
            if (result["output_sha256"] != m_repairData["output_sha256"]
                || result["source_sha256"] != m_analysis.value("source_sha256")) {
                m_repairData.remove("compatibility");
                m_outcome->setText(tr("Datei seit der Prüfung verändert. Keine Übernahme."));
            } else {
                m_repairData.insert("validated_files", result);
                emit adoptRequested(m_repairData);
            }
        } else if (m_command == "compatibility") {
            m_repairData.insert("compatibility", result);
            QFile report(m_repairData["output"].toString() + ".compatibility-"
                         + QUuid::createUuid().toString(QUuid::WithoutBraces) + ".json");
            if (report.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
                report.write(QJsonDocument(result).toJson());
                report.close();
                m_repairData.insert("compatibility_report", report.fileName());
            }
            m_analysis.insert("last_output", m_repairData);
            emit diagnosisReady(m_analysis);
            if (result["timeline_allowed"].toBool() && result["requires_confirmation"].toBool())
                m_outcome->setText(tr("Datei und fortlaufende Wiedergabe geprüft. Beim Springen zu "
                                      "einer Stelle unterscheidet sich der Toneinstieg. Übernahme "
                                      "deshalb nur experimentell mit ausdrücklicher Bestätigung."));
            else if (result["timeline_allowed"].toBool())
                m_outcome->setText(
                    tr("Ergebnis bereit. Datei und Shotcut-Wiedergabe im aktuellen Projektraster "
                       "geprüft. Sie können das Ergebnis ansehen, übernehmen oder verwerfen."));
            else if (result["audio_streams"].toInt() > 1 && result["images_equal"].toBool()
                     && !result["vfr"].toBool())
                m_outcome->setText(
                    tr("Datei geprüft. Mehrere Audiostreams: Auswahl und Wiedergabe nicht "
                       "vollständig untersucht. Timeline-Übernahme bleibt gesperrt."));
            else
                m_outcome->setText(
                    tr("Separate Datei geprüft. Die Timeline-Übernahme ist gesperrt: %1. Nutzen "
                       "Sie den direkten Ergebnisvergleich.")
                        .arg(result["vfr"].toBool()
                                 ? tr("VFR-Wiedergabe in Shotcut noch nicht freigegeben")
                                 : tr("Bild-/Tonauswahl oder Projektlänge stimmt nicht vollständig "
                                      "überein")));
            m_status->appendPlainText(QString::fromUtf8(QJsonDocument(result).toJson()));
        } else if (m_command == "result-view") {
            m_analysis.insert("last_result_view", result);
            emit diagnosisReady(m_analysis);
            if (m_resultViewer && result["output_sha256"] == m_repairData["output_sha256"]
                && result["index"].toInt() == m_resultFrame->value()) {
                m_resultBefore->setPixmap(
                    QPixmap(result["original"].toString())
                        .scaled(420, 240, Qt::KeepAspectRatio, Qt::SmoothTransformation));
                m_resultAfter->setPixmap(
                    QPixmap(result["proposed"].toString())
                        .scaled(420, 240, Qt::KeepAspectRatio, Qt::SmoothTransformation));
                m_resultTime->setText(tr("Original und tatsächliches Ergebnis bei %1 s. "
                                         "Originalbild %2 / Ausgabebild %3.")
                                          .arg(result["pts"].toString())
                                          .arg(result["index"].toInt())
                                          .arg(result["output_frame"].toInt()));
            }
        } else if (m_command == "frame-view") {
            if (m_inspector)
                m_inspector->showFrame(result);
        } else if (m_command == "timeline-plan") {
            if (m_inspector)
                m_inspector->showPlan(result);
            m_analysis.insert("last_plan", result);
            emit diagnosisReady(m_analysis);
        } else if (m_command == "preview" || m_command == "vfr-preview") {
            m_previewData = result;
            m_analysis.insert("last_preview", result);
            emit diagnosisReady(m_analysis);
            QPixmap before(result["before"].toString()), after(result["after"].toString());
            m_before->setPixmap(before.scaledToWidth(420, Qt::SmoothTransformation));
            m_after->setPixmap(after.scaledToWidth(420, Qt::SmoothTransformation));
            m_status->appendPlainText(
                tr("Vergleich vorbereitet: Start %1 s, Länge %2 s. Vorschau ohne Audio; "
                   "Bildfolgeanalyse bleibt in Originalauflösung.")
                    .arg(result["start"].toString(), result["duration"].toString()));
            if (m_command == "vfr-preview")
                m_status->appendPlainText(result["explanation"].toString());
        } else {
            m_repairData = result;
            m_adopted = false;
            delete m_resultViewer;
            m_resultViewer = nullptr;
            m_outcome->setText(tr("Separate Datei erfolgreich geprüft. Shotcut-Kompatibilität: "
                                  "Nicht untersucht. Das Original bleibt unverändert."));
            m_analysis.insert("last_output", result);
            emit diagnosisReady(m_analysis);
            if (m_command == "vfr-repair")
                m_status->appendPlainText(
                    tr("Original-PTS geprüft. Maximale PTS-Abweichung: %1 s. AAC-/PCM-Samples und "
                       "Audiopakete geprüft; keine künstlichen Ausgabeduplikate. VFR kann beim "
                       "späteren CFR-Projektexport wieder Wiederholungen erhalten.")
                        .arg(result["max_pts_error"].toString()));
            else
                m_status->appendPlainText(
                    tr("Maximale lokale Bildzeitverschiebung: %1 s; keine aufsummierte Laufzeit- "
                       "oder "
                       "Tonverschiebung.")
                        .arg(result["max_frame_time_shift_s"].toDouble(), 0, 'f', 6));
            if (m_command == "vfr-repair")
                m_status->appendPlainText(result["playback_limit"].toString());
            if (m_command != "vfr-repair")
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
    if (m_progress->maximum() == 0)
        m_progress->setRange(0, 100);
    if (m_cancelled)
        m_status->appendPlainText(tr("Abgebrochen. Keine ungeprüfte Ausgabedatei übernommen."));
    else if (code || status != QProcess::NormalExit)
        m_status->appendPlainText(
            tr("Fehler: %1").arg(m_error.isEmpty() ? m_process.errorString() : m_error));
    if (m_cancelled || code || status != QProcess::NormalExit) {
        m_outcome->setText(
            m_cancelled ? tr("Abgebrochen. Das Original und die Timeline bleiben unverändert.")
                        : tr("Vorgang fehlgeschlagen. Das Original bleibt unverändert. "
                             "Einzelheiten unter „Erweiterte Einstellungen“."));
        m_autoRepair = false;
        if (m_command == "validate-result" || m_command == "compatibility")
            m_repairData.remove("compatibility");
    } else if (m_autoRepair && (m_command == "repair" || m_command == "vfr-repair" || m_command == "adaptive-repair")
               && !m_repairData.isEmpty()) {
        m_chainPending = true;
        m_outcome->setText(tr("Datei geprüft. Shotcut-Wiedergabe wird geprüft…"));
        QTimer::singleShot(0, this, [this] {
            m_chainPending = false;
            if (!m_cancelled)
                startCompatibility();
        });
    }
    updateControls();
}
} // namespace Extensions
