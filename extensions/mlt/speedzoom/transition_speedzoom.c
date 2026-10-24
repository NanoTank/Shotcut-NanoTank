#include "speedzoom_timing.h"
#include <framework/mlt.h>
#include <limits.h>
#include <stdio.h>
/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */

typedef speedzoom_shutter animation;

// Streak buffers store premultiplied RGBA. A bounded recursive radial dilation
// transports actual image peaks without dividing their brightness by tap count.
typedef struct
{
    const uint8_t *source;
    uint8_t *output;
    int width, height;
    float cx, cy, factor, attenuation;
} streak_job;

// All operands in the pixel kernel are finite bounded coordinates/colors.
// Keep simple comparisons inline instead of calling libm per pixel. No fast-math
// compiler flags: P1 arithmetic and deterministic interpolation remain unchanged.
static inline float maximum(float a, float b)
{
    return a > b ? a : b;
}
static inline float minimum(float a, float b)
{
    return a < b ? a : b;
}

static void sample_rgba(const uint8_t *source, int width, int height, float x, float y, float out[4])
{
    x = maximum(0, minimum(width - 1, x));
    y = maximum(0, minimum(height - 1, y));
    int x0 = (int) x, y0 = (int) y;
    int x1 = x0 + 1 < width ? x0 + 1 : x0;
    int y1 = y0 + 1 < height ? y0 + 1 : y0;
    float fx = x - x0, fy = y - y0;
    for (int c = 0; c < 4; ++c)
        out[c] = (1 - fy)
                     * ((1 - fx) * source[4 * (y0 * width + x0) + c]
                        + fx * source[4 * (y0 * width + x1) + c])
                 + fy
                       * ((1 - fx) * source[4 * (y1 * width + x0) + c]
                          + fx * source[4 * (y1 * width + x1) + c]);
}

static int render_streak(int id, int index, int jobs, void *cookie)
{
    (void) id;
    const streak_job *job = cookie;
    int start;
    int count = mlt_slices_size_slice(jobs, index, job->height, &start);
    for (int y = start; y < start + count; ++y) {
        float sy = (y - job->cy) * job->factor + job->cy;
        for (int x = 0; x < job->width; ++x) {
            const uint8_t *src = job->source + 4 * (y * job->width + x);
            uint8_t *dst = job->output + 4 * (y * job->width + x);
            float sx = (x - job->cx) * job->factor + job->cx;
            float color[4] = {0};
            // Outside taps contribute nothing; never replicate border lights.
            if (sx >= 0 && sx <= job->width - 1 && sy >= 0 && sy <= job->height - 1)
                sample_rgba(job->source, job->width, job->height, sx, sy, color);
            for (int c = 0; c < 4; ++c) {
                int trail = (int) (color[c] * job->attenuation);
                dst[c] = src[c] > trail ? src[c] : trail;
            }
        }
    }
    return 0;
}

typedef struct
{
    uint8_t *image, *seed;
    const uint8_t *trail;
    int width, height, w, h;
    double gain, dissolve;
    float radial[1025];
} image_job;

static int seed_streak(int id, int index, int jobs, void *cookie)
{
    (void) id;
    image_job *job = cookie;
    int start;
    int count = mlt_slices_size_slice(jobs, index, job->h, &start);
    int width = job->width, height = job->height, w = job->w;
    uint8_t *image = job->image, *seed = job->seed;
    // Peak pooling preserves small real light sources at half resolution.
    for (int y = start; y < start + count; ++y)
        for (int x = 0; x < w; ++x) {
            uint8_t *dst = seed + 4 * (y * w + x);
            for (int c = 0; c < 4; ++c)
                dst[c] = 0;
            for (int dy = 0; dy < 2 && y * 2 + dy < height; ++dy)
                for (int dx = 0; dx < 2 && x * 2 + dx < width; ++dx) {
                    const uint8_t *p = image + 4 * ((y * 2 + dy) * width + x * 2 + dx);
                    for (int c = 0; c < 4; ++c) {
                        int value = c == 3 ? p[3] : (p[c] * p[3] + 127) / 255;
                        if (value > dst[c])
                            dst[c] = value;
                    }
                }
        }
    return 0;
}

