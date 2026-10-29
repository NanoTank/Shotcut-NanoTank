#include "speedzoom_timing.h"
#include "speedzoom_blend.h"
#include "warp_v2.h"
#include <framework/mlt.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */

static int get_warp_image(mlt_frame frame,
                          uint8_t **image,
                          mlt_image_format *format,
                          int *width,
                          int *height,
                          int writable)
{
    (void) writable;
    const warp_snapshot *snapshot = mlt_frame_pop_service(frame);
    *format = mlt_image_rgba;
    int error = mlt_frame_get_image(frame, image, format, width, height, 0);
    if (error)
        return error;
    if (*format != mlt_image_rgba || *width <= 0 || *height <= 0
        || (int64_t) *width * *height > INT_MAX / 16)
        return 1;
    int size = *width * *height * 4;
    uint8_t *output = mlt_pool_alloc(size);
    if (!output)
        return 1;
    if (warp_v2_render(*image, output, *width, *height, snapshot)) {
        mlt_pool_release(output);
        return 1;
    }
    mlt_frame_set_image(frame, output, size, mlt_pool_release);
    *image = output;
    return 0;
}

typedef struct
{
    warp_snapshot selected, other;
    mlt_frame other_frame;
    double weight;
    int selected_b;
} blend_snapshot;

static void close_blend_snapshot(void *data)
{
    blend_snapshot *snapshot = data;
    if (snapshot->other_frame)
        mlt_frame_close(snapshot->other_frame);
    mlt_pool_release(snapshot);
}

static int get_blend_image(mlt_frame frame, uint8_t **image, mlt_image_format *format,
                           int *width, int *height, int writable)
{
    (void) writable;
    const blend_snapshot *snapshot = mlt_frame_pop_service(frame);
    *format = mlt_image_rgba;
    int error = mlt_frame_get_image(frame, image, format, width, height, 0);
    if (error) return error;
    if (*format != mlt_image_rgba || *width <= 0 || *height <= 0
        || (int64_t) *width * *height > INT_MAX / 16)
        return 1;
    int size = *width * *height * 4;
    uint8_t *selected = mlt_pool_alloc(size), *other = mlt_pool_alloc(size);
    if (!selected || !other) {
        if (selected) mlt_pool_release(selected);
        if (other) mlt_pool_release(other);
        return 1;
    }
    error = warp_v2_render(*image, selected, *width, *height, &snapshot->selected);
    uint8_t *other_image = *image;
    if (!error && snapshot->other_frame) {
        int other_width = *width, other_height = *height;
        mlt_image_format other_format = mlt_image_rgba;
        error = mlt_frame_get_image(snapshot->other_frame, &other_image, &other_format,
                                    &other_width, &other_height, 0);
        if (other_format != mlt_image_rgba || other_width != *width || other_height != *height)
            error = 1;
    }
    if (!error)
        error = warp_v2_render(other_image, other, *width, *height, &snapshot->other);
    if (error) {
        mlt_pool_release(selected);
        mlt_pool_release(other);
        return error;
    }
    speedzoom_blend_rgba(snapshot->selected_b ? other : selected,
                         snapshot->selected_b ? selected : other,
                         selected, *width * *height, snapshot->weight);
    mlt_pool_release(other);
    mlt_frame_set_image(frame, selected, size, mlt_pool_release);
    *image = selected;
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
    const int blend_frames = speedzoom_blend_read(properties);
    if (blend_frames && out - in >= 2) {
        const double cut = fmax(1, fmin(out - in - 1,
                                        floor(speedzoom_normalize_switch_point(point) * (out - in) + .5)));
        const double frame = fmax(0, fmin(out - in, position - in));
        const double weight = speedzoom_blend_weight(frame, out - in + 1, cut, blend_frames, NULL);
        if (weight > 0 && weight < 1) {
            blend_snapshot *snapshot = mlt_pool_alloc(sizeof(*snapshot));
            if (!snapshot) return selected;
            memset(snapshot, 0, sizeof(*snapshot));
            snapshot->selected_b = selected == b_frame;
            snapshot->weight = weight;
            snapshot->selected.length = out - in + 1;
            snapshot->selected.cut = cut;
            snapshot->selected.incoming = snapshot->selected_b;
            /* Keep current source images; hold each warp at its cut-side peak
             * across the opposite phase instead of extrapolating its geometry. */
            snapshot->selected.frame = snapshot->selected_b ? fmax(frame, cut) : fmin(frame, cut);
            warp_v2_read_settings(properties, &snapshot->selected);
            snapshot->other = snapshot->selected;
            snapshot->other.incoming = !snapshot->selected_b;
            snapshot->other.frame = snapshot->other.incoming ? fmax(frame, cut) : fmin(frame, cut);
            mlt_frame partner = snapshot->selected_b ? a_frame : b_frame;
            if (partner != selected) {
                snapshot->other_frame = partner;
                mlt_properties_inc_ref(MLT_FRAME_PROPERTIES(partner));
            }
            char key[64];
            snprintf(key, sizeof(key), "_speedzoom_blend_%p", (void *) snapshot);
            mlt_properties_set_data(MLT_FRAME_PROPERTIES(selected), key, snapshot,
                                    sizeof(*snapshot), close_blend_snapshot, NULL);
            mlt_frame_push_service(selected, snapshot);
            mlt_frame_push_get_image(selected, get_blend_image);
            return selected;
        }
    }
    /* Zero and frames outside the blend window use the original render path. */
    if (out - in >= 2) {
        warp_snapshot *snapshot = mlt_pool_alloc(sizeof(*snapshot));
        if (!snapshot)
            return selected;
        snapshot->length = out - in + 1;
        snapshot->frame = fmax(0, fmin(out - in, position - in));
        snapshot->cut = fmax(1,
                             fmin(out - in - 1,
                                  floor(speedzoom_normalize_switch_point(point) * (out - in) + .5)));
        snapshot->incoming = selected == b_frame;
        warp_v2_read_settings(properties, snapshot);
        char key[64];
        snprintf(key, sizeof(key), "_speedzoom_warp_%p", (void *) snapshot);
        mlt_properties_set_data(MLT_FRAME_PROPERTIES(selected),
                                key,
                                snapshot,
                                sizeof(*snapshot),
                                mlt_pool_release,
                                NULL);
        mlt_frame_push_service(selected, snapshot);
        mlt_frame_push_get_image(selected, get_warp_image);
        return selected;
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
    mlt_properties_set_int(properties, "speedzoom_version", 2);
    mlt_properties_set_int(properties, SPEEDZOOM_BLEND_PROPERTY, 0);
    return transition;
}
