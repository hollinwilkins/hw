// Copyright (C) 2026 Hollin Wilkins
// SPDX-License-Identifier: Zlib

#ifndef HWRP_H
#define HWRP_H

/*

hw_rectpack - v0.1.0 - rectangle packing algorithms
by Hollin Wilkins

SECURITY
    This library provides NO SECURITY GUARANTEES whatsoever.

WHAT DOES THIS LIBRARY DO?
    Image atlases are used in a variety of software applications, including games,
    computer graphics, and web development. Atlases allow packing multiple images
    into a single image. The packed images can then be referenced by their bounds
    within the atlas. There are many algorithms to pack rectangles inside of other
    rectangles. See an overview of some algorithms, including maxrect and guillotine, here:
    https://eatplayhate.me/2013/09/17/adventures-in-engine-construction-rectangle-packing/

FEATURE OVERVIEW
    - pack rectangles into bigger rectangles using the maxrect or guillotine algorithm
    - unpack rectangles that were previously packed
    - support for multi atlas, a collection of atlases with the same dimensions

COMPILING & LINKING
    This library requires C99, though it may be refactored to support C89 in the future.

    In one C/C++ file that includes this file, do this:
        #define HWRP_IMPLEMENTATION
    before the include, that will create the implementation in that file.

    If you also do this:
        #define HWRP_STATIC
    then all of the functions will be declared as static.

EXAMPLES
    Atlas
        #define WIDTH 1024
        #define HEIGHT 1024

        hwrp_atlas_options options = (hwrp_atlas_options){
            .width = WIDTH,
            .height = HEIGHT,
        };

        hwrp_result result;
        hwrp_atlas atlas;
        hwrp_size required_size;

        result = hwrp_atlas_init(
            HWRP_NULL,
            &options,
            0,
            HWRP_NULL,
            &required_size
        );
        HWRP_ASSERT(result == hwrp_alloc);

        void * const buffer = malloc(required_size);

        result = hwrp_atlas_init(
            &atlas,
            &options,
            required_size,
            buffer,
            &required_size
        );
        HWRP_ASSERT(result == hwrp_ok);

        // pack a 32x32 rectangle
        hwrp_rect rect1 = (hwrp_rect){ .width = 32, .height = 32 };
        result = hwrp_atlas_pack(&atlas, hwrp_strategy_default, &rect1);
        HWRP_ASSERT(result == hwrp_ok);

        // pack another
        hwrp_rect rect2 = (hwrp_rect){ .width = 32, .height = 32 };
        result = hwrp_atlas_pack(&atlas, hwrp_strategy_default, &rect2);
        HWRP_ASSERT(result == hwrp_ok);

        // unpack the first rectangle
        result = hwrp_atlas_unpack(&atlas, &rect1);
        HWRP_ASSERT(result == hwrp_ok);

    Multi atlas
        #define LAYERS 2
        #define WIDTH 1024
        #define HEIGHT 1024

        hwrp_multi_atlas_options options = (hwrp_multi_atlas_options){
            .atlas_options = (hwrp_atlas_options){
                .width = WIDTH,
                .height = HEIGHT,
            },
            .layers = LAYERS,
        };

        hwrp_result result;
        hwrp_multi_atlas atlas;
        hwrp_size required_size;

        result = hwrp_multi_atlas_init(
            HWRP_NULL,
            &options,
            0,
            HWRP_NULL,
            &required_size
        );
        HWRP_ASSERT(result == hwrp_alloc);

        void * const buffer = malloc(required_size);

        result = hwrp_multi_atlas_init(
            &atlas,
            &options,
            required_size,
            buffer,
            &required_size
        );
        HWRP_ASSERT(result == hwrp_ok);

        // pack a 32x32 rectangle
        hwrp_size layer1;
        hwrp_rect rect1 = (hwrp_rect){ .width = 32, .height = 32 };
        result = hwrp_multi_atlas_pack(&atlas, hwrp_pick_default, hwrp_strategy_default, &layer1, &rect1);
        HWRP_ASSERT(result == hwrp_ok);

        // pack another
        hwrp_size layer2;
        hwrp_rect rect2 = (hwrp_rect){ .width = 32, .height = 32 };
        result = hwrp_multi_atlas_pack(&atlas, hwrp_pick_default, hwrp_strategy_default, &layer2, &rect2);
        HWRP_ASSERT(result == hwrp_ok);

        // unpack the first rectangle
        result = hwrp_multi_atlas_unpack(&atlas, layer1, &rect1);
        HWRP_ASSERT(result == hwrp_ok);

*/

#ifndef hwrp_size
#   if defined(__SIZE_TYPE__)
#       define hwrp_size __SIZE_TYPE__
#   elif defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || \
    defined(__LP64__) || defined(_LP64) || (defined(__WORDSIZE) && __WORDSIZE == 64)
#       define hwrp_size unsigned long long
#   elif defined(__i386__) || defined(_M_IX86) || defined(__arm__) || \
    defined(__ILP32__) || (defined(__WORDSIZE) && __WORDSIZE == 32)
#       define hwrp_size unsigned int
#   else
#       define hwrp_size unsigned long
#   endif
#endif

#ifndef hwrp_ptr
#   if defined(__UINTPTR_TYPE__)
#       define hwrp_ptr __UINTPTR_TYPE__
#   elif defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || \
    defined(__LP64__) || defined(_LP64) || defined(_WIND64)
#       define hwrp_ptr unsigned long long
#   elif defined(__i386__) || defined(_M_IX86) || defined(__arm__) || \
    defined(__ILP32__) || defined(_WIN32)
#       define hwrp_ptr unsigned int
#   else
#       define hwrp_ptr unsigned long
#   endif
#endif

#ifndef hwrp_u8
#   define hwrp_u8 unsigned char
#endif
#ifndef hwrp_u32
#   define hwrp_u32 unsigned
#endif
#ifndef hwrp_bool
#   define hwrp_bool int
#endif
#ifndef hwrp_true
#   define hwrp_true 1
#endif
#ifndef hwrp_false
#   define hwrp_false 0
#endif
#ifndef HWRP_NULL
#   define HWRP_NULL 0
#endif

#ifndef HWRP_EXPORT
#   ifdef HWRP_STATIC
#       define HWRP_EXPORT static
#   else
#       ifdef __cplusplus
#           define HWRP_EXPORT extern "C"
#       else
#           define HWRP_EXPORT extern
#       endif
#   endif
#endif

