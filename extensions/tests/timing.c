/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#include "speedzoom_timing.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
static void expect_switch(int64_t in, int64_t out, double point, int64_t first_b)
{
    for (int64_t pos = in; pos <= out; ++pos)
        assert(speedzoom_use_b_frame(pos, in, out, point) == (pos >= first_b));
}
int main(void)
{
    for (int fps = 25; fps <= 60; ++fps) {
        if (fps != 25 && fps != 30 && fps != 50 && fps != 60)
            continue;
        for (int z = 1; z <= 12; ++z) {
            for (int pct = 25; pct <= 75; pct += 25) {
                int peak = (int) floor(pct / 100.0 * (fps - 1) + 0.5);
                assert(speedzoom_scale(0, 0, fps - 1, pct / 100.0, z) == 1.0);
                assert(speedzoom_scale(peak, 0, fps - 1, pct / 100.0, z) == z);
                assert(speedzoom_scale(fps - 1, 0, fps - 1, pct / 100.0, z) == 1.0);
            }
        }
    }
    assert(speedzoom_scale(0, 0, 0, 0.5, 12) == 1.0);
    assert(speedzoom_scale(1, 0, 1, 0.5, 12) == 1.0);
    for (int fps = 25; fps <= 60; ++fps) {
        if (fps != 25 && fps != 30 && fps != 50 && fps != 60)
            continue;
        for (int pct = 0; pct <= 100; pct += 25) {
            int count = 3 * fps, peak = (int) floor(pct / 100.0 * (count - 1) + 0.5);
            if (peak < 1)
                peak = 1;
            if (peak > count - 2)
                peak = count - 2;
            for (int z = 1; z <= 12; ++z)
                for (int n = 0; n < count; ++n) {
                    double base = speedzoom_scale(n + 100, 100, count - 1 + 100, pct / 100.0, z);
                    assert(speedzoom_sample_scale(n + 100, 100, count - 1 + 100, pct / 100.0, z)
                           == base);
                    speedzoom_shutter sh = speedzoom_make_shutter(n + 100,
                                                                  100,
                                                                  count - 1 + 100,
                                                                  pct / 100.0,
                                                                  1,
                                                                  z,
                                                                  fps);
                    assert(sh.scale == base);
                    assert(speedzoom_make_shutter(n, 0, count - 1, pct / 100.0, 0, z, fps).active
                           == 0);
                    if (n == 0 || n == count - 1 || z == 1) {
                        assert(sh.active == 0);
                        continue;
                    }
                    assert(sh.active && isfinite(sh.span) && sh.span > 0);
                    assert(sh.gain == 1);
                    assert(sh.dissolve > 0 && sh.dissolve <= 1);
                    if (n == peak)
                        assert(sh.dissolve == 1);
                    for (int r = 1; r <= 100; ++r) {
                        double radius = r / 100.0;
                        assert(speedzoom_warp_radius(radius, sh.span, 1) <= radius);
                        assert(speedzoom_warp_radius(radius, sh.span, 0) >= radius);
                        assert(speedzoom_warp_radius(radius, sh.span, 0) <= 1);
                    }
                    assert(sh.outward == (n < peak));
                    assert(sh.span < 2.7 * log(z) + 1e-12);
                    speedzoom_shutter weak = speedzoom_make_shutter(n + 100,
                                                                    100,
                                                                    count - 1 + 100,
                                                                    pct / 100.0,
                                                                    0.6,
                                                                    z,
                                                                    fps);
                    assert(weak.span < sh.span && weak.gain < sh.gain);
                }
        }
        int peak = (int) floor((3 * fps - 1) * 0.5 + 0.5);
        speedzoom_shutter strong = speedzoom_make_shutter(peak, 0, 3 * fps - 1, 0.5, 1, 8, fps);
        assert(strong.span > 2); // Extreme, long spatial trails at the cut.
    }
    for (int count = 1; count <= 3; ++count) {
        assert(speedzoom_make_shutter(0, 0, count - 1, 0.5, 1, 8, 25).active == 0);
        assert(speedzoom_make_shutter(count - 1, 0, count - 1, 0.5, 1, 8, 25).active == 0);
    }
    expect_switch(100, 124, 0.5, 112);
    expect_switch(100, 124, 0.0, 101);
    expect_switch(100, 124, 1.0, 123);
    expect_switch(100, 124, -20.0, 101);
    expect_switch(100, 124, 20.0, 123);
    expect_switch(100, 124, NAN, 112);
    expect_switch(100, 124, INFINITY, 112);
    expect_switch(0, 1, 0.0, 1);
    expect_switch(0, 1, 1.0, 1);
    expect_switch(0, 0, 0.5, 0);
    expect_switch(10, 12, 0.5, 11);
    assert(speedzoom_use_b_frame(102, 100, 124, 0.5) == 0);
    assert(speedzoom_use_b_frame(122, 100, 124, 0.5) == 1);
    assert(speedzoom_use_b_frame(102, 100, 124, 0.5) == 0);
    puts("PASS: frame-exact switch points, short durations and seek");
    return 0;
}
