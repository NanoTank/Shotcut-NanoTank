// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#ifndef SCROLLTEXTPRODUCERWIDGET_H
#define SCROLLTEXTPRODUCERWIDGET_H
#include "src/abstractproducerwidget.h"
#include "scrolltextdocument.h"
#include <QUuid>
#include <QWidget>
#include <functional>
class QTextEdit;
class QDoubleSpinBox;
class QFontComboBox;
class QLabel;
class QCheckBox;
class QComboBox;
class QPushButton;
class ScrollTextProducerWidget : public QWidget, public AbstractProducerWidget
{
    Q_OBJECT
public:
    explicit ScrollTextProducerWidget(QWidget *parent = nullptr);
    Mlt::Producer *newProducer(Mlt::Profile &profile) override;
    void setProducer(Mlt::Producer *producer) override;
    bool importFile(const QString &path, QString *error = nullptr);
    bool exportFile(const QString &path, QString *error = nullptr) const;
    bool exportOriginalFile(const QString &path, QString *error = nullptr) const;
    void refresh();
private:
    void edit(const QString &kind);
    void format(const std::function<void()> &change);
    void setFontSize(double points);
    void sync(const ScrollText::State &state);
    void updateDuration();
    void importContent(const QString &html, bool replace, const QByteArray &bytes = {});
    QTextEdit *m_editor;
    QDoubleSpinBox *m_speed;
    QFontComboBox *m_family;
    QDoubleSpinBox *m_size;
    QLabel *m_duration;
    QLabel *m_notice;
    QPushButton *m_exportOriginal;
    QString m_reportSource;
    QStringList m_importLosses;
    QComboBox *m_direction;
    QCheckBox *m_loop;
    QDoubleSpinBox *m_gap;
    QCheckBox *m_shadowEnabled;
    QPushButton *m_shadowColor;
    QDoubleSpinBox *m_shadowOpacity;
    QDoubleSpinBox *m_shadowX;
    QDoubleSpinBox *m_shadowY;
    QDoubleSpinBox *m_shadowBlur;
    QColor m_shadowColorValue = Qt::black;
    ScrollText::State m_state;
    QUuid m_uuid;
    bool m_loading = false;
};
#endif
