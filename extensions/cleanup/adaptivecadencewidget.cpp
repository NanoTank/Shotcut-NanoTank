// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include "adaptivecadencewidget.h"

#include <QAbstractTableModel>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLocale>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSaveFile>
#include <QSpinBox>
#include <QTableView>
#include <QTemporaryDir>
#include <QTimer>
#include <QVBoxLayout>

#ifdef Q_OS_UNIX
#include <signal.h>
#include <unistd.h>
#endif

namespace Extensions {
namespace {
QString valueText(const QJsonValue &value)
{
    return value.isString() ? value.toString() : QStringLiteral("—");
}

QString decimal(double number, int precision = 2)
{
    return QLocale().toString(number, 'f', precision);
}

QString rateText(const QJsonValue &value)
{
    const auto parts = value.toString().split('/');
    bool valid = false;
    const auto numerator = parts.value(0).toDouble(&valid);
    const auto denominator = parts.size() == 2 ? parts[1].toDouble() : 1.;
    if (!valid || denominator <= 0.)
        return QStringLiteral("—");
    return denominator == 1. ? QString::number(numerator) : decimal(numerator / denominator, 3);
}

QStringList arrayText(const QJsonArray &values)
{
    QStringList result;
    for (const auto &value : values)
        result.append(value.toVariant().toString());
    return result;
}

QLabel *plainLabel(QWidget *parent, const char *name)
{
    auto label = new QLabel(parent);
    label->setObjectName(QLatin1String(name));
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}
} // namespace

class CadencePlanModel : public QAbstractTableModel
{
public:
    using QAbstractTableModel::QAbstractTableModel;
    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : m_rows.size(); }
    int columnCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : 4; }
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (role != Qt::DisplayRole || orientation != Qt::Horizontal)
            return {};
        return QStringList{translate("Frame (ab 0)"), translate("Original-PTS (s)"),
                           translate("Dauer (s)"), translate("Begründung")}.value(section);
    }
    QVariant data(const QModelIndex &index, int role) const override
    {
        if (!index.isValid() || (role != Qt::DisplayRole && role != Qt::ToolTipRole))
            return {};
        const auto row = m_rows.at(index.row()).toObject();
        if (index.column() == 0)
            return row["index"].toInt();
        if (index.column() == 1)
            return row["pts"].toString();
        if (index.column() == 2)
            return row["duration"].toString();
        const auto reason = row["reason"].toString() == "native_match_with_motion_on_both_sides"
                                ? translate("Identisches Bild zwischen unterschiedlichen Bewegungsbildern")
                                : translate("Strukturell ähnliches Bild mit passendem Bewegungskontext");
        return translate("%1. Kadenz unabhängig bestätigt. Referenzframes %2 und %3.")
            .arg(reason).arg(row["left"].toInt()).arg(row["right"].toInt());
    }
    void setRows(const QJsonArray &rows)
    {
        beginResetModel();
        m_rows = rows;
        endResetModel();
    }

private:
    static QString translate(const char *text) { return QCoreApplication::translate("CadencePlan", text); }
    QJsonArray m_rows;
};

