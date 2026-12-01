/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once

#include <QComboBox>
#include <QPointer>

class QEvent;
class QLineEdit;
class QListWidget;
class QMenu;

class CodecCombo : public QComboBox
{
    Q_OBJECT
public:
    explicit CodecCombo(QWidget *parent = nullptr);
    static QString containerLabel(const QString &id);
    void setContainers(QStringList names);
    void setEncoders(const QStringList &names, bool video, bool individual = false);
    void showPopup() override;
    void hidePopup() override;

protected:
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    void filter(const QString &query);
    void selectRow(int row);

    QPointer<QMenu> m_popup;
    QPointer<QLineEdit> m_search;
    QPointer<QListWidget> m_results;
};
