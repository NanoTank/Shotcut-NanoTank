// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 NanoTank.
#include <framework/mlt.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SHUTTER_SECONDS 10

struct shutter_sound
{
    int rate;
    int frames;
    int impulse;
    float samples[];
};

static uint32_t read_le(const uint8_t *bytes, int count)
{
    uint32_t value = 0;
    for (int i = 0; i < count; ++i)
        value |= (uint32_t) bytes[i] << (8 * i);
    return value;
}

static struct shutter_sound *read_shutter(FILE *file)
{
    uint8_t header[16];
    if (fread(header, 1, 12, file) != 12 || memcmp(header, "RIFF", 4)
        || memcmp(header + 8, "WAVE", 4))
        return NULL;

    int rate = 0, channels = 0, bytes = 0;
    while (fread(header, 1, 8, file) == 8) {
        const uint32_t size = read_le(header + 4, 4);
        if (size >= INT32_MAX)
            return NULL;
        if (!memcmp(header, "fmt ", 4)) {
            if (size < 16 || fread(header, 1, 16, file) != 16)
                return NULL;
            channels = read_le(header + 2, 2);
            const uint32_t sample_rate = read_le(header + 4, 4);
            const int bits = read_le(header + 14, 2);
            const int encoding = read_le(header, 2);
            bytes = bits / 8;
            if (channels < 1 || channels > 2 || sample_rate < 8000 || sample_rate > 192000
                || (bits != 16 && bits != 24 && bits != 32)
                || read_le(header + 12, 2) != (uint32_t) (channels * bytes))
                return NULL;
            rate = sample_rate;
            uint32_t consumed = 16;
            if (encoding == 0xfffe) {
                const uint8_t pcm_guid[] = {1, 0, 0, 0, 0, 0, 0x10, 0,
                                            0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71};
                uint8_t extension[24];
                if (size < 40 || fread(extension, 1, 24, file) != 24
                    || read_le(extension, 2) < 22 || read_le(extension + 2, 2) != (uint32_t) bits
                    || memcmp(extension + 8, pcm_guid, sizeof(pcm_guid)))
                    return NULL;
                consumed = 40;
            } else if (encoding != 1) {
                return NULL;
            }
            if (fseek(file, size - consumed + (size & 1), SEEK_CUR))
                return NULL;
        } else if (!memcmp(header, "data", 4)) {
            if (!rate || !size || size % (channels * bytes))
                return NULL;
            const uint32_t frames = size / (channels * bytes);
            if (frames > (uint32_t) (rate * MAX_SHUTTER_SECONDS))
                return NULL;
            struct shutter_sound *sound = malloc(sizeof(*sound) + frames * 2 * sizeof(float));
            if (!sound)
                return NULL;
            sound->rate = rate;
            sound->frames = frames;
            sound->impulse = 0;
            float peak = 0;
            const int64_t range = INT64_C(1) << (bytes * 8);
            for (uint32_t i = 0; i < frames; ++i) {
                if (fread(header, bytes, channels, file) != (size_t) channels) {
                    free(sound);
                    return NULL;
                }
                for (int c = 0; c < channels; ++c) {
                    int64_t sample = read_le(header + c * bytes, bytes);
                    if (sample >= range / 2)
                        sample -= range;
                    const float value = (float) sample / (range / 2);
                    sound->samples[2 * i + c] = value;
                    if (fabsf(value) > peak) {
                        peak = fabsf(value);
                        sound->impulse = i;
                    }
                }
                if (channels == 1)
                    sound->samples[2 * i + 1] = sound->samples[2 * i];
            }
            return sound;
        } else if (fseek(file, size + (size & 1), SEEK_CUR)) {
            return NULL;
        }
    }
    return NULL;
}

static mlt_properties shutter_cache(mlt_filter filter)
{
    mlt_properties props = MLT_FILTER_PROPERTIES(filter);
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_lock(&lock);
    const char *path = mlt_properties_get(props, "av.filename");
    mlt_properties cache = mlt_properties_get_data(props, "_shutter_cache", NULL);
    if (path && *path && (!cache || strcmp(path, mlt_properties_get(cache, "path")))) {
        cache = mlt_properties_new();
        if (cache) {
            mlt_properties_set(cache, "path", path);
            FILE *file = mlt_fopen(path, "rb");
            if (file) {
                mlt_properties_set_data(cache, "sound", read_shutter(file), 0, free, NULL);
                fclose(file);
            }
            mlt_properties_set_data(props, "_shutter_cache", cache, 0,
                                    (mlt_destructor) mlt_properties_close, NULL);
        }
    }
    if (!path || !*path)
        cache = NULL;
    if (cache)
        mlt_properties_inc_ref(cache);
    pthread_mutex_unlock(&lock);
    return cache;
}

