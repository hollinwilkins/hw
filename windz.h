// Copyright (C) 2026 Hollin Wilkins
// SPDX-License-Identifier: Zlib

#ifndef WINDZ_H
#define WINDZ_H

/*

windz.h v0.1.0 - windfoil band packer
by Hollin Wilkins

SECURITY
    This library provides no security guarantees whatsoever.

WHAT DOES THIS LIBRARY DO?
    Windfoil (https://github.com/texel-org/windfoil-algorithm) renders filled vector shapes straight
    from their curves on the GPU: each pixel integrates the shape's winding number over its footprint
    in closed form (Green's theorem over xy-monotone quadratic pieces) and folds the average into
    coverage. There is no crossing-parity decision, so there are no speckles where curves meet, and
    the result stays exact under any scale or transform.

    The GPU needs the shape's xy-monotone quadratic pieces filed into horizontal row bands, plus a
    small table per band. This library builds that data on the CPU and leaves rendering to the user.
    The pieces are float32 (three points each); the row table is 5 u32 per band:
        start       -   first piece of the band, relative to the shape's `curves_index`
        count       -   pieces in the band (bands with more than WINDZ_SORT_MIN are sorted
                        by hull x-max, descending, so a scan can stop at the first piece left of it)
        density     -   f32 bits: the band's winding area / (band height * hull width)
        x_min       -   f32 bits: the band's hull (an empty band has x_min > x_max)
        x_max       -   f32 bits
    density and the hull feed an optional minification guard: integrate the constant density over
    the pixel instead of gathering curves when the whole shape is a few pixels wide.

    The algorithm is ported from windfoil-algorithm (Apache-2.0): geometry.js and bands.js on
    the CPU side. A shader port of windfoil.wgsl integrates the bands.

FEATURES
    -   no hard C runtime requirements
    -   single static memory allocations provided by caller for api and bundle
    -   use lines, quadratic beziers, and cubic beziers
    -   shapes in a bundle are generational ids, kept or dropped by epoch (a cache)
    -   each shape also keeps its pieces in contour order (its outline)

NOTE ON CUBIC BEZIERS
    Cubic beziers are converted into quadratic beziers within `tolerance` (windz_options). Build
    shapes at the largest scale you render them at if you use cubics. Lines and quadratics are exact.

API
    There are 2 main objects to work with
        1.  windz_api       -   context for building shapes
        2.  windz_bundle    -   collection of packed shapes, ready to upload to GPU

    General usage flow is:
        1.  create your windz_api
        2.  create your windz_bundle
        3.  draw shapes into your windz_bundle and store their ids as you build them
        4.  upload curve and row data to the gpu
        5.  index into the curve/row data using your saved shapes to render into your scene

    Memory management
        Memory is managed entirely by the user. Functions that require an allocated buffer
        will always have an output parameter to specify the required size of the buffer.
        You can "dry-run" these functions with NULL buffers to get sizing requirements.
        `*_alloc` versions take a mems_allocator (hw_mems.h) instead.

    Error handling
        Every API function that can error returns a windz_result.
            -   windz_ok        -   indicates successful operation
            -   windz_error     -   indicates an error occurred
            -   windz_alloc     -   indicates this operation will succeed
                                    if retried with a larger buffer
        A failed windz_end_shape leaves the bundle as it was.

API DOCUMENTATION

    THE BUILDER API

        windz_result windz_api_init(windz_api ** api, const windz_options * options,
            windz_size buffer_len, void * buffer, windz_size * required_size)
            Places and initializes the builder API (dry-run with a NULL buffer).

        windz_result windz_api_init_alloc(windz_api ** api, const windz_options * options,
            const mems_allocator * allocator)
        void windz_api_deinit_alloc(windz_api * api, const mems_allocator * allocator)

        windz_result windz_begin(windz_api * api, windz_bundle * bundle)
        windz_result windz_end(windz_api * api)
            Opens and closes `bundle` for adding shapes.

        windz_result windz_begin_shape(windz_api * api)
        windz_result windz_end_shape(windz_api * api, windz_u64 * shape_id)
            Builds a shape and commits it to the bundle. A shape with no area gets
            WINDZ_EMPTY_PATH. Ids carry a generation so removed shapes don't come back to life.

        windz_result windz_set_tag(windz_api * api, windz_u32 tag)
            A user-defined tag saved to the shapes ended after it.

        windz_result windz_move_to(windz_api * api, float x0, float y0)
        windz_result windz_line_to(windz_api * api, float x1, float y1)
        windz_result windz_quad_to(windz_api * api, float x1, float y1, float x2, float y2)
        windz_result windz_cubic_to(windz_api * api, float x1, float y1, float x2, float y2, float x3, float y3)
        windz_result windz_close(windz_api * api)
            Path commands. Shapes are fills: an open subpath is closed with a line by the
            next move_to or by end_shape.

    THE BUNDLE API

        windz_result windz_bundle_init(windz_bundle ** bundle, const windz_bundle_options * options,
            windz_size buffer_len, void * buffer, windz_size * required_size)
        windz_result windz_bundle_init_alloc(windz_bundle ** bundle, const windz_bundle_options * options,
            const mems_allocator * allocator)
        void windz_bundle_deinit_alloc(windz_bundle * bundle, const mems_allocator * allocator)

        void windz_bundle_set_userdata(windz_bundle * bundle, void * userdata)
        void * windz_bundle_get_userdata(windz_bundle * bundle)

        void windz_bundle_reset(windz_bundle * bundle)
            Removes every shape.

        windz_shape * windz_bundle_get_shape(windz_bundle * bundle, windz_u64 id)
            The shape for `id`, or NULL when it was removed.

        windz_piece * windz_bundle_get_curves(windz_bundle * bundle, windz_size * len, windz_size * capacity)
            The pieces to upload, `len` and `capacity` in pieces (three float x, y points each).
            A shape's pieces start at its `curves_index`: first its `outline_len` pieces in contour
            order (not referenced by the rows), then the banded ones.

        windz_u32 * windz_bundle_get_rows(windz_bundle * bundle, windz_size * len, windz_size * capacity)
            The row table to upload, `len` and `capacity` in u32s (WINDZ_ROW_STRIDE a band).
            A shape's bands start at row `rows_index`.

    THE BUNDLE CACHE API

        windz_bool windz_bundle_maintain(windz_bundle * bundle, windz_u32 keep_epochs)
            Removes shapes not touched in the last `keep_epochs` epochs and compacts the data.
        void windz_bundle_next_epoch(windz_bundle * bundle)
        void windz_bundle_set_epoch(windz_bundle * bundle, windz_u32 epoch)
        windz_u32 windz_bundle_get_epoch(const windz_bundle * bundle)
        windz_bool windz_bundle_touch_shape(windz_bundle * bundle, windz_u64 id)
            Keeps the shape through the next maintain.

RENDERING
    For a pixel at shape-space point `p` with footprint `s` (shape units per pixel, per axis):
        dy0 = shape.bounds.min.y - p.y
        bands ri from band(-dy0 - s.y / 2) to band(-dy0 + s.y / 2),
            band(dy) = clamp(floor(dy * inv_band_height), 0, bands_len - 1)
        each band's y-window: [-s.y / 2, s.y / 2] clipped to dy0 + (ri, ri + 1) * band_height
            (unclipped when bands_len == 1)
        sum the pieces' box-filtered winding integrals over the window, divide by s.x * s.y,
        fold: nonzero min(|f|, 1), even-odd 1 - |1 - (f mod 2)|
    See windfoil.wgsl in windfoil-algorithm for the per-piece integral.

COMPILING & LINKING
    This library requires C99 or later, plus hw_mems.h and hw_ds.h from this repository.

    In one C/C++ file that includes this file, do this:
        #define WINDZ_IMPLEMENTATION
    before the include, that will create the implementation in that file.

    #define WINDZ_STATIC to declare all of the functions static.

    #define WINDZ_NO_CRT to not use the C standard library; then provide:
        WINDZ_LOG_ERROR, WINDZ_MEMMOVE, WINDZ_QSORT, WINDZ_FMAXF, WINDZ_FMINF,
        WINDZ_CEILF, WINDZ_FLOORF, WINDZ_POWF, WINDZ_ABORT

EXAMPLES
    windz_api * api;
    windz_bundle * bundle;
    WINDZ_ENSURE(windz_api_init_alloc(&api, WINDZ_NULL, &mems_system_allocator) == windz_ok);
    WINDZ_ENSURE(windz_bundle_init_alloc(&bundle, WINDZ_NULL, &mems_system_allocator) == windz_ok);

    windz_u64 shape_id;
    windz_begin(api, bundle);
        windz_begin_shape(api);
            windz_move_to(api, -10.0f, 0.0f);
            windz_quad_to(api, 0.0f, -10.0f, 10.0f, 0.0f);
            windz_quad_to(api, 0.0f, 10.0f, -10.0f, 0.0f);
            windz_close(api);
        windz_end_shape(api, &shape_id);
    WINDZ_ENSURE(windz_end(api) == windz_ok);
*/