static int composite_streak(int id, int index, int jobs, void *cookie)
{
    (void) id;
    image_job *job = cookie;
    int start;
    int count = mlt_slices_size_slice(jobs, index, job->height, &start);
    int width = job->width, height = job->height, w = job->w, h = job->h;
    uint8_t *image = job->image, *seed = job->seed;
    const uint8_t *input = job->trail;
    for (int y = start; y < start + count; ++y)
        for (int x = 0; x < width; ++x) {
            float trail[4], original[4];
            float sx = width == 1 ? 0 : x * 0.5f - 0.25f;
            float sy = height == 1 ? 0 : y * 0.5f - 0.25f;
            sample_rgba(input, w, h, sx, sy, trail);
            sample_rgba(seed, w, h, sx, sy, original);
            for (int c = 0; c < 4; ++c)
                trail[c] = maximum(0, trail[c] - original[c]) * job->gain / 255;
            // Premultiplied screen retains the complete current core. Subtracting
            // the seed prevents static pooling halos or invented uniform rays.
            float ta = maximum(trail[3], maximum(trail[0], maximum(trail[1], trail[2])));
            uint8_t *dst = image + 4 * (y * width + x);
            float alpha = dst[3] / 255.0f;
            float out_alpha = alpha + (1 - alpha) * ta;
            // The whole current image is advected along the zoom direction.
            // A compresses lookup radii (features shoot out); B expands them
            // (features pull in). Valid normalized radii avoid any border fill.
            float cx = (width - 1) * 0.5f, cy = (height - 1) * 0.5f;
            float dx = x - cx, dy = y - cy;
            float radius = maximum(width > 1 ? fabsf(dx) / cx : 0, height > 1 ? fabsf(dy) / cy : 0);
            float at = minimum(1024, radius * 1024);
            int index = (int) at;
            float mapped = job->radial[index];
            if (index < 1024)
                mapped += (job->radial[index + 1] - mapped) * (at - index);
            float ratio = radius > 0 ? mapped / radius : 0;
            float transported[4];
            sample_rgba(input,
                        w,
                        h,
                        width > 1 ? (cx + dx * ratio) * .5f - .25f : 0,
                        height > 1 ? (cy + dy * ratio) * .5f - .25f : 0,
                        transported);
            float target_alpha = transported[3] / 255;
            float final_alpha = out_alpha * (1 - job->dissolve) + target_alpha * job->dissolve;
            for (int c = 0; c < 3; ++c) {
                float base = dst[c] * alpha / 255;
                float color = base + (1 - base) * trail[c];
                color = color * (1 - job->dissolve) + transported[c] / 255 * job->dissolve;
                dst[c] = final_alpha > 0 ? (uint8_t) minimum(255, color / final_alpha * 255 + 0.5f)
                                         : 0;
            }
            dst[3] = (uint8_t) (final_alpha * 255 + 0.5f);
        }
    return 0;
}

static int add_streak(uint8_t *pixels, int width, int height, const animation *motion)
{
    const int w = (width + 1) / 2, h = (height + 1) / 2;
    const int size = w * h * 4;
    uint8_t *seed = mlt_pool_alloc(size), *one = mlt_pool_alloc(size), *two = mlt_pool_alloc(size);
    if (!seed || !one || !two) {
        mlt_pool_release(seed);
        mlt_pool_release(one);
        mlt_pool_release(two);
        return 1;
    }
    image_job image = {pixels, seed, NULL, width, height, w, h, motion->gain, motion->dissolve, {0}};
    // A small shared lookup table bounds the cost: no per-pixel transcendental.
    for (int i = 1; i <= 1024; ++i) {
        double radius = i / 1024.0;
        image.radial[i] = speedzoom_warp_radius(radius, motion->span, motion->outward);
    }
    if (h < 128)
        seed_streak(0, 0, 1, &image);
    else
        mlt_slices_run_normal(8, seed_streak, &image);
    int passes = (int) ceil(log2(1 + motion->span * fmax(width, height) / 8));
    passes = passes < 3 ? 3 : passes > 10 ? 10 : passes;
    const uint8_t *input = seed;
    uint8_t *output = one;
    for (int pass = 0; pass < passes; ++pass) {
        double step = motion->span * (1 << pass) / ((1 << passes) - 1);
        streak_job job = {input,
                          output,
                          w,
                          h,
                          width == 1 ? 0 : (width - 2) * 0.25f,
                          height == 1 ? 0 : (height - 2) * 0.25f,
                          exp((motion->outward ? 1 : -1) * step),
                          exp(-(1.6 - 0.7 * motion->gain * motion->gain) * step / motion->span)};
        if (h < 128)
            render_streak(0, 0, 1, &job);
        else
            mlt_slices_run_normal(8, render_streak, &job);
        input = output;
        output = output == one ? two : one;
    }
    image.trail = input;
    if (height < 128)
        composite_streak(0, 0, 1, &image);
    else
        mlt_slices_run_normal(8, composite_streak, &image);
    mlt_pool_release(seed);
    mlt_pool_release(one);
    mlt_pool_release(two);
    return 0;
}

typedef struct
{
    const uint8_t *source;
    uint8_t *output;
    int width, height;
    double scale;
} zoom_job;

