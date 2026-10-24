/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#include "warp_v2.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>

typedef struct
{
    float *pixels;
    int w, h;
} level;
static double clamp(double x, double lo, double hi)
{
    return fmax(lo, fmin(hi, x));
}
static double scale_at(const warp_snapshot *s, double at, double *fov)
{
    const double *v = s->values;
    double span = fmin(s->incoming ? s->length - 1 - s->cut : s->cut,
                       v[s->incoming ? 12 : 11] * (s->length - 1));
    double lead = s->incoming ? span * v[13] : 0;
    double p = clamp((at - (s->incoming ? s->cut - lead : s->cut - span)) / (span + lead), 0, 1);
    double q = s->incoming ? p : 1 - p;
    double sharp = 3 * cbrt(q) * cbrt(q) - 2 * q;
    if (!s->incoming)
        sharp = 1 - sharp;
    double shaped = (1 - v[s->incoming ? 8 : 7]) * p + v[s->incoming ? 8 : 7] * sharp;
    double lp = clamp((at - (s->incoming ? s->cut : s->cut - span)) / span, 0, 1);
    double smooth = lp * lp * (3 - 2 * lp);
    *fov = v[6] * v[5] * (s->incoming ? 1 - smooth : smooth);
    int base = s->incoming ? 2 : 0;
    return v[base] + (v[base + 1] - v[base]) * shaped;
}
static double coordinate(double x, int size, int mirror)
{
    if (mirror) {
        double r = fmod(x + .5, 2.0 * size);
        if (r < 0)
            r += 2.0 * size;
        x = (r < size ? r : 2.0 * size - r) - .5;
    }
    return clamp(x, 0, size - 1);
}
static void tap(const level *l, double x, double y, int mirror, double result[4])
{
    x = coordinate(x, l->w, mirror);
    y = coordinate(y, l->h, mirror);
    int x0 = (int) x, y0 = (int) y, x1 = x0 + 1 < l->w ? x0 + 1 : x0;
    int y1 = y0 + 1 < l->h ? y0 + 1 : y0;
    double fx = x - x0, fy = y - y0;
    for (int c = 0; c < 4; ++c)
        result[c] = (1 - fy)
                        * ((1 - fx) * l->pixels[4 * (y0 * l->w + x0) + c]
                           + fx * l->pixels[4 * (y0 * l->w + x1) + c])
                    + fy
                          * ((1 - fx) * l->pixels[4 * (y1 * l->w + x0) + c]
                             + fx * l->pixels[4 * (y1 * l->w + x1) + c]);
}
typedef struct
{
    level *levels;
    int top, w, h, samples;
    double scales[48], lod[48], focal;
    const warp_snapshot *settings;
    unsigned char *output;
} warp_job;
static int render_rows(int id, int index, int jobs, void *cookie)
{
    (void) id;
    warp_job *j = cookie;
    int start, count = mlt_slices_size_slice(jobs, index, j->h, &start);
    for (int y = start; y < start + count; ++y)
        for (int x = 0; x < j->w; ++x) {
            double dx = x - (j->w - 1) * .5, dy = y - (j->h - 1) * .5;
            if (j->focal > 0) {
                double r = hypot(dx, dy), ratio = r > 0 ? j->focal * atan(r / j->focal) / r : 1;
                dx *= ratio;
                dy *= ratio;
            }
            double total[4] = {0};
            for (int n = 0; n < j->samples; ++n) {
                double xx = dx / j->scales[n], yy = dy / j->scales[n];
                int low = (int) j->lod[n], high = low < j->top ? low + 1 : low;
                double mix = j->lod[n] - low, a[4], b[4];
                level *l = &j->levels[low];
                tap(l,
                    (xx + j->w * .5) * l->w / j->w - .5,
                    (yy + j->h * .5) * l->h / j->h - .5,
                    j->settings->mirror,
                    a);
                if (mix > 0) {
                    l = &j->levels[high];
                    tap(l,
                        (xx + j->w * .5) * l->w / j->w - .5,
                        (yy + j->h * .5) * l->h / j->h - .5,
                        j->settings->mirror,
                        b);
                } else
                    for (int c = 0; c < 4; ++c)
                        b[c] = a[c];
                for (int c = 0; c < 4; ++c)
                    total[c] += a[c] * (1 - mix) + b[c] * mix;
            }
            unsigned char *dst = j->output + 4 * (y * j->w + x);
            for (int c = 0; c < 3; ++c)
                dst[c] = (unsigned char)
                    clamp(floor((total[3] > 0 ? total[c] / total[3] : 0) * 255 + .5), 0, 255);
            dst[3] = (unsigned char) clamp(floor(total[3] / j->samples * 255 + .5), 0, 255);
        }
    return 0;
}
int warp_v2_render(
    const unsigned char *source, unsigned char *output, int w, int h, const warp_snapshot *s)
{
    if (w <= 0 || h <= 0 || (int64_t) w * h > INT_MAX / 16)
        return 1;
    level levels[8] = {{0}};
    double minimum = 1;
    for (int i = 0; i < 4; ++i)
        minimum = fmin(minimum, s->values[i]);
    int top = (int) clamp(ceil(log2(1 / minimum)), 0, 7), error = 1;
    levels[0] = (level){malloc((size_t) w * h * 4 * sizeof(float)), w, h};
    if (!levels[0].pixels)
        goto done;
    for (int i = 0; i < w * h; ++i) {
        float alpha = source[4 * i + 3] / 255.0f;
        for (int c = 0; c < 3; ++c)
            levels[0].pixels[4 * i + c] = source[4 * i + c] / 255.0f * alpha;
        levels[0].pixels[4 * i + 3] = alpha;
    }
    for (int n = 1; n <= top; ++n) {
        level *prev = &levels[n - 1], *l = &levels[n];
        l->w = (prev->w + 1) / 2;
        l->h = (prev->h + 1) / 2;
        l->pixels = malloc((size_t) l->w * l->h * 4 * sizeof(float));
        if (!l->pixels)
            goto done;
        for (int y = 0; y < l->h; ++y)
            for (int x = 0; x < l->w; ++x)
                for (int c = 0; c < 4; ++c) {
                    float sum = 0;
                    for (int dy = 0; dy < 2; ++dy)
                        for (int dx = 0; dx < 2; ++dx) {
                            int xx = 2 * x + dx < prev->w ? 2 * x + dx : prev->w - 1;
                            int yy = 2 * y + dy < prev->h ? 2 * y + dy : prev->h - 1;
                            sum += prev->pixels[4 * (yy * prev->w + xx) + c];
                        }
                    l->pixels[4 * (y * l->w + x) + c] = sum * .25f;
                }
    }
    double fov, unused;
    scale_at(s, s->frame, &fov);
    double first = s->frame + s->values[10] * s->values[4] / 360;
    double lo = fmax(s->incoming ? s->cut : 0, first);
    double hi = fmin(s->incoming ? s->length : s->cut, first + s->values[9] * s->values[4] / 360);
    int samples = (s->values[9] * s->values[4] == 0 || s->frame <= 0 || s->frame >= s->length - 1
                   || hi <= lo)
                      ? 1
                      : 48;
    warp_job job = {.levels = levels,
                    .top = top,
                    .w = w,
                    .h = h,
                    .samples = samples,
                    .focal = fov > 0 ? s->values[14] * (w * .5) / tan(fov * acos(-1) / 360) : 0,
                    .settings = s,
                    .output = output};
    for (int n = 0; n < samples; ++n) {
        double at = samples == 1 ? s->frame : lo + (n + .5) * (hi - lo) / samples;
        job.scales[n] = scale_at(s, at, &unused);
        job.lod[n] = clamp(log2(1 / job.scales[n]), 0, top);
    }
    if (h < 128)
        render_rows(0, 0, 1, &job);
    else
        mlt_slices_run_normal(8, render_rows, &job);
    error = 0;
done:
    for (int n = 0; n < 8; ++n)
        free(levels[n].pixels);
    return error;
}
