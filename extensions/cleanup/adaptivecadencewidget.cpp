// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include "adaptivecadencewidget.h"

#include <QAbstractTableModel>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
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
    int columnCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : 3; }
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (role != Qt::DisplayRole || orientation != Qt::Horizontal)
            return {};
        return QStringList{translate("Frame (ab 0)"), translate("Original-PTS (s)"),
                           translate("Relative Bildevidenz")}.value(section);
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
        const auto evidence = row["reason"].toString();
        if (evidence == "supported")
            return translate("Geringerer Bildunterschied");
        if (evidence == "conflict")
            return translate("Abweichender Bildunterschied");
        return translate("Bildpaar wenig aussagekräftig");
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
    m_rows->setAccessibleName(tr("Zur Entfernung vorgesehene Frames"));
    m_rowsModel = new CadencePlanModel(m_rows);
    m_rows->setModel(m_rowsModel);
    m_rows->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_rows->setSelectionMode(QAbstractItemView::SingleSelection);
    m_rows->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_rows->verticalHeader()->hide();
    m_rows->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_rows->horizontalHeader()->setStretchLastSection(true);
    m_rows->setColumnWidth(0, 105);
    m_rows->setColumnWidth(1, 150);
    layout->addWidget(m_rows, 1);
    auto approvals = new QHBoxLayout;
    m_approve = button(tr("Gesamten Plan freigeben"), "cadenceApprove");
    m_save = button(tr("Plan und Freigabe speichern…"), "cadenceSave");
    m_render = button(tr("Video bereinigen…"), "cadenceRender");
    m_replace = button(tr("Timeline-Clip ersetzen"), "cadenceReplace");
    for (auto item : {m_approve, m_save, m_render, m_replace})
        approvals->addWidget(item);
    approvals->addStretch();
    layout->addLayout(approvals);
    connect(m_approve, &QPushButton::clicked, this, [this] { start("approve"); });
    connect(m_save, &QPushButton::clicked, this, &AdaptiveCadenceWidget::saveApproval);
    connect(m_render, &QPushButton::clicked, this, &AdaptiveCadenceWidget::chooseOutput);
    connect(m_replace, &QPushButton::clicked, this, [this] { emit replacementRequested(m_exported); });
    m_status = plainLabel(this, "cadenceStatus");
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
    m_verify->setEnabled(!running && !m_quick["seal"].toString().isEmpty());
    m_makePlan->setEnabled(!running && m_verification["status"] == "accepted");
    m_rows->setVisible(planned);
    m_rows->setEnabled(!running && planned);
    m_approve->setEnabled(!running && planned && m_approval.isEmpty());
    m_render->setEnabled(!running && !m_approval.isEmpty());
    m_replace->setVisible(m_exported["timeline_allowed"].toBool());
    m_replace->setEnabled(!running && m_exported["timeline_allowed"].toBool());
    m_save->setEnabled(!running && !m_approval.isEmpty());
    m_progress->setVisible(running);
}

