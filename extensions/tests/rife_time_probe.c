// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the installed timeremap, including its actual image selection.
#include <framework/mlt.h>
#include <math.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static void rate(const char *text, int *num, int *den)
{
    if (sscanf(text, "%d/%d", num, den) != 2) {
        *den = 1001;
        *num = (int) llround(atof(text) * *den);
    }
}

static int marker_image(mlt_frame frame, uint8_t **image, mlt_image_format *format,
                        int *width, int *height, int writable)
{
    (void) writable;
    *width = *height = 1;
    *format = mlt_image_rgba;
    *image = mlt_pool_alloc(4);
    unsigned pos = mlt_frame_get_position(frame);
    if (getenv("RIFE_TIME_PROBE_STATIC")) pos = 0;
    (*image)[0] = pos & 255;
    (*image)[1] = (pos >> 8) & 255;
    (*image)[2] = (pos >> 16) & 255;
    (*image)[3] = 255;
    mlt_frame_set_image(frame, *image, 4, mlt_pool_release);
    return 0;
}

static int marker_frame(mlt_producer producer, mlt_frame *frame, int index)
{
    (void) index;
    *frame = mlt_frame_init(MLT_PRODUCER_SERVICE(producer));
    mlt_frame_set_position(*frame, mlt_producer_position(producer));
    mlt_frame_push_get_image(*frame, marker_image);
    mlt_producer_prepare_next(producer);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 8) return 2;
    int source_num, source_den, project_num, project_den;
    rate(argv[1], &source_num, &source_den);
    rate(argv[2], &project_num, &project_den);
    const double fps = (double) project_num / project_den;
    const int factor = atoi(argv[3]);
    const int brake = atoi(argv[4]), accelerate = atoi(argv[5]);
    const int source_frames = atoi(argv[6]), order = atoi(argv[7]);
    mlt_factory_init(NULL);
    mlt_profile profile = mlt_profile_init(NULL);
    profile->frame_rate_num = project_num;
    profile->frame_rate_den = project_den;
    mlt_profile source_profile = mlt_profile_clone(profile);
    source_profile->frame_rate_num = source_num;
    source_profile->frame_rate_den = source_den;
    mlt_producer source = mlt_producer_new(source_profile);
    mlt_properties_set_int(MLT_PRODUCER_PROPERTIES(source), "length", INT_MAX);
    mlt_producer_set_in_and_out(source, 0, INT_MAX - 1);
    source->get_frame = marker_frame;
    mlt_link link = mlt_factory_link("timeremap", NULL);
    if (!link || mlt_link_connect_next(link, source, profile)) return 3;
    mlt_properties props = MLT_LINK_PROPERTIES(link);
    char map[256];
    const double slow = 1.0 / factor;
    snprintf(map, sizeof(map), "0c=1;%d=%.17g;%dc=%.17g;%d=1",
             brake - 1, slow, brake, slow, brake + accelerate - 1);
    mlt_properties_set(props, "speed_map", map);
    if (getenv("RIFE_TIME_MAP"))
        mlt_properties_set(props, "speed_map", getenv("RIFE_TIME_MAP"));
    double consumed = 0;
    for (int p = 0; p < brake + accelerate; ++p)
        consumed += mlt_properties_anim_get_double(props, "speed_map", p, brake + accelerate);
    if (consumed > source_frames + 1e-9) return 4;
    const int plateau = (int) ceil(fmax(0, (source_frames - consumed) / slow - 1e-8));
    const int length = brake + plateau + accelerate;
    snprintf(map, sizeof(map), "0c=1;%d=%.17g;%dc=%.17g;%d=1",
             brake - 1, slow, brake + plateau, slow, length - 1);
    mlt_properties_set(props, "speed_map", map);
    if (getenv("RIFE_TIME_MAP"))
        mlt_properties_set(props, "speed_map", getenv("RIFE_TIME_MAP"));
    mlt_properties_set(props, "image_mode", "nearest");
    mlt_properties_set_int(props, "length", length);
    mlt_producer_set_in_and_out(MLT_LINK_PRODUCER(link), 0, length - 1);
    if (getenv("RIFE_TIME_MODE")) {
        mlt_properties_clear(props, "speed_map");
        if (getenv("RIFE_TIME_ABSOLUTE_MAP"))
            mlt_properties_set(props, "time_map", getenv("RIFE_TIME_ABSOLUTE_MAP"));
    }
    if (getenv("RIFE_TIME_WARM")) {
        mlt_frame warm = NULL;
        mlt_producer_seek(MLT_LINK_PRODUCER(link), length / 2);
        if (mlt_service_get_frame(MLT_LINK_SERVICE(link), &warm, 0)) return 7;
        mlt_frame_close(warm);
    }
    const int trim = getenv("RIFE_TIME_IN") ? atoi(getenv("RIFE_TIME_IN")) : 0;
    if (trim) {
        mlt_properties_set_int(props, "length", length + trim);
        mlt_producer_set_in_and_out(MLT_LINK_PRODUCER(link), trim, length + trim - 1);
    }
    printf("# length=%d map=%s\n", length, map);
    for (int i = 0; i < length; ++i) {
        const int p = trim + (order == 1 ? length - 1 - i : order == 2 ? (i % 2 ? length - 1 - i / 2 : i / 2) : i);
        mlt_producer_seek(MLT_LINK_PRODUCER(link), p);
        mlt_frame frame = NULL;
        if (mlt_service_get_frame(MLT_LINK_SERVICE(link), &frame, 0) || !frame) return 5;
        mlt_properties unique = mlt_frame_get_unique_properties(frame, MLT_LINK_SERVICE(link));
        double time = mlt_properties_get_double(unique, "source_time");
        double duration = mlt_properties_get_double(unique, "source_duration");
        double native_fps = mlt_properties_get_double(unique, "source_fps");
        uint8_t *image = NULL;
        mlt_image_format format = mlt_image_rgba;
        int w = 1, h = 1;
        if (mlt_frame_get_image(frame, &image, &format, &w, &h, 0)) return 6;
        unsigned selected = image[0] + (image[1] << 8) + (image[2] << 16);
        printf("%d,%.17g,%.17g,%.17g,%u\n", p, time, duration, native_fps, selected);
        if (getenv("RIFE_TIME_TRACE"))
            fprintf(stderr, "%d,%a\n", p,
                    mlt_properties_anim_get_double(props, "speed_map", p - trim, length + trim));
        mlt_frame_close(frame);
    }
    // A keyframe value change invalidates integration, but does not resize a link.
    mlt_properties_anim_set_double(props, "speed_map", slow / 2, brake - 1, length, mlt_keyframe_linear);
    double edited_coverage = 0;
    for (int p = 0; p < length; ++p)
        edited_coverage += mlt_properties_anim_get_double(props, "speed_map", p, length) / fps;
    printf("# edited_length=%d out=%d covered=%.17g\n", mlt_producer_get_length(MLT_LINK_PRODUCER(link)),
           mlt_producer_get_out(MLT_LINK_PRODUCER(link)), edited_coverage);
    mlt_link_close(link);
    mlt_producer_close(source);
    mlt_profile_close(source_profile);
    mlt_profile_close(profile);
    mlt_factory_close();
    return 0;
}
