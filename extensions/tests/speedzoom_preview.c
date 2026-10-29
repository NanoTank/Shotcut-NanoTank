/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
/* The embedded preview's XML clone + direct RGB request, without a consumer. */
#include <framework/mlt.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv)
{
    assert(argc == 8);
    mlt_factory_init(argv[1]);
    mlt_profile profile = mlt_profile_init("atsc_1080p_25");
    profile->is_explicit = 1;
    mlt_producer producer = mlt_factory_producer(profile, "xml", argv[2]);
    assert(producer);
    int width = atoi(argv[3]), height = atoi(argv[4]), count = atoi(argv[5]);
    int rgba = atoi(argv[6]);
    assert(width > 0 && height > 0 && count > 0);
    FILE *output = fopen(argv[7], "wb"); assert(output);
    for (int n = 0; n < count; ++n) {
        mlt_producer_seek(producer, n);
        mlt_frame frame = NULL;
        assert(!mlt_service_get_frame(MLT_PRODUCER_SERVICE(producer), &frame, 0));
        mlt_properties_set(MLT_FRAME_PROPERTIES(frame), "rescale.interp", "bilinear");
        unsigned char *pixels = NULL;
        int w = width, h = height;
        mlt_image_format format = rgba ? mlt_image_rgba : mlt_image_rgb;
        assert(!mlt_frame_get_image(frame, &pixels, &format, &w, &h, 0));
        assert(pixels && w == width && h == height);
        assert(format == (rgba ? mlt_image_rgba : mlt_image_rgb));
        size_t size = (size_t) w * h * (rgba ? 4 : 3);
        assert(fwrite(pixels, 1, size, output) == size);
        mlt_frame_close(frame);
    }
    fclose(output);
    mlt_producer_close(producer); mlt_profile_close(profile); mlt_factory_close();
    return 0;
}