#ifdef _MSC_VER
#   define HWRP_INLINE static __forceinline
#   define HWRP_NOINLINE static __declspec(noinline)
#   define HWRP_ALIGNOF __alignof
#else
#   ifdef __has_attribute
#       if __has_attribute(always_inline)
#           define HWRP_INLINE static inline __attribute__((always_inline))
#       endif
#       if __has_attribute(noinline)
#           define HWRP_NOINLINE static __attribute__((noinline))
#       endif
#   endif
#   define HWRP_ALIGNOF __alignof__
#endif

#ifndef HWRP_INLINE
#   define HWRP_INLINE static inline
#endif

#if defined(__GNUC__) || defined(__clang__)
#   define HWRP_UNUSED __attribute__((unused))
#else
#   define HWRP_UNUSED
#endif

#ifndef HWRP_MIN
#   define HWRP_MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

#ifndef HWRP_MAX
#   define HWRP_MAX(a, b) ((a) > (b) ? (a) : (b))
#endif

#ifndef HWRP_NO_CRT
#   ifndef HWRP_ABORT
#       include <stdlib.h>
#       define HWRP_ABORT() abort()
#   endif
#   ifndef HWRP_ASSERT
#       if defined(HWRP_NO_ASSERT) || defined(NDEBUG)
#           define HWRP_ASSERT(condition) ((void)(condition))
#       else
#           include <assert.h>
#           define HWRP_ASSERT(condition) assert(condition)
#       endif
#   endif
#else
#   ifndef HWRP_ABORT
#       define HWRP_ABORT() void
#   endif
#   ifndef HWRP_ASSERT
#       define HWRP_ASSERT(condition) ((void)condition)
#   endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef hwrp_u32 hwrp_result;
typedef enum hwrp_result_enum
{
    // indicates the operation was successfull
    hwrp_ok = 0,

    // indicates there was an error
    hwrp_error = 1,

    // indicates that more memory is required for this operation to succeed
    // allocate memory that meets the size requirements and try again
    hwrp_alloc = 2,

    // indicates there is no space left in the atlas, or there are not enough buckets
    hwrp_no_space = 3,
} hwrp_result_enum;

typedef hwrp_u32 hwrp_algorithm;
typedef enum hwrp_algorithm_enum
{
    hwrp_algorithm_maxrect = 0,
    hwrp_algorithm_guillotine = 1,
} hwrp_algorithm_enum;

typedef hwrp_u32 hwrp_strategy;
typedef enum hwrp_strategy_enum
{
    // pack based on best fit of width/height, whichever is shorter
    hwrp_strategy_best_short_side = 1,

    // pack based on best fit of width/height, whichever is longer
    hwrp_strategy_best_long_side = 2,

    // pack based on best fit by area
    hwrp_strategy_best_area = 3,

    // pack based on lowest y coordinate
    hwrp_strategy_bottom_left = 4,

    // will use the default strategy
    hwrp_strategy_default = hwrp_strategy_best_area,
} hwrp_strategy_enum;

typedef hwrp_u32 hwrp_pick;
typedef enum hwrp_pick_enum
{
    hwrp_pick_first = 1,
    hwrp_pick_best = 2,
    hwrp_pick_least_used = 3,
    hwrp_pick_round_robin = 4,
    hwrp_pick_default = hwrp_pick_first,
} hwrp_pick_enum;

typedef struct hwrp_rect {
    hwrp_u32 x, y;
    hwrp_u32 width, height;
} hwrp_rect;

typedef struct hwrp_atlas {
    hwrp_algorithm algorithm;
    hwrp_size buckets_capacity, buckets_len;
    hwrp_rect * buckets;
    hwrp_u32 * overlaps;
    hwrp_u32 width, height;
    hwrp_u32 allocated_area;
} hwrp_atlas;

typedef struct hwrp_atlas_options {
    hwrp_algorithm algorithm;
    hwrp_size max_buckets;
    hwrp_u32 width, height;
    hwrp_bool is_initialized;
} hwrp_atlas_options;

typedef struct hwrp_multi_atlas
{
    hwrp_size allocation_count;
    hwrp_size last_allocated_atlas;
    hwrp_size atlases_capacity, atlases_len;
    hwrp_atlas * atlases;
    hwrp_bool autogrow;
} hwrp_multi_atlas;

typedef struct hwrp_multi_atlas_options
{
    hwrp_atlas_options atlas_options;
    hwrp_bool autogrow;
    hwrp_size layers;
    hwrp_size max_layers;
    hwrp_bool is_initialized;
} hwrp_multi_atlas_options;

HWRP_EXPORT hwrp_result hwrp_multi_atlas_init(
    hwrp_multi_atlas * multi_atlas,
    const hwrp_multi_atlas_options * options,
    hwrp_size buffer_len,
    void * buffer,
    hwrp_size * required_size
);

HWRP_EXPORT hwrp_bool hwrp_multi_atlas_grow(hwrp_multi_atlas * multi_atlas);

HWRP_EXPORT hwrp_result hwrp_multi_atlas_pack(
    hwrp_multi_atlas * multi_atlas,
    hwrp_pick pick,
    hwrp_strategy strategy,
    hwrp_size * layer,
    hwrp_rect * rect
);

HWRP_EXPORT hwrp_result hwrp_multi_atlas_pack_first(
    hwrp_multi_atlas * multi_atlas,
    hwrp_strategy strategy,
    hwrp_size * layer,
    hwrp_rect * rect
);

HWRP_EXPORT hwrp_result hwrp_multi_atlas_pack_best(
    hwrp_multi_atlas * multi_atlas,
    hwrp_strategy strategy,
    hwrp_size * layer,
    hwrp_rect * rect
);

HWRP_EXPORT hwrp_result hwrp_multi_atlas_pack_least_used(
    hwrp_multi_atlas * multi_atlas,
    hwrp_strategy strategy,
    hwrp_size * layer,
    hwrp_rect * rect
);

HWRP_EXPORT hwrp_result hwrp_multi_atlas_pack_round_robin(
    hwrp_multi_atlas * multi_atlas,
    hwrp_strategy strategy,
    hwrp_size * layer,
    hwrp_rect * rect
);

HWRP_EXPORT hwrp_result hwrp_multi_atlas_unpack(
    hwrp_multi_atlas * multi_atlas,
    hwrp_size layer,
    const hwrp_rect * rect
);