AdaptiveCadenceWidget::AdaptiveCadenceWidget(const QString &source, int stream, QWidget *parent)
    : QWidget(parent)
    , m_source(source)
    , m_stream(stream)
{
    setObjectName("adaptiveCadencePanel");
    const QDir application(QCoreApplication::applicationDirPath());
    m_tools = application.absolutePath();
    m_python = application.absoluteFilePath("../share/shotcut/cadence-python/bin/python3");
    m_worker = application.absoluteFilePath("../share/shotcut/cadence/adaptive-cadence-phase3/gui_worker.py");
#ifdef Q_OS_UNIX
    m_process.setChildProcessModifier([] { ::setsid(); });
#endif
    connect(&m_process, &QProcess::started, this, [this] {
        m_processId = m_process.processId();
        if (m_cancelled)
            interrupt();
    });
    connect(&m_process, &QProcess::readyReadStandardOutput, this, &AdaptiveCadenceWidget::read);
    connect(&m_process, &QProcess::readyReadStandardError, this, [this] { m_process.readAllStandardError(); });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish(false);
    });
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        finish(code == 0 && status == QProcess::NormalExit);
    });
    m_clock = new QTimer(this);
    m_clock->setInterval(200);
    connect(m_clock, &QTimer::timeout, this, &AdaptiveCadenceWidget::showProgress);

    auto layout = new QVBoxLayout(this);
    auto sourceLabel = plainLabel(this, "cadenceSource");
    sourceLabel->setText(tr("Originaldatei %1 · Videostream %2").arg(QFileInfo(source).fileName()).arg(stream));
    layout->addWidget(sourceLabel);
    auto button = [this](const QString &text, const char *name) {
        auto item = new QPushButton(text, this);
        item->setObjectName(QLatin1String(name));
        return item;
    };
    auto form = new QHBoxLayout;
    m_mode = new QComboBox(this);
    m_mode->setObjectName("cadenceMode");
    m_mode->setAccessibleName(tr("Kadenzvorgabe"));
    m_mode->addItem(tr("Automatisch"), 0);
    m_mode->addItem(tr("Jedes zweite Bild"), 2);
    m_mode->addItem(tr("Jedes dritte Bild"), 3);
    m_mode->addItem(tr("Jedes fünfte Bild"), 5);
    m_mode->addItem(tr("Jedes sechste Bild"), 6);
    m_mode->addItem(tr("Benutzerdefinierte Periode"), -1);
    m_mode->addItem(tr("Alternierende Abstände"), -2);
    form->addWidget(m_mode);
    auto spin = [this, form](int initial, const QString &label, const char *name) {
        auto box = new QSpinBox(this);
        box->setObjectName(QLatin1String(name));
        box->setAccessibleName(label);
        box->setPrefix(label + ' ');
        box->setRange(2, 30);
        box->setValue(initial);
        form->addWidget(box);
        return box;
    };
    m_period = spin(4, tr("Periode"), "cadencePeriod");
    m_firstGap = spin(5, tr("Abstand 1"), "cadenceFirstGap");
    m_secondGap = spin(6, tr("Abstand 2"), "cadenceSecondGap");
    m_analyze = button(tr("Schnellanalyse starten"), "cadenceAnalyze");
    m_cancel = button(tr("Abbrechen"), "cadenceCancel");
    form->addWidget(m_analyze);
    form->addWidget(m_cancel);
    form->addStretch();
    layout->addLayout(form);
    connect(m_mode, &QComboBox::currentIndexChanged, this, &AdaptiveCadenceWidget::refresh);
    connect(m_analyze, &QPushButton::clicked, this, [this] { start("quick"); });
    connect(m_cancel, &QPushButton::clicked, this, &AdaptiveCadenceWidget::cancel);

    m_progress = new QProgressBar(this);
    m_progress->setRange(0, 0);
    m_progress->setAccessibleName(tr("Analyse läuft"));
    m_progress->setTextVisible(false);
    m_progress->setMaximumHeight(8);
    layout->addWidget(m_progress);
    m_progressText = plainLabel(this, "cadenceProgress");
    layout->addWidget(m_progressText);
    m_quickText = plainLabel(this, "cadenceDiagnosis");
    m_quickText->setText(tr("Die Schnellanalyse untersucht kurze Ausschnitte der Originaldatei."));
    layout->addWidget(m_quickText);

    auto stages = new QHBoxLayout;
    m_details = button(tr("Hypothese und Stichproben ansehen…"), "cadenceDetails");
    m_verify = button(tr("Vollständig verifizieren"), "cadenceVerify");
    m_makePlan = button(tr("Reparaturplan erstellen"), "cadenceMakePlan");
    for (auto item : {m_details, m_verify, m_makePlan})
        stages->addWidget(item);
    stages->addStretch();
    layout->addLayout(stages);
    connect(m_details, &QPushButton::clicked, this, &AdaptiveCadenceWidget::showDetails);
    connect(m_verify, &QPushButton::clicked, this, [this] { start("verify"); });
    connect(m_makePlan, &QPushButton::clicked, this, [this] { start("plan"); });
    m_verifiedText = plainLabel(this, "cadenceVerification");
    layout->addWidget(m_verifiedText);
    m_planText = plainLabel(this, "cadencePlanSummary");
    layout->addWidget(m_planText);
    m_rows = new QTableView(this);
    m_rows->setObjectName("cadencePlan");
    m_rows->setAccessibleName(tr("Für spätere Reparatur vorgeschlagene Frames"));
    m_rowsModel = new CadencePlanModel(m_rows);
    m_rows->setModel(m_rowsModel);
    m_rows->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_rows->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_rows->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_rows->verticalHeader()->hide();
    m_rows->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_rows->horizontalHeader()->setStretchLastSection(true);
    m_rows->setColumnWidth(0, 105);
    m_rows->setColumnWidth(1, 150);
    layout->addWidget(m_rows, 1);
    connect(m_rows->selectionModel(), &QItemSelectionModel::selectionChanged, this, &AdaptiveCadenceWidget::refresh);
    auto approvals = new QHBoxLayout;
    m_selectAll = button(tr("Alle Vorschläge auswählen"), "cadenceSelectAll");
    m_approve = button(tr("Ausgewählte Frames freigeben"), "cadenceApprove");
    m_save = button(tr("Plan und Freigabe speichern…"), "cadenceSave");
    for (auto item : {m_selectAll, m_approve, m_save})
        approvals->addWidget(item);
    approvals->addStretch();
    layout->addLayout(approvals);
    connect(m_selectAll, &QPushButton::clicked, m_rows, &QTableView::selectAll);
    connect(m_approve, &QPushButton::clicked, this, [this] { start("approve"); });
    connect(m_save, &QPushButton::clicked, this, &AdaptiveCadenceWidget::saveApproval);
    m_status = plainLabel(this, "cadenceStatus");
    m_status->setText(tr("Diese Version erstellt und speichert Freigaben. Die Reparaturausführung ist noch nicht verfügbar."));
    layout->addWidget(m_status);
    refresh();
}

