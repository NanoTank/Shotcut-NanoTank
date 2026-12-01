/*
 * Copyright (c) 2018-2026 Meltytech, LLC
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

#include "listselectiondialog.h"
#include "ui_listselectiondialog.h"

#include <QLineEdit>
#include <QListWidget>
#include <QVBoxLayout>

ListSelectionDialog::ListSelectionDialog(const QStringList &list, QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::ListSelectionDialog)
{
    ui->setupUi(this);
    for (auto &text : list) {
        QListWidgetItem *item = new QListWidgetItem(text, ui->listWidget);
        item->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        item->setCheckState(Qt::Unchecked);
        connect(ui->listWidget,
                SIGNAL(itemActivated(QListWidgetItem *)),
                SLOT(onItemActivated(QListWidgetItem *)));
    }
}

ListSelectionDialog::~ListSelectionDialog()
{
    delete ui;
}

void ListSelectionDialog::setColors(const QStringList &list)
{
    ui->listWidget->setAlternatingRowColors(false);
    ui->listWidget->setSortingEnabled(false);
    for (auto &text : list) {
        QListWidgetItem *item = new QListWidgetItem(text, ui->listWidget);
        item->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        connect(ui->listWidget,
                SIGNAL(itemActivated(QListWidgetItem *)),
                SLOT(onItemActivated(QListWidgetItem *)));
        QColor color(text);
        item->setCheckState(Qt::Checked);
        if (color.isValid()) {
            item->setBackground(color);
        }
    }
}

void ListSelectionDialog::setSearchableLabels(const QHash<QString, QString> &labels,
                                              const QString &placeholder)
{
    m_hasLabels = true;
    const auto list = ui->listWidget;
    disconnect(list, &QListWidget::itemActivated, this, &ListSelectionDialog::onItemActivated);
    connect(list, &QListWidget::itemActivated, this, &ListSelectionDialog::onItemActivated);
    list->setSortingEnabled(false);
    for (int i = 0; i < list->count(); ++i) {
        const auto item = list->item(i);
        const auto id = item->text();
        item->setData(Qt::UserRole, id);
        item->setText(labels.value(id, id));
    }
    list->setSortingEnabled(true);
    auto search = new QLineEdit(this);
    search->setObjectName("listSelectionSearch");
    search->setPlaceholderText(placeholder);
    search->setAccessibleName(placeholder);
    search->setClearButtonEnabled(true);
    ui->verticalLayout->insertWidget(0, search);
    connect(search, &QLineEdit::textChanged, list, [list](const QString &query) {
        for (int i = 0; i < list->count(); ++i) {
            const auto item = list->item(i);
            item->setHidden(!item->text().contains(query.trimmed(), Qt::CaseInsensitive));
        }
    });
    search->setFocus();
}

void ListSelectionDialog::setSelection(const QStringList &selection)
{
    int n = ui->listWidget->count();
    for (int i = 0; i < n; ++i) {
        QListWidgetItem *item = ui->listWidget->item(i);
        if (selection.contains(m_hasLabels ? item->data(Qt::UserRole).toString() : item->text()))
            item->setCheckState(Qt::Checked);
    }
}

QStringList ListSelectionDialog::selection() const
{
    QStringList result;
    int n = ui->listWidget->count();
    for (int i = 0; i < n; ++i) {
        QListWidgetItem *item = ui->listWidget->item(i);
        if (item->checkState() == Qt::Checked)
            result << (m_hasLabels ? item->data(Qt::UserRole).toString() : item->text());
    }
    // Preserve the original encoder preference ordering by technical ID.
    if (m_hasLabels)
        result.sort();
    return result;
}

QDialogButtonBox *ListSelectionDialog::buttonBox() const
{
    return ui->buttonBox;
}

void ListSelectionDialog::onItemActivated(QListWidgetItem *item)
{
    item->setCheckState(item->checkState() == Qt::Checked ? Qt::Unchecked : Qt::Checked);
}
