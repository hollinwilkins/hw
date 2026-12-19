// Copyright (C) 2026 Hollin Wilkins
// SPDX-License-Identifier: Zlib

#ifndef SLUGZ_H
#define SLUGZ_H

/*

slugz.h v0.1.0 - slug (Eric Lengyel) band packer
by Hollin Wilkins

SECURITY
    This library provides no security guarantees whatsoever.

WHAT DOES THIS LIBRARY DO?
    Font rendering is needed in a variety of contexts on the computer: text editing, application UIs,
    in-game graphics with text in perspective, as well as many other uses. For 2d applications,
    caching glyphs at subpixel offsets into texture atlases, then blitting them to the screen is a common
    way to handle text rendering. This is extremely fast, but is not a valid strategy for rendering animated
    text. For 3d applications that may need to render text in 3d perspective, simply rendering 2d text to a quad
    and then transforming the quad into 3d space produces poor results. Slug solves these problems by
    rendering the actual Bezier curves of vector graphics correctly even when under  perspective transform.
    Slug rendering integrates with any existing rendering pipeline, 2d or 3d, with about ~200 lines of shader code.
    The CPU side needs to pack quadratic beziers into textures, along with lookup tables for vertical/horizontal
    bands and complete shapes. This library implements the CPU side of packing all of the data and leaves the
    actual rendering up to the user, as there are many ways to render Slug shapes.

FEATURES
    -   no hard C runtime requirements
    -   single static memory allocations provided by caller for api, fonts, and text objects
    -   use lines, quadratic beziers, and cubic beziers
    -   float16 packing of the design-space curves (reduces memory footprint)

NOTE ON CUBIC BEZIERS
    Cubic beziers are converted into quadratic beziers before being packed into the Slug bundle. Fitting quadratic
    beziers to cubic beziers is an imperfect process and results in error loss. This error loss is tunable with this
    library. In order to get your shapes rendering properlyr, make sure to scale your design space curves at the largest
    scale you will render them at. This is only needed if you use cubic beziers, quadratics and lines will scale without
    any error loss.

API
    There are 2 main objects to work with
        1.  slugz_api       -   context for driving all of the slugz API
        2.  slugz_bundle    -   collection of packed Slug shapes, ready to upload to GPU

    General usage flow is:
        1.  create your slugz_api
        2.  create your slugz_bundle
        3.  draw shapes into your slugz_bundle and store their ids as you build them
        4.  upload curve and band data to the gpu
        5.  index into the curve/band data using your saved shapes to render into your scene

    Memory management
        Memory is managed entirely by the user. Functions that require an allocated buffer
        will always have an output parameter to specify the required size of the buffer.
        You can "dry-run" these functions with NULL buffers to get sizing requirements.

        This library also integrates with hw_mems.h allocator. Functions that require
        memory allocations will have a `*_alloc` version that takes in a mems_allocator
        instead of an allocated buffer. These are provided for convenience.

    Error handling
        The API uses a sticky error pattern. Errors are sticky to the slugz_bundle objects,
        so if building fails, so will text flow and iteration. Every API function that
        can error will return a scripz_result.
            -   slugz_ok        -   indicates successful operation
            -   slugz_error     -   indicates an error occurred
            -   slugz_alloc     -   indicates this operation will succeed
                                    if retried with a larger buffer

API DOCUMENTATION

    THE BUILDER API

        slugz_result slugz_api_init(
            slugz_api ** api,                   // builder api
            const slugz_options * options,      // builder options (memory sizing)
            slugz_size buffer_len,              // length of `buffer` in bytes, 0 for "dry-run"
            void * buffer,                      // allocated buffer, SLUGZ_NULL for "dry-run"
            slugz_size * required_size          // required `buffer_len` of `buffer`
        )
            Places and initializes the builder API.
            Return slugz_alloc if buffer is not large enough. Use `required_size` to allocate
            properly-sized buffer.

        slugz_result slugz_api_init_alloc(
            slugz_api ** api,                   // builder api
            const slugz_options * options,      // builder options (memory sizing)
            const mems_allocator * allocator    // memory allocator
        )
            Places and initializes the builder API using `allocator` to allocate memory.
            See `slugz_api_init`.

        void slugz_api_deinit_alloc(
            slugz_api * api,                    // builder api
            const mems_allocator * allocator    // memory allocator
        )
            Frees all memory of the API using `allocator`.

        slugz_result slugz_begin(
            slugz_api * api,                // builder api
            slugz_bundle * bundle           // bundle to add shapes to
        )
            Opens `bundle` to start adding more shapes to.

        slugz_result slugz_end(
            slugz_api * api     // builder api
        )
            Closes `bundle`, ends the builder session.

        slugz_result slugz_begin_shape(
            slugz_api * api     // builder api
        )
            Begins a new shape in the bundle. Paths can have multiple subpaths with
            different winding directions, allowing for non-zero or even-odd fills.

        slugz_result slugz_end_shape(
            slugz_api * api,            // builder api
            slugz_u64 * shape_id        // id of the new shape
        )
            Stops building a shape and commits it to the bundle. `shape_id` includes a generation as well as an id.
            This is to make sure that removed shapes don't come back to life.

        slugz_result slugz_set_tag(
            slugz_api * api,        // builder api
            slugz_u32 tag           // user-defined tag
        )
            Sets a user-defined tag that will be saved to any shapes that are closed during this session.
            Can be updated between shapes.

        slugz_result slugz_move_to(
            slugz_api * api,        // builder api
            float x0,               // new x position of pen
            float y0                // new y position of pen
        )
            Updates the pen position. Closes a currently open subpath with a line segment.

        slugz_result slugz_line_to(
            slugz_api * api,        // builder api
            float x1,               // end x position of line
            float y1                // end y position of line
        )
            Draws a line from the current pen position to `x1`, `y1`.

        slugz_result slugz_quad_to(
            slugz_api * api,        // builder api
            float x1,               // x of control point
            float y1,               // y of control point
            float x2,               // end x of quad
            float y2                // end y of quad
        )
            Draws a quadratic bezier through control point `x1`, `y1` to end point `x2`, `y2`.

        slugz_result slugz_cubic_to(
            slugz_api * api,        // builder api
            float x1,               // x of control point 1
            float y1,               // y of control point 1
            float x2,               // x of control point 2
            float y2,               // y of control point 2
            float x3,               // end x of cubic
            float y3                // end y of cubic
        )
            Draws a cubic bezier through control points `x1`, `y1, and `x2`, `y2` to end point `x3`, `y3`.

        slugz_result slugz_close(
            slugz_api * api         // builder api
        )
            Closes the currently-open subpath with a line segment if it is not already a closed path.

    THE BUNDLE API

        slugz_result slugz_bundle_init(
            slugz_bundle ** bundle,                 // slug bundle
            const slugz_bundle_options * options,   // bundle options (memory sizing)
            slugz_size buffer_len,                  // length of `buffer` in bytes, 0 for "dry-run"
            void * buffer,                          // allocated buffer, SLUGZ_NULL for "dry-run"
            slugz_size * required_size              // required `buffer_len` of `buffer`
        )
            Places and initializes a bundle of slug shapes.
            Return slugz_alloc if buffer is not large enough. Use `required_size` to allocate
                properly-sized buffer.

        slugz_result slugz_bundle_init_alloc(
            slugz_bundle ** bundle,                 // slug bundle
            const slugz_bundle_options * options,   // bundle options (memory sizing)
            const mems_allocator * allocator        // memory allocator
        )
            Places and initializes a bundle of slug shapes. Uses `allocator` to allocator memory.

        void slugz_bundle_deinit_alloc(
            slugz_bundle * bundle,                  // slug bundle
            const mems_allocator * allocator        // memory allocator
        )
            Frees all memory used by the slug bundle.
            Only works if the slug bundle was allocated using `allocator`.

        void slugz_bundle_set_userdata(
            slugz_bundle * bundle,          // slug bundle
            void * userdata                 // userdata
        )
            Sets userdata on the bundle. Can be retrieved with `slugz_bundle_get_userdata`.

        void * slugz_bundle_get_userdata(
            slugz_bundle * bundle           // slug bundle
        )
            Returns userdata set with `slugz_bundle_set_userdata`.

        void slugz_bundle_reset(
            slugz_bundle * bundle           // slug bundle
        )
            Resets all shape data in the bundle, invalidating all shapes currently referenced in the bundle.

        slugz_shape * slugz_bundle_get_shape(
            slugz_bundle * bundle,      // slug bundle
            slugz_u64 id                // shape id
        )
            Returns shape data for the given id. Uses this to setup your vertex/instance data on the CPU to
            render a given shape.

        hwsimd_f16x4 * slugz_bundle_get_curves(
            slugz_bundle * bundle,      // slug bundle
            slugz_size * len,           // length of the curve data
            slugz_size * capacity       // capacity of the curve data
        )
            Returns the curve data that needs to be uploaded to the GPU. `len` and `capacity` are in units
            of `hwsimd_f16x4`, which is equivalent to `uint16_t[4]`. This data is meant to be used with
            a texture that has the format RGFloat16.

        slugz_u32 * slugz_bundle_get_bands(
            slugz_bundle * bundle,      // slug bundle
            slugz_size * len,           // length of the bands data
            slugz_size * capacity       // capacity of the bands data
        )
            Returns the band data that needs to be uploaded to the GPU. `len` and `capacity` are in units
            of `slugz_u32`, which is equivalent to `uint32_t`. This data is meant to be used with
            a texture that has the format RGBAUint32 or RUint32.

    THE BUNDLE CACHE API

        slugz_bool slugz_bundle_maintain(
            slugz_bundle * bundle,          // slug bundle
            slugz_u32 keep_epochs           // number of epochs to keep
        )
            Removes all shape data that is older than `keep_epochs`. Not needed unless you are using
            a bundle as a cache and need to periodically maintain the cache.

        void slugz_bundle_next_epoch(
            slugz_bundle * bundle       // slug bundle
        )
            Increase the bundle epoch by 1.

        void slugz_bundle_set_epoch(
            slugz_bundle * bundle,      // slug bundle
            slugz_u32 epoch             // new epoch
        )
            Sets the bundle epoch to `epoch`. Used if you want to manually sync the bundle epoch to an external epoch.

        slugz_u32 slugz_bundle_get_epoch(
            const slugz_bundle * bundle     // slug bundle
        )
            Get the current epoch of the bundle.

        void slugz_bundle_touch_shape(
            slugz_bundle * bundle,      // slug bundle
            slugz_u64 id                // id of shape
        )
            Sets the epoch of the shape to the current bundle epoch. Use this to prevent a shape from begin deleted
            during `slugz_bundle_maintain`.

COMPILING & LINKING
    This library requires C99 or later to compile.

    This library depends on several other C libraries and files found in this repository.

    The dependencies are contained in this project and are also structured as single C
    header files. Read the documentation in the dependent libraries for compiling/linking
    instructions.

    In one C/C++ file that includes this file, do this:
        #define SLUGZ_IMPLEMENTATION
    before the include, that will create the implementation in that file.

    If you also do this:
        #define SLUGZ_STATIC
    then all of the functions will be declared as static.

    If you do this:
        #define SLUGZ_NO_CRT
    then we do not use the C standard library.
    In that case, if you want the system allocator implementation,
    you will need to provide your own defines for:
        SLUGZ_LOG_ERROR
            defaults to fprintf otherwise
        SLUGZ_SPRINTF
            defaults to sprintf otherwise
        SLUGZ_MEMMOVE
            defaults to memmove otherwise
        SCRIPZ_QSORT
            defaults to qsort otherwise
        SLUGZ_FMAXF
            defaults to fmaxf otherwise
        SLUGZ_FMINF
            defaults to fminf otherwise
        SLUGZ_CEILF
            defaults to ceilf otherwise
        SLUGZ_FLOORF
            defaults to floorf otherwise
        SLUGZ_POWF
            defaults to powf otherwise
        SCRIPZ_ABORT
            defaults to abort otherwise

EXAMPLES
    slugz_api * api;
    slugz_bundle * bundle;

    // initialize default-sized builder api
    SLUGZ_ENSURE(slugz_api_init_alloc(
        &api,
        SCRIPZ_NULL,
        &mems_system_allocator
    ) == slugz_ok);

    // initialize default-sized bundle
    SLUGZ_ENSURE(slugz_bundle_init_alloc(
        &bundle,
        SCRIPZ_NULL,
        &mems_system_allocator
    ) == slugz_ok);

    slugz_u64 shape_id;
    slugz_begin(api, bundle);
        slugz_begin_shape(api); // draw a lense
            slugz_move_to(api, -10.0f, 0.0f);
            slugz_quad_to(api, 0.0f, -10.0f, 10.0f, 0.0f);
            slugz_quad_to(api, 0.0f, 10.0f, -10.0f, 0.0f);
            slugz_close(api);
        slugz_end_shape(api, &shape_id); // commit the lense to the bundle and store its id for later use
    SLUGZ_ENSURE(slugz_end(api) == slugz_ok); // check once at end for errors at least

    ...

    // upload curves/bands textures to the GPU
    // setup your vertices to reference the curves/bands textures
    //  by accessing shapes in the bundle using your stored shape_ids
*/

