/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NANOTANK_WARP_V2_H
#define NANOTANK_WARP_V2_H
#include <framework/mlt.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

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
/* Migration is shared by rendering and the UI; never mutates a live service.
 * Already resolved v2 values always take precedence over historical properties. */
static inline int warp_v2_is_legacy(mlt_properties p)
{
    const char *style = mlt_properties_get(p, "warp_style");
    if ((style && !strcmp(style, "ae-warp-v2")) || mlt_properties_exists(p, "warp_a_start"))
        return 0;
    return (style && !strcmp(style, "legacy")) || mlt_properties_get_int(p, "speedzoom_version") < 2
           || mlt_properties_exists(p, "zoom") || mlt_properties_exists(p, "motion_blur");
}
static inline void warp_v2_read_settings(mlt_properties p, warp_snapshot *snapshot)
{
    int legacy = warp_v2_is_legacy(p);
    double zoom = mlt_properties_exists(p, "zoom") ? mlt_properties_get_double(p, "zoom") : 3;
    if (!isfinite(zoom))
        zoom = 3;
    zoom = fmax(1, fmin(12, zoom));
    double blur = mlt_properties_exists(p, "motion_blur")
                      ? mlt_properties_get_double(p, "motion_blur")
                      : .6;
    if (!isfinite(blur))
        blur = .6;
    const char *edge = mlt_properties_get(p, "warp_edge");
    snapshot->mirror = !edge || strcmp(edge, "clamp");
    for (int i = 0; i < WARP_PARAMETER_COUNT; ++i) {
        char key[64];
        snprintf(key, sizeof(key), "warp_%s", warp_parameters[i].key);
        double fallback = warp_parameters[i].value;
        if (legacy) {
            if (i == 1)
                fallback = zoom;
            if (i == 2)
                fallback = 1 / zoom;
            if (i == 4)
                fallback = blur;
        }
        double value = mlt_properties_exists(p, key) ? mlt_properties_get_double(p, key) : fallback;
        if (!isfinite(value))
            value = fallback;
        snapshot->values[i] = fmax(warp_parameters[i].minimum,
                                   fmin(warp_parameters[i].maximum, value));
    }
}
int warp_v2_render(const unsigned char *source,
                   unsigned char *output,
                   int w,
                   int h,
                   const warp_snapshot *settings);
#endif