#ifndef WINDZ_NO_CRT
#   include <stddef.h>
#   include <stdint.h>
#   include <stdbool.h>
#   include <stdlib.h>
#   include <string.h>
#   include <stdio.h>
#   include <math.h>
#endif

#ifndef WINDZ_NO_CRT
#   ifndef windz_size
#       define windz_size size_t
#   endif
#   ifndef windz_u32
#       define windz_u32 uint32_t
#   endif
#   ifndef windz_u64
#       define windz_u64 uint64_t
#   endif
#   ifndef windz_bool
#       define windz_bool bool
#   endif
#   ifndef windz_true
#       define windz_true true
#   endif
#   ifndef windz_false
#       define windz_false false
#   endif
#   ifndef WINDZ_NULL
#       define WINDZ_NULL NULL
#   endif
#else
#   ifndef windz_size
#      if defined(__SIZE_TYPE__)
#          define windz_size __SIZE_TYPE__
#      elif defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || \
       defined(__LP64__) || defined(_LP64) || (defined(__WORDSIZE) && __WORDSIZE == 64)
#          define windz_size unsigned long long
#      else
#          define windz_size unsigned int
#      endif
#   endif
#   ifndef windz_u32
#      define windz_u32 unsigned
#   endif
#   ifndef windz_u64
#      define windz_u64 unsigned long long
#   endif
#   ifndef windz_bool
#       define windz_bool int
#   endif
#   ifndef windz_true
#       define windz_true 1
#   endif
#   ifndef windz_false
#       define windz_false 0
#   endif
#   ifndef WINDZ_NULL
#      define WINDZ_NULL 0
#   endif
#endif

#ifndef WINDZ_EXPORT
#   ifdef WINDZ_STATIC
#       define WINDZ_EXPORT static
#   else
#       ifdef __cplusplus
#           define WINDZ_EXPORT extern "C"
#       else
#           define WINDZ_EXPORT extern
#       endif
#   endif
#endif

#ifndef WINDZ_NO_CRT
#   ifndef WINDZ_LOG_ERROR
#       define WINDZ_LOG_ERROR(...) fprintf(stderr, __VA_ARGS__)
#   endif
#   ifndef WINDZ_MEMMOVE
#       define WINDZ_MEMMOVE(dst, src, n) memmove(dst, src, n)
#   endif
#   ifndef WINDZ_QSORT
#       define WINDZ_QSORT(base, nel, width, compare) qsort(base, nel, width, compare)
#   endif
#   ifndef WINDZ_FMAXF
#       define WINDZ_FMAXF(a, b) fmaxf(a, b)
#   endif
#   ifndef WINDZ_FMINF
#       define WINDZ_FMINF(a, b) fminf(a, b)
#   endif
#   ifndef WINDZ_CEILF
#       define WINDZ_CEILF(v) ceilf(v)
#   endif
#   ifndef WINDZ_FLOORF
#       define WINDZ_FLOORF(v) floorf(v)
#   endif
#   ifndef WINDZ_POWF
#       define WINDZ_POWF(base, exp) powf(base, exp)
#   endif
#   ifndef WINDZ_ABORT
#       define WINDZ_ABORT() abort()
#   endif
#endif

#ifndef WINDZ_ASSERT
#   if defined(WINDZ_NO_ASSERT) || defined(NDEBUG)
#       define WINDZ_ASSERT(condition) ((void)(condition))
#   else
#       define WINDZ_ASSERT(condition) do { \
    if (!(condition)) { \
        WINDZ_LOG_ERROR("Assertion failed: %s, file %s:%d\n\n", #condition, __FILE__, __LINE__); \
        WINDZ_ABORT(); \
    } \
} while (0)
#   endif
#endif

#ifndef WINDZ_ENSURE
#   define WINDZ_ENSURE(condition) do { \
    if (!(condition)) { \
        WINDZ_LOG_ERROR("Assertion failed: %s, file %s:%d\n", #condition, __FILE__, __LINE__); \
        WINDZ_ABORT(); \
    } \
} while (0)
#endif

#ifndef WINDZ_TRY
#   define WINDZ_TRY(expr) do { \
    const windz_result __try_result = (expr); \
    if (__try_result != windz_ok) return __try_result; \
} while (0)
#endif