#ifndef SLUGZ_NO_CRT
#   include <stddef.h>
#   include <stdint.h>
#   include <stdbool.h>
#   include <string.h>
#   include <stdio.h>
#   include <math.h>
#endif

#ifndef SLUGZ_NO_CRT
#   ifndef slugz_size
#       define slugz_size size_t
#   endif
#   ifndef slugz_ptr
#       define slugz_ptr uintptr_t
#   endif
#   ifndef slugz_u8
#       define slugz_u8 uint8_t
#   endif
#   ifndef slugz_u16
#       define slugz_u16 uint16_t
#   endif
#   ifndef slugz_u32
#       define slugz_u32 uint32_t
#   endif
#   ifndef slugz_u64
#       define slugz_u64 uint64_t
#   endif
#   ifndef slugz_i8
#       define slugz_i8 int8_t
#   endif
#   ifndef slugz_i16
#       define slugz_i16 int16_t
#   endif
#   ifndef slugz_i32
#       define slugz_i32 int32_t
#   endif
#   ifndef slugz_i64
#       define slugz_i64 int64_t
#   endif
#   ifndef slugz_bool
#       define slugz_bool bool
#   endif
#   ifndef slugz_true
#       define slugz_true true
#   endif
#   ifndef slugz_false
#       define slugz_false false
#   endif
#   ifndef SLUGZ_NULL
#       define SLUGZ_NULL NULL
#   endif
#else
#   ifndef slugz_size
#      if defined(__SIZE_TYPE__)
#          define slugz_size __SIZE_TYPE__
#      elif defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || \
       defined(__LP64__) || defined(_LP64) || (defined(__WORDSIZE) && __WORDSIZE == 64)
#          define slugz_size unsigned long long
#      elif defined(__i386__) || defined(_M_IX86) || defined(__arm__) || \
       defined(__ILP32__) || (defined(__WORDSIZE) && __WORDSIZE == 32)
#          define slugz_size unsigned int
#      else
#          define slugz_size unsigned long
#      endif
#   endif
#   ifndef slugz_ptr
#       if defined(__UINTPTR_TYPE__)
#           define slugz_ptr __UINTPTR_TYPE__
#       elif defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || \
        defined(__LP64__) || defined(_LP64) || defined(_WIND64)
#           define slugz_ptr unsigned long long
#       elif defined(__i386__) || defined(_M_IX86) || defined(__arm__) || \
        defined(__ILP32__) || defined(_WIN32)
#           define slugz_ptr unsigned int
#       else
#           define slugz_ptr unsigned long
#       endif
#   endif
#   ifndef slugz_u8
#      define slugz_u8 unsigned char
#   endif
#   ifndef slugz_u16
#       define slugz_u16 unsigned short
#   endif
#   ifndef slugz_u32
#      define slugz_u32 unsigned
#   endif
#   ifndef slugz_u64
#      define slugz_u64 unsigned long long
#   endif
#   ifndef slugz_i8
#      define slugz_i8 char
#   endif
#   ifndef slugz_i16
#       define slugz_i16 short
#   endif
#   ifndef slugz_i32
#      define slugz_i32 int
#   endif
#   ifndef slugz_i64
#      define slugz_i64 long long
#   endif
#   ifndef slugz_bool
#       define slugz_bool int
#   endif
#   ifndef slugz_true
#       define slugz_true 1
#   endif
#   ifndef slugz_false
#       define slugz_false 0
#   endif
#   ifndef SLUGZ_NULL
#      define SLUGZ_NULL 0
#   endif
#endif

#ifndef SLUGZ_EXPORT
#   ifdef SLUGZ_STATIC
#       define SLUGZ_EXPORT static
#   else
#       ifdef __cplusplus
#           define SLUGZ_EXPORT extern "C"
#       else
#           define SLUGZ_EXPORT extern
#       endif
#   endif
#endif

#ifdef _MSC_VER
#   define SLUGZ_INLINE static __forceinline
#   define SLUGZ_NOINLINE static __declspec(noinline)
#   define SLUGZ_ALIGNOF __alignof
#else
#   ifdef __has_attribute
#       if __has_attribute(always_inline)
#           define SLUGZ_INLINE static inline __attribute__((always_inline))
#       endif
#       if __has_attribute(noinline)
#           define SLUGZ_NOINLINE static __attribute__((noinline))
#       endif
#   endif
#   define SLUGZ_ALIGNOF __alignof__
#endif

#ifndef SLUGZ_INLINE
#   define SLUGZ_INLINE static inline
#endif

#ifndef SLUGZ_NOINLINE
#   define SLUGZ_NOINLINE static
#endif

