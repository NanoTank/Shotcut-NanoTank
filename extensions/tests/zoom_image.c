/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#include "speedzoom_timing.h"
#include <assert.h>
#include <framework/mlt.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static void check(
    mlt_transition transition, int w, int h, int n, int count, double point, double zoom)
{
    mlt_frame frames[2] = {mlt_frame_init(NULL), mlt_frame_init(NULL)};
    int size = w * h * 4;
    uint8_t *source[2];
    for (int f = 0; f < 2; ++f) {
        source[f] = mlt_pool_alloc(size);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                uint8_t *p = source[f] + 4 * (y * w + x);
                p[0] = x * 200 / w;
                p[1] = y * 200 / h;
                p[2] = f * 200;
                p[3] = 255;
            }
        mlt_frame_set_image(frames[f], source[f], size, NULL);
        mlt_properties props = MLT_FRAME_PROPERTIES(frames[f]);
        mlt_properties_set_int(props, "format", mlt_image_rgba);
        mlt_properties_set_int(props, "width", w);
        mlt_properties_set_int(props, "height", h);
        mlt_frame_set_position(frames[f], n);
    }
    mlt_transition_set_in_and_out(transition, 0, count - 1);
    mlt_properties_set_double(MLT_TRANSITION_PROPERTIES(transition), "switch_point", point);
    mlt_properties_set_double(MLT_TRANSITION_PROPERTIES(transition), "zoom", zoom);
    int b = speedzoom_use_b_frame(n, 0, count - 1, point);
    mlt_frame output = mlt_transition_process(transition, frames[0], frames[1]);
    // Parameters may change before a worker requests the already produced frame.
    mlt_properties_set_double(MLT_TRANSITION_PROPERTIES(transition), "zoom", 1);
    uint8_t *pixels = NULL;
    mlt_image_format format = mlt_image_rgba;
    int width = w, height = h;
    assert(!mlt_frame_get_image(output, &pixels, &format, &width, &height, 0));
    double scale = speedzoom_scale(n, 0, count - 1, point, zoom);
    assert(format == mlt_image_rgba && width == w && height == h);
    // Independent affine ramp oracle across the entire image, including edges.
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            double sx = (x - (w - 1) * 0.5) / scale + (w - 1) * 0.5;
            double sy = (y - (h - 1) * 0.5) / scale + (h - 1) * 0.5;
            uint8_t *p = pixels + 4 * (y * w + x);
            assert(fabs(p[0] - sx * 200 / w) < 1.6);
            assert(fabs(p[1] - sy * 200 / h) < 1.6);
            assert(p[2] == b * 200 && p[3] == 255);
        }
    if (scale > 1)
        assert(pixels != source[b]);
    for (int f = 0; f < 2; ++f)
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const uint8_t *p = source[f] + 4 * (y * w + x);
                assert(p[0] == x * 200 / w && p[1] == y * 200 / h);
                assert(p[2] == f * 200 && p[3] == 255);
            }
    mlt_frame_close(frames[0]);
    mlt_frame_close(frames[1]);
    mlt_pool_release(source[0]);
    mlt_pool_release(source[1]);
}
static void check_alpha(mlt_transition transition)
{
    mlt_frame a = mlt_frame_init(NULL), b = mlt_frame_init(NULL);
    uint8_t *source = mlt_pool_alloc(12);
    const uint8_t input[12] = {255, 0, 0, 0, 0, 255, 0, 255, 0, 255, 0, 255};
    memcpy(source, input, 12);
    mlt_frame_set_image(b, source, 12, mlt_pool_release);
    mlt_properties p = MLT_FRAME_PROPERTIES(b);
    mlt_properties_set_int(p, "format", mlt_image_rgba);
    mlt_properties_set_int(p, "width", 3);
    mlt_properties_set_int(p, "height", 1);
    mlt_frame_set_position(a, 1);
    mlt_transition_set_in_and_out(transition, 0, 2);
    mlt_properties_set_double(MLT_TRANSITION_PROPERTIES(transition), "switch_point", 0.5);
    mlt_properties_set_double(MLT_TRANSITION_PROPERTIES(transition), "zoom", 3);
    mlt_frame output = mlt_transition_process(transition, a, b);
    uint8_t *image = NULL;
    mlt_image_format format = mlt_image_rgba;
    int w = 3, h = 1;
    assert(!mlt_frame_get_image(output, &image, &format, &w, &h, 0));
    assert(image[0] == 0 && image[1] == 255 && image[2] == 0 && image[3] == 170);
    assert(image[7] == 255 && image[11] == 255);
    // Repeated requests must return the cached transformed image.
    uint8_t *again = NULL;
    assert(!mlt_frame_get_image(output, &again, &format, &w, &h, 0));
    assert(again == image);
    mlt_frame_close(a);
    mlt_frame_close(b);
}

int main(int argc, char **argv)
{
    assert(argc == 2 && mlt_factory_init(argv[1]));
    mlt_profile profile = mlt_profile_init("atsc_1080p_25");
    mlt_transition transition = mlt_factory_transition(profile, "speedzoom_transition", NULL);
    assert(transition);
    mlt_properties_set_double(MLT_TRANSITION_PROPERTIES(transition), "motion_blur", 0);
    check_alpha(transition);
    clock_t start = clock();
    for (int count = 1; count <= 60; ++count) {
        if (count > 3 && count != 25 && count != 30 && count != 50 && count != 60)
            continue;
        for (int pct = 0; pct <= 100; pct += 25)
            for (int z = 1; z <= 12; z += (z == 1 ? 2 : 9))
                for (int i = 0; i < count; ++i)
                    check(transition, 33, 19, (i * 17) % count, count, pct / 100.0, z);
    }
    for (int fps = 25; fps <= 60; ++fps) {
        if (fps != 25 && fps != 30 && fps != 50 && fps != 60)
            continue;
        for (int factor = 1; factor <= 2; ++factor)
            check(transition, 1920 * factor, 1080 * factor, fps / 2, fps + 1, 0.5, 3);
    }
    printf("PASS: pixel oracle, seeks, short transitions, HD/4K; CPU %.3fs\n",
           (double) (clock() - start) / CLOCKS_PER_SEC);
    mlt_transition_close(transition);
    mlt_profile_close(profile);
    mlt_factory_close();
}