void AdaptiveCadenceWidget::start(const QString &stage, QStringList options)
{
    if (busy())
        return;
    if (!QFileInfo(m_python).isExecutable() || !QFileInfo(m_worker).isFile()) {
        m_status->setText(tr("Die Laufzeit für die Kadenzanalyse fehlt in diesem Shotcut-Paket."));
        return;
    }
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
    if (stage == "verify")
        options << "--seal" << m_quick["seal"].toString();
    else if (stage == "plan")
        options << "--seal" << m_verification["seal"].toString();
    else if (stage == "approve")
        options << "--seal" << m_plan["seal"].toString();
    else if (stage == "render")
        options << "--seal" << m_approval["seal"].toString();

    if (stage == "quick" || stage == "verify") {
        m_verification = {};
        m_verifiedText->clear();
        QFile::remove(m_session->filePath("verification.json"));
    }
    if (stage == "quick" || stage == "verify" || stage == "plan") {
        m_plan = {};
        m_rowsModel->setRows({});
        m_planText->clear();
        QFile::remove(m_session->filePath("plan.json"));
    }
    if (stage != "render") {
        QFile::remove(m_session->filePath("approval.json"));
        m_approval = {};
    }
    m_exported = {};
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

QString AdaptiveCadenceWidget::errorText() const
{
    if (m_error == "source_changed")
        return tr("Die Originaldatei hat sich geändert. Bitte erneut analysieren.");
    if (m_error == "native_grid")
        return tr("Die Datei hat kein konsistentes natives Frameraster. Eine Bereinigung ist hier nicht möglich.");
    if (m_error == "picture_format")
        return tr("Die Bereinigung benötigt durchgängig progressive 8- oder 10-Bit-4:2:0-Bilder mit gerader Auflösung.");
    if (m_error == "no_evidence")
        return tr("Im vollständigen Stream gibt es zu wenig aussagekräftige Kadenzsignale.");
    if (m_error == "audio_copy")
        return tr("Der gewählte Container konnte die Audiospuren samt Zeitstempeln nicht unverändert übernehmen. Wähle gegebenenfalls das andere Format.");
    if (m_error == "encode")
        return tr("Der Encoder oder Container konnte die Datei nicht erstellen. Prüfe die Encoderwahl und die Kompatibilität der Audiospuren.");
    if (m_error == "output_check")
        return tr("Die Ausgabedatei erfüllt den geprüften Plan für Bilder, Farbe oder Zeitachse nicht.");
    return tr("Der Arbeitsschritt konnte für diese Datei nicht abgeschlossen werden.");
}

QString AdaptiveCadenceWidget::planSummary() const
{
    const auto input = m_plan["frames"].toInt();
    const auto output = m_plan["output_frames"].toInt();
    auto text = tr("%1 · %2 → %3 fps\n%4 Originalframes · %5 entfernen · %6 ausgeben\n"
                   "Originaldauer %7 s · erwartete Videodauer %8 s")
        .arg(hypothesisText(m_plan["cadence"].toObject()), valueText(m_plan["rate"]),
             valueText(m_plan["output_rate"]))
        .arg(input).arg(input-output).arg(output)
        .arg(valueText(m_plan["duration"]), valueText(m_plan["output_duration"]));
    if (m_plan["boundary_delta"] != "0")
        text += tr("\nAbweichung am Videoende %1 s").arg(valueText(m_plan["boundary_delta"]));
    return text;
}

void AdaptiveCadenceWidget::finish(bool successful)
{
    if (!busy())
        return;
    read();
    m_clock->stop();
    const auto stage = m_stage;
    bool ok = successful && !m_cancelled && !m_result.isEmpty();
    if (m_cancelled) {
#ifdef Q_OS_UNIX
        if (m_processId > 0)
            ::kill(-m_processId, SIGKILL);
#endif
        m_status->setText(tr("Verarbeitung abgebrochen."));
    } else if (!ok) {
        m_status->setText(errorText());
    } else if (stage == "quick") {
        m_quick = m_result;
        showQuickResult();
        emit diagnosisReady(m_quick);
    } else if (stage == "verify") {
        m_verification = m_result;
        const auto evidence = m_verification["evidence"].toObject();
        auto summary = tr("%1 · %2 geprüfte Frames\n%3 stützend · %4 wenig aussagekräftig · %5 widersprüchlich")
            .arg(hypothesisText(m_verification["cadence"].toObject())).arg(m_verification["frames"].toInt())
            .arg(evidence["supported"].toInt()).arg(evidence["inconclusive"].toInt())
            .arg(evidence["conflicts"].toInt());
        if (m_verification["status"] != "accepted")
            summary += m_verification["status"] == "conflicting_cadence"
                ? tr("\nErhebliche Widersprüche zur durchgehenden Kadenz. Bereinigung gesperrt.")
                : tr("\nZu wenig aussagekräftige Evidenz. Bereinigung gesperrt.");
        m_verifiedText->setText(summary);
    } else if (stage == "plan") {
        m_plan = m_result;
        m_rowsModel->setRows(m_plan["rows"].toArray());
        m_planText->setText(planSummary());
    } else if (stage == "approve") {
        m_approval = m_result;
        m_status->setText(tr("%1 Positionen zur Entfernung freigegeben.").arg(m_approval["count"].toInt()));
    } else {
        ok = publishOutput();
        if (ok) {
            m_exported = m_result;
            m_exported["output"] = m_destination;
            const QFileInfo output(m_destination);
            m_exported["output_size"] = output.size();
            m_exported["output_mtime"] = output.lastModified().toMSecsSinceEpoch();
            m_status->setText(tr("Datei erstellt · %1 · %2 Frames · %3 Audiospuren · %4 s")
                .arg(QFileInfo(m_destination).fileName()).arg(m_result["frames"].toInt())
                .arg(m_result["audio_tracks"].toInt()).arg(valueText(m_result["duration"])));
            if (m_result["boundary_delta"] != "0")
                m_status->setText(m_status->text() + tr("\nAbweichung am Videoende %1 s")
                                  .arg(valueText(m_result["boundary_delta"])));
        } else {
            m_status->setText(tr("Die geprüfte Datei konnte am Ziel nicht angelegt werden. Wähle einen neuen Dateinamen."));
        }
    }
    if (stage == "render") {
        m_exportTemp.reset();
    } else if (!ok && m_session) {
        const auto artifact = stage == "quick" ? "diagnosis" : stage == "verify" ? "verification"
            : stage == "plan" ? "plan" : "approval";
        QFile::remove(m_session->filePath(QString(artifact) + ".json"));
        QFile::remove(m_session->filePath(QString(artifact) + ".pending"));
    }
    m_processId = 0;
    m_stage.clear();
    m_progressText->clear();
    refresh();
    emit stageFinished(stage, ok);
}

bool AdaptiveCadenceWidget::publishOutput()
{
#ifdef Q_OS_UNIX
    return ::link(QFile::encodeName(m_stagedVideo).constData(),
                  QFile::encodeName(m_destination).constData()) == 0;
#else
    return QFile::rename(m_stagedVideo, m_destination);
#endif
}

void AdaptiveCadenceWidget::chooseOutput()
{
    if (busy() || m_approval.isEmpty())
        return;
    QDialog dialog(this);
    dialog.setObjectName("cadenceExportDialog");
    dialog.setWindowTitle(tr("Video bereinigen"));
    auto form = new QFormLayout(&dialog);
    auto summary = plainLabel(&dialog, "cadenceExportSummary");
    summary->setText(planSummary());
    form->addRow(summary);
    auto container = new QComboBox(&dialog);
    container->setObjectName("cadenceContainer");
    container->addItem("MKV", "mkv");
    container->addItem("MP4", "mp4");
    if (QFileInfo(m_source).suffix().compare("mp4", Qt::CaseInsensitive) == 0)
        container->setCurrentIndex(1);
    form->addRow(tr("Container"), container);
    auto encoder = new QComboBox(&dialog);
    encoder->setObjectName("cadenceEncoder");
    encoder->addItem(tr("AV1 – SVT"), "libsvtav1");
    encoder->addItem(tr("AV1 – NVIDIA NVENC"), "av1_nvenc");
    form->addRow(tr("Encoder"), encoder);
    auto quality = new QSpinBox(&dialog);
    quality->setRange(1, 63);
    quality->setValue(23);
    form->addRow(tr("CRF / CQ (kleiner bedeutet höhere Qualität)"), quality);
    form->addRow(tr("Farbtiefe"), new QLabel(tr("%1 Bit (wie Quelle)").arg(m_plan["bit_depth"].toInt()), &dialog));

    const QFileInfo original(m_source);
    auto path = new QLineEdit(&dialog);
    path->setObjectName("cadenceOutputPath");
    path->setText(original.dir().filePath(original.completeBaseName() + "-bereinigt."
                                          + container->currentData().toString()));
    auto browse = new QPushButton(tr("Durchsuchen…"), &dialog);
    auto pathRow = new QHBoxLayout;
    pathRow->addWidget(path, 1);
    pathRow->addWidget(browse);
    form->addRow(tr("Ausgabedatei"), pathRow);
    connect(container, &QComboBox::currentIndexChanged, &dialog, [=] {
        const QFileInfo current(path->text());
        path->setText(current.dir().filePath(current.completeBaseName() + "." + container->currentData().toString()));
    });
    connect(browse, &QPushButton::clicked, &dialog, [&] {
        const auto extension = container->currentData().toString();
        const auto filename = QFileDialog::getSaveFileName(&dialog, tr("Neue Videodatei wählen"),
            path->text(), tr("Videodatei (*.%1)").arg(extension), nullptr, QFileDialog::DontConfirmOverwrite);
        if (!filename.isEmpty())
            path->setText(filename);
    });
    auto feedback = plainLabel(&dialog, "cadenceExportError");
    form->addRow(feedback);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Bereinigung starten"));
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        const QFileInfo target(path->text().trimmed());
        if (!target.isAbsolute() || target.exists() || target.isSymLink() || !target.dir().exists()
            || target.suffix().compare(container->currentData().toString(), Qt::CaseInsensitive) != 0) {
            feedback->setText(tr("Gib einen neuen absoluten Dateinamen mit der gewählten Containerendung ein."));
            return;
        }
        m_destination = target.absoluteFilePath();
        dialog.accept();
    });
    if (dialog.exec() != QDialog::Accepted)
        return;
    m_exportTemp = std::make_unique<QTemporaryDir>(QFileInfo(m_destination).dir().filePath(".shotcut-cadence-XXXXXX"));
    if (!m_exportTemp->isValid()) {
        m_status->setText(tr("Am Ziel konnte kein temporärer Arbeitsordner angelegt werden."));
        m_exportTemp.reset();
        return;
    }
    m_stagedVideo = m_exportTemp->filePath("video." + container->currentData().toString());
    start("render", {"--output", m_stagedVideo, "--encoder", encoder->currentData().toString(),
                     "--quality", QString::number(quality->value())});
    if (!busy())
        m_exportTemp.reset();
}

