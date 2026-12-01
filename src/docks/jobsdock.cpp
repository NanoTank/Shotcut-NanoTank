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

#include "jobsdock.h"
#include "ui_jobsdock.h"

#include "Logger.h"
#include "dialogs/textviewerdialog.h"
#include "jobqueue.h"
#include "jobs/encodejob.h"

#include <QtWidgets>

JobsDock::JobsDock(QWidget *parent)
    : QDockWidget(parent)
    , ui(new Ui::JobsDock)
{
    LOG_DEBUG() << "begin";
    ui->setupUi(this);
    QIcon icon = QIcon::fromTheme("run-build", QIcon(":/icons/oxygen/32x32/actions/run-builld.png"));
    toggleViewAction()->setIcon(icon);
    ui->treeView->setModel(&JOBS);
    QHeaderView *header = ui->treeView->header();
    header->setStretchLastSection(false);
    header->setSectionResizeMode(JobQueue::COLUMN_ICON, QHeaderView::Fixed);
    ui->treeView->setColumnWidth(JobQueue::COLUMN_ICON, 24);
    header->setSectionResizeMode(JobQueue::COLUMN_OUTPUT, QHeaderView::Stretch);
    header->setSectionResizeMode(JobQueue::COLUMN_STATUS, QHeaderView::ResizeToContents);
    ui->cleanButton->hide();
    m_errorPanel = new QWidget(ui->dockWidgetContents);
    m_errorPanel->setObjectName("exportErrorPanel");
    auto panel = new QVBoxLayout(m_errorPanel);
    panel->setContentsMargins(2, 4, 2, 4);
    panel->addWidget(new QLabel(tr("Export failed"), m_errorPanel));
    m_errorTail = new QPlainTextEdit(m_errorPanel);
    m_errorTail->setObjectName("exportErrorTail");
    m_errorTail->setReadOnly(true);
    m_errorTail->setMaximumHeight(m_errorTail->fontMetrics().lineSpacing() * 5 + 12);
    panel->addWidget(m_errorTail);
    auto buttons = new QHBoxLayout;
    panel->addLayout(buttons);
    auto details = new QPushButton(tr("Error details…"), m_errorPanel);
    auto copy = new QPushButton(tr("Copy error details"), m_errorPanel);
    copy->setObjectName("copyExportErrorDetails");
    buttons->addWidget(details);
    buttons->addWidget(copy);
    ui->verticalLayout_2->insertWidget(1, m_errorPanel);
    m_errorPanel->hide();
    connect(details, &QPushButton::clicked, this, [this] { showExportError(currentJob()); });
    connect(copy, &QPushButton::clicked, this, [this] {
        if (auto job = currentJob())
            QGuiApplication::clipboard()->setText(job->log());
    });
    connect(ui->treeView->selectionModel(), &QItemSelectionModel::currentChanged, this,
            &JobsDock::updateExportError, Qt::QueuedConnection);
    connect(&JOBS, &QAbstractItemModel::rowsRemoved, this, &JobsDock::updateExportError,
            Qt::QueuedConnection);
    LOG_DEBUG() << "end";
}

JobsDock::~JobsDock()
{
    JOBS.cleanup();
    delete ui;
}

AbstractJob *JobsDock::currentJob() const
{
    QModelIndex index = ui->treeView->currentIndex();
    if (!index.isValid())
        return 0;
    return JOBS.jobFromIndex(index);
}

void JobsDock::onJobAdded()
{
    QModelIndex index = JOBS.index(JOBS.rowCount() - 1, JobQueue::COLUMN_OUTPUT);
    QProgressBar *progressBar = new QProgressBar;
    progressBar->setMinimum(0);
    progressBar->setMaximum(100);
    progressBar->setAutoFillBackground(true);
    progressBar->setTextVisible(false);
    QHBoxLayout *layout = new QHBoxLayout(progressBar);
    QLabel *label = new QLabel;
    layout->addWidget(label);
    layout->setContentsMargins(0, 0, 0, 0);
    ui->treeView->setIndexWidget(index, progressBar);
    ui->treeView->resizeColumnToContents(JobQueue::COLUMN_STATUS);
    label->setToolTip(JOBS.data(index).toString());
    label->setText(
        label->fontMetrics().elidedText(JOBS.data(index).toString(),
                                        Qt::ElideMiddle,
                                        ui->treeView->columnWidth(JobQueue::COLUMN_OUTPUT)));
    connect(JOBS.jobFromIndex(index),
            SIGNAL(progressUpdated(QStandardItem *, int)),
            SLOT(onProgressUpdated(QStandardItem *, int)));
    auto job = JOBS.jobFromIndex(index);
    if (qobject_cast<EncodeJob *>(job)) {
        connect(job, &AbstractJob::finished, this, [this](AbstractJob *finishedJob, bool success) {
            if (!success && !finishedJob->stopped() && finishedJob->standardItem()) {
                const auto row = finishedJob->standardItem()->row();
                ui->treeView->setCurrentIndex(JOBS.index(row, JobQueue::COLUMN_OUTPUT));
                updateExportError();
                show();
            }
        });
    }
    show();
    raise();
}

bool JobsDock::failedExport(const QModelIndex &index) const
{
    return index.isValid() && qobject_cast<EncodeJob *>(JOBS.jobFromIndex(index))
           && index.siblingAtColumn(JobQueue::COLUMN_STATUS).data(JobQueue::FailedRole).toBool();
}

