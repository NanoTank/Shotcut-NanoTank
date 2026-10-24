/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#include "warp_v2.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
int approved_warp_v2_render(const unsigned char *, unsigned char *, int, int, const warp_snapshot *);
static double seconds(clockid_t clock)
{
    struct timespec t;
    clock_gettime(clock, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}
int main(int argc, char **argv)
{
    assert(argc == 4);
    int w = atoi(argv[1]), h = atoi(argv[2]), fps = atoi(argv[3]);
    assert(w > 0 && h > 0 && fps > 0);
    size_t size = (size_t) w * h * 4;
    unsigned char *source = malloc(size), *a = malloc(size), *b = malloc(size);
    assert(source && a && b);
    for (size_t i = 0; i < size; ++i)
        source[i] = i % 4 == 3 ? 255 : (i * 37 + i / 157) % 256;
    warp_snapshot s = {0};
    for (int i = 0; i < WARP_PARAMETER_COUNT; ++i)
        s.values[i] = warp_parameters[i].value;
    s.values[1] = 8;
    s.values[2] = .125;
    s.values[6] = 174;
    s.values[9] = 720;
    s.values[10] = -360;
    s.length = floor(26.0 / 30 * fps + .5);
    s.cut = floor((s.length - 1) * .5 + .5);
    s.frame = s.cut - 1;
    s.mirror = 1;
    mlt_factory_init(NULL);
    // Warm both implementations and the MLT pool before the timed pair.
    assert(!approved_warp_v2_render(source, a, w, h, &s));
    assert(!warp_v2_render(source, b, w, h, &s));
    assert(!memcmp(a, b, size));
    double wall[2], cpu[2];
    for (int n = 0; n < 2; ++n) {
        double begin = seconds(CLOCK_MONOTONIC), c = seconds(CLOCK_PROCESS_CPUTIME_ID);
        assert(!(n ? warp_v2_render(source, b, w, h, &s)
                   : approved_warp_v2_render(source, a, w, h, &s)));
        wall[n] = seconds(CLOCK_MONOTONIC) - begin;
        cpu[n] = seconds(CLOCK_PROCESS_CPUTIME_ID) - c;
    }
    assert(!memcmp(a, b, size));
    printf("{\"width\":%d,\"height\":%d,\"fps\":%d,\"frames\":%.0f,\"frame\":%.0f,\"preset\":"
           "\"extreme\",\"reference_wall\":%.6f,\"reference_cpu\":%.6f,\"current_wall\":%.6f,"
           "\"current_cpu\":%.6f,\"pixel_identical\":true}\n",
           w,
           h,
           fps,
           s.length,
           s.frame,
           wall[0],
           cpu[0],
           wall[1],
           cpu[1]);
    free(source);
    free(a);
    free(b);
    mlt_factory_close();
}