AdaptiveCadenceWidget::~AdaptiveCadenceWidget()
{
    if (busy()) {
        disconnect(&m_process, nullptr, this, nullptr);
        interrupt();
        if (!m_process.waitForFinished(1500)) {
#ifdef Q_OS_UNIX
            if (m_processId > 0)
                ::kill(-m_processId, SIGKILL);
#endif
            m_process.kill();
            m_process.waitForFinished(1000);
        }
    }
}

bool AdaptiveCadenceWidget::busy() const
{
    return !m_stage.isEmpty();
}

void AdaptiveCadenceWidget::refresh()
{
    const bool running = busy();
    const bool planned = !m_plan.isEmpty();
    m_period->setVisible(m_mode->currentData().toInt() == -1);
    m_firstGap->setVisible(m_mode->currentData().toInt() == -2);
    m_secondGap->setVisible(m_firstGap->isVisibleTo(this));
    m_mode->setEnabled(!running);
    for (auto spin : {m_period, m_firstGap, m_secondGap})
        spin->setEnabled(!running);
    m_analyze->setEnabled(!running);
    m_cancel->setEnabled(running && !m_cancelled);
    m_details->setEnabled(!running && !m_quick.isEmpty());
    m_verify->setEnabled(!running && !m_quick.isEmpty());
    m_makePlan->setEnabled(!running && !m_verification.isEmpty());
    m_rows->setVisible(planned);
    m_rows->setEnabled(!running && planned);
    m_selectAll->setEnabled(!running && m_rowsModel->rowCount() > 0);
    m_approve->setEnabled(!running && planned && m_rows->selectionModel()->hasSelection());
    m_save->setEnabled(!running && !m_approval.isEmpty());
    m_progress->setVisible(running);
}