#ifndef SLUGZ_NO_CRT
#   ifndef SLUGZ_LOG_ERROR
#       define SLUGZ_LOG_ERROR(...) fprintf(stderr, __VA_ARGS__)
#   endif
#   ifndef SLUGZ_SPRINTF
#       define SLUGZ_SPRINTF(...) sprintf(__VA_ARGS__)
#   endif
#   ifndef SLUGZ_MEMMOVE
#       define SLUGZ_MEMMOVE(dst, src, n) memmove(dst, src, n)
#   endif
#   ifndef SLUGZ_QSORT
#       define SLUGZ_QSORT(base, nel, width, compare) qsort(base, nel, width, compare)
#   endif
#   ifndef SLUGZ_FMAXF
#       define SLUGZ_FMAXF(a, b) fmaxf(a, b)
#   endif
#   ifndef SLUGZ_FMINF
#       define SLUGZ_FMINF(a, b) fminf(a, b)
#   endif
#   ifndef SLUGZ_CEILF
#       define SLUGZ_CEILF(v) ceilf(v)
#   endif
#   ifndef SLUGZ_FLOORF
#       define SLUGZ_FLOORF(v) floorf(v)
#   endif
#   ifndef SLUGZ_POWF
#       define SLUGZ_POWF(base, exp) powf(base, exp)
#   endif
#   ifndef SLUGZ_ABORT
#       define SLUGZ_ABORT() abort()
#   endif
#   ifndef SLUGZ_ASSERT
#       if defined(SLUGZ_NO_ASSERT) || defined(NDEBUG)
#           define SLUGZ_ASSERT(condition) ((void)(condition))
#       else
#           define SLUGZ_ASSERT(condition) do { \
    if (!(condition)) { \
        SLUGZ_LOG_ERROR("Assertion failed: %s, file %s:%d\n\n", \
                #condition, __FILE__, __LINE__); \
        SLUGZ_ABORT(); \
    } \
} while (0)
#       endif
#   endif
#else
#   ifndef SLUGZ_ASSERT
#       if defined(SLUGZ_NO_ASSERT) || defined(NDEBUG)
#           define SLUGZ_ASSERT(condition) ((void)(condition))
#       else
#           define SLUGZ_ASSERT(condition) do { \
    if (!(condition)) { \
        SLUGZ_LOG_ERROR("Assertion failed: %s, file %s:%d\n\n", \
                #condition, __FILE__, __LINE__); \
        SLUGZ_ABORT(); \
    } \
} while (0)
#       endif
#   endif
#endif

#ifndef SLUGZ_PANIC
#   define SLUGZ_PANIC(...) do { \
    SLUGZ_LOG_ERROR(__VA_ARGS__); \
    abort(); \
} while(0)
#endif

#ifndef SLUGZ_ENSURE
#   define SLUGZ_ENSURE(condition) do { \
    if (!(condition)) { \
        SLUGZ_LOG_ERROR("Assertion failed: %s, file %s:%d\n", \
                #condition, __FILE__, __LINE__); \
        SLUGZ_ABORT(); \
    } \
} while (0)
#endif

#ifndef SLUGZ_TRY
#   define SLUGZ_TRY(expr) do { \
    const slugz_result __try_result = (expr); \
    if (__try_result != slugz_ok) return __try_result; \
} while (0)
#endif

#define SLUGZ_GUARD(ctx) do { \
    if (ctx->last_error != slugz_ok) return ctx->last_error; \
} while (0)

#define SLUGZ_SET_ERROR(ctx, error) do { \
    abort(); \
    ctx->last_error = error; \
    return ctx->last_error; \
} while (0)

#define SLUGZ_REMOVED ((slugz_u32)-1)
#define SLUGZ_EMPTY_PATH ((slugz_u64)-1)
#define SLUGZ_MAX_BANDS 16

#define SLUGZ_CLAMP(v, lo, hi) (v < lo ? lo : v > hi ? hi : v);

#include "hw_simd.h"
#include "hw_mems.h"
#include "hw_ds.h"

typedef enum slugz_result
{
    slugz_ok = 1,
    slugz_error = 2,
    slugz_alloc = 3,
} slugz_result;

typedef struct slugz_point
{
    float x, y;
} slugz_point;

typedef struct slugz_options
{
    slugz_size max_contours;
    slugz_size max_points;
    slugz_size max_shape_bands;
    slugz_size bands_capacity;
    slugz_bool is_initialized;
} slugz_options;

typedef struct slugz_bundle_options
{
    slugz_size max_shapes;
    slugz_size max_points;
    slugz_size max_bands;
    slugz_bool is_initialized;
} slugz_bundle_options;

typedef struct slugz_api slugz_api;
typedef struct slugz_bundle slugz_bundle;

typedef struct slugz_bounds
{
    slugz_point min;
    slugz_point max;
} slugz_bounds;

typedef struct slugz_shape
{
    slugz_u64 id;
    slugz_u32 epoch;
    slugz_bounds bounds;
    slugz_u32 tag;
    slugz_u32 curves_len;
    slugz_u32 curves_index;
    slugz_u32 bands_len;
    slugz_u32 bands_index;
    slugz_u32 horizontal_bands_len;
    slugz_u32 vertical_bands_len;
} slugz_shape;

SLUGZ_EXPORT void slugz_options_init(slugz_options * options);

SLUGZ_EXPORT slugz_result slugz_api_init(
    slugz_api ** api,
    const slugz_options * options,
    slugz_size buffer_len,
    void * buffer,
    slugz_size * required_size
);

SLUGZ_EXPORT slugz_result slugz_api_init_alloc(
    slugz_api ** api,
    const slugz_options * options,
    const mems_allocator * allocator
);

SLUGZ_EXPORT void slugz_api_deinit_alloc(
    slugz_api * api,
    const mems_allocator * allocator
);

SLUGZ_EXPORT slugz_result slugz_begin(slugz_api * api, slugz_bundle * bundle);
SLUGZ_EXPORT slugz_result slugz_end(slugz_api * api);
SLUGZ_EXPORT slugz_result slugz_begin_shape(slugz_api * api);
SLUGZ_EXPORT slugz_result slugz_end_shape(slugz_api * api, slugz_u64 * shape_id);

SLUGZ_EXPORT slugz_result slugz_set_tag(slugz_api * api, slugz_u32 tag);
SLUGZ_EXPORT slugz_result slugz_move_to(slugz_api * api, float x0, float y0);
SLUGZ_EXPORT slugz_result slugz_line_to(slugz_api * api, float x1, float y1);
SLUGZ_EXPORT slugz_result slugz_quad_to(slugz_api * api, float x1, float y1, float x2, float y2);
SLUGZ_EXPORT slugz_result slugz_cubic_to(slugz_api * api, float x1, float y1, float x2, float y2, float x3, float y3);
SLUGZ_EXPORT slugz_result slugz_close(slugz_api * api);

SLUGZ_EXPORT void slugz_bundle_options_init(slugz_bundle_options * options);

SLUGZ_EXPORT slugz_result slugz_bundle_init(
    slugz_bundle ** bundle,
    const slugz_bundle_options * options,
    slugz_size buffer_len,
    void * buffer,
    slugz_size * required_size
);

SLUGZ_EXPORT slugz_result slugz_bundle_init_alloc(
    slugz_bundle ** bundle,
    const slugz_bundle_options * options,
    const mems_allocator * allocator
);

SLUGZ_EXPORT void slugz_bundle_deinit_alloc(
    slugz_bundle * bundle,
    const mems_allocator * allocator
);

SLUGZ_EXPORT void slugz_bundle_set_userdata(slugz_bundle * bundle, void * userdata);
SLUGZ_EXPORT void * slugz_bundle_get_userdata(slugz_bundle * bundle);

SLUGZ_EXPORT void slugz_bundle_reset(slugz_bundle * bundle);
SLUGZ_EXPORT slugz_shape * slugz_bundle_get_shape(slugz_bundle * bundle, slugz_u64 id);
SLUGZ_EXPORT hwsimd_f16x4 * slugz_bundle_get_curves(slugz_bundle * bundle, slugz_size * len, slugz_size * capacity);
SLUGZ_EXPORT slugz_u32 * slugz_bundle_get_bands(slugz_bundle * bundle, slugz_size * len, slugz_size * capacity);

SLUGZ_EXPORT slugz_bool slugz_bundle_maintain(slugz_bundle * bundle, slugz_u32 keep_epochs);
SLUGZ_EXPORT void slugz_bundle_next_epoch(slugz_bundle * bundle);
SLUGZ_EXPORT void slugz_bundle_set_epoch(slugz_bundle * bundle, slugz_u32 epoch);
SLUGZ_EXPORT slugz_u32 slugz_bundle_get_epoch(const slugz_bundle * bundle);
SLUGZ_EXPORT slugz_bool slugz_bundle_touch_shape(slugz_bundle * bundle, slugz_u64 shape_id);

#endif // SLUGZ_H

#ifdef SLUGZ_IMPLEMENTATION
#ifndef SLUGZ_IMPLEMENTED
#define SLUGZ_IMPLEMENTED

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME slugz__u32_list
#define HWDS_ITEM slugz_u32
#include "hw_ds.h"

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME slugz__f16x4_list
#define HWDS_ITEM hwsimd_f16x4
#include "hw_ds.h"

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME slugz__points
#define HWDS_ITEM slugz_point
#include "hw_ds.h"

typedef struct slugz__contour
{
    slugz_size start;
    slugz_size len;
} slugz__contour;

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME slugz__contours
#define HWDS_ITEM slugz__contour
#include "hw_ds.h"

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME slugz__shapes
#define HWDS_ITEM slugz_shape
#include "hw_ds.h"

typedef struct slugz__band
{
    // absolute index into the points texture
    slugz_u32 curve_index;
    float sort_key;
} slugz__band;

