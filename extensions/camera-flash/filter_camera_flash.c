// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 NanoTank.
#include <framework/mlt.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct flash_image
{
    float strength;
    float bloom;
    int white;
};

static float clamp(float value, float low, float high)
{
    return value < low ? low : value > high ? high : value;
}

static int bounded(mlt_properties props, const char *key, int low, int high)
{
    int value = mlt_properties_get_int(props, key);
    return value < low ? low : value > high ? high : value;
}

static float intensity(int64_t offset, int duration, int symmetric)
{
    const int before = symmetric ? duration / 2 : 1;
    const int after = duration - before - 1;
    if (offset < -before || offset > after)
        return 0;
    if (symmetric)
        return 1.f - (float) llabs(offset) / (before + 1);
    if (offset < 0)
        return .15f;
    return powf(1.f - (float) offset / (after + 1), 1.4f);
}

static float srgb_to_linear(float sample)
{
    return sample <= .04045f ? sample / 12.92f : powf((sample + .055f) / 1.055f, 2.4f);
}

static uint8_t linear_to_srgb(float sample)
{
    sample = clamp(sample, 0, 1);
    return (uint8_t) lrintf(255.f * (sample <= .0031308f
                                      ? sample * 12.92f
                                      : 1.055f * powf(sample, 1.f / 2.4f) - .055f));
}

// Average a box along rows or columns with zero extension outside the image.
// Two passes per axis approximate a Gaussian without a per-pixel kernel.
static void blur_axis(const float *src, float *dst, int lines, int length,
                      int line_stride, int step, int radius)
{
    const float weight = 1.f / (2 * radius + 1);
    for (int line = 0; line < lines; ++line) {
        const float *input = src + (size_t) line * line_stride;
        float *output = dst + (size_t) line * line_stride;
        float sum = 0;
        for (int i = 0; i <= radius && i < length; ++i)
            sum += input[i * (size_t) step];
        for (int i = 0; i < length; ++i) {
            output[i * (size_t) step] = fmaxf(0.f, sum * weight);
            if (i >= radius)
                sum -= input[(i - radius) * (size_t) step];
            if (i + radius + 1 < length)
                sum += input[(i + radius + 1) * (size_t) step];
        }
    }
}

static void blur_grid(const float *src, float *dst, float *temp, int width, int height,
                      int radius)
{
    blur_axis(src, temp, height, width, width, 1, radius);
    blur_axis(temp, dst, height, width, width, 1, radius);
    blur_axis(dst, temp, width, height, 1, width, radius);
    blur_axis(temp, dst, width, height, 1, width, radius);
}

// Extract from the original image before the flash clips ordinary midtones.
static float *bloom_grid(const uint8_t *rgba, const float *linear, int width, int height,
                         int grid_width, int grid_height, int block, float exposure)
{
    const size_t count = (size_t) grid_width * grid_height;
    float *grid = calloc(count * 4, sizeof(*grid));
    if (!grid)
        return NULL;
    float *seed = grid + count;
    float *wide = seed + count;
    float *temp = wide + count;
    const int stride = block < 4 ? 1 : block / 4;
    for (int gy = 0; gy < grid_height; ++gy) {
        for (int gx = 0; gx < grid_width; ++gx) {
            float sum = 0.f;
            float peak = 0.f;
            int n = 0;
            for (int y = gy * block; y < (gy + 1) * block && y < height; y += stride) {
                for (int x = gx * block; x < (gx + 1) * block && x < width; x += stride) {
                    const uint8_t *pixel = rgba + 4 * ((size_t) y * width + x);
                    const float luminance = .2126f * linear[pixel[0]]
                                            + .7152f * linear[pixel[1]]
                                            + .0722f * linear[pixel[2]];
                    const float highlight = clamp((luminance - .29f) / .52f, 0, 1);
                    const float overexposed = clamp((luminance * exposure - .72f) * 1.4f, 0, 1);
                    const float source = highlight * highlight * overexposed;
                    sum += source;
                    peak = fmaxf(peak, source);
                    ++n;
                }
            }
            seed[(size_t) gy * grid_width + gx] = .8f * sum / n + .2f * peak;
        }
    }

    // The compact core preserves small reflections. The wider skirt reaches
    // past the clipped highlights into neighboring, still-visible midtones.
    const int core_radius = (grid_height + 44) / 90;
    const int wide_radius = (grid_height + 11) / 23;
    blur_grid(seed, grid, temp, grid_width, grid_height, core_radius > 0 ? core_radius : 1);
    blur_grid(seed, wide, temp, grid_width, grid_height, wide_radius > 0 ? wide_radius : 1);
    for (size_t i = 0; i < count; ++i)
        grid[i] = .66f * grid[i] + .75f * wide[i];
    return grid;
}

struct exposure_render
{
    uint8_t *image;
    const float *grid;
    const float *linear;
    const uint8_t *encoded;
    int width;
    int height;
    int grid_width;
    int grid_height;
    int block;
    float strength;
    float exposure;
    float bloom;
};

