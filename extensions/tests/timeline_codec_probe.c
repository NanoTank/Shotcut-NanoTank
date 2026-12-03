/* Copyright (C) 2026 NanoTank.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Optional Linux preload for counting external libavcodec calls. This adds
 * profiling overhead and is intended for resource diagnosis.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>

struct AVCodec;
struct AVCodecContext;

static pthread_once_t resolve_once = PTHREAD_ONCE_INIT;
static struct AVCodecContext *(*allocate_context)(const struct AVCodec *);
static void (*free_context)(struct AVCodecContext **);
static _Atomic uint64_t allocations;
static _Atomic uint64_t frees;

static void resolve_functions(void)
{
    void *library = dlopen("libavcodec.so.63", RTLD_LAZY | RTLD_NOLOAD);
    if (!library)
        library = dlopen("libavcodec.so.62", RTLD_LAZY | RTLD_NOLOAD);
    if (!library)
        library = RTLD_NEXT;
    allocate_context = dlsym(library, "avcodec_alloc_context3");
    free_context = dlsym(library, "avcodec_free_context");
    if (!allocate_context || !free_context)
        abort();
}

struct AVCodecContext *avcodec_alloc_context3(const struct AVCodec *codec)
{
    pthread_once(&resolve_once, resolve_functions);
    struct AVCodecContext *context = allocate_context(codec);
    if (context)
        atomic_fetch_add_explicit(&allocations, 1, memory_order_relaxed);
    return context;
}

void avcodec_free_context(struct AVCodecContext **context)
{
    pthread_once(&resolve_once, resolve_functions);
    if (context && *context)
        atomic_fetch_add_explicit(&frees, 1, memory_order_relaxed);
    free_context(context);
}

void nanotank_timeline_codec_counts(uint64_t *allocated, uint64_t *freed)
{
    *allocated = atomic_load_explicit(&allocations, memory_order_relaxed);
    *freed = atomic_load_explicit(&frees, memory_order_relaxed);
}
