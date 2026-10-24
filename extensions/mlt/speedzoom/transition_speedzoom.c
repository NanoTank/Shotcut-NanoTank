#include "speedzoom_timing.h"
#include <framework/mlt.h>
#include <limits.h>
#include <stdio.h>
/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */

typedef struct
{
    double scale, blur;
    int outgoing;
} animation;

typedef struct
{
    const uint8_t *source;
    uint8_t *output;
    int width, height, opaque;
    int samples;
    float reciprocal[24];
} blur_job;

// Adaptive, bounded shutter samples, fused with zoom. Disjoint row slices share only
// immutable input; accumulation order is fixed, independent of worker scheduling.
static int render_blur(int id, int index, int jobs, void *cookie)
{
    (void) id;
    const blur_job *job = cookie;
    int start;
    int count = mlt_slices_size_slice(jobs, index, job->height, &start);
    const float cx = (job->width - 1) * 0.5f, cy = (job->height - 1) * 0.5f;
    for (int y = start; y < start + count; ++y) {
        float sy[24], fy[24];
        int row0[24], row1[24];
        for (int sample = 0; sample < job->samples; ++sample) {
            sy[sample] = (y - cy) * job->reciprocal[sample] + cy;
            int y0 = (int) sy[sample];
            row0[sample] = y0 * job->width;
            row1[sample] = (y0 + 1 < job->height ? y0 + 1 : y0) * job->width;
            fy[sample] = sy[sample] - y0;
        }
        for (int x = 0; x < job->width; ++x) {
            float alpha = 0.0f, colors[3] = {0, 0, 0};
            for (int sample = 0; sample < job->samples; ++sample) {
                float sx = (x - cx) * job->reciprocal[sample] + cx;
                int x0 = (int) sx, x1 = x0 + 1 < job->width ? x0 + 1 : x0;
                float fx = sx - x0;
                const uint8_t *p[4] = {job->source + 4 * (row0[sample] + x0),
                                       job->source + 4 * (row0[sample] + x1),
                                       job->source + 4 * (row1[sample] + x0),
                                       job->source + 4 * (row1[sample] + x1)};
                float weights[4] = {(1 - fx) * (1 - fy[sample]),
                                    fx * (1 - fy[sample]),
                                    (1 - fx) * fy[sample],
                                    fx * fy[sample]};
                for (int i = 0; i < 4; ++i) {
                    float a = weights[i] * (job->opaque ? 1.0f : p[i][3]);
                    if (!job->opaque)
                        alpha += a;
                    for (int c = 0; c < 3; ++c)
                        colors[c] += a * p[i][c];
                }
            }
            uint8_t *dst = job->output + 4 * (y * job->width + x);
            float reciprocal_alpha = job->opaque ? 1.0f / job->samples
                                     : alpha > 0 ? 1.0f / alpha
                                                 : 0;
            for (int c = 0; c < 3; ++c)
                dst[c] = (uint8_t) fminf(255.0f, colors[c] * reciprocal_alpha + 0.5f);
            dst[3] = job->opaque ? 255 : (uint8_t) fminf(255.0f, alpha / job->samples + 0.5f);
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
    if (stored->blur > 0.0) {
        blur_job job
            = {*image, output, *width, *height, 1, speedzoom_blur_samples(stored->blur), {0}};
        // Most video is opaque. One scan avoids needless alpha products at every
        // shutter tap, while transparent input retains full premultiplied math.
        for (int pixel = 0; pixel < size / 4; ++pixel) {
            if ((*image)[4 * pixel + 3] != 255) {
                job.opaque = 0;
                break;
            }
        }
        for (int sample = 0; sample < job.samples; ++sample) {
            double shutter = stored->blur * sample / (job.samples - 1);
            // Sample earlier zoom positions: larger source radii for zoom-in,
            // smaller radii for zoom-out. Never sample
            // outside the source: even zooms close to 1 keep valid edge pixels.
            job.reciprocal[sample] = fmin(1.0, exp(stored->outgoing ? shutter : -shutter) / scale);
        }
        if (*height < 128)
            render_blur(0, 0, 1, &job);
        else
            mlt_slices_run_normal(8, render_blur, &job);
    } else {
        // MLT's packed RGBA contract has width * 4 stride; conversion is owned by MLT.
        // Interpolate premultiplied colors to avoid fringes around transparent pixels.
        for (int y = 0; y < *height; ++y) {
            double sy = (y - (*height - 1) * 0.5) / scale + (*height - 1) * 0.5;
            int y0 = (int) sy, y1 = y0 + 1 < *height ? y0 + 1 : y0;
            double fy = sy - y0;
            for (int x = 0; x < *width; ++x) {
                double sx = (x - (*width - 1) * 0.5) / scale + (*width - 1) * 0.5;
                int x0 = (int) sx, x1 = x0 + 1 < *width ? x0 + 1 : x0;
                double fx = sx - x0;
                const uint8_t *p[4] = {*image + 4 * (y0 * *width + x0),
                                       *image + 4 * (y0 * *width + x1),
                                       *image + 4 * (y1 * *width + x0),
                                       *image + 4 * (y1 * *width + x1)};
                double weights[4] = {(1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy};
                double alpha = 0.0, colors[3] = {0, 0, 0};
                for (int i = 0; i < 4; ++i) {
                    alpha += weights[i] * p[i][3];
                    for (int c = 0; c < 3; ++c)
                        colors[c] += weights[i] * p[i][3] * p[i][c];
                }
                uint8_t *dst = output + 4 * (y * *width + x);
                for (int c = 0; c < 3; ++c)
                    dst[c] = alpha > 0 ? (uint8_t) (colors[c] / alpha + 0.5) : 0;
                dst[3] = (uint8_t) (alpha + 0.5);
            }
        }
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
            snapshot->scale = scale;
            const mlt_profile profile = mlt_service_profile(MLT_TRANSITION_SERVICE(transition));
            snapshot->blur = speedzoom_blur(position,
                                            in,
                                            out,
                                            point,
                                            mlt_properties_get_double(properties, "motion_blur"),
                                            mlt_properties_get_double(properties, "zoom"),
                                            profile ? mlt_profile_fps(profile) : 25.0);
            snapshot->outgoing = selected == a_frame;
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