HWRP_EXPORT void hwrp_multi_atlas_options_init(hwrp_multi_atlas_options * options);

// returns hwrp_result_alloc if buffer is not large enough
// if buffer is not large enough, set required_size to the required size
HWRP_EXPORT hwrp_result hwrp_atlas_init(
    hwrp_atlas * atlas,
    const hwrp_atlas_options * options,
    hwrp_size buffer_len,
    void * buffer,
    hwrp_size * required_size
);

HWRP_EXPORT hwrp_result hwrp_atlas_pack(hwrp_atlas * atlas, hwrp_strategy strategy, hwrp_rect * rect);

HWRP_EXPORT hwrp_result hwrp_atlas_pack_array(
    hwrp_atlas * const atlas,
    hwrp_strategy strategy,
    const hwrp_size rectes_len,
    hwrp_rect ** const rectes
);

HWRP_EXPORT hwrp_result hwrp_atlas_unpack(hwrp_atlas * atlas, const hwrp_rect *rect);

HWRP_EXPORT void hwrp_atlas_reset(hwrp_atlas * atlas);

HWRP_EXPORT void hwrp_atlas_options_init(hwrp_atlas_options * options);

#ifdef __cplusplus
}
#endif

#endif // MRP

#ifdef HWRP_IMPLEMENTATION
#ifndef HWRP_IMPLEMENTED
#define HWRP_IMPLEMENTED

#ifdef HWRP_DEBUG

static void hwrp__atlas_debug_buckets(hwrp_atlas * atlas);

#else

#define hwrp__atlas_debug_buckets(atlas)

#endif

HWRP_INLINE void hwrp__set_overlap(hwrp_u32 * const overlaps, const hwrp_size i)
{
    hwrp_u32 * const overlap = (overlaps + (i / 32));
    *overlap |= (1u << (i % 32));
}

HWRP_INLINE void hwrp__unset_overlap(hwrp_u32 * const overlaps, const hwrp_size i)
{
    hwrp_u32 * const overlap = (overlaps + (i / 32));
    *overlap &= ~(1u << (i % 32));
}

HWRP_INLINE hwrp_bool hwrp__is_overlap_set(hwrp_u32 * const overlaps, const hwrp_size i)
{
    return (*(overlaps + (i / 32)) & (1u << (i % 32))) > 0;
}

static void hwrp__rect_sort(const hwrp_size rectes_len, hwrp_rect ** const rectes);
static int hwrp__atlas_find_best(
    const hwrp_atlas * atlas,
    hwrp_strategy strategy,
    hwrp_u32 width,
    hwrp_u32 height
);
static void hwrp__score(
    const hwrp_rect * bucket,
    hwrp_u32 width, hwrp_u32 height,
    hwrp_strategy strategy,
    hwrp_u32 * primary, hwrp_u32 * secondary
);
static hwrp_result hwrp__atlas_pack_at(hwrp_atlas * atlas, hwrp_rect * rect, hwrp_size bucket_index);
static void hwrp__atlas_prune(hwrp_atlas * atlas);
static void hwrp__atlas_remove_overlapping_buckets(hwrp_atlas * atlas);
static void hwrp__atlas_reset_overlap(hwrp_atlas * atlas);

static hwrp_result hwrp__multi_atlas_try_pack_first(
    hwrp_multi_atlas * multi_atlas,
    hwrp_strategy strategy,
    hwrp_size * layer,
    hwrp_rect * rect
);

static hwrp_result hwrp__multi_atlas_try_pack_best(
    hwrp_multi_atlas * multi_atlas,
    hwrp_strategy strategy,
    hwrp_size * layer,
    hwrp_rect * rect
);

static hwrp_result hwrp__multi_atlas_try_pack_least_used(
    hwrp_multi_atlas * multi_atlas,
    hwrp_strategy strategy,
    hwrp_size * layer,
    hwrp_rect * rect
);

static hwrp_result hwrp__multi_atlas_try_pack_round_robin(
    hwrp_multi_atlas * multi_atlas,
    hwrp_strategy strategy,
    hwrp_size * layer,
    hwrp_rect * rect
);

HWRP_INLINE hwrp_result hwrp__atlas_append_bucket(hwrp_atlas * atlas, const hwrp_rect * bucket)
{
    if (atlas->buckets_len >= atlas->buckets_capacity) return hwrp_error;
    atlas->buckets[atlas->buckets_len] = *bucket;
    atlas->buckets_len += 1;

    return hwrp_ok;
}

HWRP_INLINE hwrp_bool hwrp__rect_overlap(
    const hwrp_u32 x00, const hwrp_u32 y00, const hwrp_u32 x01, const hwrp_u32 y01,
    const hwrp_u32 x10, const hwrp_u32 y10, const hwrp_u32 x11, const hwrp_u32 y11
)
{
    hwrp_bool c1 = x00 >= x11;
    hwrp_bool c2 = x01 <= x10;
    hwrp_bool c3 = y00 >= y11;
    hwrp_bool c4 = y01 <= y10;

    return !(c1 | c2 | c3 | c4);
}

HWRP_INLINE hwrp_bool hwrp__rect_contains(
    const hwrp_u32 x00, const hwrp_u32 y00, const hwrp_u32 x01, const hwrp_u32 y01,
    const hwrp_u32 x10, const hwrp_u32 y10, const hwrp_u32 x11, const hwrp_u32 y11
)
{
    hwrp_bool c1 = x10 >= x00;
    hwrp_bool c2 = x11 <= x01;
    hwrp_bool c3 = y10 >= y00;
    hwrp_bool c4 = y11 <= y01;

    return c1 & c2 & c3 & c4;
}

HWRP_EXPORT hwrp_result hwrp_atlas_init(
    hwrp_atlas * const atlas,
    const hwrp_atlas_options * const options,
    const hwrp_size buffer_len,
    void * const buffer,
    hwrp_size * const required_size
)
{
    hwrp_atlas_options options2 = *options;
    hwrp_atlas_options_init(&options2);

    if (options2.max_buckets <= 0) return hwrp_error;

    const hwrp_size overlaps_len = (options2.max_buckets + 31) / 32;
    (*required_size) = (sizeof(hwrp_u32) * overlaps_len) +
        (sizeof(hwrp_rect) * (options2.max_buckets));
    if (buffer_len < (*required_size)) return hwrp_alloc;

    atlas->algorithm = options2.algorithm;
    atlas->buckets_capacity = options2.max_buckets;
    atlas->overlaps = (hwrp_u32 *)buffer;
    atlas->buckets = (hwrp_rect *)(atlas->overlaps + overlaps_len);
    atlas->width = options2.width;
    atlas->height = options2.height;
    atlas->allocated_area = 0;
    hwrp_atlas_reset(atlas);

    return hwrp_ok;
}