#define WINDZ_REMOVED ((windz_u32)-1)
#define WINDZ_EMPTY_PATH ((windz_u64)-1)
// bands a shape gets at most, and the pieces a band aims for
#define WINDZ_MAX_BANDS 64u
#define WINDZ_TARGET_PER_BAND 10u
// bands with more pieces than this are sorted by hull x-max, descending
#define WINDZ_SORT_MIN 4u
#define WINDZ_ROW_STRIDE 5u
#define WINDZ_ROW_START 0u
#define WINDZ_ROW_COUNT 1u
#define WINDZ_ROW_DENSITY 2u
#define WINDZ_ROW_X_MIN 3u
#define WINDZ_ROW_X_MAX 4u

#include "hw_mems.h"
#include "hw_ds.h"

typedef enum windz_result
{
    windz_ok = 1,
    windz_error = 2,
    windz_alloc = 3,
} windz_result;

typedef struct windz_point
{
    float x, y;
} windz_point;

// an xy-monotone quadratic: endpoints p0, p2, control p1
typedef struct windz_piece
{
    windz_point p0, p1, p2;
} windz_piece;

typedef struct windz_bounds
{
    windz_point min;
    windz_point max;
} windz_bounds;

typedef struct windz_options
{
    // monotone pieces a shape holds at most
    windz_size max_pieces;
    // cubic to quadratic fitting tolerance, in shape units
    float tolerance;
    windz_bool is_initialized;
} windz_options;

typedef struct windz_bundle_options
{
    windz_size max_shapes;
    // pieces, outline and banded
    windz_size max_curves;
    // u32s of the row table
    windz_size max_rows;
    windz_bool is_initialized;
} windz_bundle_options;

typedef struct windz_api windz_api;
typedef struct windz_bundle windz_bundle;

typedef struct windz_shape
{
    windz_u64 id;
    windz_u32 epoch;
    windz_bounds bounds;
    windz_u32 tag;
    // pieces from curves_index: outline_len in contour order, then the bands'
    windz_u32 curves_index;
    windz_u32 curves_len;
    windz_u32 outline_len;
    // bands from row rows_index (WINDZ_ROW_STRIDE u32s each), from bounds.min.y down
    windz_u32 rows_index;
    windz_u32 bands_len;
    float band_height;
    // 0 when bands_len is 1
    float inv_band_height;
} windz_shape;

WINDZ_EXPORT void windz_options_init(windz_options * options);

WINDZ_EXPORT windz_result windz_api_init(
    windz_api ** api,
    const windz_options * options,
    windz_size buffer_len,
    void * buffer,
    windz_size * required_size
);

WINDZ_EXPORT windz_result windz_api_init_alloc(
    windz_api ** api,
    const windz_options * options,
    const mems_allocator * allocator
);

WINDZ_EXPORT void windz_api_deinit_alloc(windz_api * api, const mems_allocator * allocator);

WINDZ_EXPORT windz_result windz_begin(windz_api * api, windz_bundle * bundle);
WINDZ_EXPORT windz_result windz_end(windz_api * api);
WINDZ_EXPORT windz_result windz_begin_shape(windz_api * api);
WINDZ_EXPORT windz_result windz_end_shape(windz_api * api, windz_u64 * shape_id);

WINDZ_EXPORT windz_result windz_set_tag(windz_api * api, windz_u32 tag);
WINDZ_EXPORT windz_result windz_move_to(windz_api * api, float x0, float y0);
WINDZ_EXPORT windz_result windz_line_to(windz_api * api, float x1, float y1);
WINDZ_EXPORT windz_result windz_quad_to(windz_api * api, float x1, float y1, float x2, float y2);
WINDZ_EXPORT windz_result windz_cubic_to(windz_api * api, float x1, float y1, float x2, float y2, float x3, float y3);
WINDZ_EXPORT windz_result windz_close(windz_api * api);

WINDZ_EXPORT void windz_bundle_options_init(windz_bundle_options * options);

WINDZ_EXPORT windz_result windz_bundle_init(
    windz_bundle ** bundle,
    const windz_bundle_options * options,
    windz_size buffer_len,
    void * buffer,
    windz_size * required_size
);

WINDZ_EXPORT windz_result windz_bundle_init_alloc(
    windz_bundle ** bundle,
    const windz_bundle_options * options,
    const mems_allocator * allocator
);

WINDZ_EXPORT void windz_bundle_deinit_alloc(windz_bundle * bundle, const mems_allocator * allocator);

WINDZ_EXPORT void windz_bundle_set_userdata(windz_bundle * bundle, void * userdata);
WINDZ_EXPORT void * windz_bundle_get_userdata(windz_bundle * bundle);

WINDZ_EXPORT void windz_bundle_reset(windz_bundle * bundle);
WINDZ_EXPORT windz_shape * windz_bundle_get_shape(windz_bundle * bundle, windz_u64 id);
WINDZ_EXPORT windz_piece * windz_bundle_get_curves(windz_bundle * bundle, windz_size * len, windz_size * capacity);
WINDZ_EXPORT windz_u32 * windz_bundle_get_rows(windz_bundle * bundle, windz_size * len, windz_size * capacity);

WINDZ_EXPORT windz_bool windz_bundle_maintain(windz_bundle * bundle, windz_u32 keep_epochs);
WINDZ_EXPORT void windz_bundle_next_epoch(windz_bundle * bundle);
WINDZ_EXPORT void windz_bundle_set_epoch(windz_bundle * bundle, windz_u32 epoch);
WINDZ_EXPORT windz_u32 windz_bundle_get_epoch(const windz_bundle * bundle);
WINDZ_EXPORT windz_bool windz_bundle_touch_shape(windz_bundle * bundle, windz_u64 shape_id);

#endif // WINDZ_H

#ifdef WINDZ_IMPLEMENTATION
#ifndef WINDZ_IMPLEMENTED
#define WINDZ_IMPLEMENTED

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME windz__u32_list
#define HWDS_ITEM windz_u32
#include "hw_ds.h"

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME windz__pieces
#define HWDS_ITEM windz_piece
#include "hw_ds.h"

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME windz__shapes
#define HWDS_ITEM windz_shape
#include "hw_ds.h"

typedef enum windz__api_state
{
    windz__api_state_init = 0,
    windz__api_state_draw = 1,
    windz__api_state_path = 2,
} windz__api_state;

struct windz_api
{
    windz__api_state state;
    windz_bundle * bundle;
    // the contour's start and the pen; segments since the last move_to
    windz_point start;
    windz_point pen;
    windz_bool has_pen;
    windz_bool has_segments;
    windz__pieces pieces;
    float tolerance;
    windz_u32 tag;
    windz_result last_error;
};

