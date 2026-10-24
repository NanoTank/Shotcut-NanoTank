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
// Exposure half-width in frames. Bound it by elapsed zoom motion, not by an
// independent spatial radius. No interior exposure reaches the 1x endpoint.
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
    if (out - in < 2 || position <= in || position >= out || zoom == 1 || amount == 0)
        return 0;
    const double from_outer = speedzoom_use_b_frame(position, in, out, point)
                                  ? (double) (out - position)
                                  : (double) (position - in);
    return amount * fmin(0.45 * fps, 0.25 * from_outer);
}
// Continuous counterpart of the UNCHANGED P1 integer-frame curve, solely for
// simulated shutter times. Callers constrain time to one valid zoom phase.
static inline double speedzoom_sample_scale(
    double position, int64_t in, int64_t out, double point, double zoom)
{
    if (!isfinite(zoom))
        zoom = 3.0;
    zoom = fmax(1.0, fmin(12.0, zoom));
    if (out - in < 2)
        return 1;
    int64_t peak = (int64_t) floor(speedzoom_normalize_switch_point(point) * (out - in) + 0.5);
    if (peak < 1)
        peak = 1;
    if (peak > out - in - 1)
        peak = out - in - 1;
    double t = position - in <= peak ? (position - in) / peak
                                     : (out - position) / (out - in - peak);
    t = fmax(0.0, fmin(1.0, t));
    return 1 + (zoom - 1) * t * t;
}
static inline int speedzoom_blur_samples(double span)
{
    int samples = (int) ceil(4 + 24 * span);
    return samples < 4 ? 4 : samples > 24 ? 24 : samples;
}
typedef struct
{
    double scale;
    int samples;
    double reciprocal[24], weight[24];
} speedzoom_shutter;

static inline speedzoom_shutter speedzoom_make_shutter(
    int64_t position, int64_t in, int64_t out, double point, double amount, double zoom, double fps)
{
    speedzoom_shutter result = {0};
    result.scale = speedzoom_scale(position, in, out, point, zoom);
    const double half = speedzoom_blur(position, in, out, point, amount, zoom, fps);
    if (half == 0)
        return result;
    int64_t peak = (int64_t) floor(speedzoom_normalize_switch_point(point) * (out - in) + 0.5);
    if (peak < 1)
        peak = 1;
    if (peak > out - in - 1)
        peak = out - in - 1;
    const int use_b = speedzoom_use_b_frame(position, in, out, point);
    const double phase_in = use_b ? in + peak : in, phase_out = use_b ? out : in + peak;
    // Shift the complete exposure inside the phase at the cut. Never clamp
    // individual scales or sample the other clip/another zoom phase.
    const double start = fmax(phase_in, fmin(position - half, phase_out - 2 * half));
    const double end = start + 2 * half;
    const double first = speedzoom_sample_scale(start, in, out, point, zoom);
    const double last = speedzoom_sample_scale(end, in, out, point, zoom);
    result.samples = speedzoom_blur_samples(fabs(log(last / first)));
    result.reciprocal[0] = 1 / result.scale;
    result.weight[0] = 0.55; // The current P1 geometry must remain the dominant core.
    for (int i = 1; i < result.samples; ++i) {
        const double time = start + (end - start) * (i - 1) / (result.samples - 2);
        result.reciprocal[i] = 1 / speedzoom_sample_scale(time, in, out, point, zoom);
        result.weight[i] = 0.45 / (result.samples - 1);
    }
    return result;
}
#endif