QString AdaptiveCadenceWidget::phaseText(const QString &phase) const
{
    if (phase == "probing_metadata") return tr("Metadaten lesen");
    if (phase == "decoding") return tr("Stichprobe dekodieren");
    if (phase == "evaluating_frames") return tr("Bildmerkmale auswerten");
    if (phase.startsWith("independent_audit")) return tr("Unabhängige Stichproben prüfen");
    if (phase == "hypothesis_formed") return tr("Hypothese gebildet");
    if (phase == "hypothesis_refined") return tr("Weitere Hypothese prüfen");
    if (phase == "verifying_source_hash" || phase == "checking_source_identity") return tr("Originaldatei identifizieren");
    if (phase == "reading_native_timestamps" || phase == "verifying_native_clock") return tr("Native Zeitachse prüfen");
    if (phase == "verifying_frames") return tr("Alle Originalframes verifizieren");
    if (phase == "verifying_hypotheses") return tr("Kadenz vollständig prüfen");
    if (phase == "building_native_plan") return tr("Reparaturplan erstellen");
    if (phase == "writing_approval") return tr("Freigabe festhalten");
    if (phase == "encoding_repair") return tr("Video bereinigen");
    if (phase == "validating_repair") return tr("Ausgabedatei prüfen");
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
    if (m_stage == "render" && m_event["percent"].isDouble()) {
        const int percent = m_event["percent"].toInt();
        m_progress->setRange(0, 100);
        m_progress->setValue(percent);
        text = tr("%1 · %2 s · %3 %").arg(phase, seconds).arg(percent);
    } else {
        m_progress->setRange(0, 0);
    }
    if (!text.isEmpty()) {
        m_progressText->setText(text);
        return;
    }
    if (m_stage == "quick") {
        const auto current = m_event["hypothesis"].toObject();
        text = tr("%1 · %2 s\nStichproben %3 / %4 · Ausgewertete Frames %5 · Stützende Fenster %6 · Abweichende Fenster %7")
            .arg(phase, seconds).arg(m_event["samples_completed"].toInt()).arg(m_event["samples_planned"].toInt())
            .arg(m_event["evaluated_frames"].toInt()).arg(m_event["supporting_samples"].toInt())
            .arg(m_event["conflicting_samples"].toInt());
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
    int support = 0, conflicts = 0, windows = 0;
    const auto attempts = m_quick["hypotheses"].toArray();
    if (!attempts.isEmpty()) {
        const auto evidence = attempts.last().toObject()["audit"].toArray();
        windows = evidence.size();
        for (const auto &value : evidence) {
            const auto status = value.toObject()["status"].toString();
            support += status == "supported";
            conflicts += status == "different_cadence" || status == "off_frame_grid";
        }
    }
    const auto fraction = rateText(m_quick["estimated_repeated_fraction"]);
    QString repeated = fraction == QStringLiteral("—") ? fraction
        : decimal(QLocale().toDouble(fraction)*100, 1) + " %";
    const auto overall = tr("Stichprobendiagnose · %1\nDeklarierte Bildrate %2 fps · Geschätzte ursprüngliche Bildrate %3 fps · Wiederholungen %4\n"
                            "%5 Stichproben · %6 ausgewertete Frames · %7 s\n"
                            "%8 unabhängige Prüffenster · %9 stützend · %10 abweichend")
        .arg(hypothesisText(cadence), rateText(m_quick["stream"].toObject()["declared_rate"]),
             rateText(m_quick["estimated_original_rate"]), repeated)
        .arg(processing["sample_count"].toInt()).arg(processing["evaluated_frames"].toInt())
        .arg(decimal(m_elapsed.elapsed()/1000.)).arg(windows).arg(support).arg(conflicts);
    m_quickText->setText(overall);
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
    const auto statusText = [this](const QString &status) {
        if (status == "supported") return tr("Phase und Periode stimmen überein");
        if (status == "different_cadence") return tr("Abweichende Phase oder Periode");
        if (status == "off_frame_grid") return tr("Kein eindeutiges natives Frameraster");
        if (status == "insufficient_motion") return tr("Zu wenig Bewegung");
        if (status == "too_few_pairs") return tr("Zu wenige Bildpaare");
        if (status == "periodic_evidence") return tr("Periodische Bildunterschiede");
        return tr("Keine belastbare Periodizität");
    };
    for (const auto &value : m_quick["samples"].toArray()) {
        const auto sample = value.toObject();
        lines << tr("Stichprobe %1 · Original-PTS %2 bis %3 s · %4 Frames · %5 Frames Dekodiervorlauf · %6")
            .arg(sample["sample"].toInt()).arg(valueText(sample["first_pts"]), valueText(sample["last_pts"]))
            .arg(sample["evaluated_frames"].toInt()).arg(sample["preroll_frames"].toInt())
            .arg(statusText(sample["status"].toString()));
    }
    for (const auto &value : m_quick["hypotheses"].toArray()) {
        const auto attempt = value.toObject();
        const auto decision = attempt["decision"].toString();
        auto outcome = tr("Evidenz unzureichend");
        if (decision == "supported_by_independent_samples") outcome = tr("Unabhängig gestützt");
        if (decision == "all_requested_phases_contradicted") outcome = tr("Vorgabe statistisch nicht gestützt");
        if (decision == "contradicted_in_audit") outcome = tr("Abweichende Prüfstatistik");
        lines << "" << hypothesisText(attempt["hypothesis"].toObject()) << outcome;
        const auto statistics = attempt["statistics"].toObject();
        if (!statistics.isEmpty()) {
            lines << tr("Stichprobe %1 · Phasenkontrast %2 · Autokorrelation %3")
                .arg(attempt["fit"].toInt()).arg(decimal(statistics["contrast"].toDouble()),
                                              decimal(statistics["autocorrelation"].toDouble()));
        }
        for (const auto &evidence : attempt["audit"].toArray()) {
            const auto row = evidence.toObject();
            auto description = tr("Stichprobe %1 · %2").arg(row["sample"].toInt())
                .arg(statusText(row["status"].toString()));
            if (row.contains("score"))
                description += tr(" · Phasenkontrast %1 · Autokorrelation %2")
                    .arg(decimal(row["contrast"].toDouble()), decimal(row["autocorrelation"].toDouble()));
            lines << description;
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