void JobsDock::updateExportError()
{
    const auto index = ui->treeView->currentIndex();
    const bool showFailure = failedExport(index);
    m_errorPanel->setVisible(showFailure);
    if (showFailure) {
        auto log = currentJob()->log().trimmed();
        auto tail = log.last(qMin(qsizetype(3500), log.size()));
        m_errorTail->setPlainText(tail);
        m_errorTail->moveCursor(QTextCursor::End);
    }
}

void JobsDock::showExportError(AbstractJob *job)
{
    if (!job)
        return;
    auto dialog = new TextViewerDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Export error details"));
    dialog->setCopyButtonText(tr("Copy error details"));
    dialog->setText(job->log(), true);
    dialog->show();
}

void JobsDock::onProgressUpdated(QStandardItem *item, int percent)
{
    if (item) {
        QModelIndex index = JOBS.index(item->row(), JobQueue::COLUMN_OUTPUT);
        QProgressBar *progressBar = qobject_cast<QProgressBar *>(ui->treeView->indexWidget(index));
        if (progressBar && percent > progressBar->value())
            progressBar->setValue(percent);
    }
}

void JobsDock::resizeEvent(QResizeEvent *event)
{
    QDockWidget::resizeEvent(event);
    foreach (QLabel *label, ui->treeView->findChildren<QLabel *>()) {
        label->setText(
            label->fontMetrics().elidedText(label->toolTip(),
                                            Qt::ElideMiddle,
                                            ui->treeView->columnWidth(JobQueue::COLUMN_OUTPUT)));
    }
}

void JobsDock::on_treeView_customContextMenuRequested(const QPoint &pos)
{
    const auto underPointer = ui->treeView->indexAt(pos);
    if (underPointer.isValid())
        ui->treeView->setCurrentIndex(underPointer);
    QModelIndex index = ui->treeView->currentIndex();
    QMenu menu(this);
    AbstractJob *job = index.isValid() ? JOBS.jobFromIndex(index) : nullptr;
    if (job) {
        if (job->ran() && job->state() == QProcess::NotRunning
            && job->exitStatus() == QProcess::NormalExit) {
            menu.addActions(job->successActions());
        }
        if (job->stopped() || (JOBS.isPaused() && !job->ran()))
            menu.addAction(ui->actionRun);
        if (job->state() == QProcess::Running)
            menu.addAction(ui->actionStopJob);
        else
            menu.addAction(ui->actionRemove);
        if (failedExport(index)) {
            menu.addAction(tr("Error details…"), this, [this, job] { showExportError(job); });
            menu.addAction(tr("Copy error details"), this, [job] {
                QGuiApplication::clipboard()->setText(job->log());
            });
        } else if (job->ran()) {
            menu.addAction(ui->actionViewLog);
        }
        menu.addActions(job->standardActions());
    }
    for (auto job : JOBS.jobs()) {
        if (job->ran() && job->state() != QProcess::Running) {
            menu.addAction(ui->actionRemoveFinished);
            break;
        }
    }
    menu.exec(ui->treeView->viewport()->mapToGlobal(pos));
}

void JobsDock::on_actionStopJob_triggered()
{
    QModelIndex index = ui->treeView->currentIndex();
    if (!index.isValid())
        return;
    AbstractJob *job = JOBS.jobFromIndex(index);
    if (job)
        job->stop();
}

void JobsDock::on_actionViewLog_triggered()
{
    QModelIndex index = ui->treeView->currentIndex();
    if (!index.isValid())
        return;
    AbstractJob *job = JOBS.jobFromIndex(index);
    if (job) {
        TextViewerDialog dialog(this);
        dialog.setWindowTitle(tr("Job Log"));
        dialog.setText(job->log());
        auto connection = connect(job, &AbstractJob::progressUpdated, this, [&]() {
            dialog.setText(job->log(), true);
        });
        dialog.exec();
        disconnect(connection);
    }
}

void JobsDock::on_pauseButton_toggled(bool checked)
{
    if (checked)
        JOBS.pause();
    else
        JOBS.resume();
}

void JobsDock::on_actionRun_triggered()
{
    QModelIndex index = ui->treeView->currentIndex();
    if (!index.isValid())
        return;
    AbstractJob *job = JOBS.jobFromIndex(index);
    if (job)
        job->start();
}

void JobsDock::on_menuButton_clicked()
{
    on_treeView_customContextMenuRequested(ui->treeView->viewport()->mapFromGlobal(
        ui->menuButton->mapToGlobal(QPoint(0, 0))));
}

void JobsDock::on_treeView_doubleClicked(const QModelIndex &index)
{
    AbstractJob *job = JOBS.jobFromIndex(index);
    if (failedExport(index)) {
        showExportError(job);
        return;
    }
    if (job && job->ran() && job->state() == QProcess::NotRunning
        && job->exitStatus() == QProcess::NormalExit) {
        foreach (QAction *action, job->successActions()) {
            if (action->data() == "Open") {
                action->trigger();
                break;
            }
        }
    }
}

void JobsDock::on_actionRemove_triggered()
{
    QModelIndex index = ui->treeView->currentIndex();
    if (!index.isValid())
        return;
    JOBS.remove(index);
}

void JobsDock::on_actionRemoveFinished_triggered()
{
    JOBS.removeFinished();
}

void JobsDock::on_JobsDock_visibilityChanged(bool visible)
{
    if (visible) {
        foreach (QLabel *label, ui->treeView->findChildren<QLabel *>()) {
            label->setText(label->fontMetrics().elidedText(label->toolTip(),
                                                           Qt::ElideMiddle,
                                                           ui->treeView->columnWidth(
                                                               JobQueue::COLUMN_OUTPUT)));
        }
    }
}
