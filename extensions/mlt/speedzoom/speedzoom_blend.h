/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SPEEDZOOM_BLEND_H
#define SPEEDZOOM_BLEND_H
#include <framework/mlt.h>
#include <math.h>

#define SPEEDZOOM_BLEND_PROPERTY "warp_blend_frames"

static inline int speedzoom_blend_read(mlt_properties properties)
{
    double value = mlt_properties_get_double(properties, SPEEDZOOM_BLEND_PROPERTY);
    return isfinite(value) ? (int) floor(fmax(0, fmin(20, value)) + .5) : 0;
}

/* Requested number of partially mixed frames, centered at the existing cut.
 * Even windows straddle the A/B frame boundary; odd windows center on cut.
 * Preserve pure first/last frames and shorten symmetrically near either edge. */
static inline double speedzoom_blend_weight(double frame, double length, double cut,
                                             int requested, int *effective)
{
    int count = requested;
    if (count < 0) count = 0;
    if (count > 20) count = 20;
    while (count && (length < 3 || cut - count / 2 < 1
                     || cut + (count - 1) / 2 > length - 2))
        --count;
    if (effective) *effective = count;
    if (!count) return frame >= cut;
    const double t = fmax(0, fmin(1, (frame - (cut - count / 2) + .5) / count));
    return t * t * (3 - 2 * t);
}

/* The warp kernel returns straight RGBA. Mix coverage and premultiplied color
 * together so transparent RGB cannot create fringes. Output may alias a or b. */
static inline void speedzoom_blend_rgba(const unsigned char *a, const unsigned char *b,
                                         unsigned char *output, int pixels, double weight)
{
    for (int i = 0; i < pixels; ++i) {
        double aa = (1 - weight) * a[4 * i + 3], ab = weight * b[4 * i + 3];
        double alpha = aa + ab;
        for (int c = 0; c < 3; ++c)
            output[4 * i + c] = alpha > 0
                ? (unsigned char) floor((aa * a[4 * i + c] + ab * b[4 * i + c]) / alpha + .5)
                : 0;
        output[4 * i + 3] = (unsigned char) floor(alpha + .5);
    }
}
#endif