#define HWDS_SEGMENT_LIST_DECLARATION
#define HWDS_SEGMENT_LIST_IMPLEMENTATION
#define HWDS_NAME slugz__ck_bands
#define HWDS_ITEM slugz__band
#include "hw_ds.h"

typedef struct slugz__quad
{
    slugz_point p0, p1, p2;
} slugz__quad;

typedef struct slugz__cubic
{
    slugz_point p0, p1, p2, p3;
} slugz__cubic;

typedef struct slugz__cubic_to_quads_iter
{
    const slugz__cubic * cubic;
    slugz_size i;
    slugz_size n;
} slugz__cubic_to_quads_iter;

typedef enum slugz__api_state
{
    slugz__api_state_init = 0,
    slugz__api_state_draw = 1,
    slugz__api_state_path = 2,
} slugz__api_state;

typedef enum slugz__draw_state
{
    slugz__draw_state_init = 0,
    slugz__draw_state_move_to = 1,
    slugz__draw_state_contour = 2,
} slugz__draw_state;

struct slugz_api
{
    slugz__api_state state;
    mems_bump bands_bump;
    slugz_bundle * bundle;
    slugz__draw_state draw_state;
    slugz__contours contours;
    slugz__points points;
    slugz__ck_bands horizontal_bands[SLUGZ_MAX_BANDS];
    slugz__ck_bands vertical_bands[SLUGZ_MAX_BANDS];
    slugz__band * sort_bands;
    slugz_size curves_len;
    slugz_u32 tag;
};

struct slugz_bundle
{
    slugz_u32 generation;
    slugz_u32 epoch;
    slugz_u32 epoch_maintained;
    void * userdata;
    slugz__u32_list shape_indices;
    slugz__u32_list free_shape_indices;
    slugz__shapes shapes;
    slugz__f16x4_list curves;
    slugz__u32_list bands;
    slugz_result last_error;
};

static slugz_bool slugz_point_equal(slugz_point a, slugz_point b);
static slugz_point slugz_point_add(slugz_point a, slugz_point b);
static slugz_point slugz_point_sub(slugz_point a, slugz_point b);
static slugz_point slugz_point_mul_scalar(slugz_point a, float v);
static slugz_point slugz_point_div_scalar(slugz_point a, float v);
static slugz_point slugz_point_midpoint(slugz_point a, slugz_point b);
static float slugz_point_dot(slugz_point a, slugz_point b);
static float slugz_point_length(slugz_point a);
static float slugz_point_length_squared(slugz_point a);

static slugz_point slugz__quad_apply(const slugz__quad * quad, float t);
static slugz_point slugz__cubic_apply(const slugz__cubic * cubic, float t);
static slugz__cubic slugz__cubic_subsegment(const slugz__cubic * cubic, float t0, float t1);

static void slugz__cubic_to_quads_iter_init(slugz__cubic_to_quads_iter * iter, const slugz__cubic * cubic, float accuracy);
static slugz_bool slugz__cubic_to_quads_iter_next(slugz__cubic_to_quads_iter * iter, slugz__quad * quad);

#define SLUGZ_OPTIONS_DEFAULT_MAX_CONTOURS 1024
#define SLUGZ_OPTIONS_DEFAULT_MAX_POINTS 1024 * 256
#define SLUGZ_OPTIONS_DEFAULT_MAX_SHAPE_BANDS (32 * SLUGZ_MAX_BANDS * 2)
#define SLUGZ_OPTIONS_DEFAULT_BANDS_CAPACITY 1024 * 1024

SLUGZ_EXPORT void slugz_options_init(slugz_options * const options)
{
    if (options->is_initialized == slugz_true) return;

    options->max_contours = options->max_contours == 0 ? SLUGZ_OPTIONS_DEFAULT_MAX_CONTOURS : options->max_contours;
    options->max_points = options->max_points == 0 ? SLUGZ_OPTIONS_DEFAULT_MAX_POINTS : options->max_points;
    options->bands_capacity = options->bands_capacity == 0 ? SLUGZ_OPTIONS_DEFAULT_BANDS_CAPACITY : options->bands_capacity;

    options->is_initialized = slugz_true;
}

SLUGZ_EXPORT slugz_result slugz_api_init(
    slugz_api ** const api,
    const slugz_options * const options,
    const slugz_size buffer_len,
    void * const buffer,
    slugz_size * const required_size
)
{
    slugz_options options2 = options == SLUGZ_NULL ? (slugz_options){0} : *options;
    slugz_options_init(&options2);

    slugz_size required_contours_size,
        required_points_size;

    SLUGZ_ENSURE(slugz__contours_init(
        SLUGZ_NULL,
        options2.max_contours,
        0,
        SLUGZ_NULL,
        &required_contours_size
    ) == hwds_alloc);

    SLUGZ_ENSURE(slugz__points_init(
        SLUGZ_NULL,
        options2.max_points,
        0,
        SLUGZ_NULL,
        &required_points_size
    ) == hwds_alloc);

    *required_size = 0;
    *required_size += sizeof(slugz_api);
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(slugz__contour));
    *required_size += required_contours_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(slugz_point));
    *required_size += required_points_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(slugz__band));
    *required_size += options2.bands_capacity * sizeof(slugz__band) * SLUGZ_MAX_BANDS;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(slugz__band));
    *required_size += options2.bands_capacity * sizeof(slugz__band);

    if (buffer_len < *required_size) return slugz_alloc;

    slugz_size buffer_offset = 0;

    *api = (slugz_api *)((mems_ptr)buffer + buffer_offset);
    **api = (slugz_api){0};

    buffer_offset += sizeof(slugz_api);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(slugz__contour));

    SLUGZ_ENSURE(slugz__contours_init(
        &(*api)->contours,
        options2.max_contours,
        required_contours_size,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_contours_size
    ) == hwds_ok);

    buffer_offset += required_contours_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(slugz_point));

    SLUGZ_ENSURE(slugz__points_init(
        &(*api)->points,
        options2.max_points,
        required_points_size,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_points_size
    ) == hwds_ok);

    buffer_offset += required_points_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(slugz__band));

    mems_bump_init(
        &(*api)->bands_bump,
        options2.bands_capacity * sizeof(slugz__band),
        (void *)((mems_ptr)buffer + buffer_offset)
    );

    buffer_offset += options2.bands_capacity * sizeof(slugz__band) * SLUGZ_MAX_BANDS;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(slugz__band));

    (*api)->sort_bands = (slugz__band *)((mems_ptr)buffer + buffer_offset);

    buffer_offset += options2.bands_capacity * sizeof(slugz__band);
    SLUGZ_ASSERT(buffer_offset == *required_size);

    return slugz_ok;
}

SLUGZ_EXPORT slugz_result slugz_api_init_alloc(
    slugz_api ** const api,
    const slugz_options * const options,
    const mems_allocator * const allocator
)
{
    slugz_size required_size;

    SLUGZ_ENSURE(slugz_api_init(
        SLUGZ_NULL,
        options,
        0,
        SLUGZ_NULL,
        &required_size
    ) == slugz_alloc);

    void * const buffer = mems_allocator_alloc(allocator, MEMS_ALIGN_DEFAULT, required_size);
    if (buffer == SLUGZ_NULL) return slugz_alloc;

    SLUGZ_ENSURE(slugz_api_init(
        api,
        options,
        required_size,
        buffer,
        &required_size
    ) == slugz_ok);

    return slugz_ok;
}

SLUGZ_EXPORT void slugz_api_deinit_alloc(
    slugz_api * const api,
    const mems_allocator * const allocator
)
{
    mems_allocator_free(allocator, api);
}

SLUGZ_EXPORT slugz_result slugz_begin(slugz_api * const api, slugz_bundle * const bundle)
{
    SLUGZ_GUARD(bundle);
    SLUGZ_ASSERT(api->state == slugz__api_state_init);

    api->state = slugz__api_state_draw;
    api->bundle = bundle;

    return slugz_ok;
}

SLUGZ_EXPORT slugz_result slugz_end(slugz_api * const api)
{
    SLUGZ_GUARD(api->bundle);
    SLUGZ_ASSERT(api->state == slugz__api_state_draw);

    api->state = slugz__api_state_init;

    return slugz_ok;
}

SLUGZ_EXPORT slugz_result slugz_begin_shape(slugz_api * const api)
{
    SLUGZ_GUARD(api->bundle);
    SLUGZ_ASSERT(api->state == slugz__api_state_draw);

    api->state = slugz__api_state_path;
    api->draw_state = slugz__draw_state_init;
    slugz__contours_reset(&api->contours);
    slugz__points_reset(&api->points);
    api->curves_len = 0;

    return slugz_ok;
}

static slugz_result slugz__close_contour(slugz_api * const api)
{
    if (api->draw_state == slugz__draw_state_move_to)
    {
        api->points.len--;
        api->draw_state = slugz__draw_state_init;
        return slugz_ok;
    }

    // close out contour if it is still open
    slugz__contour * const previous_contour = api->contours.len > 0 ?
        api->contours.items + api->contours.len - 1 :
        SLUGZ_NULL;
    slugz_size start = previous_contour != SLUGZ_NULL ?
        previous_contour->start + previous_contour->len :
        0;

    if (api->points.len - start > 0)
    {
        slugz__contour * const add_contour = slugz__contours_append(&api->contours);
        if (add_contour == SLUGZ_NULL) return slugz_alloc;
        *add_contour = (slugz__contour){ .start = start, .len = api->points.len - start };
    }

    return slugz_ok;
}

