/* Copyright (C) 2026 NanoTank.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Optional Linux preload for profiling synchronous MLT work on the GUI thread.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <framework/mlt.h>

enum Metric { ClipInfo, Clip, Xml, XmlRead, MetricCount };
static pthread_once_t resolve_once = PTHREAD_ONCE_INIT;
static int (*clip_info)(mlt_playlist, mlt_playlist_clip_info *, int);
static mlt_producer (*get_clip)(mlt_playlist, int);
static mlt_producer (*factory_producer)(mlt_profile, const char *, const void *);
static int (*consumer_start)(mlt_consumer);
static _Thread_local uint64_t counts[MetricCount];
static _Thread_local uint64_t nanos[MetricCount];
static _Thread_local bool active;

static void resolve_functions(void)
{
    clip_info = dlsym(RTLD_NEXT, "mlt_playlist_get_clip_info");
    get_clip = dlsym(RTLD_NEXT, "mlt_playlist_get_clip");
    factory_producer = dlsym(RTLD_NEXT, "mlt_factory_producer");
    consumer_start = dlsym(RTLD_NEXT, "mlt_consumer_start");
    if (!clip_info || !get_clip || !factory_producer || !consumer_start)
        abort();
}

static uint64_t now(void)
{
    struct timespec time;
    clock_gettime(CLOCK_MONOTONIC, &time);
    return (uint64_t) time.tv_sec * 1000000000 + time.tv_nsec;
}

static void record(enum Metric metric, uint64_t start)
{
    if (start) {
        nanos[metric] += now() - start;
        ++counts[metric];
    }
}

int mlt_playlist_get_clip_info(mlt_playlist playlist, mlt_playlist_clip_info *info, int index)
{
    pthread_once(&resolve_once, resolve_functions);
    uint64_t start = active ? now() : 0;
    int result = clip_info(playlist, info, index);
    record(ClipInfo, start);
    return result;
}

mlt_producer mlt_playlist_get_clip(mlt_playlist playlist, int index)
{
    pthread_once(&resolve_once, resolve_functions);
    uint64_t start = active ? now() : 0;
    mlt_producer result = get_clip(playlist, index);
    record(Clip, start);
    return result;
}

mlt_producer mlt_factory_producer(mlt_profile profile, const char *service, const void *input)
{
    pthread_once(&resolve_once, resolve_functions);
    uint64_t start = active && service && strcmp(service, "xml-string") == 0 ? now() : 0;
    mlt_producer result = factory_producer(profile, service, input);
    record(XmlRead, start);
    return result;
}

int mlt_consumer_start(mlt_consumer consumer)
{
    pthread_once(&resolve_once, resolve_functions);
    uint64_t start = 0;
    if (active && consumer) {
        const char *service = mlt_properties_get(MLT_CONSUMER_PROPERTIES(consumer), "mlt_service");
        if (service && strcmp(service, "xml") == 0)
            start = now();
    }
    int result = consumer_start(consumer);
    record(Xml, start);
    return result;
}

void nanotank_timeline_mlt_profile(int begin, uint64_t *result_counts, uint64_t *result_nanos)
{
    active = begin;
    if (begin) {
        memset(counts, 0, sizeof counts);
        memset(nanos, 0, sizeof nanos);
    } else {
        memcpy(result_counts, counts, sizeof counts);
        memcpy(result_nanos, nanos, sizeof nanos);
    }
}