struct windz_bundle
{
    windz_u32 generation;
    windz_u32 epoch;
    windz_u32 epoch_maintained;
    void * userdata;
    windz__u32_list shape_indices;
    windz__u32_list free_shape_indices;
    windz__shapes shapes;
    windz__pieces curves;
    windz__u32_list rows;
    windz_result last_error;
};

#define WINDZ_OPTIONS_DEFAULT_MAX_PIECES (64u * 1024u)
#define WINDZ_OPTIONS_DEFAULT_TOLERANCE 0.25f

WINDZ_EXPORT void windz_options_init(windz_options * const options)
{
    if (options->is_initialized) return;
    options->max_pieces = options->max_pieces == 0 ? WINDZ_OPTIONS_DEFAULT_MAX_PIECES : options->max_pieces;
    options->tolerance = options->tolerance > 0.0f ? options->tolerance : WINDZ_OPTIONS_DEFAULT_TOLERANCE;
    options->is_initialized = windz_true;
}

WINDZ_EXPORT windz_result windz_api_init(
    windz_api ** const api,
    const windz_options * const options,
    const windz_size buffer_len,
    void * const buffer,
    windz_size * const required_size
)
{
    windz_options options2 = options == WINDZ_NULL ? (windz_options){0} : *options;
    windz_options_init(&options2);

    windz_size pieces_size;
    WINDZ_ENSURE(windz__pieces_init(WINDZ_NULL, options2.max_pieces, 0, WINDZ_NULL, &pieces_size) == hwds_alloc);

    *required_size = MEMS_ALIGN_FORWARD(sizeof(windz_api), MEMS_ALIGNOF(windz_piece)) + pieces_size;
    if (buffer_len < *required_size) return windz_alloc;

    *api = (windz_api *)buffer;
    **api = (windz_api){ .tolerance = options2.tolerance, .last_error = windz_ok };
    const windz_size offset = MEMS_ALIGN_FORWARD(sizeof(windz_api), MEMS_ALIGNOF(windz_piece));
    WINDZ_ENSURE(windz__pieces_init(
        &(*api)->pieces, options2.max_pieces, pieces_size, (void *)((mems_ptr)buffer + offset), &pieces_size
    ) == hwds_ok);

    return windz_ok;
}

WINDZ_EXPORT windz_result windz_api_init_alloc(
    windz_api ** const api,
    const windz_options * const options,
    const mems_allocator * const allocator
)
{
    windz_size required_size;
    WINDZ_ENSURE(windz_api_init(WINDZ_NULL, options, 0, WINDZ_NULL, &required_size) == windz_alloc);
    void * const buffer = mems_allocator_alloc(allocator, MEMS_ALIGN_DEFAULT, required_size);
    if (buffer == WINDZ_NULL) return windz_alloc;
    WINDZ_ENSURE(windz_api_init(api, options, required_size, buffer, &required_size) == windz_ok);
    return windz_ok;
}

WINDZ_EXPORT void windz_api_deinit_alloc(windz_api * const api, const mems_allocator * const allocator)
{
    mems_allocator_free(allocator, api);
}

WINDZ_EXPORT windz_result windz_begin(windz_api * const api, windz_bundle * const bundle)
{
    if (bundle->last_error != windz_ok) return bundle->last_error;
    WINDZ_ASSERT(api->state == windz__api_state_init);
    api->state = windz__api_state_draw;
    api->bundle = bundle;
    api->last_error = windz_ok;
    return windz_ok;
}

WINDZ_EXPORT windz_result windz_end(windz_api * const api)
{
    WINDZ_ASSERT(api->state == windz__api_state_draw);
    api->state = windz__api_state_init;
    api->bundle = WINDZ_NULL;
    return api->last_error;
}

WINDZ_EXPORT windz_result windz_begin_shape(windz_api * const api)
{
    if (api->last_error != windz_ok) return api->last_error;
    WINDZ_ASSERT(api->state == windz__api_state_draw);
    api->state = windz__api_state_path;
    api->has_pen = windz_false;
    api->has_segments = windz_false;
    windz__pieces_reset(&api->pieces);
    return windz_ok;
}

WINDZ_EXPORT windz_result windz_set_tag(windz_api * const api, const windz_u32 tag)
{
    api->tag = tag;
    return windz_ok;
}

static windz_result windz__fail(windz_api * const api, const windz_result result)
{
    if (api->last_error == windz_ok) api->last_error = result;
    return result;
}

static windz_result windz__push_piece(windz_api * const api, const windz_piece piece)
{
    // a point: no area, no outline
    if (piece.p0.x == piece.p2.x && piece.p0.y == piece.p2.y &&
        piece.p0.x == piece.p1.x && piece.p0.y == piece.p1.y) return windz_ok;
    windz_piece * const add = windz__pieces_append(&api->pieces);
    if (add == WINDZ_NULL) return windz__fail(api, windz_alloc);
    *add = piece;
    return windz_ok;
}

// the interior extremum of a quadratic component, strictly inside (0, 1), else -1
static float windz__extremum_t(const float p0, const float p1, const float p2)
{
    const float a = p0 - 2.0f * p1 + p2;
    if (a == 0.0f) return -1.0f;
    const float t = (p0 - p1) / a;
    return t > 0.0f && t < 1.0f ? t : -1.0f;
}

static void windz__subdivide(const windz_piece q, const float t, windz_piece * const left, windz_piece * const right)
{
    const windz_point a = { q.p0.x + (q.p1.x - q.p0.x) * t, q.p0.y + (q.p1.y - q.p0.y) * t };
    const windz_point b = { q.p1.x + (q.p2.x - q.p1.x) * t, q.p1.y + (q.p2.y - q.p1.y) * t };
    const windz_point m = { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t };
    *left = (windz_piece){ q.p0, a, m };
    *right = (windz_piece){ m, b, q.p2 };
}

// a quadratic as its 1-3 xy-monotone pieces, in curve order
static windz_result windz__push_quad(windz_api * const api, const windz_piece q)
{
    const float tx = windz__extremum_t(q.p0.x, q.p1.x, q.p2.x);
    const float ty = windz__extremum_t(q.p0.y, q.p1.y, q.p2.y);
    float splits[2] = { -1.0f, -1.0f };
    if (tx >= 0.0f && ty >= 0.0f)
    {
        splits[0] = WINDZ_FMINF(tx, ty);
        splits[1] = WINDZ_FMAXF(tx, ty);
    }
    else splits[0] = tx >= 0.0f ? tx : ty;

    windz_piece rest = q;
    float consumed = 0.0f;
    for (int i = 0; i < 2; i++)
    {
        const float t = splits[i];
        if (t < 0.0f) continue;
        const float denom = 1.0f - consumed;
        const float local = denom > 0.0f ? (t - consumed) / denom : 1.0f;
        if (!(local > 0.0f && local < 1.0f)) continue;
        windz_piece left;
        windz__subdivide(rest, local, &left, &rest);
        WINDZ_TRY(windz__push_piece(api, left));
        consumed = t;
    }
    return windz__push_piece(api, rest);
}

