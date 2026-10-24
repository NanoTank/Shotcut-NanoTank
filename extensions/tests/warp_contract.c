/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
/* Frozen native reference plus default, presets, custom and old XML-property contract. */
#include "warp_v2.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int approved_warp_v2_render(const unsigned char *, unsigned char *, int, int, const warp_snapshot *);
int main(int argc, char **argv)
{
    assert(argc == 2 || argc == 4);
    mlt_factory_init(argv[1]);
    mlt_profile profile = mlt_profile_init("atsc_720p_30");
    const int w = argc == 4 ? atoi(argv[2]) : 65, h = argc == 4 ? atoi(argv[3]) : 37;
    assert(w > 0 && h > 0);
    const int size = w * h * 4;
    unsigned char *source = malloc(size), *expected = malloc(size);
    assert(source && expected);
    for (int variant = 0; variant < 7; ++variant) {
        mlt_transition t = mlt_factory_transition(profile, "speedzoom_transition", NULL);
        assert(t);
        mlt_properties p = MLT_TRANSITION_PROPERTIES(t);
        /* Independent approved constants; never replace with candidate defaults. */
        warp_snapshot s
            = {{1, 3, .25, 1, 1, 1, 160, 1, 1, 360, -180, .4, .4, .1, .6867574625}, 0, 26, 13, 0, 1};
        if (variant == 1) {
            s.values[1] = 1.8;
            s.values[2] = .65;
            s.values[4] = s.values[5] = .5;
            s.values[6] = 140;
            s.values[7] = s.values[8] = .65;
        }
        if (variant == 2) {
            s.values[1] = 8;
            s.values[2] = .125;
            s.values[6] = 174;
            s.values[9] = 720;
            s.values[10] = -360;
        }
        if (variant == 3) {
            s.values[0] = .8;
            s.values[1] = 6;
            s.values[2] = .2;
            s.values[3] = 1.2;
            s.values[4] = .6;
            s.values[5] = .7;
            s.cut = 6;
            s.mirror = 0;
        }
        if (variant >= 4) {
            /* Legacy migration: explicit version 1, absent version with old
             * properties, and V1 with blur zero. No legacy renderer permitted. */
            if (variant != 5)
                mlt_properties_set_int(p, "speedzoom_version", 1);
            mlt_properties_set_double(p, "zoom", 4.5);
            mlt_properties_set_double(p, "motion_blur", variant == 6 ? 0 : .85);
            if (variant == 4)
                mlt_properties_set(p, "warp_style", "legacy");
            s.values[1] = 4.5;
            s.values[2] = 1 / 4.5;
            s.values[4] = variant == 6 ? 0 : .85;
        } else if (variant > 0) {
            mlt_properties_set(p, "warp_style", "ae-warp-v2");
            /* Include stale historical attributes: v2 must win. */
            mlt_properties_set_double(p, "zoom", 12);
            mlt_properties_set_double(p, "motion_blur", 0);
            for (int i = 0; i < WARP_PARAMETER_COUNT; ++i) {
                char key[64];
                snprintf(key, sizeof(key), "warp_%s", warp_parameters[i].key);
                mlt_properties_set_double(p, key, s.values[i]);
            }
            mlt_properties_set(p, "warp_edge", s.mirror ? "mirror" : "clamp");
        }
        mlt_properties_set_double(p, "switch_point", variant == 3 ? .25 : .5);
        mlt_transition_set_in_and_out(t, 0, 25);
        for (int request = 0; request < 26; ++request) {
            const int n = (request * 7) % 26; // deterministic nonsequential seeks
            mlt_frame frames[2];
            s.frame = n;
            s.incoming = n >= s.cut;
            for (int f = 0; f < 2; ++f) {
                unsigned char *pixels = mlt_pool_alloc(size);
                for (int i = 0; i < size; ++i)
                    pixels[i] = (i * 37 + i / 157 + n * 11 + f * 29) % 256;
                if (f == s.incoming)
                    memcpy(source, pixels, size);
                frames[f] = mlt_frame_init(NULL);
                mlt_frame_set_position(frames[f], n);
                mlt_frame_set_image(frames[f], pixels, size, mlt_pool_release);
                mlt_properties fp = MLT_FRAME_PROPERTIES(frames[f]);
                mlt_properties_set_int(fp, "format", mlt_image_rgba);
                mlt_properties_set_int(fp, "width", w);
                mlt_properties_set_int(fp, "height", h);
            }
            assert(!approved_warp_v2_render(source, expected, w, h, &s));
            mlt_frame result = mlt_transition_process(t, frames[0], frames[1]);
            unsigned char *actual = NULL;
            mlt_image_format format = mlt_image_rgba;
            int width = w, height = h;
            assert(!mlt_frame_get_image(result, &actual, &format, &width, &height, 0));
            assert(format == mlt_image_rgba && width == w && height == h);
            assert(!memcmp(actual, expected, size));
            mlt_frame_close(frames[0]);
            mlt_frame_close(frames[1]);
        }
        mlt_transition_close(t);
        printf("PASS frozen native pixels: case %d, all 26 RGBA frames byte-identical\n", variant);
    }
    free(source);
    free(expected);
    mlt_profile_close(profile);
    mlt_factory_close();
}