void AdaptiveCadenceWidget::start(const QString &stage)
{
    if (busy())
        return;
    if (!QFileInfo(m_python).isExecutable() || !QFileInfo(m_worker).isFile()) {
        m_status->setText(tr("Die Laufzeit für die Kadenzanalyse fehlt in diesem Shotcut-Paket."));
        return;
    }
    QStringList options;
    if (stage == "quick") {
        const auto mode = m_mode->currentData().toInt();
        if (mode == -2 && m_firstGap->value() == m_secondGap->value()) {
            m_status->setText(tr("Für alternierende Abstände zwei unterschiedliche Werte eingeben."));
            return;
        }
        if (mode != 0) {
            const auto gaps = mode == -2 ? QString("%1,%2").arg(m_firstGap->value()).arg(m_secondGap->value())
                                        : QString::number(mode == -1 ? m_period->value() : mode);
            options << "--gaps" << gaps;
        }
        m_session = std::make_unique<QTemporaryDir>(QDir::temp().filePath("shotcut-cadence-XXXXXX"));
        m_quick = {};
        m_quickText->clear();
        emit diagnosisReady({});
    }
    if (!m_session || !m_session->isValid()) {
        m_status->setText(tr("Der private Arbeitsordner konnte nicht erstellt werden."));
        refresh();
        return;
    }
    if (stage == "quick" || stage == "verify") {
        m_verification = {};
        m_verifiedText->clear();
        QFile::remove(m_session->filePath("verification.json"));
    }
    if (stage == "plan")
        options << "--seal" << m_verification["seal"].toString();
    if (stage != "approve") {
        m_plan = {};
        m_rowsModel->setRows({});
        m_planText->clear();
        QFile::remove(m_session->filePath("plan.json"));
    } else {
        QJsonArray selected;
        for (const auto &row : m_rows->selectionModel()->selectedRows(0))
            selected.append(row.data().toInt());
        if (selected.isEmpty())
            return;
        QSaveFile selection(m_session->filePath("selection.json"));
        if (!selection.open(QIODevice::WriteOnly)
            || selection.write(QJsonDocument(selected).toJson(QJsonDocument::Compact)) < 0
            || !selection.commit()) {
            m_status->setText(tr("Die Frameauswahl konnte nicht gespeichert werden."));
            return;
        }
        options << "--seal" << m_plan["seal"].toString();
    }
    QFile::remove(m_session->filePath("approval.json"));
    m_approval = {};
    m_stage = stage;
    m_event = {};
    m_result = {};
    m_pending.clear();
    m_error.clear();
    m_cancelled = false;
    ++m_job;
    m_status->clear();
    m_elapsed.start();
    m_clock->start();
    showProgress();
    refresh();
    m_process.start(m_python, QStringList{"-IBu", m_worker, stage,
        "--source", m_source, "--session", m_session->path(), "--tools", m_tools,
        "--stream", QString::number(m_stream)} + options);
}

void AdaptiveCadenceWidget::interrupt()
{
#ifdef Q_OS_UNIX
    if (m_processId > 0 && ::kill(-m_processId, SIGTERM) == 0)
        return;
#endif
    m_process.terminate();
}

void AdaptiveCadenceWidget::cancel()
{
    if (!busy() || m_cancelled)
        return;
    m_cancelled = true;
    refresh();
    showProgress();
    interrupt();
    QTimer::singleShot(1500, this, [this, job = m_job] {
        if (busy() && job == m_job) {
#ifdef Q_OS_UNIX
            if (m_processId > 0)
                ::kill(-m_processId, SIGKILL);
#endif
            m_process.kill();
        }
    });
}

void AdaptiveCadenceWidget::read()
{
    m_pending += m_process.readAllStandardOutput();
    qsizetype start = 0;
    for (auto end = m_pending.indexOf('\n'); end >= 0; end = m_pending.indexOf('\n', start)) {
        const auto event = QJsonDocument::fromJson(m_pending.sliced(start, end-start)).object();
        start = end+1;
        if (event["event"] == "progress") {
            for (auto item = event.constBegin(); item != event.constEnd(); ++item)
                m_event.insert(item.key(), item.value());
            showProgress();
            emit progressChanged(m_event);
        } else if (event["event"] == "result") {
            m_result = event["data"].toObject();
        } else if (event["event"] == "error") {
            m_error = event["kind"].toString();
        }
    }
    m_pending.remove(0, start);
}