static windz_result windz__push_line(windz_api * const api, const windz_point p0, const windz_point p1)
{
    if (p0.x == p1.x && p0.y == p1.y) return windz_ok;
    return windz__push_piece(api, (windz_piece){ p0, { (p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f }, p1 });
}

// closes an open subpath with a line to its start
static windz_result windz__close_contour(windz_api * const api)
{
    if (api->has_segments) WINDZ_TRY(windz__push_line(api, api->pen, api->start));
    api->has_segments = windz_false;
    api->pen = api->start;
    return windz_ok;
}

WINDZ_EXPORT windz_result windz_move_to(windz_api * const api, const float x0, const float y0)
{
    if (api->last_error != windz_ok) return api->last_error;
    WINDZ_ASSERT(api->state == windz__api_state_path);
    WINDZ_TRY(windz__close_contour(api));
    api->start = (windz_point){ x0, y0 };
    api->pen = api->start;
    api->has_pen = windz_true;
    return windz_ok;
}

WINDZ_EXPORT windz_result windz_line_to(windz_api * const api, const float x1, const float y1)
{
    if (api->last_error != windz_ok) return api->last_error;
    WINDZ_ASSERT(api->state == windz__api_state_path);
    if (!api->has_pen) return windz_move_to(api, x1, y1);
    const windz_point p1 = { x1, y1 };
    WINDZ_TRY(windz__push_line(api, api->pen, p1));
    api->pen = p1;
    api->has_segments = windz_true;
    return windz_ok;
}

WINDZ_EXPORT windz_result windz_quad_to(windz_api * const api, const float x1, const float y1, const float x2, const float y2)
{
    if (api->last_error != windz_ok) return api->last_error;
    WINDZ_ASSERT(api->state == windz__api_state_path);
    if (!api->has_pen) WINDZ_TRY(windz_move_to(api, x1, y1));
    const windz_piece q = { api->pen, { x1, y1 }, { x2, y2 } };
    WINDZ_TRY(windz__push_quad(api, q));
    api->pen = q.p2;
    api->has_segments = windz_true;
    return windz_ok;
}

static windz_point windz__cubic_at(const windz_point p[4], const float t)
{
    const float mt = 1.0f - t;
    const float a = mt * mt * mt, b = 3.0f * mt * mt * t, c = 3.0f * mt * t * t, d = t * t * t;
    return (windz_point){
        a * p[0].x + b * p[1].x + c * p[2].x + d * p[3].x,
        a * p[0].y + b * p[1].y + c * p[2].y + d * p[3].y,
    };
}

static windz_point windz__cubic_tangent(const windz_point p[4], const float t)
{
    const float mt = 1.0f - t;
    const float a = 3.0f * mt * mt, b = 6.0f * mt * t, c = 3.0f * t * t;
    return (windz_point){
        a * (p[1].x - p[0].x) + b * (p[2].x - p[1].x) + c * (p[3].x - p[2].x),
        a * (p[1].y - p[0].y) + b * (p[2].y - p[1].y) + c * (p[3].y - p[2].y),
    };
}

// a cubic as n quadratics, n from the cubic's third-derivative error bound
WINDZ_EXPORT windz_result windz_cubic_to(
    windz_api * const api,
    const float x1, const float y1,
    const float x2, const float y2,
    const float x3, const float y3
)
{
    if (api->last_error != windz_ok) return api->last_error;
    WINDZ_ASSERT(api->state == windz__api_state_path);
    if (!api->has_pen) WINDZ_TRY(windz_move_to(api, x1, y1));
    const windz_point c[4] = { api->pen, { x1, y1 }, { x2, y2 }, { x3, y3 } };

    const float dx = (3.0f * c[2].x - c[3].x) - (3.0f * c[1].x - c[0].x);
    const float dy = (3.0f * c[2].y - c[3].y) - (3.0f * c[1].y - c[0].y);
    const float max_err = 432.0f * api->tolerance * api->tolerance;
    float nf = WINDZ_CEILF(WINDZ_POWF((dx * dx + dy * dy) / max_err, 1.0f / 6.0f));
    nf = WINDZ_FMINF(WINDZ_FMAXF(nf, 1.0f), 64.0f);
    const int n = (int)nf;

    windz_point p0 = c[0];
    for (int i = 0; i < n; i++)
    {
        const float t0 = (float)i / (float)n;
        const float t1 = (float)(i + 1) / (float)n;
        const float scale = (t1 - t0) * (1.0f / 3.0f);
        const windz_point p3 = i + 1 == n ? c[3] : windz__cubic_at(c, t1);
        const windz_point d0 = windz__cubic_tangent(c, t0);
        const windz_point d1 = windz__cubic_tangent(c, t1);
        // the quadratic through the segment's two cubic control points' average
        const windz_point a = { p0.x + d0.x * scale, p0.y + d0.y * scale };
        const windz_point b = { p3.x - d1.x * scale, p3.y - d1.y * scale };
        const windz_point ctrl = {
            ((3.0f * a.x - p0.x) + (3.0f * b.x - p3.x)) * 0.25f,
            ((3.0f * a.y - p0.y) + (3.0f * b.y - p3.y)) * 0.25f,
        };
        WINDZ_TRY(windz__push_quad(api, (windz_piece){ p0, ctrl, p3 }));
        p0 = p3;
    }
    api->pen = c[3];
    api->has_segments = windz_true;
    return windz_ok;
}

WINDZ_EXPORT windz_result windz_close(windz_api * const api)
{
    if (api->last_error != windz_ok) return api->last_error;
    WINDZ_ASSERT(api->state == windz__api_state_path);
    return windz__close_contour(api);
}

static float windz__piece_x_min(const windz_piece * const p)
{
    return WINDZ_FMINF(WINDZ_FMINF(p->p0.x, p->p1.x), p->p2.x);
}

static float windz__piece_x_max(const windz_piece * const p)
{
    return WINDZ_FMAXF(WINDZ_FMAXF(p->p0.x, p->p1.x), p->p2.x);
}

static int windz__piece_compare(const void * const a, const void * const b)
{
    const float xa = windz__piece_x_max((const windz_piece *)a);
    const float xb = windz__piece_x_max((const windz_piece *)b);
    return xa > xb ? -1 : xa < xb ? 1 : 0;
}

static windz_u32 windz__band_index(const float dy, const float inv_h, const windz_u32 bands)
{
    if (!(inv_h > 0.0f)) return 0u;
    const float f = WINDZ_FLOORF(dy * inv_h);
    if (!(f > 0.0f)) return 0u;
    return f >= (float)(bands - 1u) ? bands - 1u : (windz_u32)f;
}

static windz_u32 windz__f32_bits(const float v)
{
    union { float f; windz_u32 u; } b;
    b.f = v;
    return b.u;
}

// the monotone quadratic a t^2 + b t + e0 = v on [0, 1], saturating at the ends
static double windz__mono_root(const double a, const double b, const double e0, const double e1, const double v, const windz_bool rising)
{
    if (rising ? e0 >= v : e0 <= v) return 0.0;
    if (rising ? e1 <= v : e1 >= v) return 1.0;
    const double c = e0 - v;
    double t;
    if (fabs(a) < 1e-12 * fmax(fabs(b), 1.0)) t = -c / b;
    else
    {
        const double disc = fmax(b * b - 4.0 * a * c, 0.0);
        const double q = -0.5 * (b + (b >= 0.0 ? 1.0 : -1.0) * sqrt(disc));
        const double r1 = q / a, r2 = q != 0.0 ? c / q : 0.0;
        t = (2.0 * a * r1 + b) * (rising ? 1.0 : -1.0) >= 0.0 ? r1 : r2;
    }
    return fmin(fmax(t, 0.0), 1.0);
}

// the exact winding integral of a piece over the strip [b0, b1], x relative to x0
static double windz__piece_area(const windz_piece * const p, const double x0, const double b0, const double b1)
{
    const double X0 = p->p0.x, Y0 = p->p0.y, CX = p->p1.x, CY = p->p1.y, X1 = p->p2.x, Y1 = p->p2.y;
    const double lo = fmax(b0, fmin(Y0, Y1));
    const double hi = fmin(b1, fmax(Y0, Y1));
    if (hi <= lo) return 0.0;
    const windz_bool rising = Y1 >= Y0;
    const double ay = Y0 - 2.0 * CY + Y1, by = 2.0 * (CY - Y0);
    const double ta = windz__mono_root(ay, by, Y0, Y1, rising ? lo : hi, rising);
    const double tb = windz__mono_root(ay, by, Y0, Y1, rising ? hi : lo, rising);
    if (tb <= ta) return 0.0;
    const double ax = X0 - 2.0 * CX + X1, bx = 2.0 * (CX - X0), cx = X0 - x0;
    const double c3 = 2.0 * ax * ay, c2 = ax * by + 2.0 * bx * ay, c1 = bx * by + 2.0 * cx * ay, c0 = cx * by;
    #define WINDZ__F(t) ((((c3 / 4.0) * (t) + c2 / 3.0) * (t) + c1 / 2.0) * (t) * (t) + c0 * (t))
    const double area = WINDZ__F(tb) - WINDZ__F(ta);
    #undef WINDZ__F
    return area;
}

WINDZ_EXPORT windz_result windz_end_shape(windz_api * const api, windz_u64 * const out_shape_id)
{
    if (api->last_error != windz_ok) return api->last_error;
    WINDZ_ASSERT(api->state == windz__api_state_path);
    WINDZ_TRY(windz__close_contour(api));
    api->state = windz__api_state_draw;

    const windz_size n = api->pieces.len;
    const windz_piece * const pieces = api->pieces.items;
    windz_bounds bounds = { { INFINITY, INFINITY }, { -INFINITY, -INFINITY } };
    for (windz_size i = 0; i < n; i++)
    {
        const windz_point * const p = &pieces[i].p0;
        for (int j = 0; j < 3; j++)
        {
            bounds.min.x = WINDZ_FMINF(bounds.min.x, p[j].x);
            bounds.min.y = WINDZ_FMINF(bounds.min.y, p[j].y);
            bounds.max.x = WINDZ_FMAXF(bounds.max.x, p[j].x);
            bounds.max.y = WINDZ_FMAXF(bounds.max.y, p[j].y);
        }
    }
    if (n == 0 || !(bounds.max.y > bounds.min.y) || !(bounds.max.x > bounds.min.x))
    {
        *out_shape_id = WINDZ_EMPTY_PATH;
        return windz_ok;
    }

    windz_bundle * const bundle = api->bundle;
    const windz_bundle old = *bundle;
    windz_result result = windz_alloc;

    const float y0 = bounds.min.y, y1 = bounds.max.y;
    windz_u32 bands = n <= WINDZ_TARGET_PER_BAND ? 1u : (windz_u32)((n + WINDZ_TARGET_PER_BAND - 1u) / WINDZ_TARGET_PER_BAND);
    if (bands > WINDZ_MAX_BANDS) bands = WINDZ_MAX_BANDS;
    const float inv_h = bands > 1u ? (float)bands / (y1 - y0) : 0.0f;
    // the edges the shader clips with, so filing and gathering share one grid
    const float band_h = bands > 1u ? 1.0f / inv_h : y1 - y0;
    // files a piece into a band past the one its extent maps to by this margin, against rounding
    const float margin = band_h * (1.0f / 1024.0f);

    windz_u32 shape_slot;
    windz_u32 * const free_slot = windz__u32_list_pop(&bundle->free_shape_indices);
    windz_u32 * slot;
    if (free_slot != WINDZ_NULL)
    {
        shape_slot = *free_slot;
        slot = bundle->shape_indices.items + shape_slot;
    }
    else
    {
        shape_slot = (windz_u32)bundle->shape_indices.len;
        slot = windz__u32_list_append(&bundle->shape_indices);
        if (slot == WINDZ_NULL) goto fail;
    }
    windz_shape * const shape = windz__shapes_append(&bundle->shapes);
    if (shape == WINDZ_NULL) goto fail;
    *slot = (windz_u32)old.shapes.len;

    const windz_size curves_index = bundle->curves.len;
    windz_piece * const outline = windz__pieces_append_many(&bundle->curves, n);
    if (outline == WINDZ_NULL) goto fail;
    WINDZ_MEMMOVE(outline, pieces, n * sizeof(windz_piece));

    windz_u32 * const rows = windz__u32_list_append_many(&bundle->rows, (windz_size)bands * WINDZ_ROW_STRIDE);
    if (rows == WINDZ_NULL) goto fail;

    // the x reference for the band areas (any constant works for closed contours)
    const double x_left = bounds.min.x;
    const double strip_h = bands > 1u ? ((double)y1 - (double)y0) / bands : (double)y1 - (double)y0;
    for (windz_u32 b = 0; b < bands; b++)
    {
        const windz_size start = bundle->curves.len;
        float x_min = 3e38f, x_max = -3e38f;
        double area = 0.0;
        const double b0 = (double)y0 + b * strip_h, b1 = (double)y0 + (b + 1u) * strip_h;
        for (windz_size i = 0; i < n; i++)
        {
            const windz_piece * const p = pieces + i;
            const float lo_y = WINDZ_FMINF(WINDZ_FMINF(p->p0.y, p->p1.y), p->p2.y);
            const float hi_y = WINDZ_FMAXF(WINDZ_FMAXF(p->p0.y, p->p1.y), p->p2.y);
            const windz_u32 lo = windz__band_index(lo_y - y0 - margin, inv_h, bands);
            const windz_u32 hi = windz__band_index(hi_y - y0 + margin, inv_h, bands);
            if (b < lo || b > hi) continue;
            x_min = WINDZ_FMINF(x_min, windz__piece_x_min(p));
            x_max = WINDZ_FMAXF(x_max, windz__piece_x_max(p));
            area += windz__piece_area(p, x_left, b0, b1);
            // horizontal: no winding, kept for the density only
            if (p->p0.y == p->p1.y && p->p0.y == p->p2.y) continue;
            windz_piece * const add = windz__pieces_append(&bundle->curves);
            if (add == WINDZ_NULL) goto fail;
            *add = *p;
        }
        const windz_size count = bundle->curves.len - start;
        if (count > WINDZ_SORT_MIN) WINDZ_QSORT(bundle->curves.items + start, count, sizeof(windz_piece), windz__piece_compare);
        const double width = x_max > x_min ? (double)x_max - (double)x_min : 0.0;
        const double density = area / fmax((double)band_h * width, 1e-30);
        windz_u32 * const row = rows + (windz_size)b * WINDZ_ROW_STRIDE;
        row[WINDZ_ROW_START] = (windz_u32)(start - curves_index);
        row[WINDZ_ROW_COUNT] = (windz_u32)count;
        row[WINDZ_ROW_DENSITY] = windz__f32_bits((float)density);
        row[WINDZ_ROW_X_MIN] = windz__f32_bits(x_min);
        row[WINDZ_ROW_X_MAX] = windz__f32_bits(x_max);
    }

    *out_shape_id = (windz_u64)shape_slot | ((windz_u64)(++bundle->generation) << 32);
    *shape = (windz_shape){
        .id = *out_shape_id,
        .epoch = bundle->epoch,
        .bounds = bounds,
        .tag = api->tag,
        .curves_index = (windz_u32)curves_index,
        .curves_len = (windz_u32)(bundle->curves.len - curves_index),
        .outline_len = (windz_u32)n,
        .rows_index = (windz_u32)(old.rows.len / WINDZ_ROW_STRIDE),
        .bands_len = bands,
        .band_height = band_h,
        .inv_band_height = inv_h,
    };
    return windz_ok;

fail:
    // the lists only grew: restoring their lengths drops what this shape added
    bundle->shape_indices.len = old.shape_indices.len;
    bundle->free_shape_indices.len = old.free_shape_indices.len;
    bundle->shapes.len = old.shapes.len;
    bundle->curves.len = old.curves.len;
    bundle->rows.len = old.rows.len;
    bundle->generation = old.generation;
    return windz__fail(api, result);
}

#define WINDZ_BUNDLE_OPTIONS_DEFAULT_MAX_SHAPES (64u * 1024u)
#define WINDZ_BUNDLE_OPTIONS_DEFAULT_MAX_CURVES (1024u * 1024u)
#define WINDZ_BUNDLE_OPTIONS_DEFAULT_MAX_ROWS (1024u * 1024u)

WINDZ_EXPORT void windz_bundle_options_init(windz_bundle_options * const options)
{
    if (options->is_initialized) return;
    options->max_shapes = options->max_shapes == 0 ? WINDZ_BUNDLE_OPTIONS_DEFAULT_MAX_SHAPES : options->max_shapes;
    options->max_curves = options->max_curves == 0 ? WINDZ_BUNDLE_OPTIONS_DEFAULT_MAX_CURVES : options->max_curves;
    options->max_rows = options->max_rows == 0 ? WINDZ_BUNDLE_OPTIONS_DEFAULT_MAX_ROWS : options->max_rows;
    options->is_initialized = windz_true;
}

WINDZ_EXPORT windz_result windz_bundle_init(
    windz_bundle ** const bundle,
    const windz_bundle_options * const options,
    const windz_size buffer_len,
    void * const buffer,
    windz_size * const required_size
)
{
    windz_bundle_options options2 = options == WINDZ_NULL ? (windz_bundle_options){0} : *options;
    windz_bundle_options_init(&options2);

    windz_size indices_size, shapes_size, curves_size, rows_size;
    WINDZ_ENSURE(windz__u32_list_init(WINDZ_NULL, options2.max_shapes, 0, WINDZ_NULL, &indices_size) == hwds_alloc);
    WINDZ_ENSURE(windz__shapes_init(WINDZ_NULL, options2.max_shapes, 0, WINDZ_NULL, &shapes_size) == hwds_alloc);
    WINDZ_ENSURE(windz__pieces_init(WINDZ_NULL, options2.max_curves, 0, WINDZ_NULL, &curves_size) == hwds_alloc);
    WINDZ_ENSURE(windz__u32_list_init(WINDZ_NULL, options2.max_rows, 0, WINDZ_NULL, &rows_size) == hwds_alloc);

    windz_size offsets[5];
    windz_size size = sizeof(windz_bundle);
    size = MEMS_ALIGN_FORWARD(size, 16u);
    offsets[0] = size;
    size += indices_size;
    size = MEMS_ALIGN_FORWARD(size, 16u);
    offsets[1] = size;
    size += indices_size;
    size = MEMS_ALIGN_FORWARD(size, 16u);
    offsets[2] = size;
    size += shapes_size;
    size = MEMS_ALIGN_FORWARD(size, 16u);
    offsets[3] = size;
    size += curves_size;
    size = MEMS_ALIGN_FORWARD(size, 16u);
    offsets[4] = size;
    size += rows_size;
    *required_size = size;
    if (buffer_len < *required_size) return windz_alloc;

    const mems_ptr base = (mems_ptr)buffer;
    *bundle = (windz_bundle *)buffer;
    **bundle = (windz_bundle){ .last_error = windz_ok };
    WINDZ_ENSURE(windz__u32_list_init(&(*bundle)->shape_indices, options2.max_shapes, indices_size, (void *)(base + offsets[0]), &indices_size) == hwds_ok);
    WINDZ_ENSURE(windz__u32_list_init(&(*bundle)->free_shape_indices, options2.max_shapes, indices_size, (void *)(base + offsets[1]), &indices_size) == hwds_ok);
    WINDZ_ENSURE(windz__shapes_init(&(*bundle)->shapes, options2.max_shapes, shapes_size, (void *)(base + offsets[2]), &shapes_size) == hwds_ok);
    WINDZ_ENSURE(windz__pieces_init(&(*bundle)->curves, options2.max_curves, curves_size, (void *)(base + offsets[3]), &curves_size) == hwds_ok);
    WINDZ_ENSURE(windz__u32_list_init(&(*bundle)->rows, options2.max_rows, rows_size, (void *)(base + offsets[4]), &rows_size) == hwds_ok);
    return windz_ok;
}

WINDZ_EXPORT windz_result windz_bundle_init_alloc(
    windz_bundle ** const bundle,
    const windz_bundle_options * const options,
    const mems_allocator * const allocator
)
{
    windz_size required_size;
    WINDZ_ENSURE(windz_bundle_init(WINDZ_NULL, options, 0, WINDZ_NULL, &required_size) == windz_alloc);
    void * const buffer = mems_allocator_alloc(allocator, MEMS_ALIGN_DEFAULT, required_size);
    if (buffer == WINDZ_NULL) return windz_alloc;
    WINDZ_ENSURE(windz_bundle_init(bundle, options, required_size, buffer, &required_size) == windz_ok);
    return windz_ok;
}

WINDZ_EXPORT void windz_bundle_deinit_alloc(windz_bundle * const bundle, const mems_allocator * const allocator)
{
    mems_allocator_free(allocator, bundle);
}

WINDZ_EXPORT void windz_bundle_set_userdata(windz_bundle * const bundle, void * const userdata)
{
    bundle->userdata = userdata;
}

WINDZ_EXPORT void * windz_bundle_get_userdata(windz_bundle * const bundle)
{
    return bundle->userdata;
}

WINDZ_EXPORT void windz_bundle_reset(windz_bundle * const bundle)
{
    windz__u32_list_reset(&bundle->shape_indices);
    windz__u32_list_reset(&bundle->free_shape_indices);
    windz__shapes_reset(&bundle->shapes);
    windz__pieces_reset(&bundle->curves);
    windz__u32_list_reset(&bundle->rows);
    bundle->last_error = windz_ok;
}

WINDZ_EXPORT windz_shape * windz_bundle_get_shape(windz_bundle * const bundle, const windz_u64 id)
{
    const windz_u32 slot = (windz_u32)(id & 0xFFFFFFFFu);
    if (id == WINDZ_EMPTY_PATH || slot >= bundle->shape_indices.len) return WINDZ_NULL;
    const windz_u32 index = bundle->shape_indices.items[slot];
    if (index == WINDZ_REMOVED) return WINDZ_NULL;
    windz_shape * const shape = bundle->shapes.items + index;
    return shape->id == id ? shape : WINDZ_NULL;
}

WINDZ_EXPORT windz_piece * windz_bundle_get_curves(windz_bundle * const bundle, windz_size * const len, windz_size * const capacity)
{
    *len = bundle->curves.len;
    *capacity = bundle->curves.capacity;
    return bundle->curves.items;
}

WINDZ_EXPORT windz_u32 * windz_bundle_get_rows(windz_bundle * const bundle, windz_size * const len, windz_size * const capacity)
{
    *len = bundle->rows.len;
    *capacity = bundle->rows.capacity;
    return bundle->rows.items;
}

WINDZ_EXPORT windz_bool windz_bundle_maintain(windz_bundle * const bundle, const windz_u32 keep_epochs)
{
    const windz_u32 cutoff = keep_epochs <= bundle->epoch ? bundle->epoch - keep_epochs : 0;
    if (bundle->epoch_maintained >= cutoff) return windz_false;

    windz_size shapes_n = 0, curves_n = 0, rows_n = 0;
    for (windz_size i = 0; i < bundle->shapes.len; i++)
    {
        windz_shape shape = bundle->shapes.items[i];
        const windz_u32 slot = (windz_u32)(shape.id & 0xFFFFFFFFu);
        if (shape.epoch <= cutoff)
        {
            bundle->shape_indices.items[slot] = WINDZ_REMOVED;
            windz_u32 * const free_slot = windz__u32_list_append(&bundle->free_shape_indices);
            WINDZ_ASSERT(free_slot != WINDZ_NULL);
            *free_slot = slot;
            continue;
        }
        const windz_size rows_len = (windz_size)shape.bands_len * WINDZ_ROW_STRIDE;
        WINDZ_MEMMOVE(bundle->curves.items + curves_n, bundle->curves.items + shape.curves_index, shape.curves_len * sizeof(windz_piece));
        WINDZ_MEMMOVE(bundle->rows.items + rows_n, bundle->rows.items + (windz_size)shape.rows_index * WINDZ_ROW_STRIDE, rows_len * sizeof(windz_u32));
        shape.curves_index = (windz_u32)curves_n;
        shape.rows_index = (windz_u32)(rows_n / WINDZ_ROW_STRIDE);
        curves_n += shape.curves_len;
        rows_n += rows_len;
        bundle->shape_indices.items[slot] = (windz_u32)shapes_n;
        bundle->shapes.items[shapes_n++] = shape;
    }
    bundle->shapes.len = shapes_n;
    bundle->curves.len = curves_n;
    bundle->rows.len = rows_n;
    bundle->epoch_maintained = cutoff;
    return windz_true;
}

WINDZ_EXPORT void windz_bundle_next_epoch(windz_bundle * const bundle)
{
    bundle->epoch++;
}

WINDZ_EXPORT void windz_bundle_set_epoch(windz_bundle * const bundle, const windz_u32 epoch)
{
    bundle->epoch = epoch;
}

WINDZ_EXPORT windz_u32 windz_bundle_get_epoch(const windz_bundle * const bundle)
{
    return bundle->epoch;
}

WINDZ_EXPORT windz_bool windz_bundle_touch_shape(windz_bundle * const bundle, const windz_u64 shape_id)
{
    windz_shape * const shape = windz_bundle_get_shape(bundle, shape_id);
    if (shape == WINDZ_NULL) return windz_false;
    shape->epoch = bundle->epoch;
    return windz_true;
}

#endif // WINDZ_IMPLEMENTED
#endif // WINDZ_IMPLEMENTATION

#ifndef WINDZ_LICENSE
#define WINDZ_LICENSE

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

The band packing (monotone splitting, row bands, band density) is a port of
windfoil-algorithm (https://github.com/texel-org/windfoil-algorithm),
licensed under the Apache License, Version 2.0:
http://www.apache.org/licenses/LICENSE-2.0
*/

#endif // WINDZ_LICENSE
