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
static double marker_center(const uint8_t *image, int w)
{
    double sum = 0;
    int count = 0, maximum = 0;
    for (int x = w / 2; x < w; ++x)
        if (image[4 * x] > maximum)
            maximum = image[4 * x];
    for (int x = w / 2; x < w; ++x)
        if (image[4 * x] >= maximum - 1) {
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
            if (fabs(a - b) > 2 || b < previous)
                fprintf(stderr,
                        "early n=%d amount=%d sharp=%g warped=%g previous=%g\n",
                        n,
                        strength,
                        a,
                        b,
                        previous);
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
                            uint8_t *again = render(current, a, b, w, h, n, count, point, z, blur);
                            assert(!memcmp(actual, again, size));
                            free(again);
                            if (opaque)
                                for (int pixel = 0; pixel < w * h; ++pixel)
                                    assert(actual[4 * pixel + 3] == 255);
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
static void streak_test(mlt_transition current, mlt_transition p1)
{
    const int w = 961, h = 33, size = w * h * 4;
    uint8_t *source = calloc(size, 1);
    assert(source);
    for (int i = 0; i < w * h; ++i)
        source[4 * i + 3] = 255;
    for (int y = 15; y <= 17; ++y)
        for (int x = 501; x <= 503; ++x)
            source[4 * (y * w + x)] = source[4 * (y * w + x) + 1] = source[4 * (y * w + x) + 2]
                = 255;
    // At 100% the readable P1 core must actually be replaced, not retained
    // beneath an overlay. A bright line off center must lose its old footprint.
    for (int n = 36; n <= 37; ++n) {
        uint8_t *sharp = render(p1, source, source, w, h, n, 75, .5, 8, 0);
        uint8_t *warped = render(current, source, source, w, h, n, 75, .5, 8, 1);
        int bright = 0, lost = 0, transported = 0;
        for (int i = 0; i < w * h; ++i)
            if (sharp[4 * i] >= 240) {
                ++bright;
                lost += warped[4 * i] < 180;
            }
        for (int i = 0; i < w * h; ++i)
            transported += sharp[4 * i] < 16 && warped[4 * i] > 64;
        printf("dissolution frame %d: %d/%d original bright core pixels replaced\n",
               n,
               lost,
               bright);
        assert(bright && (n == 36 ? lost > bright / 2 : transported > bright * 5));
        free(sharp);
        free(warped);
    }
    // Invisible source RGB must never generate light rays or dark alpha fringes.
    for (int i = 0; i < w * h; ++i) {
        source[4 * i] = 255;
        source[4 * i + 1] = 0;
        source[4 * i + 2] = 255;
        source[4 * i + 3] = 0;
    }
    uint8_t *empty = render(current, source, source, w, h, 37, 75, .5, 8, 1);
    for (int i = 0; i < size; ++i)
        assert(empty[i] == 0);
    free(empty);
    // Constant semi-transparent colors are invariant (no artificial rays).
    for (int i = 0; i < w * h; ++i) {
        source[4 * i] = 255;
        source[4 * i + 1] = 0;
        source[4 * i + 2] = 0;
        source[4 * i + 3] = 128;
    }
    uint8_t *flat = render(current, source, source, w, h, 37, 75, .5, 8, 1);
    assert(!memcmp(flat, source, size));
    // A translucent red light on invisible blue: tails remain red with correct
    // premultiplied coverage; hidden blue never leaks through interpolation.
    for (int i = 0; i < w * h; ++i) {
        source[4 * i] = 0;
        source[4 * i + 1] = 0;
        source[4 * i + 2] = 255;
        source[4 * i + 3] = 0;
    }
    for (int y = 15; y <= 17; ++y)
        for (int x = 489; x <= 491; ++x) {
            uint8_t *p = source + 4 * (y * w + x);
            p[0] = 255;
            p[1] = p[2] = 0;
            p[3] = 128;
        }
    for (int n = 36; n <= 37; ++n) {
        uint8_t *light = render(current, source, source, w, h, n, 75, .5, 8, 1);
        int covered = 0;
        for (int i = 0; i < w * h; ++i) {
            assert(light[4 * i + 1] == 0 && light[4 * i + 2] == 0);
            if (light[4 * i + 3]) {
                assert(light[4 * i] >= 254);
                ++covered;
            }
        }
        assert(covered > 200);
        free(light);
    }
    free(flat);
    free(source);
}

static void stress_images(mlt_transition transition, mlt_profile profile)
{
    for (int pass = 0; pass < 2; ++pass) {
        int w = pass ? 3841 : 1921, h = pass ? 2161 : 1081;
        uint8_t *source = malloc(w * h * 4);
        assert(source);
        for (int pixel = 0; pixel < w * h; ++pixel) {
            source[4 * pixel] = pixel % 256;
            source[4 * pixel + 1] = (pixel / 256) % 256;
            source[4 * pixel + 2] = 255;
            source[4 * pixel + 3] = pixel % 7 ? 255 : 0;
        }
        for (int fps = 25; fps <= 60; ++fps) {
            if (fps != 25 && fps != 30 && fps != 50 && fps != 60)
                continue;
            profile->frame_rate_num = fps;
            for (int peak = 25; peak <= 75; peak += 25) {
                int n = (int) floor(peak / 100.0 * (3 * fps - 1) + .5);
                uint8_t *result
                    = render(transition, source, source, w, h, n, 3 * fps, peak / 100.0, 12, 1);
                assert(result);
                free(result);
            }
        }
        printf("PASS: odd-sized %dx%d alpha stress at 25/30/50/60 FPS and 25/50/75%% switch\n",
               w,
               h);
        free(source);
    }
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
    if (argc == 3 && !strcmp(argv[2], "--stress")) {
        stress_images(current, profile);
        mlt_transition_close(current);
        mlt_transition_close(p1);
        mlt_profile_close(profile);
        mlt_factory_close();
        return 0;
    }
    if (argc == 3) {
        assert(!strcmp(argv[2], "--benchmark"));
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
    streak_test(current, p1);
    clock_t start = clock();
    test(current, p1, 19, 11, 0);
    test(current, p1, 19, 11, 1);
    test(current, p1, 1, 3, 0);
    // Compare threaded and serial kernels on identical top-left pixels with a
    // complete independent oracle, including both alpha and image boundaries.
    test(current, p1, 3, 129, 0);
    test(current, p1, 3, 129, 1);
    printf("PASS: frozen P1 exact, directional long streaks/alpha invariants, "
           "strength/zoom/peak/seek matrix; CPU %.3fs\n",
           (double) (clock() - start) / CLOCKS_PER_SEC);
    mlt_transition_close(current);
    mlt_transition_close(p1);
    mlt_profile_close(profile);
    mlt_factory_close();
}