HWRP_EXPORT hwrp_result hwrp_atlas_pack(hwrp_atlas * const atlas, const hwrp_strategy strategy, hwrp_rect * const rect)
{
    int bucket_index = hwrp__atlas_find_best(atlas, strategy, rect->width, rect->height);
    if (bucket_index == -1) return hwrp_no_space;

    return hwrp__atlas_pack_at(atlas, rect, bucket_index);
}

HWRP_EXPORT hwrp_result hwrp_atlas_pack_array(
    hwrp_atlas * const atlas,
    const hwrp_strategy strategy,
    const hwrp_size rectes_len,
    hwrp_rect ** const rectes
)
{
    hwrp__rect_sort(rectes_len, rectes);

    for (hwrp_size i = 0; i < rectes_len; i++)
    {
        hwrp_result result = hwrp_atlas_pack(atlas, strategy, *(rectes + i));
        if (result != hwrp_ok) return hwrp_error;
    }

    return hwrp_ok;
}

static hwrp_result hwrp__atlas_maxrect_unpack(hwrp_atlas * atlas, const hwrp_rect * rect)
{
    hwrp_u32 x0 = rect->x;
    hwrp_u32 x1 = rect->x + rect->width;
    {
        hwrp_bool changed = hwrp_true;

        while (changed)
        {
            changed = hwrp_false;
            for (hwrp_size i = 0; i < atlas->buckets_len; i++)
            {
                const hwrp_rect * const bucket = atlas->buckets + i;

                // can only coalesce on same row and same height dimension
                if (bucket->y != rect->y || bucket->height != rect->height) continue;

                const hwrp_u32 bucket_x1 = bucket->x + bucket->width;
                if (bucket->x < x0 && bucket_x1 >= x0)
                {
                    // coalesce left
                    x0 = bucket->x;
                    changed = hwrp_true;
                }
                if (bucket->x <= x1 && bucket_x1 > x1)
                {
                    // coalesce right
                    x1 = bucket_x1;
                    changed = hwrp_true;
                }
            }
        }
    }

    hwrp_u32 y0 = rect->y;
    hwrp_u32 y1 = rect->y + rect->height;

    {
        hwrp_bool changed = hwrp_true;

        while (changed)
        {
            changed = hwrp_false;
            for (hwrp_size i = 0; i < atlas->buckets_len; i++)
            {
                const hwrp_rect * const bucket = atlas->buckets + i;

                // can only coalesce on same col and same width dimension
                if (bucket->x != rect->x || bucket->width != rect->width) continue;

                const hwrp_u32 bucket_y1 = bucket->y + bucket->height;
                if (bucket->y < y0 && bucket_y1 >= y0)
                {
                    // coalesce up
                    y0 = bucket->y;
                    changed = hwrp_true;
                }
                if (bucket->y <= y1 && bucket_y1 > y1)
                {
                    // coalesce down
                    y1 = bucket_y1;
                    changed = hwrp_true;
                }
            }
        }
    }

    const hwrp_rect h_merged = (hwrp_rect){
        .x = x0,
        .y = rect->y,
        .width = x1 - x0,
        .height = rect->height,
    };
    if (hwrp__atlas_append_bucket(atlas, &h_merged) != hwrp_ok) return hwrp_no_space;
    hwrp__unset_overlap(atlas->overlaps, atlas->buckets_len - 1);

    if (y0 != rect->y || y1 != rect->y + rect->height)
    {
        const hwrp_rect v_merged = (hwrp_rect){
            .x = rect->x,
            .y = y0,
            .width = rect->width,
            .height = y1 - y0,
        };

        if (hwrp__atlas_append_bucket(atlas, &v_merged) != hwrp_ok) return hwrp_no_space;
        hwrp__unset_overlap(atlas->overlaps, atlas->buckets_len - 1);
    }

    hwrp__atlas_prune(atlas);
    atlas->allocated_area -= rect->width * rect->height;

    return hwrp_ok;
}

static hwrp_result hwrp__atlas_guillotine_unpack(hwrp_atlas * atlas, const hwrp_rect * rect)
{
    hwrp_rect merge_rect = *rect;

    hwrp_bool changed = hwrp_true;
    while (changed)
    {
        changed = hwrp_false;
        for (hwrp_size i = 0; i < atlas->buckets_len; )
        {
            hwrp_rect * const b = atlas->buckets + i;
            hwrp_bool is_merged = hwrp_false;

            if (b->y == merge_rect.y && b->height == merge_rect.height)
            {
                if (b->x + b->width == merge_rect.x)
                {
                    merge_rect.x = b->x;
                    merge_rect.width += b->width;
                    is_merged = hwrp_true;
                }
                else if (merge_rect.x + merge_rect.width == b->x)
                {
                    merge_rect.width += b->width;
                    is_merged = hwrp_true;
                }
            }
            if (!is_merged && b->x == merge_rect.x && b->width == merge_rect.width)
            {
                if (b->y + b->height == merge_rect.y)
                {
                    merge_rect.y = b->y;
                    merge_rect.height += b->height;
                    is_merged = hwrp_true;
                }
                else if (merge_rect.y + merge_rect.height == b->y)
                {
                    merge_rect.height += b->height;
                    is_merged = hwrp_true;
                }
            }

            if (is_merged) {
                *b = atlas->buckets[--atlas->buckets_len];
                changed = hwrp_true;
            }
            else
            {
                i++;
            }
        }
    }

    if (hwrp__atlas_append_bucket(atlas, &merge_rect) != hwrp_ok) return hwrp_no_space;
    atlas->allocated_area -= rect->width * rect->height;
    return hwrp_ok;
}


HWRP_EXPORT hwrp_result hwrp_atlas_unpack(hwrp_atlas * atlas, const hwrp_rect * rect)
{
    switch (atlas->algorithm)
    {
        case hwrp_algorithm_maxrect: return hwrp__atlas_maxrect_unpack(atlas, rect);
        case hwrp_algorithm_guillotine: return hwrp__atlas_guillotine_unpack(atlas, rect);
        default: HWRP_ABORT();
    }
}

