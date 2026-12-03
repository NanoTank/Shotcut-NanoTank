/*
 * Copyright (c) 2020 Meltytech, LLC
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

#include "longuitask.h"

#include "mainwindow.h"

#include <QEventLoop>
#include <QScopeGuard>
#include <QScopedValueRollback>
#include <QTimer>

static LongUiTask *g_instance = nullptr;
static bool g_waiting = false;

LongUiTask::LongUiTask(QString title)
    : QProgressDialog(title, QString(), 0, 0, &MAIN)
{
    setWindowTitle(title);
    setModal(true);
    setWindowModality(Qt::ApplicationModal);
    setMinimumDuration(2000);
    setRange(0, 0);
    g_instance = this;
}

LongUiTask::~LongUiTask()
{
    g_instance = nullptr;
}

void LongUiTask::waitForFinished(QFutureWatcherBase &watcher)
{
    QEventLoop loop;
    connect(&watcher, &QFutureWatcherBase::finished, &loop, &QEventLoop::quit);
    QScopedValueRollback waiting(g_waiting, true);
    // The progress dialog becomes modal when shown, after its minimum duration.
    // Protect the edit in progress during that initial delay as well.
    const bool wasEnabled = MAIN.isEnabled();
    MAIN.setEnabled(false);
    setEnabled(true);
    const auto restoreWindow = qScopeGuard([wasEnabled] { MAIN.setEnabled(wasEnabled); });
    if (watcher.isFinished())
        return;
    QTimer::singleShot(minimumDuration(), &loop, [this] {
        if (!wasCanceled())
            show();
    });
    loop.exec();
}

bool LongUiTask::isWaiting()
{
    return g_waiting;
}

void LongUiTask::reportProgress(QString text, int value, int max)
{
    setLabelText(text);
    setRange(0, max - 1);
    setValue(value);
    QCoreApplication::processEvents();
}

void LongUiTask::cancel()
{
    if (g_instance) {
        g_instance->QProgressDialog::cancel();
    }
}
