/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
/* Focused native parity driver: frame-varying A/B RGBA streams, snapshot isolation. */
#include "speedzoom_timing.h"
#include "warp_v2.h"
#include <assert.h>
#include <framework/mlt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef WARP_APPROVED_RENDER
int approved_warp_v2_render(const unsigned char *, unsigned char *, int, int, const warp_snapshot *);
#endif
int main(int argc, char **argv)
{
    assert(argc >= 8);
    int w = atoi(argv[2]), h = atoi(argv[3]), count = atoi(argv[4]);
    assert(w > 0 && h > 0 && count >= 1);
    mlt_factory_init(argv[1]);
    mlt_profile profile = mlt_profile_init("atsc_720p_30");
    mlt_transition transition = mlt_factory_transition(profile, "speedzoom_transition", NULL);
    assert(transition);
    mlt_properties props = MLT_TRANSITION_PROPERTIES(transition);
    mlt_properties_set(props, "warp_style", "ae-warp-v2");
    for (int i = 8; i < argc; ++i) {
        char *equal = strchr(argv[i], '=');
        assert(equal);
        *equal = 0;
        mlt_properties_set(props, argv[i], equal + 1);
    }
    mlt_transition_set_in_and_out(transition, 0, count - 1);
    FILE *a = fopen(argv[5], "rb"), *b = fopen(argv[6], "rb"), *out = fopen(argv[7], "wb");
    assert(a && b && out);
    size_t size = (size_t) w * h * 4;
    unsigned char *saved[2] = {malloc(size), malloc(size)};
    for (int n = 0; n < count; ++n) {
        mlt_frame frames[2];
        unsigned char *sources[2];
        for (int f = 0; f < 2; ++f) {
            frames[f] = mlt_frame_init(NULL);
            unsigned char *pixels = mlt_pool_alloc((int) size);
            assert(fread(pixels, 1, size, f ? b : a) == size);
            memcpy(saved[f], pixels, size);
            sources[f] = pixels;
            mlt_frame_set_image(frames[f], pixels, (int) size, NULL);
            mlt_properties p = MLT_FRAME_PROPERTIES(frames[f]);
            mlt_properties_set_int(p, "format", mlt_image_rgba);
            mlt_properties_set_int(p, "width", w);
            mlt_properties_set_int(p, "height", h);
            mlt_frame_set_position(frames[f], n);
        }
#ifdef WARP_APPROVED_RENDER
        const double point = mlt_properties_get_double(props, "switch_point");
        const int incoming = speedzoom_use_b_frame(n, 0, count - 1, point);
        mlt_frame result = frames[incoming];
        if (count >= 3) {
            warp_snapshot snapshot = {0};
            warp_v2_read_settings(props, &snapshot);
            snapshot.frame = n;
            snapshot.length = count;
            snapshot.cut = fmax(1, fmin(count - 2, floor(point * (count - 1) + .5)));
            snapshot.incoming = incoming;
            unsigned char *oracle = mlt_pool_alloc((int) size);
            assert(oracle);
            assert(!approved_warp_v2_render(sources[incoming], oracle, w, h, &snapshot));
            mlt_frame_set_image(result, oracle, (int) size, mlt_pool_release);
        }
#else
        mlt_frame result = mlt_transition_process(transition, frames[0], frames[1]);
#endif
        // A delayed image request must retain the parameters from process().
        const char *old = mlt_properties_get(props, "warp_fov");
        char value[128];
        snprintf(value, sizeof(value), "%s", old ? old : "160");
        mlt_properties_set_double(props, "warp_fov", 0);
        unsigned char *pixels = NULL;
        mlt_image_format format = mlt_image_rgba;
        int width = w, height = h;
        assert(!mlt_frame_get_image(result, &pixels, &format, &width, &height, 0));
        assert(width == w && height == h && format == mlt_image_rgba);
        assert(fwrite(pixels, 1, size, out) == size);
        mlt_properties_set(props, "warp_fov", value);
        for (int f = 0; f < 2; ++f)
            assert(!memcmp(saved[f], sources[f], size));
        mlt_frame_close(frames[0]);
        mlt_frame_close(frames[1]);
        mlt_pool_release(sources[0]);
        mlt_pool_release(sources[1]);
    }
    free(saved[0]);
    free(saved[1]);
    fclose(a);
    fclose(b);
    fclose(out);
    mlt_transition_close(transition);
    mlt_profile_close(profile);
    mlt_factory_close();
    return 0;
}