void AdaptiveCadenceWidget::finish(bool successful)
{
    if (!busy())
        return;
    read();
    m_clock->stop();
    const auto stage = m_stage;
    const bool ok = successful && !m_cancelled && !m_result.isEmpty();
    if (m_cancelled) {
#ifdef Q_OS_UNIX
        if (m_processId > 0)
            ::kill(-m_processId, SIGKILL);
#endif
        m_status->setText(tr("Verarbeitung abgebrochen."));
    } else if (!ok) {
        m_status->setText(m_error == "source_changed"
            ? tr("Die Originaldatei hat sich seit der Verifikation geändert. Bitte erneut analysieren.")
            : tr("Der Arbeitsschritt konnte für diese Datei nicht abgeschlossen werden."));
    } else if (stage == "quick") {
        m_quick = m_result;
        showQuickResult();
        emit diagnosisReady(m_quick);
    } else if (stage == "verify") {
        m_verification = m_result;
        m_verifiedText->setText(tr("Vollständig verifiziert · %1 Frames · %2\n%3 · %4 bildbestätigte Positionen")
            .arg(m_verification["frames"].toInt()).arg(m_verification["format"].toString().toUpper(),
                 hypothesisText(m_verification["accepted"].toObject())).arg(m_verification["confirmed"].toInt()));
    } else if (stage == "plan") {
        m_plan = m_result;
        m_rowsModel->setRows(m_plan["proposed"].toArray());
        m_planText->setText(m_rowsModel->rowCount() > 0
            ? tr("Reparaturplan · %1 Vorschläge · %2 Originalframes bleiben erhalten.\n"
                 "Wähle die Frames aus, die du für eine spätere Reparatur freigeben möchtest.")
                  .arg(m_rowsModel->rowCount()).arg(m_plan["preserved"].toInt())
            : tr("Reparaturplan · Es wurde kein Frame für eine spätere Reparatur qualifiziert."));
    } else {
        m_approval = m_result;
        m_status->setText(tr("%1 Frames für eine spätere Reparatur freigegeben. Du kannst Plan und Freigabe speichern.")
                          .arg(m_approval["count"].toInt()));
    }
    if (!ok && stage != "quick" && m_session)
        QFile::remove(m_session->filePath(stage == "verify" ? "verification.json"
                                            : stage == "plan" ? "plan.json" : "approval.json"));
    if (m_session) {
        if (stage == "approve")
            QFile::remove(m_session->filePath("selection.json"));
        for (const auto file : {"verification.pending", "plan.pending", "approval.pending"})
            QFile::remove(m_session->filePath(file));
    }
    m_processId = 0;
    m_stage.clear();
    m_progressText->clear();
    refresh();
    emit stageFinished(stage, ok);
}

QString AdaptiveCadenceWidget::phaseText(const QString &phase) const
{
    if (phase == "probing_metadata") return tr("Metadaten lesen");
    if (phase == "decoding") return tr("Stichprobe dekodieren");
    if (phase == "evaluating_frames") return tr("Bildmerkmale auswerten");
    if (phase.startsWith("screening")) return tr("Hypothese prüfen");
    if (phase.startsWith("independent_audit")) return tr("Unabhängige Stichproben prüfen");
    if (phase == "forming_hypothesis" || phase == "hypothesis_formed") return tr("Hypothese bilden");
    if (phase == "refining_from_contradictions" || phase == "hypothesis_refined") return tr("Widersprüche auswerten");
    if (phase == "verifying_source_hash" || phase == "checking_source_identity") return tr("Originaldatei identifizieren");
    if (phase == "reading_native_timestamps" || phase == "verifying_native_clock") return tr("Native Zeitachse prüfen");
    if (phase == "verifying_frames") return tr("Alle Originalframes verifizieren");
    if (phase == "verifying_hypotheses") return tr("Kadenz vollständig prüfen");
    if (phase == "building_native_plan") return tr("Reparaturplan erstellen");
    if (phase == "writing_approval") return tr("Freigabe festhalten");
    return tr("Verarbeitung läuft");
}

