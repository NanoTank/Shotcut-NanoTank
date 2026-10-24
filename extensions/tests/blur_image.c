/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#include "speedzoom_timing.h"
#include <assert.h>
#include <framework/mlt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>
void *speedzoom_p1_create(mlt_profile, mlt_service_type, const char *, const void *);

static uint8_t *render(mlt_transition transition,
                       uint8_t *a,
                       uint8_t *b,
                       int w,
                       int h,
                       int n,
                       int count,
                       double point,
                       double zoom,
                       double blur)
{
    mlt_properties props = MLT_TRANSITION_PROPERTIES(transition);
    mlt_properties_set_double(props, "zoom", zoom);
    mlt_properties_set_double(props, "switch_point", point);
    mlt_properties_set_double(props, "motion_blur", blur);
    mlt_transition_set_in_and_out(transition, 0, count - 1);
    mlt_frame frames[2] = {mlt_frame_init(NULL), mlt_frame_init(NULL)};
    for (int i = 0; i < 2; ++i) {
        mlt_properties p = MLT_FRAME_PROPERTIES(frames[i]);
        mlt_properties_set_int(p, "format", mlt_image_rgba);
        mlt_properties_set_int(p, "width", w);
        mlt_properties_set_int(p, "height", h);
        mlt_frame_set_position(frames[i], n);
        mlt_frame_set_image(frames[i], i ? b : a, w * h * 4, NULL);
    }
    mlt_frame frame = mlt_transition_process(transition, frames[0], frames[1]);
    mlt_properties_set_double(props, "zoom", 1);
    mlt_properties_set_double(props, "motion_blur", 0);
    uint8_t *image = NULL;
    mlt_image_format format = mlt_image_rgba;
    int width = w, height = h;
    assert(!mlt_frame_get_image(frame, &image, &format, &width, &height, 0));
    assert(width == w && height == h && format == mlt_image_rgba);
    uint8_t *result = malloc(w * h * 4);
    assert(result);
    memcpy(result, image, w * h * 4);
    uint8_t *again = NULL;
    assert(!mlt_frame_get_image(frame, &again, &format, &width, &height, 0));
    assert(again == image);
    mlt_frame_close(frames[0]);
    mlt_frame_close(frames[1]);
    return result;
}
static double reference_scale(double time, int count, int peak, double zoom)
{
    double t = time <= peak ? time / peak : (count - 1 - time) / (count - 1 - peak);
    return 1 + (zoom - 1) * t * t;
}
static void oracle(const uint8_t *source,
                   const uint8_t *actual,
                   int w,
                   int h,
                   int n,
                   int count,
                   double point,
                   double zoom,
                   double strength)
{
    int peak = (int) floor(point * (count - 1) + 0.5);
    if (peak < 1)
        peak = 1;
    if (peak > count - 2)
        peak = count - 2;
    int b = n >= peak;
    double half = strength * fmin(0.45 * 25, 0.25 * (b ? count - 1 - n : n));
    double first = b ? peak : 0, last = b ? count - 1 : peak;
    double start = fmax(first, fmin(n - half, last - 2 * half)), end = start + 2 * half;
    int samples = (int) ceil(4
                             + 24
                                   * fabs(log(reference_scale(end, count, peak, zoom)
                                              / reference_scale(start, count, peak, zoom))));
    samples = samples < 4 ? 4 : samples > 24 ? 24 : samples;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            double alpha = 0, color[3] = {0, 0, 0};
            for (int sample = 0; sample < samples; ++sample) {
                double time = sample ? start + (end - start) * (sample - 1) / (samples - 2) : n;
                double shutter_weight = sample ? 0.45 / (samples - 1) : 0.55;
                double scale = reference_scale(time, count, peak, zoom);
                double sx = (x - (w - 1) * 0.5) / scale + (w - 1) * 0.5;
                double sy = (y - (h - 1) * 0.5) / scale + (h - 1) * 0.5;
                int x0 = (int) sx, y0 = (int) sy;
                for (int dy = 0; dy < 2; ++dy)
                    for (int dx = 0; dx < 2; ++dx) {
                        int xx = x0 + dx < w ? x0 + dx : x0, yy = y0 + dy < h ? y0 + dy : y0;
                        double weight = shutter_weight * (dx ? sx - x0 : 1 - sx + x0)
                                        * (dy ? sy - y0 : 1 - sy + y0);
                        const uint8_t *p = source + 4 * (yy * w + xx);
                        alpha += weight * p[3];
                        for (int c = 0; c < 3; ++c)
                            color[c] += weight * p[3] * p[c];
                    }
            }
            const uint8_t *p = actual + 4 * (y * w + x);
            assert(fabs(p[3] - alpha) < 0.501);
            for (int c = 0; c < 3; ++c)
                assert(fabs(p[c] - (alpha > 0 ? color[c] / alpha : 0)) < 0.502);
        }
}
static double marker_center(const uint8_t *image, int w)
{
    double sum = 0;
    int count = 0;
    for (int x = w / 2; x < w; ++x)
        if (image[4 * x] >= 128) {
            sum += x;
            ++count;
        }
    assert(count > 0);
    return sum / count;
}
static void early_zoom_test(mlt_transition current, mlt_transition p1)
{
    const int w = 961, h = 1;
    uint8_t source[w * 4];
    for (int x = 0; x < w; ++x) {
        source[4 * x] = source[4 * x + 1] = source[4 * x + 2] = x >= 576 && x <= 584 ? 255 : 0;
        source[4 * x + 3] = 255;
    }
    for (int strength = 60; strength <= 100; strength += 40) {
        double previous = 0;
        for (int n = 0; n < 19; ++n) {
            uint8_t *sharp = render(p1, source, source, w, h, n, 75, 0.5, 8, 0);
            uint8_t *blur = render(current, source, source, w, h, n, 75, 0.5, 8, strength / 100.0);
            double a = marker_center(sharp, w), b = marker_center(blur, w);
            assert(fabs(a - b) <= 2.0 && b >= previous);
            previous = b;
            free(sharp);
            free(blur);
        }
    }
}
static void test(mlt_transition current, mlt_transition p1, int w, int h, int opaque)
{
    int size = w * h * 4;
    uint8_t *a = malloc(size), *b = malloc(size), *saved = malloc(size * 2);
    assert(a && b && saved);
    for (int i = 0; i < size / 4; ++i) {
        a[4 * i] = (i * 47) % 256;
        a[4 * i + 1] = (i * 7) % 256;
        a[4 * i + 2] = 0;
        a[4 * i + 3] = opaque || i % 3 ? 255 : 0;
        b[4 * i] = 0;
        b[4 * i + 1] = (i * 13) % 256;
        b[4 * i + 2] = (i * 37) % 256;
        b[4 * i + 3] = opaque || i % 5 ? 255 : 0;
    }
    memcpy(saved, a, size);
    memcpy(saved + size, b, size);
    for (int count = 1; count <= 60; ++count) {
        if (h > 128 && count != 7)
            continue;
        if (count > 3 && count != 7 && count != 25 && count != 30 && count != 50 && count != 60)
            continue;
        for (int pct = 25; pct <= 75; pct += 25)
            for (int z = 1; z <= 12; z += (z == 1 ? 2 : z == 3 ? 3 : 6)) {
                for (int strength = 0; strength <= 100; strength += (strength == 0    ? 20
                                                                     : strength == 20 ? 40
                                                                                      : 40)) {
                    for (int i = 0; i < count; ++i) {
                        int n = (17 * i) % count;
                        double point = pct / 100.0, blur = strength / 100.0;
                        uint8_t *actual = render(current, a, b, w, h, n, count, point, z, blur);
                        double scale = speedzoom_scale(n, 0, count - 1, point, z);
                        double amount = speedzoom_blur(n, 0, count - 1, point, blur, z, 25);
                        if (amount == 0 || scale == 1) {
                            uint8_t *reference = render(p1, a, b, w, h, n, count, point, z, 0);
                            assert(!memcmp(actual, reference, size));
                            free(reference);
                        } else {
                            int use_b = speedzoom_use_b_frame(n, 0, count - 1, point);
                            oracle(use_b ? b : a, actual, w, h, n, count, point, z, blur);
                        }
                        free(actual);
                    }
                }
            }
    }
    assert(!memcmp(a, saved, size) && !memcmp(b, saved + size, size));
    free(a);
    free(b);
    free(saved);
}
static void benchmark(mlt_transition transition, int w, int h, int fps, double blur)
{
    uint8_t *source = malloc(w * h * 4);
    assert(source);
    for (int i = 0; i < w * h; ++i) {
        source[4 * i] = (i * 47) % 256;
        source[4 * i + 1] = (i * 13) % 256;
        source[4 * i + 2] = (i * 7) % 256;
        source[4 * i + 3] = 255;
    }
    mlt_properties props = MLT_TRANSITION_PROPERTIES(transition);
    mlt_properties_set_double(props, "motion_blur", blur);
    mlt_properties_set_double(props, "zoom", 8);
    mlt_profile profile = mlt_service_profile(MLT_TRANSITION_SERVICE(transition));
    profile->frame_rate_num = fps;
    profile->frame_rate_den = 1;
    mlt_properties_set_double(props, "switch_point", 0.5);
    mlt_transition_set_in_and_out(transition, 0, fps - 1);
    struct timespec begin, end, start, stop;
    double maximum = 0;
    int late = 0;
    clock_t cpu = clock();
    clock_gettime(CLOCK_MONOTONIC, &begin);
    for (int n = 0; n < fps; ++n) {
        mlt_frame a = mlt_frame_init(NULL), b = mlt_frame_init(NULL);
        for (int f = 0; f < 2; ++f) {
            mlt_frame frame = f ? b : a;
            mlt_properties p = MLT_FRAME_PROPERTIES(frame);
            mlt_properties_set_int(p, "format", mlt_image_rgba);
            mlt_properties_set_int(p, "width", w);
            mlt_properties_set_int(p, "height", h);
            mlt_frame_set_image(frame, source, w * h * 4, NULL);
            mlt_frame_set_position(frame, n);
        }
        clock_gettime(CLOCK_MONOTONIC, &start);
        mlt_frame frame = mlt_transition_process(transition, a, b);
        uint8_t *image = NULL;
        int width = w, height = h;
        mlt_image_format format = mlt_image_rgba;
        assert(!mlt_frame_get_image(frame, &image, &format, &width, &height, 0));
        clock_gettime(CLOCK_MONOTONIC, &stop);
        double elapsed = stop.tv_sec - start.tv_sec + (stop.tv_nsec - start.tv_nsec) / 1e9;
        if (elapsed > maximum)
            maximum = elapsed;
        if (elapsed > 1.0 / fps)
            ++late;
        mlt_frame_close(a);
        mlt_frame_close(b);
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    struct rusage usage;
    getrusage(RUSAGE_SELF, &usage);
    printf("{\"width\":%d,\"height\":%d,\"fps\":%d,\"blur\":%.1f,\"wall_seconds\":%.6f,"
           "\"cpu_seconds\":%.6f,\"peak_frame_ms\":%.3f,\"missed_frame_deadlines\":%d,\"process_"
           "peak_rss_kib\":%ld}\n",
           w,
           h,
           fps,
           blur,
           end.tv_sec - begin.tv_sec + (end.tv_nsec - begin.tv_nsec) / 1e9,
           (double) (clock() - cpu) / CLOCKS_PER_SEC,
           maximum * 1000,
           late,
           usage.ru_maxrss);
    fflush(stdout);
    free(source);
}

int main(int argc, char **argv)
{
    assert((argc == 2 || argc == 3) && mlt_factory_init(argv[1]));
    mlt_profile profile = mlt_profile_init("atsc_1080p_25");
    mlt_transition current = mlt_factory_transition(profile, "speedzoom_transition", NULL);
    mlt_transition p1 = speedzoom_p1_create(profile, mlt_service_transition_type, NULL, NULL);
    assert(current && p1);
    assert(mlt_properties_get_double(MLT_TRANSITION_PROPERTIES(current), "motion_blur") == 0.6);
    if (argc == 3) {
        for (int res = 0; res < 3; ++res)
            for (int fps = 25; fps <= 60; ++fps) {
                if (fps != 25 && fps != 30 && fps != 50 && fps != 60)
                    continue;
                for (int strength = 0; strength <= 100; strength += (strength == 0 ? 60 : 40))
                    benchmark(current,
                              res == 0   ? 960
                              : res == 1 ? 1920
                                         : 3840,
                              res == 0   ? 540
                              : res == 1 ? 1080
                                         : 2160,
                              fps,
                              strength / 100.0);
            }
        mlt_transition_close(current);
        mlt_transition_close(p1);
        mlt_profile_close(profile);
        mlt_factory_close();
        return 0;
    }
    early_zoom_test(current, p1);
    clock_t start = clock();
    test(current, p1, 19, 11, 0);
    test(current, p1, 19, 11, 1);
    test(current, p1, 1, 3, 0);
    // Compare threaded and serial kernels on identical top-left pixels with a
    // complete independent oracle, including both alpha and image boundaries.
    test(current, p1, 3, 129, 0);
    test(current, p1, 3, 129, 1);
    printf(
        "PASS: frozen P1 exact, radial/alpha oracle, strength/zoom/peak/seek matrix; CPU %.3fs\n",
        (double) (clock() - start) / CLOCKS_PER_SEC);
    mlt_transition_close(current);
    mlt_transition_close(p1);
    mlt_profile_close(profile);
    mlt_factory_close();
}
