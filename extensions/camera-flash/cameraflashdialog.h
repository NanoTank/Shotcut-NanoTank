// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 NanoTank.
#ifndef CAMERAFLASHDIALOG_H
#define CAMERAFLASHDIALOG_H

#include <QVariantList>

class TimelineDock;
class MultitrackModel;
namespace Mlt { class Producer; }

namespace CameraFlash {
void insert(TimelineDock &timeline);
void manage(TimelineDock &timeline);
void synchronize(MultitrackModel &model);
void splitAnchors(Mlt::Producer &right, Mlt::Producer &left, int splitFrame);
void retainAnchors(Mlt::Producer &from, Mlt::Producer &to);
QVariantList timelineItems(TimelineDock &timeline);
QString timelineAction(TimelineDock &timeline, const QString &id, const QString &action, int frame);

}

#endif