QString AdaptiveCadenceWidget::hypothesisText(const QJsonObject &hypothesis) const
{
    if (hypothesis.contains("requested_gaps"))
        return tr("Vorgabe %1 · Phase wird ermittelt").arg(arrayText(hypothesis["requested_gaps"].toArray()).join(" / "));
    QStringList models;
    for (const auto &value : hypothesis["models"].toArray()) {
        const auto model = value.toObject();
        auto motif = model["gaps"].toArray();
        if (motif.isEmpty())
            motif = model["motif"].toArray();
        if (!motif.isEmpty())
            models << tr("Abstandsfolge %1").arg(arrayText(motif).join(" / "));
        else if (model["family"] == "time")
            models << tr("PTS-Periode %1 s").arg(rateText(model["period"]));
        else
            models << tr("Periode %1 Frames").arg(rateText(model["period"]));
        const auto phase = model.contains("phase") ? model["phase"] : model["origin"];
        if (phase.isString())
            models.last().append(tr(" · Phase %1").arg(phase.toString()));
    }
    return models.isEmpty() ? tr("Keine belastbare Kadenz") : models.join(tr(" → "));
}

void AdaptiveCadenceWidget::showProgress()
{
    if (!busy())
        return;
    const auto phase = m_cancelled ? tr("Abbruch läuft") : phaseText(m_event["phase"].toString());
    const auto seconds = decimal(m_elapsed.elapsed()/1000., 1);
    QString text;
    if (m_stage == "quick") {
        const auto current = m_event["hypothesis"].toObject();
        text = tr("%1 · %2 s\nStichproben %3 / %4 · Ausgewertete Frames %5 · Bestätigungen %6 · Widersprüche %7")
            .arg(phase, seconds).arg(m_event["samples_completed"].toInt()).arg(m_event["samples_planned"].toInt())
            .arg(m_event["evaluated_frames"].toInt()).arg(m_event["confirmed"].toInt()).arg(m_event["contradicted"].toInt());
        if (!current.isEmpty())
            text += "\n" + hypothesisText(current);
    } else if (m_event["total_frames"].toInt() > 0) {
        text = tr("%1 · %2 s · Ausgewertete Frames %3 / %4").arg(phase, seconds)
            .arg(m_event["evaluated_frames"].toInt()).arg(m_event["total_frames"].toInt());
    } else {
        text = tr("%1 · %2 s").arg(phase, seconds);
    }
    m_progressText->setText(text);
}

void AdaptiveCadenceWidget::showQuickResult()
{
    const auto cadence = m_quick["cadence"].toObject();
    const auto processing = m_quick["processing"].toObject();
    int hits = 0, conflicts = 0, windows = 0, missed = 0;
    const auto attempts = m_quick["hypotheses"].toArray();
    if (!attempts.isEmpty()) {
        const auto latest = attempts.last().toObject();
        const auto evidence = latest.contains("audit") ? latest["audit"].toArray() : latest["screen"].toArray();
        windows = evidence.size();
        for (const auto &value : evidence) {
            const auto window = value.toObject();
            hits += window["confirmed"].toInt();
            conflicts += window["contradicted"].toInt();
            missed += window["missed"].toInt();
        }
    }
    const auto fraction = rateText(m_quick["estimated_repeated_fraction"]);
    QString repeated = fraction == QStringLiteral("—") ? fraction
        : decimal(QLocale().toDouble(fraction)*100, 1) + " %";
    const auto overall = tr("Stichprobendiagnose · %1\nDeklarierte Bildrate %2 fps · Geschätzte ursprüngliche Bildrate %3 fps · Wiederholungen %4\n"
                            "%5 Stichproben · %6 ausgewertete Frames · %7 s\n"
                            "Evidenz in %8 Prüffenstern · %9 Bestätigungen · %10 Widersprüche · %11 unerklärte Wiederholungen")
        .arg(hypothesisText(cadence), rateText(m_quick["stream"].toObject()["declared_rate"]),
             rateText(m_quick["estimated_original_rate"]), repeated)
        .arg(processing["sample_count"].toInt()).arg(processing["evaluated_frames"].toInt())
        .arg(decimal(m_elapsed.elapsed()/1000.)).arg(windows).arg(hits).arg(conflicts).arg(missed);
    auto summary = overall;
    if (hits > 0)
        summary += tr("\nBestätigungsanteil %1 % · Abdeckung beobachteter Wiederholungen %2 %")
            .arg(decimal(100.*hits/(hits+conflicts), 1), decimal(100.*hits/(hits+missed), 1));
    const auto transition = arrayText(cadence["unresolved_transition_pts"].toArray());
    if (transition.size() == 2) {
        summary += tr("\nLokaler Wechsel zwischen Original-PTS %1 und %2 s").arg(transition[0], transition[1]);
        QStringList rates;
        for (const auto &value : m_quick["local_estimates"].toArray())
            rates << rateText(value.toObject()["estimated_original_rate"]);
        if (!rates.isEmpty())
            summary += tr(" · Geschätzte lokale Bildraten %1 fps").arg(rates.join(tr(" → ")));
    }
    m_quickText->setText(summary);
}