HWRP_EXPORT void hwrp_atlas_reset(hwrp_atlas * atlas)
{
    const hwrp_rect first_bucket = (hwrp_rect){
        .x = 0,
        .y = 0,
        .width = atlas->width,
        .height = atlas->height,
    };

    atlas->buckets_len = 0;
    hwrp__atlas_append_bucket(atlas, &first_bucket);
    hwrp__atlas_reset_overlap(atlas);
}

HWRP_EXPORT void hwrp_atlas_options_init(hwrp_atlas_options * const options)
{
    if (options->is_initialized) return;

    HWRP_ASSERT(options->width > 0);
    HWRP_ASSERT(options->height > 0);

    if (options->max_buckets == 0)
    {
        options->max_buckets = (options->width * options->height) / (32 * 32);
    }

    options->is_initialized = hwrp_true;
}

HWRP_EXPORT hwrp_result hwrp_multi_atlas_init(
    hwrp_multi_atlas * const multi_atlas,
    const hwrp_multi_atlas_options * const options,
    const hwrp_size buffer_len,
    void * const buffer,
    hwrp_size * const required_size
)
{
    hwrp_result result;

    hwrp_multi_atlas_options options2 = *options;
    hwrp_multi_atlas_options_init(&options2);

    hwrp_atlas required_size_atlas;
    hwrp_size required_atlas_size;
    result = hwrp_atlas_init(
        &required_size_atlas,
        &(options2.atlas_options),
        0,
        HWRP_NULL,
        &required_atlas_size
    );
    HWRP_ASSERT(result == hwrp_alloc);

    *required_size = sizeof(hwrp_atlas) * options2.max_layers;
    *required_size += required_atlas_size * options2.max_layers;

    if (buffer_len < *required_size) return hwrp_alloc;

    hwrp_u8 * byte_buffer = (hwrp_u8 *)buffer;
    hwrp_atlas * const atlases = (hwrp_atlas *)byte_buffer;
    byte_buffer += sizeof(hwrp_atlas) * options2.max_layers;

    hwrp_size required_atlas_size2;
    for (hwrp_size i = 0; i < options2.max_layers; i++)
    {
        result = hwrp_atlas_init(
            atlases + i,
            &(options2.atlas_options),
            required_atlas_size,
            (void *)byte_buffer,
            &required_atlas_size2
        );
        HWRP_ASSERT(result == hwrp_ok);
        HWRP_ASSERT(required_atlas_size == required_atlas_size2);

        byte_buffer += required_atlas_size;
    }

    multi_atlas->allocation_count = 0;
    multi_atlas->last_allocated_atlas = 0;
    multi_atlas->atlases_capacity = options2.max_layers;
    multi_atlas->atlases_len = options2.layers;
    multi_atlas->atlases = atlases;
    multi_atlas->autogrow = options2.autogrow;

    return hwrp_ok;
}

HWRP_EXPORT hwrp_bool hwrp_multi_atlas_grow(hwrp_multi_atlas * const multi_atlas)
{
    if (multi_atlas->atlases_len >= multi_atlas->atlases_capacity) return hwrp_false;
    multi_atlas->atlases_len++;
    return hwrp_true;
}

HWRP_EXPORT hwrp_result hwrp_multi_atlas_pack(
    hwrp_multi_atlas * const multi_atlas,
    const hwrp_pick pick,
    const hwrp_strategy strategy,
    hwrp_size * const layer,
    hwrp_rect * const rect
)
{
    switch (pick)
    {
        case hwrp_pick_first: return hwrp_multi_atlas_pack_first(multi_atlas, strategy, layer, rect);
        case hwrp_pick_best: return hwrp_multi_atlas_pack_best(multi_atlas, strategy, layer, rect);
        case hwrp_pick_least_used: return hwrp_multi_atlas_pack_least_used(multi_atlas, strategy, layer, rect);
        case hwrp_pick_round_robin: return hwrp_multi_atlas_pack_round_robin(multi_atlas, strategy, layer, rect);
        default: HWRP_ABORT();
    }

    return hwrp_error;
}

HWRP_EXPORT hwrp_result hwrp_multi_atlas_pack_first(
    hwrp_multi_atlas * const multi_atlas,
    const hwrp_strategy strategy,
    hwrp_size * const layer,
    hwrp_rect * const rect
)
{
    hwrp_result result;

    result = hwrp__multi_atlas_try_pack_first(multi_atlas, strategy, layer, rect);
    if (result != hwrp_ok)
    {
        if (!(multi_atlas->autogrow && hwrp_multi_atlas_grow(multi_atlas))) return hwrp_no_space;
        result = hwrp_atlas_pack(multi_atlas->atlases + multi_atlas->atlases_len - 1, strategy, rect);
        if (result != hwrp_ok) return hwrp_no_space;
        *layer = multi_atlas->atlases_len - 1;
        multi_atlas->last_allocated_atlas = multi_atlas->atlases_len - 1;
        return hwrp_ok;
    }

    return hwrp_ok;
}

HWRP_EXPORT hwrp_result hwrp_multi_atlas_pack_best(
    hwrp_multi_atlas * const multi_atlas,
    const hwrp_strategy strategy,
    hwrp_size * const layer,
    hwrp_rect * const rect
)
{
    hwrp_result result;

    result = hwrp__multi_atlas_try_pack_best(multi_atlas, strategy, layer, rect);
    if (result != hwrp_ok)
    {
        if (!(multi_atlas->autogrow && hwrp_multi_atlas_grow(multi_atlas))) return hwrp_no_space;
        result = hwrp_atlas_pack(multi_atlas->atlases + multi_atlas->atlases_len - 1, strategy, rect);
        if (result != hwrp_ok) return hwrp_no_space;
        *layer = multi_atlas->atlases_len - 1;
        multi_atlas->last_allocated_atlas = multi_atlas->atlases_len - 1;
        return hwrp_ok;
    }

    return hwrp_ok;
}