static int expose_slice(int id, int index, int jobs, void *data)
{
    (void) id;
    const struct exposure_render *r = data;
    const int first = (int) ((int64_t) r->height * index / jobs);
    const int last = (int) ((int64_t) r->height * (index + 1) / jobs);
    const float saturation = 1.f - .22f * r->strength;
    const float center = (r->block - 1) * .5f;
    const float inv_block = 1.f / r->block;
    for (int y = first; y < last; ++y) {
        float gy = clamp((y - center) * inv_block, 0, r->grid_height - 1);
        int y0 = (int) gy;
        int y1 = y0 + (y0 + 1 < r->grid_height);
        uint8_t *p = r->image + 4 * (size_t) y * r->width;
        for (int x = 0; x < r->width; ++x, p += 4) {
            float red = r->linear[p[0]], green = r->linear[p[1]], blue = r->linear[p[2]];
            float luminance = .2126f * red + .7152f * green + .0722f * blue;
            const float fill = .022f * r->strength * (1.f - luminance);
            float glow = 0.f;
            if (r->grid) {
                float gx = clamp((x - center) * inv_block, 0, r->grid_width - 1);
                int x0 = (int) gx;
                int x1 = x0 + (x0 + 1 < r->grid_width);
                const float *a = r->grid + (size_t) y0 * r->grid_width;
                const float *b = r->grid + (size_t) y1 * r->grid_width;
                float top = a[x0] + (gx - x0) * (a[x1] - a[x0]);
                float bottom = b[x0] + (gx - x0) * (b[x1] - b[x0]);
                glow = clamp(r->bloom * (top + (gy - y0) * (bottom - top)), 0, 1);
            }
            const float color[] = {red, green, blue};
            for (int c = 0; c < 3; ++c) {
                float v = r->exposure * (luminance + saturation * (color[c] - luminance)) + fill;
                v = clamp(v, 0, 1);
                // Screen the halo into the exposed image without changing the
                // clipped core or offering a second path to hard clipping.
                v += (1.f - v) * glow;
                p[c] = r->encoded[(int) (4095 * v + .5f)];
            }
        }
    }
    return 0;
}

static int render_image(mlt_frame frame, uint8_t **image, mlt_image_format *format,
                        int *width, int *height, int writable)
{
    (void) writable;
    const struct flash_image *flash = mlt_frame_pop_service(frame);
    *format = mlt_image_rgba;
    int error = mlt_frame_get_image(frame, image, format, width, height, 1);
    if (error || !*image || *format != mlt_image_rgba || *width < 1 || *height < 1)
        return error;
    if (flash->white) {
        uint8_t table[256];
        for (int i = 0; i < 256; ++i)
            table[i] = (uint8_t) lrintf(i + (255 - i) * flash->strength);
        for (size_t i = 0, n = (size_t) *width * *height * 4; i < n; i += 4)
            for (int c = 0; c < 3; ++c)
                (*image)[i + c] = table[(*image)[i + c]];
    } else {
        float linear[256];
        uint8_t encoded[4096];
        for (int i = 0; i < 256; ++i)
            linear[i] = srgb_to_linear(i / 255.f);
        for (int i = 0; i < 4096; ++i)
            encoded[i] = linear_to_srgb(i / 4095.f);
        // Keep the glow radius approximately proportional to image height.
        const int block = *height > 270 ? (*height + 67) / 135 : 2;
        const int gw = (*width - 1) / block + 1, gh = (*height - 1) / block + 1;
        const float exposure = exp2f(2.4f * flash->strength);
        float *grid = flash->bloom > 0
                          ? bloom_grid(*image, linear, *width, *height, gw, gh, block, exposure)
                          : NULL;
        struct exposure_render render = {*image, grid, linear, encoded, *width, *height,
                                         gw, gh, block, flash->strength, exposure,
                                         flash->bloom * flash->strength};
        mlt_slices_run_normal(8, expose_slice, &render);
        free(grid);
    }
    return 0;
}

static mlt_frame process(mlt_filter filter, mlt_frame frame)
{
    const int64_t position = mlt_frame_get_position(frame);
    mlt_properties props = MLT_FILTER_PROPERTIES(filter);
    const int64_t peak = mlt_properties_get_int(props, "peak");
    const int duration = bounded(props, "duration", 3, 7);
    const float strength = intensity(position - peak, duration,
                                     mlt_properties_get_int(props, "symmetric"))
                           * bounded(props, "intensity", 0, 100) / 100.f;
    if (strength > 0) {
        struct flash_image *image = malloc(sizeof(*image));
        if (image) {
            image->strength = strength;
            image->white = mlt_properties_get_int(props, "white");
            image->bloom = mlt_properties_get_int(props, "bloom")
                               ? bounded(props, "bloom_amount", 0, 100) / 100.f
                               : 0;
            mlt_properties_set_data(mlt_frame_unique_properties(frame, MLT_FILTER_SERVICE(filter)),
                                    "image", image, 0, free, NULL);
            mlt_frame_push_service(frame, image);
            mlt_frame_push_get_image(frame, render_image);
        }
    }
    return frame;
}

void *camera_flash_create(mlt_profile profile, mlt_service_type type, const char *id,
                          const void *arg)
{
    (void) profile;
    (void) type;
    (void) id;
    (void) arg;
    mlt_filter filter = mlt_filter_new();
    if (filter) {
        filter->process = process;
        mlt_properties props = MLT_FILTER_PROPERTIES(filter);
        mlt_properties_set_int(props, "duration", 3);
        mlt_properties_set_int(props, "intensity", 80);
        mlt_properties_set_int(props, "bloom", 1);
        mlt_properties_set_int(props, "bloom_amount", 25);
        mlt_properties_set_int(props, "gain", -3);
    }
    return filter;
}
