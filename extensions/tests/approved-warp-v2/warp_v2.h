/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NANOTANK_WARP_V2_H
#define NANOTANK_WARP_V2_H
#include <framework/mlt.h>

/* Order and defaults mirror the visually approved Python Settings exactly. */
typedef struct
{
    const char *key, *label;
    double value, minimum, maximum;
} warp_parameter;
static const warp_parameter warp_parameters[] = {
    {"a_start", "A start scale", 1, .01, 32},
    {"a_end", "A end scale", 3, .01, 32},
    {"b_start", "B start scale", .25, .01, 32},
    {"b_end", "B end scale", 1, .01, 32},
    {"blur", "Motion blur", 1, 0, 1},
    {"warp", "Lens strength", 1, 0, 1},
    {"fov", "Lens FOV (degrees)", 160, 0, 175},
    {"curve_a", "A acceleration", 1, 0, 1},
    {"curve_b", "B acceleration", 1, 0, 1},
    {"shutter_angle", "Shutter angle (degrees)", 360, 0, 1440},
    {"shutter_phase", "Shutter phase (degrees)", -180, -1440, 1440},
    {"active_a", "A active duration", .4, .001, 1},
    {"active_b", "B active duration", .4, .001, 1},
    {"b_lead", "B key lead", .1, 0, 1},
    {"lens_calibration", "Lens calibration", .6867574625, .1, 2},
};
#define WARP_PARAMETER_COUNT ((int) (sizeof(warp_parameters) / sizeof(warp_parameters[0])))
typedef struct
{
    double values[WARP_PARAMETER_COUNT];
    double frame, length, cut;
    int incoming, mirror;
} warp_snapshot;
int warp_v2_render(const unsigned char *source,
                   unsigned char *output,
                   int w,
                   int h,
                   const warp_snapshot *settings);
#endif
