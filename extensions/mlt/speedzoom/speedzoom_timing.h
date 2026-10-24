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
// Spatial shutter span (log zoom units), driven by zoom units per second.
// Match both one-sided peak speeds at the cut without a temporal blur window.
static inline double speedzoom_blur(
    int64_t position, int64_t in, int64_t out, double point, double amount, double zoom, double fps)
{
    if (!isfinite(amount))
        amount = 0.6;
    if (!isfinite(zoom))
        zoom = 3.0;
    if (!isfinite(fps) || fps <= 0)
        fps = 25.0;
    amount = fmax(0.0, fmin(1.0, amount));
    zoom = fmax(1.0, fmin(12.0, zoom));
    if (out - in < 2 || position <= in || position >= out || amount == 0 || zoom == 1)
        return 0;
    int64_t peak = (int64_t) floor(speedzoom_normalize_switch_point(point) * (out - in) + 0.5);
    if (peak < 1)
        peak = 1;
    if (peak > out - in - 1)
        peak = out - in - 1;
    double left = peak / fps, right = (out - in - peak) / fps;
    double phase = position - in <= peak ? left : right;
    double t = position - in <= peak ? (position - in) / (double) peak
                                     : (out - position) / (double) (out - in - peak);
    double phase_speed = 2.0 * (zoom - 1.0) / phase;
    double cut_speed = 2.0 * (zoom - 1.0) / fmin(left, right);
    // Start with the actual derivative of the quadratic zoom, then smoothly
    // match the faster phase's peak. This keeps asymmetric cuts continuous.
    double speed = t * ((1 - t) * phase_speed + t * cut_speed);
    return amount * 2.5 * speed / (speed + 4.0);
}
static inline int speedzoom_blur_samples(double span)
{
    int samples = (int) ceil(4.0 + 8.0 * span);
    return samples < 4 ? 4 : samples > 24 ? 24 : samples;
}
#endif
