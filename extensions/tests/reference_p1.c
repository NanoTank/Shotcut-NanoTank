// Frozen P1 implementation for pixel-exact blur-off regression tests only.
#define speedzoom_transition_create speedzoom_p1_create
#include "speedzoom_timing.h"
#include <framework/mlt.h>
#include <limits.h>
#include <stdio.h>
/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */

static int get_image(mlt_frame frame,
                     uint8_t **image,
                     mlt_image_format *format,
                     int *width,
                     int *height,
                     int writable)
{
    (void) writable;
    double *stored = mlt_frame_pop_service(frame);
    const double scale = *stored;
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
        double *snapshot = mlt_pool_alloc(sizeof(double));
        if (snapshot) {
            *snapshot = scale;
            char key[64];
            snprintf(key, sizeof(key), "_speedzoom_scale_%p", (void *) snapshot);
            mlt_properties_set_data(MLT_FRAME_PROPERTIES(selected),
                                    key,
                                    snapshot,
                                    sizeof(double),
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
    return transition;
}
