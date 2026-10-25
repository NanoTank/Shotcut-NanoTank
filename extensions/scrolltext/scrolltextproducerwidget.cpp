// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#include "scrolltextproducerwidget.h"
#include <Mlt.h>
#include <QLabel>
#include <QVBoxLayout>

ScrollTextProducerWidget::ScrollTextProducerWidget(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    auto *label = new QLabel(tr("ScrollText — sample credits\n\n"
                               "Transparent clip with upward scrolling HTML text.\n"
                               "Place it on a video track above your background.\n"
                               "Text editing will be added in a later phase."), this);
    label->setWordWrap(true);
    layout->addWidget(label);
    layout->addStretch();
}

Mlt::Producer *ScrollTextProducerWidget::newProducer(Mlt::Profile &profile)
{
    return new Mlt::Producer(profile, "nanotank_scrolltext");
}
