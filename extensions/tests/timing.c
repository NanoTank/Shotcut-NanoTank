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
    for (int count = 1; count <= 61; ++count) {
        for (int pct = 0; pct <= 100; pct += 25) {
            int peak = (int) floor(pct / 100.0 * (count - 1) + 0.5);
            if (peak < 1)
                peak = 1;
            if (peak > count - 2)
                peak = count - 2;
            assert(speedzoom_blur(0, 0, count - 1, pct / 100.0, 1) == 0);
            assert(speedzoom_blur(count - 1, 0, count - 1, pct / 100.0, 1) == 0);
            for (int n = 0; n < count; ++n) {
                double actual = speedzoom_blur(n, 0, count - 1, pct / 100.0, 0.6);
                if (count < 3)
                    assert(actual == 0);
                else {
                    double d = fabs((double) (n - peak)) / (0.2 * (count - 1));
                    double expected = n == 0 || n == count - 1 || d >= 1
                                          ? 0
                                          : 0.6 * (1 + cos(3.14159265358979323846 * d)) / 2;
                    assert(fabs(actual - expected) < 1e-14);
                    if (n == peak)
                        assert(actual == 0.6);
                }
            }
        }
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