static int render_zoom(int id, int index, int jobs, void *cookie)
{
    (void) id;
    const zoom_job *job = cookie;
    int start;
    int count = mlt_slices_size_slice(jobs, index, job->height, &start);
    const uint8_t *source = job->source;
    uint8_t *output = job->output;
    int width = job->width, height = job->height;
    double scale = job->scale;
    // MLT's packed RGBA contract has width * 4 stride; conversion is owned by MLT.
    // Interpolate premultiplied colors to avoid fringes around transparent pixels.
    for (int y = start; y < start + count; ++y) {
        double sy = (y - (height - 1) * 0.5) / scale + (height - 1) * 0.5;
        int y0 = (int) sy, y1 = y0 + 1 < height ? y0 + 1 : y0;
        double fy = sy - y0;
        for (int x = 0; x < width; ++x) {
            double sx = (x - (width - 1) * 0.5) / scale + (width - 1) * 0.5;
            int x0 = (int) sx, x1 = x0 + 1 < width ? x0 + 1 : x0;
            double fx = sx - x0;
            const uint8_t *p[4] = {source + 4 * (y0 * width + x0),
                                   source + 4 * (y0 * width + x1),
                                   source + 4 * (y1 * width + x0),
                                   source + 4 * (y1 * width + x1)};
            double weights[4] = {(1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy};
            double alpha = 0.0, colors[3] = {0, 0, 0};
            for (int i = 0; i < 4; ++i) {
                alpha += weights[i] * p[i][3];
                for (int c = 0; c < 3; ++c)
                    colors[c] += weights[i] * p[i][3] * p[i][c];
            }
            uint8_t *dst = output + 4 * (y * width + x);
            for (int c = 0; c < 3; ++c)
                dst[c] = alpha > 0 ? (uint8_t) (colors[c] / alpha + 0.5) : 0;
            dst[3] = (uint8_t) (alpha + 0.5);
        }
    }
    return 0;
}

static int get_image(mlt_frame frame,
                     uint8_t **image,
                     mlt_image_format *format,
                     int *width,
                     int *height,
                     int writable)
{
    (void) writable;
    const animation *stored = mlt_frame_pop_service(frame);
    const double scale = stored->scale;
    *format = mlt_image_rgba;
    int error = mlt_frame_get_image(frame, image, format, width, height, 0);
    if (error)
        return error;
    if (*format != mlt_image_rgba || *width <= 0 || *height <= 0
        || (int64_t) *width * *height > INT_MAX / 4)
        return 1;
    const int size = *width * *height * 4;
    uint8_t *output = mlt_pool_alloc(size);
    if (!output)
        return 1;
    zoom_job zoom = {*image, output, *width, *height, scale};
    if (*height < 128)
        render_zoom(0, 0, 1, &zoom);
    else
        mlt_slices_run_normal(8, render_zoom, &zoom);
    if (stored->active && add_streak(output, *width, *height, stored)) {
        mlt_pool_release(output);
        return 1;
    }
    mlt_frame_set_image(frame, output, size, mlt_pool_release);
    *image = output;
    return 0;
}
static mlt_frame process(mlt_transition transition, mlt_frame a_frame, mlt_frame b_frame)
{
    mlt_properties properties = MLT_TRANSITION_PROPERTIES(transition);
    const int64_t position = mlt_frame_get_position(a_frame);
    const int64_t in = mlt_transition_get_in(transition);
    const int64_t out = mlt_transition_get_out(transition);
    const double point = mlt_properties_get_double(properties, "switch_point");
    mlt_frame selected = speedzoom_use_b_frame(position, in, out, point) ? b_frame : a_frame;
    double scale
        = speedzoom_scale(position, in, out, point, mlt_properties_get_double(properties, "zoom"));
    if (scale > 1.0) {
        animation *snapshot = mlt_pool_alloc(sizeof(animation));
        if (snapshot) {
            const mlt_profile profile = mlt_service_profile(MLT_TRANSITION_SERVICE(transition));
            *snapshot = speedzoom_make_shutter(position,
                                               in,
                                               out,
                                               point,
                                               mlt_properties_get_double(properties, "motion_blur"),
                                               mlt_properties_get_double(properties, "zoom"),
                                               profile ? mlt_profile_fps(profile) : 25);
            char key[64];
            snprintf(key, sizeof(key), "_speedzoom_scale_%p", (void *) snapshot);
            mlt_properties_set_data(MLT_FRAME_PROPERTIES(selected),
                                    key,
                                    snapshot,
                                    sizeof(animation),
                                    mlt_pool_release,
                                    NULL);
            mlt_frame_push_service(selected, snapshot);
            mlt_frame_push_get_image(selected, get_image);
        }
    }
    return selected;
}
void *speedzoom_transition_create(mlt_profile profile,
                                  mlt_service_type type,
                                  const char *id,
                                  const void *arg)
{
    (void) profile;
    (void) type;
    (void) id;
    (void) arg;
    mlt_transition transition = mlt_transition_new();
    if (!transition)
        return NULL;
    transition->process = process;
    mlt_properties properties = MLT_TRANSITION_PROPERTIES(transition);
    mlt_properties_set_int(properties, "_transition_type", 1);
    mlt_properties_set_double(properties, "switch_point", 0.5);
    mlt_properties_set_int(properties, "speedzoom_version", 1);
    mlt_properties_set_double(properties, "zoom", 3.0);
    mlt_properties_set_double(properties, "motion_blur", 0.6);
    return transition;
}