HWRP_EXPORT hwrp_result hwrp_multi_atlas_pack_least_used(
    hwrp_multi_atlas * const multi_atlas,
    const hwrp_strategy strategy,
    hwrp_size * const layer,
    hwrp_rect * const rect
)
{
    hwrp_result result;

    result = hwrp__multi_atlas_try_pack_least_used(multi_atlas, strategy, layer, rect);
    if (result != hwrp_ok)
    {
        if (!(multi_atlas->autogrow && hwrp_multi_atlas_grow(multi_atlas))) return hwrp_no_space;
        result = hwrp_atlas_pack(multi_atlas->atlases + multi_atlas->atlases_len - 1, strategy, rect);
        if (result != hwrp_ok) return hwrp_no_space;
        *layer = multi_atlas->atlases_len - 1;
        multi_atlas->last_allocated_atlas = multi_atlas->atlases_len - 1;
        return hwrp_ok;
    }

    return hwrp_ok;
}

HWRP_EXPORT hwrp_result hwrp_multi_atlas_pack_round_robin(
    hwrp_multi_atlas * const multi_atlas,
    const hwrp_strategy strategy,
    hwrp_size * const layer,
    hwrp_rect * const rect
)
{
    hwrp_result result;

    result = hwrp__multi_atlas_try_pack_round_robin(multi_atlas, strategy, layer, rect);
    if (result != hwrp_ok)
    {
        if (!(multi_atlas->autogrow && hwrp_multi_atlas_grow(multi_atlas))) return hwrp_no_space;
        result = hwrp_atlas_pack(multi_atlas->atlases + multi_atlas->atlases_len - 1, strategy, rect);
        if (result != hwrp_ok) return hwrp_no_space;
        *layer = multi_atlas->atlases_len - 1;
        multi_atlas->last_allocated_atlas = multi_atlas->atlases_len - 1;
        return hwrp_ok;
    }

    return hwrp_ok;
}

static hwrp_result hwrp__multi_atlas_try_pack_first(
    hwrp_multi_atlas * const multi_atlas,
    const hwrp_strategy strategy,
    hwrp_size * const layer,
    hwrp_rect * const rect
)
{
    hwrp_result result;

    for (hwrp_size i = 0; i < multi_atlas->atlases_len; i++)
    {
        hwrp_atlas * const atlas = multi_atlas->atlases + i;
        if (atlas->buckets_len >= atlas->buckets_capacity) continue;

        result = hwrp_atlas_pack(atlas, strategy, rect);
        if (result != hwrp_ok) continue;
        multi_atlas->last_allocated_atlas = i;
        *layer = i;
        return hwrp_ok;
    }

    return hwrp_no_space;
}

static hwrp_result hwrp__multi_atlas_try_pack_best(
    hwrp_multi_atlas * const multi_atlas,
    const hwrp_strategy strategy,
    hwrp_size * const layer,
    hwrp_rect * const rect
)
{
    const hwrp_u32 width = rect->width;
    const hwrp_u32 height = rect->height;
    int best_atlas = -1;
    int best_bucket_index = -1;
    hwrp_u32 primary, secondary;
    hwrp_u32 best_primary = 0 - 1;
    hwrp_u32 best_secondary = 0 - 1;

    for (hwrp_size i = 0; i < multi_atlas->atlases_len; i++)
    {
        hwrp_atlas * const atlas = multi_atlas->atlases + i;
        if (atlas->buckets_len >= atlas->buckets_capacity) continue;

        hwrp_u32 buckets_len = atlas->buckets_len;
        for (hwrp_u32 j = 0; j < buckets_len; j++)
        {
            const hwrp_rect * bucket = atlas->buckets + j;
            // skip buckets where the rectangle won't fit
            if (width > bucket->width || height > bucket->height) continue;
            
            hwrp__score(
                bucket,
                width, height,
                strategy,
                &primary, &secondary
            );

            if (primary < best_primary || (primary == best_primary && secondary < best_secondary))
            {
                best_atlas = (int)i;
                best_primary = primary;
                best_secondary = secondary;
                best_bucket_index = j;
            }
        }
    }

    if (best_atlas >= 0)
    {
        const hwrp_result result = hwrp__atlas_pack_at(
            multi_atlas->atlases + best_atlas,
            rect,
            best_bucket_index
        );
        HWRP_ASSERT(result == hwrp_ok);
        multi_atlas->last_allocated_atlas = best_atlas;
        *layer = best_atlas;
        return hwrp_ok;
    }

    return best_bucket_index;
}

static hwrp_result hwrp__multi_atlas_try_pack_least_used(
    hwrp_multi_atlas * const multi_atlas,
    const hwrp_strategy strategy,
    hwrp_size * const layer,
    hwrp_rect * const rect
)
{
    int least_used_atlas = -1;
    hwrp_u32 least_allocated_area = (0 - 1);

    for (hwrp_size i = 0; i < multi_atlas->atlases_len; i++)
    {
        hwrp_atlas * const atlas = multi_atlas->atlases + i;
        if (atlas->buckets_len >= atlas->buckets_capacity) continue;

        if (hwrp__atlas_find_best(atlas, strategy, rect->width, rect->height) < 0) continue;
        if (multi_atlas->atlases[i].allocated_area < least_allocated_area)
        {
            least_used_atlas = i;
            least_allocated_area = multi_atlas->atlases[i].allocated_area;
        }
    }

    if (least_used_atlas >= 0)
    {
        const hwrp_result result = hwrp_atlas_pack(
            multi_atlas->atlases + least_used_atlas,
            strategy,
            rect
        );
        HWRP_ASSERT(result == hwrp_ok);
        multi_atlas->last_allocated_atlas = least_used_atlas;
        *layer = least_used_atlas;
        return result;
    }

    return hwrp_no_space;
}

static hwrp_result hwrp__multi_atlas_try_pack_round_robin(
    hwrp_multi_atlas * const multi_atlas,
    const hwrp_strategy strategy,
    hwrp_size * const layer,
    hwrp_rect * const rect
)
{
    hwrp_result result;

    for (hwrp_size _i = 0; _i < multi_atlas->atlases_len; _i++)
    {
        const hwrp_size i = (multi_atlas->last_allocated_atlas) + _i % multi_atlas->atlases_len;
        hwrp_atlas * const atlas = multi_atlas->atlases + i;
        if (atlas->buckets_len >= atlas->buckets_capacity) continue;

        result = hwrp_atlas_pack(atlas, strategy, rect);
        if (result != hwrp_ok) continue;
        multi_atlas->last_allocated_atlas = i;
        *layer = i;
        return hwrp_ok;
    }

    return hwrp_no_space;
}

HWRP_EXPORT hwrp_result hwrp_multi_atlas_unpack(
    hwrp_multi_atlas * const multi_atlas,
    const hwrp_size layer,
    const hwrp_rect * const rect
)
{
    hwrp_atlas * const atlas = multi_atlas->atlases + layer;
    return hwrp_atlas_unpack(atlas, rect);
}