void AdaptiveCadenceWidget::showDetails()
{
    auto dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Kadenzhypothesen und Stichproben"));
    dialog->resize(720, 480);
    auto layout = new QVBoxLayout(dialog);
    auto text = new QPlainTextEdit(dialog);
    text->setReadOnly(true);
    layout->addWidget(text);
    QStringList lines{m_quickText->text(), QString()};
    for (const auto &value : m_quick["samples"].toArray()) {
        const auto sample = value.toObject();
        lines << tr("Stichprobe %1 · Original-PTS %2 bis %3 s · %4 Frames · %5 Frames Dekodiervorlauf")
            .arg(sample["sample"].toInt()).arg(valueText(sample["first_pts"]), valueText(sample["last_pts"]))
            .arg(sample["evaluated_frames"].toInt()).arg(sample["preroll_frames"].toInt());
    }
    for (const auto &value : m_quick["hypotheses"].toArray()) {
        const auto attempt = value.toObject();
        const auto decision = attempt["decision"].toString();
        auto outcome = tr("Evidenz unzureichend");
        if (decision == "supported_by_independent_samples") outcome = tr("Unabhängig gestützt");
        if (decision.contains("contradicted")) outcome = tr("Durch Beobachtungen widerlegt");
        lines << "" << hypothesisText(attempt["hypothesis"].toObject()) << outcome;
        for (const auto role : {"screen", "audit"}) {
            for (const auto &evidence : attempt[role].toArray()) {
                const auto row = evidence.toObject();
                lines << tr("Stichprobe %1 · %2 bestätigt · %3 widerlegt · %4 nicht überprüfbar")
                    .arg(row["sample"].toInt()).arg(row["confirmed"].toInt())
                    .arg(row["contradicted"].toInt()).arg(row["unverifiable"].toInt());
                const auto conflicts = arrayText(row["contradicted_pts"].toArray());
                if (!conflicts.isEmpty())
                    lines << tr("Widersprüche bei Original-PTS %1 s").arg(conflicts.join(", "));
            }
        }
    }
    text->setPlainText(lines.join('\n'));
    dialog->show();
}

void AdaptiveCadenceWidget::saveApproval()
{
    const auto folder = QFileDialog::getExistingDirectory(this, tr("Zielordner für Reparaturplan und Freigabe"));
    if (folder.isEmpty() || !m_session)
        return;
    QTemporaryDir destination(QDir(folder).filePath("Shotcut-Cadence-XXXXXX"));
    if (!destination.isValid()
        || !QFile::copy(m_session->filePath("plan.json"), destination.filePath("plan.json"))
        || !QFile::copy(m_session->filePath("approval.json"), destination.filePath("approval.json"))) {
        m_status->setText(tr("Plan und Freigabe konnten nicht gespeichert werden."));
        return;
    }
    destination.setAutoRemove(false);
    m_status->setText(tr("Plan und Freigabe im Ordner %1 gespeichert.").arg(QFileInfo(destination.path()).fileName()));
}
} // namespace Extensions
