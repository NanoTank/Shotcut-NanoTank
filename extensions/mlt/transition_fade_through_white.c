/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#include <framework/mlt.h>
#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

enum { WHITE_SCALE = 65535 };

static int transition_color(mlt_transition transition)
{
    const char *hex = mlt_properties_get(MLT_TRANSITION_PROPERTIES(transition), "fade_color");
    if (!hex || strlen(hex) != 7 || hex[0] != '#'
        || strspn(hex + 1, "0123456789abcdefABCDEF") != 6)
        return 0xffffff;
    return (int) strtoul(hex + 1, NULL, 16);
}

static int get_image(mlt_frame frame, uint8_t **image, mlt_image_format *format,
                     int *width, int *height, int writable)
{
    (void) writable;
    const unsigned int weight = mlt_frame_pop_service_int(frame);
    const unsigned int rgb = mlt_frame_pop_service_int(frame);
    const unsigned int target[] = {rgb >> 16, (rgb >> 8) & 255, rgb & 255};
    *format = mlt_image_rgba;
    const int error = mlt_frame_get_image(frame, image, format, width, height, 0);
    if (error)
        return error;
    if (*format != mlt_image_rgba || !*image || *width <= 0 || *height <= 0
        || (int64_t) *width * *height > INT_MAX / 4)
        return 1;

    const int size = *width * *height * 4;
    uint8_t *output = mlt_pool_alloc(size);
    if (!output)
        return 1;
    const uint8_t *source = *image;
    const unsigned int targetAlpha = weight * 255;
    for (int i = 0; i < size; i += 4) {
        // Interpolate premultiplied colors, then return straight RGBA to MLT.
        const unsigned int sourceAlpha = source[i + 3] * (WHITE_SCALE - weight);
        const unsigned int alpha = sourceAlpha + targetAlpha;
        for (int c = 0; c < 3; ++c)
            output[i + c] = (source[i + c] * sourceAlpha + target[c] * targetAlpha + alpha / 2)
                            / alpha;
        // Keep the virtual peak unsampled even after rounding to RGBA8.
        if (output[i] == target[0] && output[i + 1] == target[1] && output[i + 2] == target[2]) {
            if (rgb == 0xffffff) {
                // Preserve the original white transition's quantization.
                output[i] = output[i + 1] = output[i + 2] = 254;
            } else {
                for (int c = 0; c < 3; ++c)
                    output[i + c] += (source[i + c] > target[c]) - (source[i + c] < target[c]);
            }
        }
        output[i + 3] = (alpha + WHITE_SCALE / 2) / WHITE_SCALE;
    }
    mlt_frame_set_image(frame, output, size, mlt_pool_release);
    mlt_frame_set_alpha(frame, NULL, 0, NULL);
    *image = output;
    return 0;
}

static mlt_frame process(mlt_transition transition, mlt_frame a, mlt_frame b)
{
    const int64_t in = mlt_transition_get_in(transition);
    const int64_t last = (int64_t) mlt_transition_get_out(transition) - in;
    const int64_t frame = (int64_t) mlt_frame_get_position(a) - in;
    if (frame <= 0 || last <= 0)
        return a;
    if (frame >= last)
        return b;

    // Place the peak halfway between the last A sample and the first B sample.
    // For odd lengths one phase gets one extra sample while both keep their endpoint.
    const int64_t firstB = (last + 1) / 2;
    const bool incoming = frame >= firstB;
    const double peak = firstB - 0.5;
    const double distance = incoming ? (frame - peak) / (last - peak)
                                     : (peak - frame) / peak;
    // Approach and leave the peak with zero slope.
    int weight = (int) ((1.0 - distance * sqrt(distance)) * WHITE_SCALE + 0.5);
    if (weight == WHITE_SCALE)
        weight = WHITE_SCALE - 1;
    if (weight <= 0)
        return incoming ? b : a;
    mlt_frame selected = incoming ? b : a;
    mlt_frame_push_service_int(selected, transition_color(transition));
    mlt_frame_push_service_int(selected, weight);
    mlt_frame_push_get_image(selected, get_image);
    return selected;
}

void *fade_through_white_create(mlt_profile profile, mlt_service_type type,
                                const char *id, const void *arg)
{
    (void) profile;
    (void) type;
    (void) id;
    (void) arg;
    mlt_transition transition = mlt_transition_new();
    if (transition) {
        transition->process = process;
        mlt_properties_set_int(MLT_TRANSITION_PROPERTIES(transition), "_transition_type", 1);
    }
    return transition;
}