HWRP_EXPORT void hwrp_multi_atlas_options_init(hwrp_multi_atlas_options * const options)
{
    if (options->is_initialized) return;

    hwrp_atlas_options_init(&(options->atlas_options));
    if (options->max_layers == 0)
    {
        HWRP_ASSERT(options->layers > 0);
        options->max_layers = options->layers;
    }
    else
    {
        HWRP_ASSERT(options->max_layers >= options->layers);
    }

    options->is_initialized = hwrp_true;
}

#ifdef HWRP_DEBUG

HWRP_UNUSED static void hwrp__atlas_debug_buckets(hwrp_atlas * atlas)
{
    printf("\nSTART debug atlas buckets %zu\n", atlas->buckets_len);
    for (hwrp_size i = 0; i < atlas->buckets_len; i++)
    {
        hwrp_rect * bucket = atlas->buckets + i;
        printf("* bucket(%d,%d,%d,%d)\n",
            bucket->x,
            bucket->y,
            bucket->width,
            bucket->height);
    }
    printf("END debug atlas buckets %zu\n", atlas->buckets_len);
}

#endif

static void hwrp__rect_swap(hwrp_rect ** const a, hwrp_rect ** const b)
{
    hwrp_rect * tmp = *a;
    *a = *b;
    *b = tmp;
}

static void hwrp__rect_sort_r(
    hwrp_rect ** const rectes,
    const int low,
    const int high
)
{
    if (low < high)
    {
        int pivot_area = rectes[high]->width * rectes[high]->height;
        int i = low - 1;

        for (int j = low; j < high; j++)
        {
            int area = rectes[j]->width * rectes[j]->height;
            if (area > pivot_area)
            {
                i++;
                hwrp__rect_swap(rectes + i, rectes + j);
            }
        }

        hwrp__rect_swap(rectes + i + 1, rectes + high);
        i++;

        hwrp__rect_sort_r(rectes, low, i - 1);
        hwrp__rect_sort_r(rectes, i + 1, high);
    }
}

static void hwrp__rect_sort(const hwrp_size rectes_len, hwrp_rect ** const rectes)
{
    HWRP_ASSERT(rectes_len > 0);

    hwrp__rect_sort_r(rectes, 0, rectes_len - 1);
}

static int hwrp__atlas_find_best(
    const hwrp_atlas * const atlas,
    const hwrp_strategy strategy,
    const hwrp_u32 width,
    const hwrp_u32 height
)
{
    int best_bucket_index = -1;
    hwrp_u32 primary, secondary;
    hwrp_u32 best_primary = 0 - 1;
    hwrp_u32 best_secondary = 0 - 1;

    hwrp_u32 buckets_len = atlas->buckets_len;
    for (hwrp_u32 i = 0; i < buckets_len; i++)
    {
        const hwrp_rect * bucket = atlas->buckets + i;

        // skip buckets where the rectangle won't fit
        if (width > bucket->width || height > bucket->height) continue;

        hwrp__score(
            bucket,
            width, height,
            strategy,
            &primary, &secondary
        );

        if (primary < best_primary || (primary == best_primary && secondary < best_secondary))
        {
            best_primary = primary;
            best_secondary = secondary;
            best_bucket_index = i;
        }
    }

    return best_bucket_index;
}

static void hwrp__score(
    const hwrp_rect * bucket,
    const hwrp_u32 width, const hwrp_u32 height,
    const hwrp_strategy strategy,
    hwrp_u32 * const primary, hwrp_u32 * const secondary
)
{
    HWRP_ASSERT(width <= bucket->width);
    HWRP_ASSERT(height <= bucket->height);

    hwrp_u32 diff_width = bucket->width - width;
    hwrp_u32 diff_height = bucket->height - height;

    switch (strategy)
    {
        case hwrp_strategy_best_long_side:
        {
            *primary = HWRP_MAX(diff_width, diff_height);
            *secondary = HWRP_MIN(diff_width, diff_height);
            break;
        }
        case hwrp_strategy_best_area:
        {
            hwrp_u32 waste = (bucket->width * bucket->height - width * height);
            *primary = waste;
            *secondary = HWRP_MIN(diff_width, diff_height);
            break;
        }
        case hwrp_strategy_bottom_left:
        {
            *primary = bucket->y;
            *secondary = bucket->x;
            break;
        }
        case hwrp_strategy_best_short_side:
        default:
        {
            *primary = HWRP_MIN(diff_width, diff_height);
            *secondary = HWRP_MAX(diff_width, diff_height);
            break;
        }
    }
}

static hwrp_result hwrp__atlas_maxrect_pack_at(hwrp_atlas * const atlas, hwrp_rect * const rect, const hwrp_size bucket_index)
{
    hwrp_rect * bucket = atlas->buckets + bucket_index;

    rect->x = bucket->x;
    rect->y = bucket->y;

    hwrp_bool has_overlap = hwrp_false;
    hwrp_size buckets_len = atlas->buckets_len;
    for (hwrp_size i = 0; i < buckets_len; i++)
    {
        bucket = atlas->buckets + i;

        const hwrp_bool rect_overlaps = hwrp__rect_overlap(
            rect->x, rect->y, rect->x + rect->width, rect->y + rect->height,
            bucket->x, bucket->y, bucket->x + bucket->width, bucket->y + bucket->height
        );

        if (rect_overlaps)
        {
            has_overlap = hwrp_true;
            hwrp__set_overlap(atlas->overlaps, i);

            if (rect->x > bucket->x)
            {
                hwrp_rect left = (hwrp_rect){
                    .x = bucket->x,
                    .y = bucket->y,
                    .width = rect->x - bucket->x,
                    .height = bucket->height,
                };
                if (hwrp__atlas_append_bucket(atlas, &left) != hwrp_ok) return hwrp_no_space;
                hwrp__unset_overlap(atlas->overlaps, atlas->buckets_len - 1);
            }

            if ((rect->x + rect->width) < (bucket->x + bucket->width))
            {
                hwrp_rect right = (hwrp_rect){
                    .x = rect->x + rect->width,
                    .y = bucket->y,
                    .width = (bucket->x + bucket->width) - (rect->x + rect->width),
                    .height = bucket->height,
                };
                if (hwrp__atlas_append_bucket(atlas, &right) != hwrp_ok) return hwrp_no_space;
                hwrp__unset_overlap(atlas->overlaps, atlas->buckets_len - 1);
            }

            if (rect->y > bucket->y)
            {
                hwrp_rect top = (hwrp_rect){
                    .x = bucket->x,
                    .y = bucket->y,
                    .width = bucket->width,
                    .height = rect->y - bucket->y,
                };
                if (hwrp__atlas_append_bucket(atlas, &top) != hwrp_ok) return hwrp_no_space;
                hwrp__unset_overlap(atlas->overlaps, atlas->buckets_len - 1);
            }

            if ((rect->y + rect->height) < (bucket->y + bucket->height))
            {
                hwrp_rect bottom = (hwrp_rect){
                    .x = bucket->x,
                    .y = rect->y + rect->height,
                    .width = bucket->width,
                    .height = (bucket->y + bucket->height) - (rect->y + rect->height),
                };
                if (hwrp__atlas_append_bucket(atlas, &bottom) != hwrp_ok) return hwrp_no_space;
                hwrp__unset_overlap(atlas->overlaps, atlas->buckets_len - 1);
            }
        }
    }

    if (has_overlap)
    {
        hwrp__atlas_remove_overlapping_buckets(atlas);
        has_overlap = hwrp_false;
    }

    buckets_len = atlas->buckets_len;
    for (hwrp_size i = 0; i < buckets_len; i++)
    {
        hwrp__unset_overlap(atlas->overlaps, i);
    }

    hwrp__atlas_prune(atlas);
    atlas->allocated_area += rect->width * rect->height;

    return hwrp_ok;
}