static int slugz__band_qsort_compare(const void * const a, const void * const b)
{
    const slugz__band * const a_band = (slugz__band *)a;
    const slugz__band * const b_band = (slugz__band *)b;

    // sort_key DESC
    if (a_band->sort_key > b_band->sort_key) return -1;
    if (a_band->sort_key < b_band->sort_key) return 1;
    return 0;
}

static void slugz__band_sort(slugz_size len, slugz__band * const bands)
{
    SLUGZ_QSORT(bands, len, sizeof(slugz__band), slugz__band_qsort_compare);
}

static slugz_result slugz__bundle_write_bands(
    slugz_api * const api,
    slugz_bundle * const bundle,
    const slugz_size bands_len,
    slugz__ck_bands * const bands,
    const slugz_size write_offset
)
{
    slugz_size offset = write_offset;
    for (slugz_size i = 0; i < bands_len; i++)
    {
        const slugz_size bands_len = bands[i].len;

        slugz__ck_bands_iter iter;
        slugz__ck_bands_iter_init(&iter, &bands[i]);

        slugz_size j = 0;
        slugz__band * band;
        while (slugz__ck_bands_iter_next(&iter, &band))
        {
            api->sort_bands[j] = *band;
            j++;
        }

        slugz_u32 * const data = slugz__u32_list_append_many(&bundle->bands, bands_len);
        if (data == SLUGZ_NULL) return slugz_alloc;

        slugz__band_sort(bands_len, api->sort_bands);

        for (slugz_size j = 0; j < bands_len; j++)
        {
            data[j] = api->sort_bands[j].curve_index;
        }

        offset += bands[i].len;
    }

    return slugz_ok;
}

static slugz_result slugz__bundle_write_band_headers(
    slugz_bundle * const bundle,
    const slugz_size horizontal_bands_len,
    slugz__ck_bands * const horizontal_bands,
    const slugz_size vertical_bands_len,
    slugz__ck_bands * const vertical_bands,
    slugz_size * const horizontal_offset,
    slugz_size * const vertical_offset
)
{
    const slugz_size band_headers_len = horizontal_bands_len + vertical_bands_len;
    slugz_u32 * const band_headers = slugz__u32_list_append_many(&bundle->bands, band_headers_len);
    if (band_headers == SLUGZ_NULL) return slugz_alloc;

    slugz_size offset = band_headers_len;
    *horizontal_offset = offset;
    for (slugz_size i = 0; i < horizontal_bands_len; i++)
    {
        band_headers[i] = (slugz_u32)horizontal_bands[i].len |
            (slugz_u32)offset << 16;
        offset += horizontal_bands[i].len;
    }

    *vertical_offset = offset;
    for (slugz_size i = 0; i < vertical_bands_len; i++)
    {
        band_headers[horizontal_bands_len + i] = (slugz_u32)vertical_bands[i].len |
            (slugz_u32)offset << 16;
        offset += vertical_bands[i].len;
    }

    return slugz_ok;
}

SLUGZ_EXPORT slugz_result slugz_end_shape(slugz_api * const api, slugz_u64 * const out_shape_id)
{
    SLUGZ_GUARD(api->bundle);
    SLUGZ_ASSERT(api->state == slugz__api_state_path);

    api->state = slugz__api_state_draw;
    SLUGZ_TRY(slugz__close_contour(api));

    mems_allocator bump;
    mems_bump_reset(&api->bands_bump);
    mems_bump_allocator_init(&api->bands_bump, &bump);

    if (api->contours.len == 0)
    {
        *out_shape_id = SLUGZ_EMPTY_PATH;
        return slugz_ok;
    }

    api->state = slugz__api_state_draw;
    slugz_bundle * const bundle = api->bundle;

    for (slugz_size i = 0; i < SLUGZ_MAX_BANDS; i++)
    {
        slugz__ck_bands_init(&api->horizontal_bands[i]);
        slugz__ck_bands_init(&api->vertical_bands[i]);
    }

    slugz_result result = slugz_ok;
    const slugz_bundle old_bundle = *bundle;

    slugz_u32 shape_id;
    slugz_u32 * shape_index;
    slugz_u32 * const free_shape_index = slugz__u32_list_pop(&bundle->free_shape_indices);

    if (free_shape_index != SLUGZ_NULL)
    {
        shape_id = *free_shape_index;
        shape_index = bundle->shape_indices.items + *free_shape_index;
    }
    else
    {
        shape_id = (slugz_u32)bundle->shape_indices.len;
        shape_index = slugz__u32_list_append(&bundle->shape_indices);
        if (shape_index == SLUGZ_NULL)
        {
            result = slugz_alloc;
            goto fail;
        }
    }

    *shape_index = (slugz_u32)old_bundle.shapes.len;
    slugz_shape * const shape = slugz__shapes_append(&bundle->shapes);
    if (shape == SLUGZ_NULL)
    {
        result = slugz_alloc;
        goto fail;
    }

    // pack points into half16
    slugz_u32 curves_len = 0;
    float min_x, min_y, max_x, max_y;
    hwsimd_f32x4 min_vec = hwsimd_f32x4_splat(INFINITY);
    hwsimd_f32x4 max_vec = hwsimd_f32x4_splat(-INFINITY);
    for (slugz_size i = 0; i < api->contours.len; i++)
    {
        const slugz__contour * const contour = api->contours.items + i;
        // align for simd (1 4xhalf16 per 2xpoint)
        const slugz_size n = (contour->len + 1) / 2;

        // align to 2 points
        const slugz_size simd_n = MEMS_ALIGN_BACKWARD(contour->len, 2);

        hwsimd_f16x4 * const add_points = (hwsimd_f16x4 *)(void *)slugz__f16x4_list_append_many(&bundle->curves, n);
        if (add_points == SLUGZ_NULL) SLUGZ_SET_ERROR(bundle, slugz_alloc);

        curves_len += n;

        // convert 2 points (f32x4) at a time to 4 half16 floats (f16x4)
        // also track running min/max
        const slugz_size contour_offset = contour->start;
        for (slugz_size j = 0; j < simd_n / 2; j++)
        {
            // add_points + j * 4
            hwsimd_f32x4 full = hwsimd_f32x4_load((float *)(api->points.items + contour_offset + j * 2));
            add_points[j] = hwsimd_f32x4_to_f16x4(full);

            // track bounds
            min_vec = hwsimd_f32x4_safemin(min_vec, full);
            max_vec = hwsimd_f32x4_safemax(max_vec, full);
        }

        // handle the last simd operation
        SLUGZ_ASSERT(simd_n / 2 == n - 1);
        const slugz_point * const last_point = api->points.items + contour->start + contour->len - 1;
        hwsimd_f32x4 full = hwsimd_f32x4_set(last_point->x, last_point->y, 0.0f, 0.0f);
        add_points[n - 1] = hwsimd_f32x4_to_f16x4(full);

        min_vec = hwsimd_f32x4_safemin(min_vec, hwsimd_f32x4_set(last_point->x, last_point->y, INFINITY, INFINITY));
        max_vec = hwsimd_f32x4_safemax(max_vec, hwsimd_f32x4_set(last_point->x, last_point->y, -INFINITY, -INFINITY));
    }

    float min[4];
    float max[4];

    hwsimd_f32x4_store(min, min_vec);
    hwsimd_f32x4_store(max, max_vec);

    min_x = SLUGZ_FMINF(min[0], min[2]);
    min_y = SLUGZ_FMINF(min[1], min[3]);
    max_x = SLUGZ_FMAXF(max[0], max[2]);
    max_y = SLUGZ_FMAXF(max[1], max[3]);

    // calculate bands for this shape for every contour
    const float band_width = SLUGZ_FMAXF(max_x - min_x, 1.0f);
    const float band_height = SLUGZ_FMAXF(max_y - min_y, 1.0f);
    const slugz_size number_of_bands_width = SLUGZ_CLAMP(api->curves_len, 1, SLUGZ_MAX_BANDS);
    const slugz_size number_of_bands_height = SLUGZ_CLAMP(api->curves_len, 1, SLUGZ_MAX_BANDS);

    const slugz_point band_scale = (slugz_point){
        (float)number_of_bands_width / band_width,
        (float)number_of_bands_height / band_height,
    };
    const slugz_point band_offset = (slugz_point){
        -(min_x * band_scale.x),
        -(min_y * band_scale.y),
    };

    const float horizontal_band_height = band_height / (float)number_of_bands_height;
    const float vertical_band_width = band_width / (float)number_of_bands_width;

    const float horizontal_pad = horizontal_band_height * 0.5f;
    const float vertical_pad = vertical_band_width * 0.5f;

    // convert to 2xf16 from 4xf16
    const slugz_size curves_offset = old_bundle.curves.len * 2;

    slugz_size bands_len = number_of_bands_height + number_of_bands_width;
    slugz_size band_first, band_last;
    slugz_size curve_point_offset = curves_offset;
    for (slugz_size i = 0; i < api->contours.len; i++)
    {
        const slugz__contour * const contour = api->contours.items + i;
        const slugz_size n_curves = (contour->len - 1) / 2;
        const slugz_size n_points = (contour->len + 1) / 2;

        // iterate through curves, each curve start is the end of the last curve inside of a contour
        for (slugz_size j = 0; j < n_curves; j++)
        {
            const slugz_point * const curve = api->points.items + contour->start + j * 2;
            const slugz_u32 curve_index = (slugz_u32)(curve_point_offset + j * 2);

            // TODO: this can probably be SIMD'd
            const float curve_x_min = SLUGZ_FMINF(SLUGZ_FMINF(curve[0].x, curve[1].x), curve[2].x);
            const float curve_y_min = SLUGZ_FMINF(SLUGZ_FMINF(curve[0].y, curve[1].y), curve[2].y);
            const float curve_x_max = SLUGZ_FMAXF(SLUGZ_FMAXF(curve[0].x, curve[1].x), curve[2].x);
            const float curve_y_max = SLUGZ_FMAXF(SLUGZ_FMAXF(curve[0].y, curve[1].y), curve[2].y);

            band_first = SLUGZ_CLAMP(
                (slugz_size)SLUGZ_FLOORF((curve_y_min - horizontal_pad - min_y) / horizontal_band_height),
                0,
                number_of_bands_height - 1
            );
            band_last = SLUGZ_CLAMP(
                (slugz_size)SLUGZ_FLOORF((curve_y_max + horizontal_pad - min_y) / horizontal_band_height),
                0,
                number_of_bands_height - 1
            );
            for (slugz_size k = band_first; k <= band_last; k++)
            {
                bands_len++;
                slugz__band * const add_band = slugz__ck_bands_append_alloc(&api->horizontal_bands[k], &bump);
                if (add_band == SLUGZ_NULL)
                {
                    result = slugz_alloc;
                    goto fail;
                }

                *add_band = (slugz__band){
                    // curve_index in units of 2xf16
                    .curve_index = curve_index,
                    .sort_key = curve_x_max,
                };
            }

            band_first = SLUGZ_CLAMP(
                (slugz_size)SLUGZ_FLOORF((curve_x_min - vertical_pad - min_x) / vertical_band_width),
                0,
                number_of_bands_width - 1
            );
            band_last = SLUGZ_CLAMP(
                (slugz_size)SLUGZ_FLOORF((curve_x_max + vertical_pad - min_x) / vertical_band_width),
                0,
                number_of_bands_width - 1
            );
            for (slugz_size k = band_first; k <= band_last; k++)
            {
                bands_len++;
                slugz__band * const add_band = slugz__ck_bands_append_alloc(&api->vertical_bands[k], &bump);
                if (add_band == SLUGZ_NULL)
                {
                    result = slugz_alloc;
                    goto fail;
                }

                *add_band = (slugz__band){
                    // curve_index in units of 2xf16
                    .curve_index = curve_index,
                    .sort_key = curve_y_max,
                };
            }
        }

         curve_point_offset += n_points * 2;
    }

    slugz_size horizontal_offset, vertical_offset;
    if (slugz__bundle_write_band_headers(
        bundle,
        number_of_bands_width,
        api->horizontal_bands,
        number_of_bands_height,
        api->vertical_bands,
        &horizontal_offset,
        &vertical_offset
    ) != slugz_ok) SLUGZ_SET_ERROR(bundle, slugz_alloc);

    if (slugz__bundle_write_bands(
        api,
        bundle,
        number_of_bands_width,
        api->horizontal_bands,
        horizontal_offset
    ) != slugz_ok) SLUGZ_SET_ERROR(bundle, slugz_alloc);

    if (slugz__bundle_write_bands(
        api,
        bundle,
        number_of_bands_height,
        api->vertical_bands,
        vertical_offset
    ) != slugz_ok) SLUGZ_SET_ERROR(bundle, slugz_alloc);

    *out_shape_id = (slugz_u64)shape_id | ((slugz_u64)(++bundle->generation) << 32);
    *shape = (slugz_shape){
        .id = *out_shape_id,
        .epoch = api->bundle->epoch,
        .bounds = (slugz_bounds){
            { min_x, min_y },
            { max_x, max_y }
        },
        .tag = api->tag,
        .curves_len = curves_len,
        .curves_index = (slugz_u32)old_bundle.curves.len,
        .bands_len = bands_len,
        .bands_index = (slugz_u32)old_bundle.bands.len,
        .horizontal_bands_len = (slugz_u32)number_of_bands_width,
        .vertical_bands_len = (slugz_u32)number_of_bands_height,
    };

    return slugz_ok;

    fail:
    {
        *api->bundle = old_bundle;
        return result;
    }
}

