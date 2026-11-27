/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once

#include <QString>

class TimelineDock;

namespace MultiAudio {
// Returns true when the import was applied or cancelled. Otherwise xml carries
// the source for Shotcut's usual single-clip insertion.
enum class Placement { Append, Insert, Overwrite };
int appendPosition(TimelineDock &dock, int track);
bool import(TimelineDock &dock, QString &xml, int track, int position, Placement placement);
}