static hwrp_result hwrp__atlas_guillotine_pack_at(hwrp_atlas * const atlas, hwrp_rect * const rect, const hwrp_size bucket_index)
{
    const hwrp_rect b = atlas->buckets[bucket_index];

    rect->x = b.x;
    rect->y = b.y;

    atlas->buckets[bucket_index] = atlas->buckets[--atlas->buckets_len];

    const hwrp_u32 dw = b.width - rect->width;
    const hwrp_u32 dh = b.height - rect->height;

    const hwrp_bool split_horizontal = dw <= dh;

    hwrp_rect right, bottom;
    if (split_horizontal)
    {
        right = (hwrp_rect){
            .x = b.x + rect->width,
            .y = b.y,
            .width = dw,
            .height = rect->height
        };
        bottom = (hwrp_rect){
            .x = b.x,
            .y = b.y + rect->height,
            .width = b.width,
            .height = dh
        };
    }
    else
    {
        right = (hwrp_rect){
            .x = b.x + rect->width,
            .y = b.y,
            .width = dw,
            .height = b.height
        };
        bottom = (hwrp_rect){
            .x = b.x,
            .y = b.y + rect->height,
            .width = rect->width,
            .height = dh
        };
    }

    if (right.width > 0 && right.height > 0)
    {
        if (hwrp__atlas_append_bucket(atlas, &right) != hwrp_ok) return hwrp_no_space;
    }
    if (bottom.width > 0 && bottom.height > 0)
    {
        if (hwrp__atlas_append_bucket(atlas, &bottom) != hwrp_ok) return hwrp_no_space;
    }

    atlas->allocated_area += rect->width * rect->height;
    return hwrp_ok;
}

static hwrp_result hwrp__atlas_pack_at(hwrp_atlas * const atlas, hwrp_rect * const rect, const hwrp_size bucket_index)
{
    switch (atlas->algorithm)
    {
        case hwrp_algorithm_maxrect: return hwrp__atlas_maxrect_pack_at(atlas, rect, bucket_index);
        case hwrp_algorithm_guillotine: return hwrp__atlas_guillotine_pack_at(atlas, rect, bucket_index);
        default: HWRP_ABORT();
    }
}

static void hwrp__atlas_prune(hwrp_atlas * atlas)
{
    hwrp_bool has_overlap = hwrp_false;

    for (hwrp_size i = 0; i < atlas->buckets_len; i++)
    {
        hwrp_rect * bucket_i = &atlas->buckets[i];

        for (hwrp_size j = i + 1; j < atlas->buckets_len; j++)
        {
            hwrp_rect * bucket_j = &atlas->buckets[j];

            if (hwrp__rect_contains(
                bucket_i->x, bucket_i->y, bucket_i->x + bucket_i->width, bucket_i->y + bucket_i->height,
                bucket_j->x, bucket_j->y, bucket_j->x + bucket_j->width, bucket_j->y + bucket_j->height
            ))
            {
                hwrp__set_overlap(atlas->overlaps, j);
                has_overlap = hwrp_true;
            }
            else if (hwrp__rect_contains(
                bucket_j->x, bucket_j->y, bucket_j->x + bucket_j->width, bucket_j->y + bucket_j->height,
                bucket_i->x, bucket_i->y, bucket_i->x + bucket_i->width, bucket_i->y + bucket_i->height
            ))
            {
                hwrp__set_overlap(atlas->overlaps, i);
                has_overlap = hwrp_true;
                break;
            }
        }
    }

    if (has_overlap)
    {
        hwrp__atlas_remove_overlapping_buckets(atlas);
    }
}

static void hwrp__atlas_remove_overlapping_buckets(hwrp_atlas * atlas)
{
    int remove_count = 0;
    hwrp_rect * write_bucket = atlas->buckets;
    const hwrp_size buckets_len = atlas->buckets_len;
    for (hwrp_size i = 0; i < buckets_len; i++)
    {
        hwrp_rect * bucket = atlas->buckets + i;

        if (hwrp__is_overlap_set(atlas->overlaps, i))
        {
            // remove bucket
            remove_count += 1;
        }
        else
        {
            *write_bucket = *bucket;
            write_bucket += 1;
        }
    }

    atlas->buckets_len -= remove_count;
    hwrp__atlas_reset_overlap(atlas);
}

static void hwrp__atlas_reset_overlap(hwrp_atlas * atlas)
{
    for (hwrp_size i = 0; i < atlas->buckets_len; i ++)
    {
        hwrp__unset_overlap(atlas->overlaps, i);
    }
}

#endif
#endif

#ifndef HWRP_LICENSE
#define HWRP_LICENSE

/*
Zlib License

Copyright (c) 2026 Hollin Wilkins

This software is provided 'as-is', without any express or implied
warranty. In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required.
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.
*/

#endif // HWRP_LICENSE