SLUGZ_EXPORT slugz_result slugz_set_tag(slugz_api * const api, const slugz_u32 tag)
{
    SLUGZ_GUARD(api->bundle);

    api->tag = tag;

    return slugz_ok;
}

SLUGZ_EXPORT slugz_result slugz_move_to(slugz_api * const api, const float x0, const float y0)
{
    SLUGZ_GUARD(api->bundle);

    switch (api->draw_state)
    {
        case slugz__draw_state_init:
        {
            slugz_point * const add_point = slugz__points_append(&api->points);
            if (add_point == SLUGZ_NULL) return slugz_alloc;
            *add_point = (slugz_point){ x0, y0 };
            api->draw_state = slugz__draw_state_move_to;
        } break;
        case slugz__draw_state_move_to:
        {
            slugz_point * const point = api->points.items + api->points.len - 1;
            *point = (slugz_point){ x0, y0 };
            api->draw_state = slugz__draw_state_move_to;
        } break;
        case slugz__draw_state_contour:
        {
            SLUGZ_TRY(slugz__close_contour(api));
            slugz_point * const add_point = slugz__points_append(&api->points);
            if (add_point == SLUGZ_NULL) return slugz_alloc;
            *add_point = (slugz_point){ x0, y0 };
            api->draw_state = slugz__draw_state_move_to;
        } break;
        default: SLUGZ_PANIC("invalid draw state");
    }

    return slugz_ok;
}

SLUGZ_EXPORT slugz_result slugz_line_to(slugz_api * const api, const float x1, const float y1)
{
    SLUGZ_GUARD(api->bundle);
    SLUGZ_ASSERT(api->draw_state != slugz__draw_state_init);

    const slugz_point * const previous_point = api->points.items + api->points.len - 1;
    switch (api->draw_state)
    {
        case slugz__draw_state_move_to:
        case slugz__draw_state_contour:
        {
            slugz_point * const add_points = slugz__points_append_many(&api->points, 2);
            if (add_points == SLUGZ_NULL) return slugz_alloc;

            api->curves_len++;
            add_points[0] = (slugz_point){ x1, y1 };
            add_points[1] = (slugz_point){ x1, y1 };
            api->draw_state = slugz__draw_state_contour;
        } break;
        default: SLUGZ_PANIC("invalid draw state");
    }

    return slugz_ok;
}

SLUGZ_EXPORT slugz_result slugz_quad_to(slugz_api * const api, const float x1, const float y1, const float x2, const float y2)
{
    SLUGZ_GUARD(api->bundle);
    SLUGZ_ASSERT(api->draw_state != slugz__draw_state_init);

    const slugz_point * const previous_point = api->points.items + api->points.len - 1;
    switch (api->draw_state)
    {
        case slugz__draw_state_move_to:
        case slugz__draw_state_contour:
        {
            slugz_point * const add_points = slugz__points_append_many(&api->points, 2);
            if (add_points == SLUGZ_NULL) return slugz_alloc;

            add_points[0] = (slugz_point){ x1, y1 };
            add_points[1] = (slugz_point){ x2, y2 };
            api->draw_state = slugz__draw_state_contour;
        } break;
        default: SLUGZ_PANIC("invalid draw state");
    }

    return slugz_ok;
}

SLUGZ_EXPORT slugz_result slugz_cubic_to(
    slugz_api * const api,
    const float x1, const float y1,
    const float x2, const float y2,
    const float x3, const float y3
)
{
    SLUGZ_GUARD(api->bundle);
    SLUGZ_ASSERT(api->draw_state != slugz__draw_state_init);

    const slugz_point * const previous_point = api->points.items + api->points.len - 1;
    switch (api->draw_state)
    {
        case slugz__draw_state_move_to:
        case slugz__draw_state_contour:
        {
            const slugz_point * const last_point = api->points.items + api->points.len - 1;

            slugz__cubic cubic = (slugz__cubic){
                .p0 = *last_point,
                .p1 = { x1, y1 },
                .p2 = { x2, y2 },
                .p3 = { x3, y3 },
            };
            slugz__cubic_to_quads_iter iter;
            slugz__cubic_to_quads_iter_init(&iter, &cubic, 0.25f);

            slugz__quad quad;
            while (slugz__cubic_to_quads_iter_next(&iter, &quad))
            {
                if (slugz_quad_to(
                    api,
                    quad.p1.x, quad.p1.y,
                    quad.p2.x, quad.p2.y
                ) != slugz_ok) SLUGZ_SET_ERROR(api->bundle, slugz_alloc);
            }

            api->draw_state = slugz__draw_state_contour;
        } break;
        default: SLUGZ_PANIC("invalid draw state");
    }

    return slugz_ok;
}

