/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
/* Independent approved warp kernels plus rational smoothstep/coverage oracle. */
#include "warp_v2.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

int approved_warp_v2_render(const unsigned char *, unsigned char *, int, int, const warp_snapshot *);
static void closed(void *p) { ++*(int *) p; }

static long double weight_at(int n, int length, int cut, double requested)
{
    int count = isfinite(requested) ? (int) floor(fmax(0, fmin(20, requested)) + .5) : 0;
    while (count && (length < 3 || cut - count / 2 < 1 || cut + (count - 1) / 2 >= length - 1))
        --count;
    if (!count) return n >= cut;
    int start = cut - count / 2;
    if (n < start) return 0;
    if (n >= start + count) return 1;
    long double k = 2 * (n - start) + 1, d = 2 * count;
    return k * k * (3 * d - 2 * k) / (d * d * d);
}

static void check(mlt_profile profile, int length, double point, double blend, int extreme,
                   int n, int width, int height, int same)
{
    const int size = width * height * 4;
    int cut = (int) floor(fmax(0, fmin(1, point)) * (length - 1) + .5);
    if (length >= 3) cut = (int) fmax(1, fmin(length - 2, cut));
    else cut = length - 1;
    const int incoming = n >= cut;
    const long double weight = length < 3 ? incoming : weight_at(n, length, cut, blend);
    unsigned char *source[2] = {malloc(size), malloc(size)};
    unsigned char *expected[2] = {malloc(size), malloc(size)};
    int closes[2] = {0};
    mlt_frame frames[2];
    for (int side = 0; side < 2; ++side) {
        for (int i = 0; i < size; ++i)
            source[side][i] = (i * 37 + i / 11 + n * 19 + side * 73) % 256;
        // Fully transparent hidden color, fractional alpha, and opaque coverage.
        for (int i = 0; i < width * height; ++i)
            source[side][4 * i + 3] = i % 3 == 0 ? 0 : i % 3 == 1 ? 127 : 255;
        if (same && side) memcpy(source[side], source[0], size);
        frames[side] = mlt_frame_init(NULL);
        unsigned char *image = mlt_pool_alloc(size);
        memcpy(image, source[side], size);
        mlt_frame_set_image(frames[side], image, size, mlt_pool_release);
        mlt_frame_set_position(frames[side], n + 17);
        mlt_properties props = MLT_FRAME_PROPERTIES(frames[side]);
        mlt_properties_set_int(props, "width", width);
        mlt_properties_set_int(props, "height", height);
        mlt_properties_set_int(props, "format", mlt_image_rgba);
        mlt_properties_set_data(props, "close_probe", &closes[side], 0, closed, NULL);
    }
    if (same) { mlt_frame_close(frames[1]); frames[1] = frames[0]; }
    warp_snapshot settings = {{1, 3, .25, 1, 1, 1, 160, 1, 1, 360, -180, .4, .4, .1, .6867574625},
                              n, length, cut, 0, 1};
    if (extreme) {
        settings.values[1] = 8; settings.values[2] = .125; settings.values[6] = 174;
        settings.values[9] = 720; settings.values[10] = -360;
    }
    mlt_transition transition = mlt_factory_transition(profile, "speedzoom_transition", NULL);
    assert(transition);
    mlt_transition_set_in_and_out(transition, 17, 17 + length - 1);
    mlt_properties props = MLT_TRANSITION_PROPERTIES(transition);
    mlt_properties_set_double(props, "switch_point", point);
    mlt_properties_set_double(props, "warp_blend_frames", blend);
    for (int i = 0; i < WARP_PARAMETER_COUNT; ++i) {
        char key[64]; snprintf(key, sizeof(key), "warp_%s", warp_parameters[i].key);
        mlt_properties_set_double(props, key, settings.values[i]);
    }
    for (int side = 0; side < 2; ++side) {
        settings.incoming = side;
        settings.frame = weight > 0 && weight < 1 ? (side ? fmax(n, cut) : fmin(n, cut)) : n;
        if (length >= 3)
            assert(!approved_warp_v2_render(source[side], expected[side], width, height, &settings));
        else memcpy(expected[side], source[side], size);
    }
    mlt_frame result = mlt_transition_process(transition, frames[0], frames[1]);
    int selected = result == frames[1];
    mlt_properties_set_double(props, "warp_fov", 0);
    mlt_properties_set_int(props, "warp_blend_frames", 0);
    mlt_transition_close(transition); // Snapshots must outlive the service itself.
    if (!same) mlt_frame_close(frames[!selected]); // Partner must remain alive until rendering.
    unsigned char *actual = NULL;
    mlt_image_format format = mlt_image_rgba;
    int w = width, h = height;
    assert(!mlt_frame_get_image(result, &actual, &format, &w, &h, 0));
    assert(w == width && h == height && format == mlt_image_rgba);
    if (weight == 0 || weight == 1) {
        assert(!memcmp(actual, expected[weight == 1], size));
    } else {
        for (int i = 0; i < width * height; ++i) {
            long double a = (1 - weight) * expected[0][4*i+3], b = weight * expected[1][4*i+3];
            for (int c = 0; c < 4; ++c) {
                long double value = c == 3 ? a + b : a + b > 0
                    ? (a * expected[0][4*i+c] + b * expected[1][4*i+c]) / (a + b) : 0;
                assert(abs(actual[4*i+c] - (int) floorl(value + .5L)) <= 1);
            }
        }
    }
    // Repeated image reads must not apply another warp or blend.
    unsigned char *again = NULL;
    assert(!mlt_frame_get_image(result, &again, &format, &w, &h, 0));
    assert(!memcmp(actual, again, size));
    mlt_frame_close(result);
    assert(closes[0] == 1 && closes[1] == 1);
    for (int i = 0; i < 2; ++i) { free(source[i]); free(expected[i]); }
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    mlt_factory_init(argv[1]);
    mlt_profile profile = mlt_profile_init("atsc_720p_30");
    const int fps[] = {25, 30, 50, 60}, blends[] = {0, 3, 5, 8, 12, 20};
    int checks = 0;
    for (int f = 0; f < 4; ++f) {
        profile->frame_rate_num = fps[f]; profile->frame_rate_den = 1;
        for (int preset = 0; preset < 2; ++preset)
            for (int p = 1; p <= 3; ++p)
                for (int b = 0; b < 6; ++b) {
                    int cut = (int) floor(p * .25 * (fps[f] - 1) + .5);
                    const int positions[] = {0, cut-10, cut-3, cut-1, cut, cut+1, cut+3, cut+10, fps[f]-1};
                    for (int i = 0; i < 9; ++i)
                        if (positions[i] >= 0 && positions[i] < fps[f]) {
                            check(profile, fps[f], p*.25, blends[b], preset, positions[i], 11, 7, 0);
                            ++checks;
                        }
                }
    }
    for (int length = 1; length <= 7; ++length)
        for (int p = 0; p <= 4; ++p)
            for (int n = 0; n < length; ++n) {
                check(profile, length, p*.25, 999, 1, n, 1, 1, 0); ++checks;
            }
    for (int i = 0; i < 3; ++i) {
        check(profile, 25, .5, i == 0 ? -1 : i == 1 ? NAN : 5, 1, 12, 11, 7, i == 2); ++checks;
    }
    printf("PASS: %d blend frames, independent alpha/warp oracle, bounds, snapshots and partner lifetime\n", checks);
    mlt_profile_close(profile); mlt_factory_close();
    return 0;
}