struct flash_image
{
    float strength;
    float bloom;
    int white;
};

struct flash_audio
{
    const struct shutter_sound *sound;
    double start;
    double frame_seconds;
    float gain;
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

static int mix_audio(mlt_frame frame, void **buffer, mlt_audio_format *format,
                     int *frequency, int *channels, int *samples)
{
    const struct flash_audio *flash = mlt_frame_pop_audio(frame);
    *format = mlt_audio_f32le;
    mlt_frame_get_audio(frame, buffer, format, frequency, channels, samples);
    if (!*buffer || *format != mlt_audio_f32le || *frequency <= 0 || *samples <= 0 || *channels <= 0)
        return 0;
    const int size = mlt_audio_format_size(*format, *samples, *channels);
    float *mixed = size > 0 ? mlt_pool_alloc(size) : NULL;
    if (!mixed)
        return 0;
    memcpy(mixed, *buffer, size);
    const struct shutter_sound *sound = flash->sound;
    const double step = (double) sound->rate / *frequency;
    const double frame_start = round(flash->frame_seconds * *frequency);
    const double sound_start = round(flash->start * *frequency);
    const double first = (frame_start - sound_start) * step;
    for (int i = 0; i < *samples; ++i) {
        double position = first + i * step;
        if (position < 0 || position >= sound->frames)
            continue;
        const int index = (int) position;
        const float t = (float) (position - index);
        float stereo[2];
        for (int c = 0; c < 2; ++c) {
            const float a = sound->samples[2 * index + c];
            const float b = index + 1 < sound->frames ? sound->samples[2 * (index + 1) + c] : 0;
            stereo[c] = flash->gain * (a + t * (b - a));
        }
        float *dst = mixed + (size_t) i * *channels;
        // Reduce only the added signal. Keep stereo balance under overload.
        float scale = 1.f;
        const int fronts = *channels == 1 ? 1 : 2;
        if (fronts == 1)
            stereo[0] = .5f * (stereo[0] + stereo[1]);
        for (int c = 0; c < fronts; ++c) {
            if (stereo[c] > 0)
                scale = fminf(scale, fmaxf(0, (1.f - dst[c]) / stereo[c]));
            else if (stereo[c] < 0)
                scale = fminf(scale, fmaxf(0, (-1.f - dst[c]) / stereo[c]));
        }
        for (int c = 0; c < fronts; ++c)
            dst[c] += scale * stereo[c];
    }
    *buffer = mixed;
    mlt_frame_set_audio(frame, mixed, *format, size, mlt_pool_release);
    mlt_properties_set_int(MLT_FRAME_PROPERTIES(frame), "test_audio", 0);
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
    mlt_profile profile = mlt_service_profile(MLT_FILTER_SERVICE(filter));
    if (profile && profile->frame_rate_num > 0 && profile->frame_rate_den > 0
        && mlt_properties_get_int(props, "shutter")) {
        mlt_properties cache = shutter_cache(filter);
        if (!cache)
            return frame;
        const struct shutter_sound *sound = mlt_properties_get_data(cache, "sound", NULL);
        if (!sound) {
            mlt_properties_close(cache);
            return frame;
        }
        const double frame_seconds = (double) profile->frame_rate_den / profile->frame_rate_num;
        const double now = position * frame_seconds;
        const double sync = (peak + bounded(props, "offset", -5, 5)) * frame_seconds;
        const double start = sync - (double) sound->impulse / sound->rate;
        const double end = start + (double) sound->frames / sound->rate;
        if (now + frame_seconds > start && now < end) {
            struct flash_audio *audio = malloc(sizeof(*audio));
            if (audio) {
                *audio = (struct flash_audio){sound, start, now,
                                               powf(10.f, bounded(props, "gain", -30, 6) / 20.f)};
                mlt_properties_set_data(mlt_frame_unique_properties(frame, MLT_FILTER_SERVICE(filter)),
                                        "shutter_cache", cache, 0,
                                        (mlt_destructor) mlt_properties_close, NULL);
                mlt_properties_set_data(mlt_frame_unique_properties(frame, MLT_FILTER_SERVICE(filter)),
                                        "shutter", audio, 0, free, NULL);
                mlt_properties_set_int(MLT_FRAME_PROPERTIES(frame), "test_audio", 0);
                mlt_frame_push_audio(frame, audio);
                mlt_frame_push_audio(frame, mix_audio);
                return frame;
            }
        }
        mlt_properties_close(cache);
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