SLUGZ_EXPORT slugz_result slugz_close(slugz_api * const api)
{
    SLUGZ_GUARD(api->bundle);

    switch (api->draw_state)
    {
        case slugz__draw_state_init: break;
        case slugz__draw_state_move_to:
        {
            api->points.len--;
        } break;
        case slugz__draw_state_contour:
        {
            slugz__contour * const previous_contour = api->contours.len > 0 ?
                api->contours.items + api->contours.len - 1 :
                SLUGZ_NULL;
            slugz_size start = previous_contour != SLUGZ_NULL ?
                previous_contour->start + previous_contour->len :
                0;
            const slugz_point * const start_point = api->points.items + start;
            const slugz_point * const end_point = api->points.items + api->points.len - 1;

            if (!slugz_point_equal(*start_point, *end_point))
            {
                slugz_point * const add_points = slugz__points_append_many(&api->points, 2);
                if (add_points == SLUGZ_NULL) return slugz_alloc;

                add_points[1] = *start_point;
                add_points[0] = slugz_point_midpoint(*end_point, add_points[1]);
            }

            slugz__contour * const add_contour = slugz__contours_append(&api->contours);
            *add_contour = (slugz__contour){ .start = start, .len = api->points.len - start };
            api->draw_state = slugz__draw_state_init;
        } break;
        default: SLUGZ_PANIC("invalid draw state");
    }

    return slugz_ok;
}

#define SLUGZ_BUNDLE_OPTIONS_DEFAULT_MAX_SHAPES 1024 * 1024
#define SLUGZ_BUNDLE_OPTIONS_DEFAULT_MAX_POINTS 1024 * 1024 * 256
#define SLUGZ_BUNDLE_OPTIONS_DEFAULT_MAX_BANDS 1024 * 1024 * 16

SLUGZ_EXPORT void slugz_bundle_options_init(slugz_bundle_options * const options)
{
    if (options->is_initialized) return;

    options->max_shapes = options->max_shapes == 0 ? SLUGZ_BUNDLE_OPTIONS_DEFAULT_MAX_SHAPES : options->max_shapes;
    options->max_points = options->max_points == 0 ? SLUGZ_BUNDLE_OPTIONS_DEFAULT_MAX_POINTS : options->max_points;
    options->max_bands = options->max_bands == 0 ? SLUGZ_BUNDLE_OPTIONS_DEFAULT_MAX_BANDS : options->max_bands;

    options->is_initialized = slugz_true;
}

SLUGZ_EXPORT slugz_result slugz_bundle_init(
    slugz_bundle ** const bundle,
    const slugz_bundle_options * const options,
    const slugz_size buffer_len,
    void * const buffer,
    slugz_size * const required_size
)
{
    slugz_bundle_options options2 = options == SLUGZ_NULL ? (slugz_bundle_options){0} : *options;
    slugz_bundle_options_init(&options2);

    slugz_size required_shape_indices_size,
        required_shapes_size,
        required_points_size,
        required_bands_size;

    SLUGZ_ENSURE(slugz__u32_list_init(
        SLUGZ_NULL,
        options2.max_shapes,
        0,
        SLUGZ_NULL,
        &required_shape_indices_size
    ) == hwds_alloc);

    SLUGZ_ENSURE(slugz__shapes_init(
        SLUGZ_NULL,
        options2.max_shapes,
        0,
        SLUGZ_NULL,
        &required_shapes_size
    ) == hwds_alloc);

    SLUGZ_ENSURE(slugz__f16x4_list_init(
        SLUGZ_NULL,
        options2.max_points,
        0,
        SLUGZ_NULL,
        &required_points_size
    ) == hwds_alloc);

    SLUGZ_ENSURE(slugz__u32_list_init(
        SLUGZ_NULL,
        options2.max_bands,
        0,
        SLUGZ_NULL,
        &required_bands_size
    ) == hwds_alloc);

    *required_size = 0;
    *required_size += sizeof(slugz_bundle);
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(slugz_u32));
    *required_size += required_shape_indices_size * 2;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(slugz_shape));
    *required_size += required_shapes_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(16));
    *required_size += required_points_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(slugz_u16));
    *required_size += required_bands_size;

    if (buffer_len < *required_size) return slugz_alloc;

    slugz_size buffer_offset = 0;

    *bundle = (slugz_bundle *)((mems_ptr)buffer + buffer_offset);
    **bundle = (slugz_bundle){
        .last_error = slugz_ok,
    };

    buffer_offset += sizeof(slugz_bundle);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(slugz_u32));

    SLUGZ_ENSURE(slugz__u32_list_init(
        &(*bundle)->shape_indices,
        options2.max_shapes,
        required_shape_indices_size,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_shape_indices_size
    ) == hwds_ok);

    buffer_offset += required_shape_indices_size;

    SLUGZ_ENSURE(slugz__u32_list_init(
        &(*bundle)->free_shape_indices,
        options2.max_shapes,
        required_shape_indices_size,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_shape_indices_size
    ) == hwds_ok);

    buffer_offset += required_shape_indices_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(slugz_shape));

    SLUGZ_ENSURE(slugz__shapes_init(
        &(*bundle)->shapes,
        options2.max_shapes,
        required_shapes_size,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_shapes_size
    ) == hwds_ok);

    buffer_offset += required_shapes_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(16));

    SLUGZ_ENSURE(slugz__f16x4_list_init(
        &(*bundle)->curves,
        options2.max_points,
        required_points_size,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_points_size
    ) == hwds_ok);

    buffer_offset += required_shapes_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(slugz_u16));

    SLUGZ_ENSURE(slugz__u32_list_init(
        &(*bundle)->bands,
        options2.max_bands,
        required_bands_size,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_bands_size
    ) == hwds_ok);

    buffer_offset += required_bands_size;
    SLUGZ_ASSERT(buffer_offset = *required_size);

    return slugz_ok;
}

SLUGZ_EXPORT slugz_result slugz_bundle_init_alloc(
    slugz_bundle ** const bundle,
    const slugz_bundle_options * const options,
    const mems_allocator * const allocator
)
{
    slugz_size required_size;

    SLUGZ_ENSURE(slugz_bundle_init(
        SLUGZ_NULL,
        options,
        0,
        SLUGZ_NULL,
        &required_size
    ) == slugz_alloc);

    void * const buffer = mems_allocator_alloc(allocator, MEMS_ALIGN_DEFAULT, required_size);
    if (buffer == SLUGZ_NULL) return slugz_alloc;

    SLUGZ_ENSURE(slugz_bundle_init(
        bundle,
        options,
        required_size,
        buffer,
        &required_size
    ) == slugz_ok);

    return slugz_ok;
}

SLUGZ_EXPORT void slugz_bundle_deinit_alloc(
    slugz_bundle * const bundle,
    const mems_allocator * const allocator
)
{
    mems_allocator_free(allocator, bundle);
}

SLUGZ_EXPORT void slugz_bundle_set_userdata(slugz_bundle * const bundle, void * const userdata)
{
    bundle->userdata = userdata;
}

SLUGZ_EXPORT void * slugz_bundle_get_userdata(slugz_bundle * const bundle)
{
    return bundle->userdata;
}

SLUGZ_EXPORT void slugz_bundle_reset(slugz_bundle * const bundle)
{
    slugz__u32_list_reset(&bundle->shape_indices);
    slugz__shapes_reset(&bundle->shapes);
    slugz__u32_list_reset(&bundle->bands);
    slugz__f16x4_list_reset(&bundle->curves);
}

SLUGZ_EXPORT slugz_shape * slugz_bundle_get_shape(slugz_bundle * const bundle, const slugz_u64 id)
{
    slugz_u32 index = id & 0xFFFFFFFFu;
    if (index == SLUGZ_REMOVED) return SLUGZ_NULL;
    index = bundle->shape_indices.items[index];
    if (index == SLUGZ_REMOVED) return SLUGZ_NULL;
    slugz_shape * const shape = bundle->shapes.items + index;
    if (shape->id != id) return SLUGZ_NULL;
    shape->epoch = bundle->epoch;
    return shape;
}

SLUGZ_EXPORT hwsimd_f16x4 * slugz_bundle_get_curves(slugz_bundle * const bundle, slugz_size * const len, slugz_size * const capacity)
{
    *len = bundle->curves.len;
    *capacity = bundle->curves.capacity;
    return bundle->curves.items;
}

SLUGZ_EXPORT slugz_u32 * slugz_bundle_get_bands(slugz_bundle * const bundle, slugz_size * const len, slugz_size * const capacity)
{
    *len = bundle->bands.len;
    *capacity = bundle->bands.capacity;
    return bundle->bands.items;
}

