// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "src/abstractproducerwidget.h"
#include <QWidget>

class ScrollTextProducerWidget : public QWidget, public AbstractProducerWidget
{
    Q_OBJECT
public:
    explicit ScrollTextProducerWidget(QWidget *parent = nullptr);
    Mlt::Producer *newProducer(Mlt::Profile &profile) override;
};
