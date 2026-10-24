/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SPEEDZOOM_TIMING_H
#define SPEEDZOOM_TIMING_H
#include <math.h>
#include <stdint.h>
static inline double speedzoom_normalize_switch_point(double value)
{
    if (!isfinite(value))
        return 0.5;
    if (value < 0.0)
        return 0.0;
    if (value > 1.0)
        return 1.0;
    return value;
}
static inline int speedzoom_use_b_frame(int64_t position,
                                        int64_t in,
                                        int64_t out,
                                        double switch_point)
{
    if (out < in)
        return position >= in;
    const int64_t count = out - in + 1;
    if (count <= 1)
        return 1;
    if (count == 2)
        return position >= out;
    const double point = speedzoom_normalize_switch_point(switch_point);
    int64_t switch_frame = (int64_t) floor(point * (double) (count - 1) + 0.5);
    if (switch_frame < 1)
        switch_frame = 1;
    if (switch_frame > count - 2)
        switch_frame = count - 2;
    return (position - in) >= switch_frame;
}
static inline double speedzoom_scale(
    int64_t position, int64_t in, int64_t out, double point, double zoom)
{
    if (!isfinite(zoom))
        zoom = 3.0;
    zoom = fmax(1.0, fmin(12.0, zoom));
    if (out - in < 2)
        return 1.0;
    int64_t peak = (int64_t) floor(speedzoom_normalize_switch_point(point) * (out - in) + 0.5);
    if (peak < 1)
        peak = 1;
    if (peak > out - in - 1)
        peak = out - in - 1;
    double t = position - in <= peak ? (double) (position - in) / peak
                                     : (double) (out - position) / (out - in - peak);
    t = fmax(0.0, fmin(1.0, t));
    // Quadratic acceleration into the cut, deceleration out of it.
    return 1.0 + (zoom - 1.0) * t * t;
}
// Raised cosine in a duration-relative window; endpoints always stay sharp.
static inline double speedzoom_blur(
    int64_t position, int64_t in, int64_t out, double point, double amount)
{
    if (!isfinite(amount))
        amount = 0.6;
    amount = fmax(0.0, fmin(1.0, amount));
    if (out - in < 2 || position <= in || position >= out || amount == 0.0)
        return 0.0;
    int64_t peak = (int64_t) floor(speedzoom_normalize_switch_point(point) * (out - in) + 0.5);
    if (peak < 1)
        peak = 1;
    if (peak > out - in - 1)
        peak = out - in - 1;
    const double distance = fabs((double) (position - in - peak)) / (0.2 * (out - in));
    if (distance >= 1.0)
        return 0.0;
    return amount * (0.5 + 0.5 * cos(3.14159265358979323846 * distance));
}
#endif