SLUGZ_EXPORT slugz_bool slugz_bundle_maintain(slugz_bundle * const bundle, const slugz_u32 keep_epochs)
{
    const slugz_u32 epoch_cutoff = keep_epochs <= bundle->epoch ? bundle->epoch - keep_epochs : 0;
    if (bundle->epoch_maintained >= epoch_cutoff) return slugz_false;

    slugz_size shape_index = 0;
    slugz_size curves_index = 0;
    slugz_size bands_index = 0;
    slugz_size removed_curves = 0;

    for (slugz_size i = 0; i < bundle->shapes.len; i++)
    {
        slugz_shape * const shape = bundle->shapes.items + i;
        const slugz_u32 index = shape->id & 0xFFFFFFFFu;

        if (shape->epoch <= epoch_cutoff)
        {
            bundle->shape_indices.items[index] = SLUGZ_REMOVED;
            slugz_u32 * const free_index = slugz__u32_list_append(&bundle->free_shape_indices);
            *free_index = index;

            removed_curves += shape->curves_len;
        }
        else
        {
            SLUGZ_MEMMOVE(
                bundle->curves.items + curves_index,
                bundle->curves.items + shape->curves_index,
                shape->curves_len * sizeof(hwsimd_f16x4)
            );
            const slugz_u32 bands_header_len = shape->horizontal_bands_len + shape->vertical_bands_len;
            slugz_u32 bands_len = 0;
            for (slugz_size i = shape->bands_index; i < shape->bands_index + bands_header_len; i++)
            {
                const slugz_u32 header = bundle->bands.items[i];
                const slugz_u32 len = header & 0xFFFFu;
                const slugz_u32 offset = header >> 16;
                bands_len += len;

                for (slugz_u32 j = shape->bands_index + offset; j < shape->bands_index + offset + len; j++)
                {
                    bundle->bands.items[j] -= removed_curves * 2;
                }
            }
            SLUGZ_MEMMOVE(
                bundle->bands.items + bands_index,
                bundle->bands.items + shape->bands_index,
                (bands_header_len + bands_len) * sizeof(slugz_u32)
            );

            shape->curves_index = curves_index;
            shape->bands_index = bands_index;

            bundle->shape_indices.items[index] = shape_index;
            bundle->shapes.items[shape_index++] = *shape;

            curves_index += shape->curves_len;
            bands_index += bands_header_len + bands_len;
        }
    }

    bundle->shapes.len = shape_index;
    bundle->bands.len = bands_index;
    bundle->curves.len = curves_index;
    bundle->epoch_maintained = epoch_cutoff;

    return slugz_true;
}

SLUGZ_EXPORT void slugz_bundle_next_epoch(slugz_bundle * const bundle)
{
    bundle->epoch++;
}

SLUGZ_EXPORT void slugz_bundle_set_epoch(slugz_bundle * const bundle, const slugz_u32 epoch)
{
    bundle->epoch = epoch;
}

SLUGZ_EXPORT slugz_u32 slugz_bundle_get_epoch(const slugz_bundle * const bundle)
{
    return bundle->epoch;
}

SLUGZ_EXPORT slugz_bool slugz_bundle_touch_shape(slugz_bundle * const bundle, const slugz_u64 shape_id)
{
    slugz_shape * const shape = slugz_bundle_get_shape(bundle, shape_id);
    if (shape == SLUGZ_NULL) return slugz_false;
    shape->epoch = bundle->epoch;

    return slugz_true;
}

static slugz_bool slugz_point_equal(const slugz_point a, const slugz_point b)
{
    return a.x == b.x && a.y == b.y;
}

static slugz_point slugz_point_add(const slugz_point a, const slugz_point b)
{
    return (slugz_point) {
        .x = a.x + b.x,
        .y = a.y + b.y,
    };
}

static slugz_point slugz_point_sub(const slugz_point a, const slugz_point b)
{
    return (slugz_point) {
        .x = a.x - b.x,
        .y = a.y - b.y,
    };
}

static slugz_point slugz_point_mul_scalar(const slugz_point a, const float v)
{
    return (slugz_point) {
        .x = a.x * v,
        .y = a.y * v,
    };
}

static slugz_point slugz_point_div_scalar(const slugz_point a, const float v)
{
    return (slugz_point) {
        .x = a.x / v,
        .y = a.y / v,
    };
}

static slugz_point slugz_point_midpoint(const slugz_point a, const slugz_point b)
{
    return slugz_point_mul_scalar(
        slugz_point_add(a, b),
        0.5f
    );
}

static float slugz_point_dot(const slugz_point a, const slugz_point b)
{
    return a.x * b.x + a.y * b.y;
}

static float slugz_point_length(const slugz_point a)
{
    return hypotf(a.x, a.y);
}

static float slugz_point_length_squared(const slugz_point a)
{
    return slugz_point_dot(a, a);
}

static slugz_point slugz__quad_apply(const slugz__quad * const quad, const float t)
{
    const float mt = 1.0 - t;

    return slugz_point_add(
        slugz_point_mul_scalar(quad->p0, mt * mt),
        slugz_point_mul_scalar(
            slugz_point_add(
                slugz_point_mul_scalar(quad->p1, mt * 2.0),
                slugz_point_mul_scalar(quad->p2, t)
            ),
            t
        )
    );
}

static slugz_point slugz__cubic_apply(const slugz__cubic * const cubic, const float t)
{
    const float mt = 1.0 - t;

    return slugz_point_add(
        slugz_point_mul_scalar(
            cubic->p0,
            mt * mt * mt
        ),
        slugz_point_mul_scalar(
            slugz_point_add(
                slugz_point_mul_scalar(
                    cubic->p1,
                    mt * mt * 3.0
                ),
                slugz_point_mul_scalar(
                    slugz_point_add(
                        slugz_point_mul_scalar(
                            cubic->p2,
                            mt * 3.0
                        ),
                        slugz_point_mul_scalar(
                            cubic->p3,
                            t
                        )
                    ),
                    t
                )
            ),
            t
        )
    );
}

static slugz__quad slugz_cubic_quad_derivative(const slugz__cubic * const cubic)
{
    return (slugz__quad){
        .p0 = slugz_point_mul_scalar(slugz_point_sub(cubic->p1, cubic->p0), 3.0),
        .p1 = slugz_point_mul_scalar(slugz_point_sub(cubic->p2, cubic->p1), 3.0),
        .p2 = slugz_point_mul_scalar(slugz_point_sub(cubic->p3, cubic->p2), 3.0),
    };
}

static slugz__cubic slugz__cubic_subsegment(const slugz__cubic * const cubic, const float t0, const float t1)
{
    const slugz_point p0 = slugz__cubic_apply(cubic, t0);
    const slugz_point p3 = slugz__cubic_apply(cubic, t1);
    const slugz__quad d = slugz_cubic_quad_derivative(cubic);
    const float scale = (t1 - t0) * (1.0f / 3.0f);
    const slugz_point p1 = slugz_point_add(
        p0,
        slugz_point_mul_scalar(
            slugz__quad_apply(&d, t0),
            scale
        )
    );
    const slugz_point p2 = slugz_point_sub(
        p3,
        slugz_point_mul_scalar(
            slugz__quad_apply(&d, t1),
            scale
        )
    );

    return (slugz__cubic){
        .p0 = p0,
        .p1 = p1,
        .p2 = p2,
        .p3 = p3,
    };
}

static void slugz__cubic_to_quads_iter_init(
    slugz__cubic_to_quads_iter * const iter,
    const slugz__cubic * const cubic,
    const float accuracy
)
{
    const float max_hypot2 = 432.0f * accuracy * accuracy;
    const slugz_point p1x2 = slugz_point_sub(
        slugz_point_mul_scalar(cubic->p1, 3.0f),
        cubic->p0
    );
    const slugz_point p2x2 = slugz_point_sub(
        slugz_point_mul_scalar(cubic->p2, 3.0f),
        cubic->p3
    );
    const float err = slugz_point_length_squared(slugz_point_sub(p2x2, p1x2));
    const slugz_size n = (slugz_size)SLUGZ_FMAXF(SLUGZ_CEILF(
        SLUGZ_POWF(
            err / max_hypot2,
            1.0f / 6.0f
        )
    ), 1.0f);

    *iter = (slugz__cubic_to_quads_iter){
        .cubic = cubic,
        .n = n,
        .i = 0,
    };
}

static slugz_bool slugz__cubic_to_quads_iter_next(slugz__cubic_to_quads_iter * const iter, slugz__quad * const quad)
{
    if (iter->i >= iter->n) return slugz_false;

    const float t0 = (float)iter->i / (float)iter->n;
    const float t1 = (float)(iter->i + 1) / (float)iter->n;

    const slugz__cubic seg = slugz__cubic_subsegment(iter->cubic, t0, t1);

    const slugz_point p1x2 = slugz_point_sub(
        slugz_point_mul_scalar(seg.p1, 3.0f),
        seg.p0
    );
    const slugz_point p2x2 = slugz_point_sub(
        slugz_point_mul_scalar(seg.p2, 3.0f),
        seg.p3
    );

    *quad = (slugz__quad){
        .p0 = seg.p0,
        .p1 = slugz_point_div_scalar(
            slugz_point_add(p1x2, p2x2),
            4.0f
        ),
        .p2 = seg.p3,
    };
    iter->i++;

    return slugz_true;
}

#endif // SLUGZ_IMPLEMENTATION
#endif // SLUGZ_IMPLEMENTED

#ifndef SLUGZ_LICENSE
#define SLUGZ_LICENSE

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

#endif // SLUGZ_LICENSE
