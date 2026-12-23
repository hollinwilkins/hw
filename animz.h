// Copyright (C) 2026 Hollin Wilkins
// SPDX-License-Identifier: Zlib

#ifndef ANIMZ_H
#define ANIMZ_H

/*

animz.h v0.1.0 - animations library that supports tweens, graph execution, and coroutines
by Hollin Wilkins

SECURITY
    This library provides no security guarantees whatsoever.

WHAT DOES THIS LIBRARY DO?
    Animations are everywhere! They make games, UIs, web pages, videos, and everything else on the computer
    visually interesting. When done right, they draw our attention where it is needed. Tweens are the kernel
    for animations, they animate beTWEEN two values. While linear interpolation is the default function to
    transition between two values, an easing function can be applied to modify how the values are interpolated.
    Tweens are easily built using data-oriented design: each type of tween (color tween, transform tween, quat tween)
    can be thought of as a table of as start,end,t,easing. In addition to tweens, animations can be structured into
    parallel execution and sequential execution. Tweens, parallels, and sequences allow for building arbitrary
    DAGs to represent an entire animation. In addition, it can be useful to structure animations using coroutines
    as well, which allow for arbitrarily spawning an animation graph.

FEATURES
    -   no hard C runtime requirements
    -   single static memory allocations provided by caller
    -   data-oriented design at the heart of the tween animation system
    -   Graph API for complex animations
    -   Coroutines for even more complex animations

API
    There are 5 main objects that drive the API:
        1.  animz_api               -   context for driving all of the animz API
        2.  animz_ease              -   easing function, all standard eases are available by default
        3.  animz_tween             -   core animation primitive beTWEEN two values
        4.  animz_tween_pool        -   pool of a single tween type, tabular data for fast execution
        5.  animz_node              -   parallel, sequential, delay, or tween execution with on_complete callbacks
                                        also drives coroutine scheduling for coroz.h

    The general usage flow is:
        1.  create animz_api instance
        2.  register animz_tween_pools for all tween types, these are your core building blocks
        3.  register any custom easing functions
        4.  create animz_tween instances, animz_node instances if you need on_complete behavior, or
            use animz_spawn if driving your animations with coroz.h fibers
        5.  call animz_tick to drive your animations forward

    Memory management
        Memory is managed entirely by the user. Functions that require an allocated buffer
        will always have an output parameter to specify the required size of the buffer.
        You can "dry-run" these functions with NULL buffers to get sizing requirements.

        This library also integrates with hw_mems.h allocator. Functions that require
        memory allocations will have a `*_alloc` version that takes in a mems_allocator
        instead of an allocated buffer. These are provided for convenience.

    Error handling
        The API uses a sticky error pattern. Errors are sticky to the scripz_text objects,
        so if building fails, so will text flow and iteration. Every API function that
        can error will return a scripz_result.
            -   animz_ok        -   indicates successful operation
            -   animz_error     -   indicates an error occurred
            -   animz_alloc     -   indicates this operation will succeed
                                    if retried with a larger buffer

API DOCUMENTATION

    THE ANIMATIONS API

        animz_result animz_api_init(
            animz_api ** api,                   // builder api
            const animz_options * options,      // options (memory capacity)
            animz_size buffer_len,              // length of `buffer` in bytes, 0 for "dry-run"
            void * buffer,                      // allocated buffer, ANIMZ_NULL for "dry-run"
            animz_size * required_size          // required `buffer_len` for the api
        )
            Places and initializes a builder API.
            Returns animz_alloc if buffer is not large enough. Use `required_size` to allocate a properly-sized
            buffer.

        animz_result animz_api_init_alloc(
            animz_api ** api,                   // builder api
            const animz_options * options,      // options (memory capacity)
            const mems_allocator * allocator    // memory allocator
        )
            Places and initializes a builder API.
            Uses `allocator` to allocate memory.

        void animz_api_deinit_alloc(
            animz_api * api,                    // builder api
            const mems_allocator * allocator    // memory allocator
        )
            Frees memory allocated by `animz_api_init_alloc`.

        animz_result animz_add_ease(
            animz_api * api,                    // builder api
            const animz_ease * ease,            // ease function
            animz_u16 * ease_id                 // generated id of ease function
        )
            Registers a new easing function.

        void animz_tick(
            animz_api * api,                    // builder api
            animz_u64 dt                        // delta time (milliseconds)
        )
            Drives animations forward one tick.
            NOTE:   to avoid drift, make sure to carry running sum of milliseconds fed into this
                    function when calculating `dt`.

    THE TWEEN/NODE API

        animz_result animz_register_tween(
            animz_api * api,                                // builder api
            const animz_tween_pool_options * options,       // pool options (memory sizing + tween functions)
            animz_u32 * pool_id                             // generated tween pool id
        )
            Registers a new tween pool to execute tweens.
            If an `update` function is not provided, then `tween.tag` will be treated as a pointer to the target
            value. If the target is non-null, then `output` will be copied into the target pointer.

        animz_result animz_run_tween(
            animz_api * api,                // builder api
            const animz_tween * tween,      // tween parameters
            animz_u64 * instance_id         // generated id of the tween instance
        )
            Runs a new tween.

        animz_result animz_run(
            animz_api * api,                // builder api
            const animz_node * node,        // animation graph
            animz_u64 * instance_id         // generated id of the graph instance
        )
            Runs an animation graph (parallel, sequence, delay, tween).

        void animz_stop(
            animz_api * api,                // builder api
            animz_u64 instance_id           // id of tween or graph to stop
        )
            Stops the tween or animation graph. If the animation graph has an `on_complete`
            handler, the status will be `animz_cancelled`.

    THE COROUTINE/FIBER API

        animz_result animz_spawn(
            animz_api * api,                // builder api
            const animz_node * node,        // animation graph
            animz_u64 * instance_id         // generated id of the graph instance
        )
            Runs an animation graph and yields execution on the current fiber until the animation
            completes or is cancelled.

COMPILING & LINKING
    This library requires C99 or later to compile.

    This library depends on several other C libraries and files found in this repository.

    The dependencies are contained in this project and are also structured as single C
    header files. Read the documentation in the dependent libraries for compiling/linking
    instructions.

    In one C/C++ file that includes this file, do this:
        #define ANIMZ_IMPLEMENTATION
    before the include, that will create the implementation in that file.

    If you also do this:
        #define ANIMZ_STATIC
    then all of the functions will be declared as static.

    If you do this:
        #define ANIMZ_NO_CRT
    then we do not use the C standard library.
    In that case, if you want the system allocator implementation,
    you will need to provide your own defines for:
        ANIMZ_LOG_ERROR
            defaults to fprintf otherwise
        ANIMZ_SPRINTF
            defaults to sprintf otherwise
        ANIMZ_MEMMOVE
            defaults to memmove otherwise
        ANIMZ_QSORT
            defaults to qsort otherwise
        ANIMZ_FMAXF
            defaults to fmaxf otherwise
        ANIMZ_FMINF
            defaults to fminf otherwise
        ANIMZ_CEILF
            defaults to ceilf otherwise
        ANIMZ_FLOORF
            defaults to floorf otherwise
        ANIMZ_POWF
            defaults to powf otherwise
        ANIMZ_SQRTF
            defaults to sqrtf otherwise
        ANIMZ_SINF
            defaults to sinf otherwise
        ANIMZ_COSF
            defaults to cosf otherwise
        ANIMZ_STRLEN
            defaults to strlen otherwise
        ANIMZ_STRNCMP
            defaults to strncmp otherwise
        ANIMZ_STRNCPY
            defaults to strncpy otherwise
        ANIMZ_MEMCPY
            defaults to memcpy otherwise
        ANIMZ_MEMCMP
            defaults to memcmp otherwise
        ANIMZ_QSORT
            defaults to qsort otherwise
        ANIMZ_ABORT
            defaults to abort otherwise

EXAMPLES
    void float_sample(
        const animz_size len,
        const float * const t,
        const void * const state,
        void * const output
    )
    {
        float * const ofs = (float *)output;

        for (animz_size i = 0; i < len; i++)
        {
            const float cur_t = t[i];
            const float * fs = (float *)state + (2 * i);
            ofs[i] = fs[0] + (fs[1] - fs[0]) * t[i];
        }
    }
    
    animz_api * api;

    // initialize the animations api
    ANIMZ_ENSURE(animz_api_init_alloc(
        &api,
        ANIMZ_NULL,
        &mems_system_allocator
    ) == animz_ok);

    // register our float lerp tween
    animz_u32 float_pool_id;
    ANIMZ_ENSURE(animz_register_tween(
        api,
        &(animz_tween_pool_options){
            .input_align = MEMS_ALIGNOF(float[2]),
            .input_size = sizeof(float[2]),
            .output_align = MEMS_ALIGNOF(float),
            .output_size = sizeof(float),
            .state_align = MEMS_ALIGNOF(float[2]),
            .state_size = sizeof(float[2]),
            .sample = float_sample,
        },
        &float_pool_id
    ) == animz_ok);

    // run a basic tween
    float tween_value;
    animz_u64 tween;
    ANIMZ_ENSURE(animz_run_tween(
        api,
        &(animz_tween){
            .values = (float[2]){ 10.0f, 20.0f },
            .ease = 0,
            .pool_id = float_pool_id,
            .duration = 100,
            .tag = (animz_u64)&tween_value,
        },
        &tween
    ) == animz_ok);

    // run a tween as a node with an on_complete handler
    float node_tween_value;
    animz_u64 node_tween;
    ANIMZ_ENSURE(animz_run(
        api,
        &(animz_node){
            .kind = animz_node_kind_tween,
            .data.tween = &(animz_tween){
                .values = (float[2]){ 10.0f, 20.0f },
                .ease = 0,
                .pool_id = float_pool_id,
                .duration = 100,
                .tag = (animz_u64)&node_tween_value,
            },
            .on_complete = my_on_complete,
            .userdata = (animz_u64)&my_userdata,
        },
        &node_tween
    ) == animz_ok);

    // run a graph of animations
    animz_u64 graph;
    ANIMZ_ENSURE(animz_run(
        api,
        &(animz_node){
            .kind = animz_node_kind_sequence,
            .data.list = &(animz_list){
                .len = 4,
                .nodes = (animz_node[]){
                    (animz_node){
                        .kind = animz_node_kind_delay,
                        .data.delay = 100,
                    },
                    (animz_node){
                        .kind = animz_node_kind_tween,
                        .data.tween = &(animz_tween){
                            .values = (float[2]){ 10.0f, 20.0f },
                            .ease = 0,
                            .pool_id = float_pool_id,
                            .duration = 100,
                        },
                    },
                    (animz_node){
                        .kind = animz_node_kind_parallel,
                        .data.list = &(animz_list){
                            .len = 2,
                            .nodes = (animz_node[]){
                                (animz_node){
                                    .kind = animz_node_kind_tween,
                                    .data.tween = &(animz_tween){
                                        .values = (float[2]){ 10.0f, 20.0f },
                                        .ease = 0,
                                        .pool_id = float_pool_id,
                                        .duration = 100,
                                    },
                                },
                                (animz_node){
                                    .kind = animz_node_kind_tween,
                                    .data.tween = &(animz_tween){
                                        .values = (float[2]){ 40.0f, 60.0f },
                                        .ease = 0,
                                        .pool_id = float_pool_id,
                                        .duration = 100,
                                        .deadline = 150,
                                        .loops = (animz_u32)-1,
                                        .pingpong = animz_true,
                                    },
                                },
                            },
                        },
                    },
                    (animz_node){
                        .kind = animz_node_kind_delay,
                        .data.delay = 100,
                    },
                },
            },
        },
        &graph
    ) == animz_ok);
*/

#ifndef ANIMZ_NO_CRT
#   include <stddef.h>
#   include <stdint.h>
#   include <stdbool.h>
#   include <string.h>
#   include <stdio.h>
#   include <math.h>
#endif

#ifndef ANIMZ_NO_CRT
#   ifndef animz_size
#       define animz_size size_t
#   endif
#   ifndef animz_ptr
#       define animz_ptr uintptr_t
#   endif
#   ifndef animz_u8
#       define animz_u8 uint8_t
#   endif
#   ifndef animz_u16
#       define animz_u16 uint16_t
#   endif
#   ifndef animz_u32
#       define animz_u32 uint32_t
#   endif
#   ifndef animz_u64
#       define animz_u64 uint64_t
#   endif
#   ifndef animz_i8
#       define animz_i8 int8_t
#   endif
#   ifndef animz_i16
#       define animz_i16 int16_t
#   endif
#   ifndef animz_i32
#       define animz_i32 int32_t
#   endif
#   ifndef animz_i64
#       define animz_i64 int64_t
#   endif
#   ifndef animz_bool
#       define animz_bool bool
#   endif
#   ifndef animz_true
#       define animz_true true
#   endif
#   ifndef animz_false
#       define animz_false false
#   endif
#   ifndef ANIMZ_NULL
#       define ANIMZ_NULL NULL
#   endif
#else
#   ifndef animz_size
#      if defined(__SIZE_TYPE__)
#          define animz_size __SIZE_TYPE__
#      elif defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || \
       defined(__LP64__) || defined(_LP64) || (defined(__WORDSIZE) && __WORDSIZE == 64)
#          define animz_size unsigned long long
#      elif defined(__i386__) || defined(_M_IX86) || defined(__arm__) || \
       defined(__ILP32__) || (defined(__WORDSIZE) && __WORDSIZE == 32)
#          define animz_size unsigned int
#      else
#          define animz_size unsigned long
#      endif
#   endif
#   ifndef animz_ptr
#       if defined(__UINTPTR_TYPE__)
#           define animz_ptr __UINTPTR_TYPE__
#       elif defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || \
        defined(__LP64__) || defined(_LP64) || defined(_WIND64)
#           define animz_ptr unsigned long long
#       elif defined(__i386__) || defined(_M_IX86) || defined(__arm__) || \
        defined(__ILP32__) || defined(_WIN32)
#           define animz_ptr unsigned int
#       else
#           define animz_ptr unsigned long
#       endif
#   endif
#   ifndef animz_u8
#      define animz_u8 unsigned char
#   endif
#   ifndef animz_u16
#       define animz_u16 unsigned short
#   endif
#   ifndef animz_u32
#      define animz_u32 unsigned
#   endif
#   ifndef animz_u64
#      define animz_u64 unsigned long long
#   endif
#   ifndef animz_i8
#      define animz_i8 char
#   endif
#   ifndef animz_i16
#       define animz_i16 short
#   endif
#   ifndef animz_i32
#      define animz_i32 int
#   endif
#   ifndef animz_i64
#      define animz_i64 long long
#   endif
#   ifndef animz_bool
#       define animz_bool int
#   endif
#   ifndef animz_true
#       define animz_true 1
#   endif
#   ifndef animz_false
#       define animz_false 0
#   endif
#   ifndef ANIMZ_NULL
#      define ANIMZ_NULL 0
#   endif
#endif

#ifndef ANIMZ_EXPORT
#   ifdef ANIMZ_STATIC
#       define ANIMZ_EXPORT static
#   else
#       ifdef __cplusplus
#           define ANIMZ_EXPORT extern "C"
#       else
#           define ANIMZ_EXPORT extern
#       endif
#   endif
#endif

#ifdef _MSC_VER
#   define ANIMZ_INLINE static __forceinline
#   define ANIMZ_NOINLINE static __declspec(noinline)
#   define ANIMZ_ALIGNOF __alignof
#else
#   ifdef __has_attribute
#       if __has_attribute(always_inline)
#           define ANIMZ_INLINE static inline __attribute__((always_inline))
#       endif
#       if __has_attribute(noinline)
#           define ANIMZ_NOINLINE static __attribute__((noinline))
#       endif
#   endif
#   define ANIMZ_ALIGNOF __alignof__
#endif

#ifndef ANIMZ_INLINE
#   define ANIMZ_INLINE static inline
#endif

#ifndef ANIMZ_NOINLINE
#   define ANIMZ_NOINLINE static
#endif

#ifndef ANIMZ_NO_CRT
#   ifndef ANIMZ_LOG_ERROR
#       define ANIMZ_LOG_ERROR(...) fprintf(stderr, __VA_ARGS__)
#   endif
#   ifndef ANIMZ_SPRINTF
#       define ANIMZ_SPRINTF(...) sprintf(__VA_ARGS__)
#   endif
#   ifndef ANIMZ_MEMMOVE
#       define ANIMZ_MEMMOVE(dst, src, n) memmove(dst, src, n)
#   endif
#   ifndef ANIMZ_QSORT
#       define ANIMZ_QSORT(base, nel, width, compare) qsort(base, nel, width, compare)
#   endif
#   ifndef ANIMZ_FMAXF
#       define ANIMZ_FMAXF(a, b) fmaxf(a, b)
#   endif
#   ifndef ANIMZ_FMINF
#       define ANIMZ_FMINF(a, b) fminf(a, b)
#   endif
#   ifndef ANIMZ_CEILF
#       define ANIMZ_CEILF(v) ceilf(v)
#   endif
#   ifndef ANIMZ_FLOORF
#       define ANIMZ_FLOORF(v) floorf(v)
#   endif
#   ifndef ANIMZ_POWF
#       define ANIMZ_POWF(base, exp) powf(base, exp)
#   endif
#   ifndef ANIMZ_SQRTF
#       define ANIMZ_SQRTF(v) sqrtf(v)
#   endif
#   ifndef ANIMZ_SINF
#       define ANIMZ_SINF(a) sin(a)
#   endif
#   ifndef ANIMZ_COSF
#       define ANIMZ_COSF(a) cos(a)
#   endif
#   ifndef ANIMZ_ABORT
#       define ANIMZ_ABORT() abort()
#   endif
#   ifndef ANIMZ_ASSERT
#       if defined(ANIMZ_NO_ASSERT) || defined(NDEBUG)
#           define ANIMZ_ASSERT(condition) ((void)(condition))
#       else
#           define ANIMZ_ASSERT(condition) do { \
    if (!(condition)) { \
        ANIMZ_LOG_ERROR("Assertion failed: %s, file %s:%d\n\n", \
                #condition, __FILE__, __LINE__); \
        ANIMZ_ABORT(); \
    } \
} while (0)
#       endif
#   endif
#else
#   ifndef ANIMZ_ASSERT
#       if defined(ANIMZ_NO_ASSERT) || defined(NDEBUG)
#           define ANIMZ_ASSERT(condition) ((void)(condition))
#       else
#           define ANIMZ_ASSERT(condition) do { \
    if (!(condition)) { \
        ANIMZ_LOG_ERROR("Assertion failed: %s, file %s:%d\n\n", \
                #condition, __FILE__, __LINE__); \
        ANIMZ_ABORT(); \
    } \
} while (0)
#       endif
#   endif
#endif

#ifndef ANIMZ_PANIC
#   define ANIMZ_PANIC(...) do { \
    ANIMZ_LOG_ERROR(__VA_ARGS__); \
    abort(); \
} while(0)
#endif

#ifndef ANIMZ_ENSURE
#   define ANIMZ_ENSURE(condition) do { \
    if (!(condition)) { \
        ANIMZ_LOG_ERROR("Assertion failed: %s, file %s:%d\n", \
                #condition, __FILE__, __LINE__); \
        ANIMZ_ABORT(); \
    } \
} while (0)
#endif

#ifndef ANIMZ_TRY
#   define ANIMZ_TRY(expr) do { \
    const animz_result __try_result = (expr); \
    if (__try_result != animz_ok) return __try_result; \
} while (0)
#endif

#define ANIMZ_GUARD(ctx) do { \
    if (ctx->last_error != animz_ok) return ctx->last_error; \
} while (0)

#define ANIMZ_SET_ERROR(ctx, error) do { \
    abort(); \
    ctx->last_error = error; \
    return ctx->last_error; \
} while (0)

#define ANIMZ_REMOVED ((animz_u32)-1)
#define ANIMZ_EMPTY_PATH ((animz_u64)-1)
#define ANIMZ_MAX_BANDS 16

#define ANIMZ_CLAMP(v, lo, hi) (v < lo ? lo : v > hi ? hi : v);

#ifndef ANIMZ_PI
#   define ANIMZ_PI 3.14159265358979323846
#endif
#ifndef ANIMZ_PI_2
#   define ANIMZ_PI_2 (ANIMZ_PI / 2.0)
#endif

#include "hw_simd.h"
#include "hw_mems.h"
#include "hw_ds.h"

#ifdef ANIMZ_COROZ_ENABLED
#   include "coroz.h"
#endif

typedef enum animz_result
{
    animz_ok = 1,
    animz_error = 2,
    animz_alloc = 3,
} animz_result;

typedef enum animz_status
{
    animz_status_init = 0,
    animz_complete = 1,
    animz_cancelled = 2,
} animz_status;

typedef animz_u32 animz_tween_flag;
typedef enum animz_tween_flag_enum
{
    animz_tween_flag_pingpong = 1u << 0,
    animz_tween_flag_reversed = 1u << 1,
} animz_tween_flag_enum;

typedef animz_u16 animz_builtin_ease;
typedef enum animz_builtin_ease_enum
{
    animz_builtin_ease_linear = 0,
    animz_builtin_ease_quad_in = 1,
    animz_builtin_ease_quad_out = 2,
    animz_builtin_ease_quad_inout = 3,
    animz_builtin_ease_cubic_in = 4,
    animz_builtin_ease_cubic_out = 5,
    animz_builtin_ease_cubic_inout = 6,
    animz_builtin_ease_quart_in = 7,
    animz_builtin_ease_quart_out = 8,
    animz_builtin_ease_quart_inout = 9,
    animz_builtin_ease_quint_in = 10,
    animz_builtin_ease_quint_out = 11,
    animz_builtin_ease_quint_inout = 12,
    animz_builtin_ease_sin_in = 13,
    animz_builtin_ease_sin_out = 14,
    animz_builtin_ease_sin_inout = 15,
    animz_builtin_ease_expo_in = 16,
    animz_builtin_ease_expo_out = 17,
    animz_builtin_ease_expo_inout = 18,
    animz_builtin_ease_circ_in = 19,
    animz_builtin_ease_circ_out = 20,
    animz_builtin_ease_circ_inout = 21,
    animz_builtin_ease_back_in = 22,
    animz_builtin_ease_back_out = 23,
    animz_builtin_ease_back_inout = 24,
    animz_builtin_ease_elastic_in = 25,
    animz_builtin_ease_elastic_out = 26,
    animz_builtin_ease_elastic_inout = 27,
    animz_builtin_ease_bounce_in = 28,
    animz_builtin_ease_bounce_out = 29,
    animz_builtin_ease_bounce_inout = 30,

    animz_builtin_ease_len,
} animz_builtin_ease_enum;

typedef struct animz_options
{

#ifdef ANIMZ_COROZ_ENABLED
    coroz_api * cz;
#endif

    animz_u32 max_tweens;
    animz_u32 max_tween_pools;
    animz_size tween_capacity;
    animz_size tween_chunks;
    animz_size tween_chunk_size;
    animz_u32 max_nodes;
    animz_u32 nodes_capacity;
    animz_u32 max_eases;
    animz_u32 ease_lut_capacity;
    animz_bool disable_default_eases;
    animz_bool is_initialized;
} animz_options;

typedef struct animz_api animz_api;

// samples and produces output ready to consume
// by library users (decoded)
typedef void (*animz_tween_sample_cb)(
    animz_size len,
    const float * t,
    const void * state,
    void * output
);

typedef void (*animz_tween_encode_cb)(
    const void * values,
    void * state
);

typedef void (*animz_tween_update_cb)(
    animz_u64 userdata,
    animz_size len,
    animz_u64 * tag,
    const void * output
);

typedef void (*animz_on_complete_cb)(
    animz_api * api,
    animz_u64 userdata,
    animz_status status
);

typedef float (*animz_ease_cb)(
    void * userdata,
    float t
);

typedef float (*animz_ease_simple_cb)(float t);

typedef struct animz_tween_pool_options
{
    animz_tween_sample_cb sample;
    animz_tween_encode_cb encode;
    animz_tween_update_cb update;
    animz_u64 userdata;

    animz_size input_size;
    animz_size input_align;
    animz_size state_size;
    animz_size state_align;
    animz_size output_size;
    animz_size output_align;
    animz_size max_chunks;
} animz_tween_pool_options;

typedef struct animz_node animz_node;

typedef struct animz_tween
{
    animz_u64 elapsed;
    animz_u64 duration;
    animz_u64 deadline;
    const void * values;
    animz_u64 tag;
    animz_u32 pool_id;
    animz_bool pingpong;
    animz_u16 ease;
    animz_u32 loops;
} animz_tween;

typedef struct animz_list
{
    animz_u64 deadline;
    animz_size len;
    animz_node * nodes;
} animz_list;

typedef animz_u32 animz_node_kind;
typedef enum animz_node_kind_enum
{
    animz_node_kind_tween = 0,
    animz_node_kind_parallel = 1,
    animz_node_kind_sequence = 2,
    animz_node_kind_delay = 3,
} animz_node_kind_enum;

typedef union animz_node_data
{
    const animz_tween * tween;
    const animz_list * list;
    animz_u64 delay;
} animz_node_data;

struct animz_node
{

#ifdef ANIMZ_COROZ_ENABLED
    coroz_fiber fiber;
#endif

    animz_u64 userdata;
    animz_u64 * leftover;
    animz_on_complete_cb on_complete;
    animz_node_kind kind;
    animz_node_data data;
};

typedef struct animz_ease
{
    void * userdata;
    animz_bool ease_has_userdata;
    void * ease;
    animz_u16 n;
} animz_ease;

ANIMZ_EXPORT void animz_options_init(animz_options * options);

ANIMZ_EXPORT animz_result animz_api_init(
    animz_api ** api,
    const animz_options * options,
    animz_size buffer_len,
    void * buffer,
    animz_size * required_size
);

ANIMZ_EXPORT animz_result animz_api_init_alloc(
    animz_api ** api,
    const animz_options * options,
    const mems_allocator * allocator
);

ANIMZ_EXPORT void animz_api_deinit_alloc(
    animz_api * api,
    const mems_allocator * allocator
);

ANIMZ_EXPORT animz_result animz_add_ease(
    animz_api * api,
    const animz_ease * ease,
    animz_u16 * ease_id
);

ANIMZ_EXPORT void animz_tick(animz_api * api, animz_u64 dt);

ANIMZ_EXPORT animz_result animz_register_tween(
    animz_api * api,
    const animz_tween_pool_options * options,
    animz_u32 * pool_id
);

ANIMZ_EXPORT animz_result animz_run_tween(
    animz_api * api,
    const animz_tween * tween,
    animz_u64 * instance_id
);

ANIMZ_EXPORT animz_result animz_run(
    animz_api * api,
    const animz_node * node,
    animz_u64 * instance_id
);

ANIMZ_EXPORT void animz_stop(animz_api * api, animz_u64 instance_id);

#ifdef ANIMZ_COROZ_ENABLED

ANIMZ_EXPORT animz_result animz_spawn(
    animz_api * api,
    const animz_node * node,
    animz_u64 * instance_id
);

#endif

#endif // ANIMZ_H

#ifdef ANIMZ_IMPLEMENTATION
#ifndef ANIMZ_IMPLEMENTED
#define ANIMZ_IMPLEMENTED

typedef struct animz__index
{
    animz_u32 tween;
    animz_u32 index;
} animz__index;

#define HWDS_SLOT_MAP_DECLARATION
#define HWDS_SLOT_MAP_IMPLEMENTATION
#define HWDS_NAME animz__indices
#define HWDS_ITEM animz__index
#include "hw_ds.h"

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME animz__u32_list
#define HWDS_ITEM animz_u32
#include "hw_ds.h"

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME animz__float_list
#define HWDS_ITEM float
#include "hw_ds.h"

typedef struct animz__run_tween
{
    animz_u64 elapsed;
    animz_u64 duration;
    animz_u64 tag;
    animz_u32 pool_id;
    animz_tween_flag flags;
    animz_u16 ease;
    animz_u32 loops;
} animz__run_tween;

typedef struct animz__run_header
{

#ifdef ANIMZ_COROZ_ENABLED
    coroz_fiber fiber;
#endif

    animz_u64 userdata;
    animz_on_complete_cb on_complete;
    animz_u64 deadline;
    animz_u64 * leftover;
    animz_node_kind kind;
    animz_u32 children_len;
} animz__run_header;

typedef struct animz__run_node
{
    // reverse index lookup into animz__indices
    animz_u32 index;

    // parallel or sequence
    animz_node_kind kind;

    // node used to generate this running state
    const void * node;

    // parent node state (((animz_u32)-1) means this is a root node)
    animz_u32 parent;

    // for parallel parent, which slot this child is running in
    animz_u32 parent_slot;

    // parallel children still running
    animz_u32 remaining;

    // sequence child index
    animz_u32 cursor;

    // amount of time taken by this node so far
    animz_u64 elapsed;

    // leftover elapsed time not consumed
    // (max of children for parallel)
    animz_u64 leftover;

    // id of associated tween
    animz_u32 tween_index;

    // index into the active_nodes array
    animz_u32 active_index;

    // node completed before duration
    animz_bool complete;
} animz__run_node;

#define HWDS_SLOT_MAP_DECLARATION
#define HWDS_SLOT_MAP_IMPLEMENTATION
#define HWDS_NAME animz__run_nodes
#define HWDS_ITEM animz__run_node
#include "hw_ds.h"

typedef struct animz__timer
{
    animz_u64 deadline;
    animz_u64 node_id;
} animz__timer;

static int animz__timer_compare(const animz__timer * const a, const animz__timer * const b)
{
    if (a->deadline < b->deadline) return -1;
    else if (a->deadline > b->deadline) return 1;
    else if (a->node_id < b->node_id) return -1;
    else if (a->node_id > b->node_id) return 1;

    return 0;
}

#define HWDS_HEAP_DECLARATION
#define HWDS_HEAP_IMPLEMENTATION
#define HWDS_NAME animz__timers
#define HWDS_ITEM animz__timer
#define HWDS_COMPARE animz__timer_compare
#include "hw_ds.h"

typedef struct animz__root_node
{
    animz_size size;
    animz_size align;
    animz_u32 index;
} animz__root_node;

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME animz__root_nodes
#define HWDS_ITEM animz__root_node
#include "hw_ds.h"

typedef struct animz__node_exec
{
    animz__run_nodes nodes;
    animz__root_nodes roots;
    animz__timers timers;
    mems_bump arena;
} animz__node_exec;

typedef struct animz__tween_complete
{
    animz_u64 elapsed;
    animz_u64 leftover;
    animz_u32 index;
    animz_u32 node_index;
    animz_u32 slot;
} animz__tween_complete;

typedef struct animz__node_complete
{

#ifdef ANIMZ_COROZ_ENABLED
    animz_u64 fiber;
#endif

    animz_u64 userdata;
    animz_on_complete_cb on_complete;
    animz_status status;
} animz__node_complete;

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME animz__node_completes
#define HWDS_ITEM animz__node_complete
#include "hw_ds.h"

typedef enum animz__tween_pool_col_kind
{
    animz__tween_pool_col_complete = 0,
    animz__tween_pool_col_record = 1,
    animz__tween_pool_col_parent = 2,
    animz__tween_pool_col_parent_slot = 3,
    animz__tween_pool_col_loop = 4,
    animz__tween_pool_col_flag = 5,
    animz__tween_pool_col_tag = 6,
    animz__tween_pool_col_elapsed = 7,
    animz__tween_pool_col_duration = 8,
    animz__tween_pool_col_deadline = 9,
    animz__tween_pool_col_ease = 10,
    animz__tween_pool_col_t = 11,
    animz__tween_pool_col_state = 12,
    animz__tween_pool_col_output = 13,
} animz__tween_pool_col_kind;

typedef struct animz__tween_pool_col
{
    mems_size align;
    mems_size size;
    animz__tween_pool_col_kind kind;
} animz__tween_pool_col;

typedef struct animz__tween_pool
{
    // samples all of the tweens
    animz_tween_sample_cb sample;

    // encodes a tween value into control points
    animz_tween_encode_cb encode;

    // (optional) update function for target
    // defaults to memcpy output -> target
    animz_tween_update_cb update;

    // userdata passed to update function
    animz_u64 userdata;

    // size of input in bytes
    animz_size input_size;
    animz_size input_align;

    // size of state item
    animz_size state_size;
    animz_size state_align;

    // size of output elements
    animz_size output_size;
    animz_size output_align;

    // number of tweens in this pool
    animz_size len;

    // number of tweens before adding new ones
    animz_size last_len;

    // length of `complete`
    animz_size complete_len;

    animz_size complete_offset;
    animz_size record_offset;
    animz_size parent_offset;
    animz_size parent_slot_offset;
    animz_size loop_offset;
    animz_size flag_offset;
    animz_size tag_offset;
    animz_size elapsed_offset;
    animz_size duration_offset;
    animz_size deadline_offset;
    animz_size ease_offset;
    animz_size t_offset;
    animz_size state_offset;
    animz_size output_offset;

    // number of rows per chunk
    mems_size rows_per_chunk;

    // contains chunks to allocate
    mems_pool * chunk_pool;

    // chunks containing:
    //  - record, parent, parent_slot, loop, flag, tag, elapsed, duration, deadline, ease, t, state, output
    mems_chunks chunks;

    // required alignment of chunks
    mems_size chunk_align;
} animz__tween_pool;

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME animz__tween_pools
#define HWDS_ITEM animz__tween_pool
#include "hw_ds.h"

typedef struct animz__ease_record
{
    animz_u32 lut_index;
    animz_u16 lut_len;
} animz__ease_record;

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME animz__ease_records
#define HWDS_ITEM animz__ease_record
#include "hw_ds.h"

typedef struct animz__easing
{
    animz__ease_records eases;
    animz__float_list lut;
} animz__easing;

typedef struct animz__phase
{
    float t;
    animz_bool complete;
    animz_u64 leftover;
} animz__phase;

typedef enum animz__api_state
{
    animz__api_state_init = 0,
    animz__api_state_tick = 1,
} animz__api_state;

struct animz_api
{

#ifdef ANIMZ_COROZ_ENABLED
    coroz_api * cz;
#endif

    animz__api_state state;
    animz_u64 clock;
    animz__indices indices;
    animz__tween_pools pools;
    animz__node_exec exec;
    animz__node_completes node_completes;
    animz__easing easing;
    mems_bump tween_arena;
    mems_pool tween_chunk_pool;
};

typedef struct animz__tween_chunk
{
    const animz__tween_pool * pool;
    void * chunk;
    animz_size base_index;
    animz_size offset;
    animz_size len;
} animz__tween_chunk;

typedef struct animz__tween_iter
{
    const animz__tween_pool * pool;
    animz_size offset;
    animz_size len;
    animz_size chunk_index;
} animz__tween_iter;

static void animz__api_delete_tween_internal(
    animz_api * api,
    animz_u32 index
);

static void animz__complete_node(
    animz_api * api,
    animz_u32 node_index,
    animz_u64 elapsed,
    animz_u64 leftover
);

static void animz__node_exec_maintain(animz__node_exec * exec);

static void animz__stop_run_node(animz_api * const api, const animz_u32 node_index, animz_status status);
static void animz__delete_run_node(animz_api * const api, const animz_u32 node_index, animz_status status);

static void animz__tween_deadline_loops(
    const animz_tween * tween,
    animz_u32 * loops,
    animz_u64 * deadline
);

static animz_result animz__run_node_internal(
    animz_api * api,
    const void * node,
    animz_u32 index,
    animz_u32 parent_node,
    animz_u32 parent_slot,
    animz_u64 elapsed,
    animz_u64 deadline,
    animz_size size,
    animz_size align,
    animz_u64 * child_index
);

static void animz__node_child_complete(
    animz_api * api,
    animz_u32 node_index,
    animz_u32 slot,
    animz_u64 elapsed,
    animz_u64 leftover
);

#ifdef ANIMZ_COROZ_ENABLED

static void animz__coroz_on_complete(
    animz_api * api,
    coroz_fiber fiber,
    animz_status status
);

#endif

static float animz__builtin_ease_linear(const float t)
{
    return t;
}

#define ANIMZ_BUILTIN_EASE_POW_IN(p, t) do { \
    float r = 1.0f; \
    for (int i = 0; i < p; i++) r *= t; \
    return r; \
} while (0)

#define ANIMZ_BUILTIN_EASE_POW_OUT(p, t) do { \
    const float t1 = (1.0f - t); \
    float r = 1.0f; \
    for (int i = 0; i < p; i++) r *= t1; \
    return 1.0f - r; \
} while (0)

#define ANIMZ_BUILTIN_EASE_POW_INOUT(p, t) do { \
    float r1 = 1.0f; \
    for (int i = 0; i < p - 1; i++) r1 *= 2.0f; \
    if (t < 0.5f) \
    { \
        float r2 = 1.0f; \
        for (int i = 0; i < p; i++) r2 *= t; \
        return r1 * r2; \
    } \
    else \
    { \
        const float r2 = 1.0f - t; \
        float r3 = 1.0f; \
        for (int i = 0; i < p; i++) r3 *= r2; \
        return 1.0f - (r1 * r3); \
    } \
} while (0)

static float animz__builtin_ease_quad_in(const float t)
{
    ANIMZ_BUILTIN_EASE_POW_IN(2, t);
}

static float animz__builtin_ease_quad_out(const float t)
{
    ANIMZ_BUILTIN_EASE_POW_OUT(2, t);
}

static float animz__builtin_ease_quad_inout(const float t)
{
    ANIMZ_BUILTIN_EASE_POW_INOUT(2, t);
}

static float animz__builtin_ease_cubic_in(const float t)
{
    ANIMZ_BUILTIN_EASE_POW_IN(3, t);
}

static float animz__builtin_ease_cubic_out(const float t)
{
    ANIMZ_BUILTIN_EASE_POW_OUT(3, t);
}

static float animz__builtin_ease_cubic_inout(const float t)
{
    ANIMZ_BUILTIN_EASE_POW_INOUT(3, t);
}

static float animz__builtin_ease_quart_in(const float t)
{
    ANIMZ_BUILTIN_EASE_POW_IN(4, t);
}

static float animz__builtin_ease_quart_out(const float t)
{
    ANIMZ_BUILTIN_EASE_POW_OUT(4, t);
}

static float animz__builtin_ease_quart_inout(const float t)
{
    ANIMZ_BUILTIN_EASE_POW_INOUT(4, t);
}

static float animz__builtin_ease_quint_in(const float t)
{
    ANIMZ_BUILTIN_EASE_POW_IN(5, t);
}

static float animz__builtin_ease_quint_out(const float t)
{
    ANIMZ_BUILTIN_EASE_POW_OUT(5, t);
}

static float animz__builtin_ease_quint_inout(const float t)
{
    ANIMZ_BUILTIN_EASE_POW_INOUT(5, t);
}

static float animz__builtin_ease_sin_in(const float t)
{
    return 1.0f - ANIMZ_COSF(t * ANIMZ_PI_2);
}

static float animz__builtin_ease_sin_out(const float t)
{
    return ANIMZ_SINF(t * ANIMZ_PI_2);
}

static float animz__builtin_ease_sin_inout(const float t)
{
    return (1.0f - ANIMZ_COSF(ANIMZ_PI * t)) / 2.0f;
}

static float animz__builtin_ease_expo_in(const float t)
{
    return t <= 0.0f ? 0.0f : ANIMZ_POWF(2.0f, 10.0f * t - 10.0f);
}

static float animz__builtin_ease_expo_out(const float t)
{
    return t >= 1.0f ? 1.0f : 1.0f - ANIMZ_POWF(2.0f, -10.0f * t);
}

static float animz__builtin_ease_expo_inout(const float t)
{
    return t <= 0.0f ? 0.0f :
        t >= 1.0f ? 1.0f :
            t < 0.5f ? ANIMZ_POWF(2.0f, 20.0f * t - 10.0f) / 2.0f :
                (2.0f - ANIMZ_POWF(2.0f, -20.0f * t + 10.0f)) / 2.0f;
}

static float animz__builtin_ease_circ_in(const float t)
{
    return 1.0f - ANIMZ_SQRTF(1.0f - t * t);
}

static float animz__builtin_ease_circ_out(const float t)
{
    return ANIMZ_SQRTF(1.0f - (t - 1.0f) * (t - 1.0f));
}

static float animz__builtin_ease_circ_inout(const float t)
{
    return t < 0.5f ?
        (1.0f - ANIMZ_SQRTF(1.0f - 4.0f * t * t)) / 2.0f :
        (ANIMZ_SQRTF(1.0f - (-2.0f * t + 2.0f) * (-2.0f * t + 2.0f)) + 1.0f) / 2.0f;
}

#define ANIMZ_C1 1.70158f
#define ANIMZ_C2 2.5949095f
#define ANIMZ_C3 2.70158f
#define ANIMZ_C4 ((float)(2.0 * ANIMZ_PI / 3.0))
#define ANIMZ_C5 ((float)(2.0 * ANIMZ_PI / 4.5))

static float animz__builtin_ease_back_in(const float t)
{
    return ANIMZ_C3 * t * t * t - ANIMZ_C1 * t * t;
}

static float animz__builtin_ease_back_out(const float t)
{
    return 1.0f + ANIMZ_C3 * (t - 1.0f) * (t - 1.0f) * (t - 1.0f) + ANIMZ_C1 * (t - 1.0f) * (t - 1.0f);
}

static float animz__builtin_ease_back_inout(const float t)
{
    return t < 0.5f ?
        ((2.0f * t) * (2.0f * t) * ((ANIMZ_C2 + 1.0f) * 2.0f * t - ANIMZ_C2)) / 2.0f :
        ((2.0f * t - 2.0f) * (2.0f * t - 2.0f) * ((ANIMZ_C2 + 1.0f) * (2.0f * t - 2.0f) + ANIMZ_C2) + 2.0f) / 2.0f;
}

static float animz__builtin_ease_elastic_in(const float t)
{
    return t <= 0.0f ? 0.0f :
        t >= 1.0f ? 1.0f :
            -ANIMZ_POWF(2.0f, 10.0f * t - 10.0f) * ANIMZ_SINF((10.0f * t - 10.75f) * ANIMZ_C4);
}

static float animz__builtin_ease_elastic_out(const float t)
{
    return t <= 0.0f ? 0.0f :
        t >= 1.0f ? 1.0f :
            ANIMZ_POWF(2.0f, -10.0f * t) * ANIMZ_SINF((10.0f * t - 0.75) * ANIMZ_C4) + 1.0f;
}

static float animz__builtin_ease_elastic_inout(const float t)
{
    return t <= 0.0f ? 0.0f :
        t >= 1.0f ? 1.0f :
            t < 0.5f ?
                -(ANIMZ_POWF(2.0f, 20.0f * t - 10.0f) * ANIMZ_SINF((20.0f * t - 11.125f) * ANIMZ_C5)) / 2.0f :
                (ANIMZ_POWF(2.0f, -20.0f * t + 10.0f)* ANIMZ_SINF((20.0f * t - 11.125f) * ANIMZ_C5)) / 2.0f + 1.0f;
}

#define ANIMZ_N1 7.5625f
#define ANIMZ_D1 2.75f


static float animz__builtin_ease_bounce_out(float t)
{
    if (t < 1.0f / ANIMZ_D1) return ANIMZ_N1 * t * t;
    else if (t < 2.0f / ANIMZ_D1)
    {
        t -= 1.5f / ANIMZ_D1;
        return ANIMZ_N1 * t * t + 0.75;
    }
    else if (t < 2.5f / ANIMZ_D1)
    {
        t -= 2.25f / ANIMZ_D1;
        return ANIMZ_N1 * t * t + 0.9375f;
    }
    else
    {
        t -= 2.625f / ANIMZ_D1;
        return ANIMZ_N1 * t * t + 0.984375f;
    }
}

static float animz__builtin_ease_bounce_in(const float t)
{
    return 1.0f - animz__builtin_ease_bounce_out(1.0f - t);
}

static float animz__builtin_ease_bounce_inout(const float t)
{
    return t < 0.5f ?
        (1.0f - animz__builtin_ease_bounce_out(1.0f - 2.0f * t)) / 2.0f :
        (1.0f + animz__builtin_ease_bounce_out(2.0f * t - 1.0f)) / 2.0f;
}

static animz_result animz__easing_init(
    animz__easing * const easing,
    const animz_size max_eases,
    const animz_size lut_capacity,
    const animz_size buffer_len,
    void * const buffer,
    animz_size * const required_size
)
{
    animz_size required_eases_len,
        required_lut_len;

    ANIMZ_ENSURE(animz__ease_records_init(
        ANIMZ_NULL,
        max_eases,
        0,
        ANIMZ_NULL,
        &required_eases_len
    ) == hwds_alloc);

    ANIMZ_ENSURE(animz__float_list_init(
        ANIMZ_NULL,
        lut_capacity,
        0,
        ANIMZ_NULL,
        &required_lut_len
    ) == hwds_alloc);

    *required_size = 0;
    *required_size += required_eases_len;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(float));
    *required_size += required_lut_len;

    if (buffer_len < *required_size) return animz_alloc;

    *easing = (animz__easing){0};

    animz_size buffer_offset = 0;

    ANIMZ_ENSURE(animz__ease_records_init(
        &easing->eases,
        max_eases,
        required_eases_len,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_eases_len
    ) == hwds_ok);

    buffer_offset += required_eases_len;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(float));

    ANIMZ_ENSURE(animz__float_list_init(
        &easing->lut,
        lut_capacity,
        required_lut_len,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_lut_len
    ) == hwds_ok);

    buffer_offset += required_lut_len;
    ANIMZ_ASSERT(buffer_offset == *required_size);

    easing->eases.len++;

    return animz_ok;
}

#define ANIMZ_EASE_DEAFULT_N 256

static animz_result animz__easing_append(
    animz__easing * const easing,
    const animz_ease * const ease,
    animz_u16 * const ease_id
)
{
    animz_result result = animz_ok;
    const animz_size old_eases_len = easing->eases.len;
    const animz_size old_lut_len = easing->lut.len;

    animz_ease ease2 = *ease;
    ease2.n = ease2.n < 2 ? 256 : ease2.n;

    animz__ease_record * const record = animz__ease_records_append(&easing->eases);
    if (record == ANIMZ_NULL)
    {
        result = animz_alloc;
        goto fail;
    }

    float * const lut = animz__float_list_append_many(&easing->lut, ease2.n);
    if (lut == ANIMZ_NULL)
    {
        result = animz_alloc;
        goto fail;
    }

    const float steps = (float)(ease2.n - 1);

    if (ease2.ease_has_userdata)
    {
        animz_ease_cb f = (animz_ease_cb)ease2.ease;
        for (animz_u16 i = 0; i < ease2.n; i++)
        {
            lut[i] = f(ease2.userdata, (float)i / steps);
        }
    }
    else
    {
        animz_ease_simple_cb f = (animz_ease_simple_cb)ease2.ease;
        for (animz_u16 i = 0; i < ease2.n; i++)
        {
            lut[i] = f((float)i / steps);
        }
    }

    *record = (animz__ease_record){
        .lut_index = (animz_u32)old_lut_len,
        .lut_len = ease2.n
    };

    *ease_id = (animz_u16)old_eases_len;

    return animz_ok;

    fail:
    {
        easing->eases.len = old_eases_len;
        easing->lut.len = old_lut_len;
        return result;
    }
}

static animz_result animz__easing_register_builtin(animz__easing * const easing)
{
    animz_u16 ease_id;

    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_quad_in, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_quad_in);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_quad_out, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_quad_out);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_quad_inout, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_quad_inout);

    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_cubic_in, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_cubic_in);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_cubic_out, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_cubic_out);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_cubic_inout, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_cubic_inout);

    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_quart_in, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_quart_in);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_quart_out, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_quart_out);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_quart_inout, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_quart_inout);

    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_quint_in, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_quint_in);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_quint_out, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_quint_out);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_quint_inout, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_quint_inout);

    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_sin_in, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_sin_in);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_sin_out, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_sin_out);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_sin_inout, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_sin_inout);

    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_expo_in, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_expo_in);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_expo_out, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_expo_out);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_expo_inout, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_expo_inout);

    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_circ_in, .n = 1024 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_circ_in);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_circ_out, .n = 1024 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_circ_out);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_circ_inout, .n = 1024 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_circ_inout);

    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_back_in, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_back_in);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_back_out, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_back_out);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_back_inout, .n = 256 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_back_inout);

    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_elastic_in, .n = 1024 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_elastic_in);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_elastic_out, .n = 1024 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_elastic_out);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_elastic_inout, .n = 1024 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_elastic_inout);

    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_bounce_in, .n = 1024 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_bounce_in);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_bounce_out, .n = 1024 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_bounce_out);
    ANIMZ_TRY(animz__easing_append(easing, &(animz_ease){ .ease = (void *)animz__builtin_ease_bounce_inout, .n = 1024 }, &ease_id));
    ANIMZ_ASSERT(ease_id == animz_builtin_ease_bounce_inout);

    return animz_ok;
}

static float animz__easing_apply(const animz__easing * const easing, const animz_u16 ease, const float t)
{
    const animz__ease_record * const record = easing->eases.items + ease;
    const float * const lut = easing->lut.items + record->lut_index;

    if (t >= 1.0f) return lut[record->lut_len - 1];

    const float lut_t = t * (float)(record->lut_len - 1);
    const animz_u16 a_index = (animz_u16)lut_t;
    const float t2 = lut_t - (float)a_index;
    const float a = lut[a_index];
    const float b = lut[a_index + 1];

    return a + (b - a) * t2;
}

static animz_size animz__nearest_power_of_2(animz_size i)
{
    if (i <= 1) return 1;

    i -= 1;
    i |= i >> 1;
    i |= i >> 2;
    i |= i >> 4;
    i |= i >> 8;
    i |= i >> 16;
    // (64-bit sizes only: shifting a 32-bit one, wasm32's, by 32 is undefined)
#if (defined(__SIZEOF_SIZE_T__) && __SIZEOF_SIZE_T__ > 4) || defined(_WIN64)
    i |= i >> 32;
#endif

    return i + 1;
}

static void animz__tween_iter_init(
    animz__tween_iter * const iter,
    const animz__tween_pool * const pool
)
{
    *iter = (animz__tween_iter){
        .pool = pool,
        .len = pool->len,
    };
}

static void animz__tween_iter_init_complete(
    animz__tween_iter * const iter,
    const animz__tween_pool * const pool
)
{
    const animz_size chunk_index = pool->complete_len == 0
        ? 0
        : (pool->complete_len - 1) / pool->rows_per_chunk;
    const animz_size item_index = pool->complete_len % pool->rows_per_chunk;

    *iter = (animz__tween_iter){
        .pool = pool,
        .len = pool->complete_len,
        .chunk_index = chunk_index,
    };
}

static void animz__tween_iter_init_at(
    animz__tween_iter * const iter,
    const animz__tween_pool * const pool,
    const animz_size index
)
{
    const animz_size chunk_index = index / pool->rows_per_chunk;
    const animz_size item_index = index % pool->rows_per_chunk;

    *iter = (animz__tween_iter){
        .pool = pool,
        .len = pool->len,
        .chunk_index = chunk_index,
        .offset = item_index,
    };
}

static void * animz__tween_pool_get_raw_chunk(const animz__tween_pool * const pool, const animz_size index)
{
    const mems_ptr raw_chunk = MEMS_ALIGN_FORWARD((mems_ptr)pool->chunks.chunks[index], pool->chunk_align);
    return (void *)raw_chunk;
}

static animz_bool animz__tween_iter_next(animz__tween_iter * const iter, animz__tween_chunk * const chunk)
{
    if (iter->chunk_index >= iter->pool->chunks.len) return animz_false;

    const animz_size rows_per_chunk = iter->pool->rows_per_chunk;
    const animz_size chunk_start = iter->chunk_index * rows_per_chunk;
    const animz_size item_index = chunk_start + iter->offset;

    if (item_index >= iter->len) return animz_false;

    animz_size chunk_end = chunk_start + rows_per_chunk;
    if (chunk_end > iter->len) chunk_end = iter->len;

    *chunk = (animz__tween_chunk){
        .pool = iter->pool,
        .chunk = animz__tween_pool_get_raw_chunk(iter->pool, iter->chunk_index++),
        .base_index = item_index,
        .offset = iter->offset,
        .len = chunk_end - item_index,
    };

    iter->offset = 0;

    return animz_true;
}

static animz_bool animz__tween_iter_previous(animz__tween_iter * const iter, animz__tween_chunk * const chunk)
{
    if (iter->len == 0) return animz_false;

    const animz_size rows_per_chunk = iter->pool->rows_per_chunk;
    const animz_size chunk_start = iter->chunk_index * rows_per_chunk;
    const animz_size item_index = chunk_start + iter->offset;

    if (item_index >= iter->len) return animz_false;

    animz_size chunk_end = chunk_start + rows_per_chunk;
    if (chunk_end > iter->len) chunk_end = iter->len;

    *chunk = (animz__tween_chunk){
        .pool = iter->pool,
        .chunk = animz__tween_pool_get_raw_chunk(iter->pool, iter->chunk_index),
        .base_index = item_index,
        .offset = iter->offset,
        .len = chunk_end - item_index,
    };

    iter->offset = 0;

    if (iter->chunk_index == 0) iter->len = 0;
    else iter->chunk_index--;

    return animz_true;
}

static animz_result animz__node_exec_init(
    animz__node_exec * const exec,
    const animz_size max_nodes,
    const animz_size nodes_capacity,
    const animz_size buffer_len,
    void * const buffer,
    animz_size * const required_size
)
{
    animz_size required_nodes_size,
        required_active_nodes_size,
        required_timers_size;

    ANIMZ_ENSURE(animz__run_nodes_init(
        ANIMZ_NULL,
        max_nodes,
        0,
        ANIMZ_NULL,
        &required_nodes_size
    ) == hwds_alloc);

    ANIMZ_ENSURE(animz__root_nodes_init(
        ANIMZ_NULL,
        max_nodes,
        0,
        ANIMZ_NULL,
        &required_active_nodes_size
    ) == hwds_alloc);

    ANIMZ_ENSURE(animz__timers_init(
        ANIMZ_NULL,
        max_nodes,
        0,
        ANIMZ_NULL,
        &required_timers_size
    ) == hwds_alloc);

    *required_size = 0;
    *required_size += required_nodes_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(animz__root_node));
    *required_size += required_active_nodes_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(animz__timer));
    *required_size += required_timers_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGN_DEFAULT);
    *required_size += nodes_capacity;

    if (buffer_len < *required_size) return animz_alloc;

    *exec = (animz__node_exec){0};

    animz_size buffer_offset = 0;

    ANIMZ_ENSURE(animz__run_nodes_init(
        &exec->nodes,
        max_nodes,
        required_nodes_size,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_nodes_size
    ) == hwds_ok);

    buffer_offset += required_nodes_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(animz__root_node));

    ANIMZ_ENSURE(animz__root_nodes_init(
        &exec->roots,
        max_nodes,
        required_active_nodes_size,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_active_nodes_size
    ) == hwds_ok);

    buffer_offset += required_active_nodes_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(animz__timer));

    ANIMZ_ENSURE(animz__timers_init(
        &exec->timers,
        max_nodes,
        required_timers_size,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_timers_size
    ) == hwds_ok);

    buffer_offset += required_timers_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGN_DEFAULT);

    mems_bump_init(
        &exec->arena,
        nodes_capacity,
        (void *)((mems_ptr)buffer + buffer_offset)
    );

    buffer_offset += nodes_capacity;
    ANIMZ_ASSERT(buffer_offset == *required_size);

    return animz_ok;
}

static animz_size animz__node_max_align(
    const animz_api * const api,
    const animz_node * const node
)
{
    switch (node->kind)
    {
        case animz_node_kind_tween:
        {
            animz_size max_align = api->pools.items[node->data.tween->pool_id].input_align;
            max_align = max_align > MEMS_ALIGNOF(animz__run_tween) ? max_align : MEMS_ALIGNOF(animz__run_tween);
            return max_align;
        } break;
        case animz_node_kind_parallel:
        case animz_node_kind_sequence:
        {
            animz_size max_align = MEMS_ALIGNOF(animz_u32);
            for (animz_size i = 0; i < node->data.list->len; i++)
            {
                const animz_size child_max_align = animz__node_max_align(api, node->data.list->nodes + i);
                max_align = max_align > child_max_align ? max_align : child_max_align;
            }
            return max_align;
        } break;
        case animz_node_kind_delay:
        {
            return MEMS_ALIGNOF(animz__run_header);
        } break;
        default: ANIMZ_PANIC("invalid node kind");
    }
}

static animz_tween_flag animz__tween_flags(const animz_tween * const tween)
{
    animz_tween_flag flags = 0;
    flags |= ((animz_u32)tween->pingpong) * animz_tween_flag_pingpong;
    return flags;
}

static animz_result animz__node_exec_clone_node_internal(
    animz_api * const api,
    mems_bump * const arena,
    const animz_node * const node
)
{
    animz_result result = animz_ok;

    animz__run_header * const header = (animz__run_header *)mems_bump_alloc(arena, MEMS_ALIGNOF(animz__run_header), sizeof(animz__run_header));
    if (header == ANIMZ_NULL) return animz_alloc;

    animz_u64 deadline;
    switch (node->kind)
    {
        case animz_node_kind_tween: deadline = node->data.tween->deadline; break;
        case animz_node_kind_parallel:
        case animz_node_kind_sequence: deadline = node->data.list->deadline; break;
        case animz_node_kind_delay: deadline = node->data.delay; break;
        default: ANIMZ_PANIC("invalid node kind");
    }
    deadline = deadline == 0 ? (animz_u64)-1 : deadline;

    const animz_size base = (animz_size)((mems_ptr)header - (mems_ptr)arena->buffer);
    *header = (animz__run_header){

#ifdef ANIMZ_COROZ_ENABLED
        .fiber = node->fiber,
#endif

        .leftover = node->leftover,
        .userdata = node->userdata,
        .deadline = deadline,
        .on_complete = node->on_complete,
        .kind = node->kind,
    };

    switch (node->kind)
    {
        case animz_node_kind_tween:
        {
            animz__run_tween * const run_tween = (animz__run_tween *)mems_bump_alloc(
                arena,
                MEMS_ALIGNOF(animz__run_tween),
                sizeof(animz__run_tween)
            );
            if (run_tween == ANIMZ_NULL) return animz_alloc;

            animz_tween tween = *node->data.tween;
            *run_tween = (animz__run_tween){
                .elapsed = tween.elapsed,
                .duration = tween.duration,
                .tag = tween.tag,
                .pool_id = tween.pool_id,
                .flags = animz__tween_flags(&tween),
                .ease = tween.ease,
                .loops = tween.loops,
            };

            const animz__tween_pool * const pool = &api->pools.items[tween.pool_id];
            void * const values = mems_bump_alloc(arena, pool->input_align, pool->input_size);
            if (values == ANIMZ_NULL) return animz_alloc;

            ANIMZ_MEMMOVE(values, tween.values, pool->input_size);
        } break;
        case animz_node_kind_sequence:
        case animz_node_kind_parallel:
        {
            const animz_u32 children_len = node->kind == animz_node_kind_parallel ? node->data.list->len : 1;
            header->children_len = (animz_u32)node->data.list->len;

            animz_u32 * const offsets = mems_bump_alloc(
                arena,
                MEMS_ALIGNOF(animz_u32),
                (2 + node->data.list->len) * sizeof(animz_u32)
            );
            if (offsets == ANIMZ_NULL) return animz_alloc;

            offsets[0] = (animz_u32)((mems_ptr)(offsets + 2) - (mems_ptr)header);

            animz_u64 * const children = mems_bump_alloc(
                arena,
                MEMS_ALIGNOF(animz_u64),
                children_len * sizeof(animz_u64)
            );
            if (children == ANIMZ_NULL) return animz_alloc;

            offsets[1] = (animz_u32)((mems_ptr)children - (mems_ptr)header);

            for (animz_size i = 0; i < node->data.list->len; i++)
            {
                animz_u64 child_duration;
                offsets[2 + i] = MEMS_ALIGN_FORWARD((animz_u32)(arena->len - base), MEMS_ALIGNOF(animz__run_header));
                result = animz__node_exec_clone_node_internal(
                    api,
                    arena,
                    node->data.list->nodes + i
                );

                if (result != animz_ok) return result;
            }
        } break;
        case animz_node_kind_delay: break;
        default: ANIMZ_PANIC("invalid node kind");
    }

    return animz_ok;
}

static animz_result animz__node_exec_clone_node(
    animz_api * const api,
    const animz_node * const node,
    void ** const root,
    animz_size * const size,
    animz_size * const max_align
)
{
    animz_result result = animz_ok;
    mems_bump arena = api->exec.arena;

    *max_align = animz__node_max_align(api, node);
    mems_bump_align(&arena, *max_align);
    const animz_size start = arena.len;

    void * const buffer = (void *)((mems_ptr)arena.buffer + arena.len);
    result = animz__node_exec_clone_node_internal(api, &arena, node);
    if (result != animz_ok) return result;

    *size = arena.len - start;

    api->exec.arena = arena;
    *root = buffer;

    return animz_ok;
}

static animz__run_node * animz__node_exec_append(
    animz__node_exec * const exec,
    const animz__run_node * const run_node,
    const animz_size size,
    const animz_size align,
    animz_u64 * const node_id
)
{
    animz__root_node * root_node = ANIMZ_NULL;
    animz__run_node * add_run_node = ANIMZ_NULL;

    add_run_node = animz__run_nodes_append(&exec->nodes, node_id);
    if (add_run_node == ANIMZ_NULL) goto fail;

    *add_run_node = *run_node;

    if (run_node->parent == (animz_u32)-1)
    {
        root_node = animz__root_nodes_append(&exec->roots);
        if (root_node == ANIMZ_NULL) goto fail;

        add_run_node->active_index = (animz_u32)(exec->roots.len - 1);

        *root_node = (animz__root_node){
            .index = (animz_u32)*node_id,
            .size = size,
            .align = align,
        };
    }
    else
    {
        add_run_node->active_index = (animz_u32)-1;
    }

    return add_run_node;

    fail:
    {
        if (add_run_node != ANIMZ_NULL) animz__run_nodes_remove_index(&exec->nodes, (animz_u32)*node_id);
        if (root_node != ANIMZ_NULL) exec->roots.len--;

        return ANIMZ_NULL;
    }
}

static void animz__node_exec_remove_index(
    animz__node_exec * const exec,
    const animz_u32 index
)
{
    const animz__run_node * const node = animz__run_nodes_get_index(&exec->nodes, index);

    if (node->active_index != (animz_u32)-1)
    {
        exec->roots.items[node->active_index].index = (animz_u32)-1;
    }

    animz__run_nodes_remove_index(&exec->nodes, index);
}

#define ANIMZ_OPTIONS_DEFAULT_MAX_TWEENS (1024 * 1024)
#define ANIMZ_OPTIONS_DEFAULT_MAX_TWEEN_POOLS 64
#define ANIMZ_OPTIONS_DEFAULT_TWEEN_CAPACITY (1024 * 4)
#define ANIMZ_OPTIONS_DEFAULT_TWEEN_CHUNKS 1024
#define ANIMZ_OPTIONS_DEFAULT_TWEEN_CHUNK_SIZE 1024 * 4
#define ANIMZ_OPTIONS_DEFAULT_MAX_NODES (1024 * 1024)
#define ANIMZ_OPTIONS_DEFAULT_NODES_CAPACITY (1024 * 1024 * 16)
#define ANIMZ_OPTIONS_DEFAULT_MAX_EASES 256
#define ANIMZ_OPTIONS_DEFAULT_EASE_LUT_CAPACITY (1024 * ANIMZ_OPTIONS_DEFAULT_MAX_EASES)

ANIMZ_EXPORT void animz_options_init(animz_options * const options)
{
    if (options->is_initialized) return;

    options->max_tweens = options->max_tweens == 0 ? ANIMZ_OPTIONS_DEFAULT_MAX_TWEENS : options->max_tweens;
    options->max_tween_pools = options->max_tween_pools == 0 ? ANIMZ_OPTIONS_DEFAULT_MAX_TWEEN_POOLS : options->max_tween_pools;
    options->tween_capacity = options->tween_capacity == 0 ? ANIMZ_OPTIONS_DEFAULT_TWEEN_CAPACITY : options->tween_capacity;
    options->tween_chunks = options->tween_chunks == 0 ? ANIMZ_OPTIONS_DEFAULT_TWEEN_CHUNKS : options->tween_chunks;
    options->tween_chunk_size = options->tween_chunk_size == 0 ? ANIMZ_OPTIONS_DEFAULT_TWEEN_CHUNK_SIZE : options->tween_chunk_size;
    options->max_nodes = options->max_nodes == 0 ? ANIMZ_OPTIONS_DEFAULT_MAX_NODES : options->max_nodes;
    options->nodes_capacity = options->nodes_capacity == 0 ? ANIMZ_OPTIONS_DEFAULT_NODES_CAPACITY : options->nodes_capacity;
    options->max_eases = options->max_eases == 0 ? ANIMZ_OPTIONS_DEFAULT_MAX_EASES : options->max_eases;
    options->ease_lut_capacity = options->ease_lut_capacity == 0 ? ANIMZ_OPTIONS_DEFAULT_EASE_LUT_CAPACITY : options->ease_lut_capacity;

    options->is_initialized = animz_true;
}

ANIMZ_EXPORT animz_result animz_api_init(
    animz_api ** const api,
    const animz_options * const options,
    const animz_size buffer_len,
    void * const buffer,
    animz_size * const required_size
)
{
    animz_options options2 = options == ANIMZ_NULL ? (animz_options){0} : *options;
    animz_options_init(&options2);

    animz_size required_indices_size,
        required_tween_pools_size,
        required_exec_size,
        required_node_completes_size,
        required_easing_size,
        required_tween_chunk_pool_size;

    ANIMZ_ENSURE(animz__indices_init(
        ANIMZ_NULL,
        options2.max_tweens,
        0,
        ANIMZ_NULL,
        &required_indices_size
    ) == hwds_alloc);

    ANIMZ_ENSURE(animz__tween_pools_init(
        ANIMZ_NULL,
        options2.max_tween_pools,
        0,
        ANIMZ_NULL,
        &required_tween_pools_size
    ) == hwds_alloc);

    ANIMZ_ENSURE(animz__node_exec_init(
        ANIMZ_NULL,
        options2.max_nodes,
        options2.nodes_capacity,
        0,
        ANIMZ_NULL,
        &required_exec_size
    ) == animz_alloc);

    ANIMZ_ENSURE(animz__node_completes_init(
        ANIMZ_NULL,
        options2.max_nodes,
        0,
        ANIMZ_NULL,
        &required_node_completes_size
    ) == hwds_alloc);

    ANIMZ_ENSURE(animz__easing_init(
        ANIMZ_NULL,
        options2.max_eases,
        options2.ease_lut_capacity,
        0,
        ANIMZ_NULL,
        &required_easing_size
    ) == animz_alloc);

    required_tween_chunk_pool_size = mems_pool_required_chunk_size(MEMS_ALIGN_DEFAULT, options2.tween_chunk_size, options2.tween_chunks);

    *required_size = 0;
    *required_size += sizeof(animz_api);
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGN_DEFAULT);
    *required_size += required_indices_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(animz__tween_pool));
    *required_size += required_tween_pools_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(animz__node_exec));
    *required_size += required_exec_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(animz__node_complete));
    *required_size += required_node_completes_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGN_DEFAULT);
    *required_size += required_easing_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGN_DEFAULT);
    *required_size += options2.tween_capacity;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGN_DEFAULT);
    *required_size += required_tween_chunk_pool_size;

    if (buffer_len < *required_size) return animz_alloc;

    animz_size buffer_offset = 0;

    *api = (animz_api *)((mems_ptr)buffer + buffer_offset);
    **api = (animz_api){0};

#ifdef ANIMZ_COROZ_ENABLED

    (*api)->cz = options2.cz;

#endif

    buffer_offset += sizeof(animz_api);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGN_DEFAULT);

    ANIMZ_ENSURE(animz__indices_init(
        &(*api)->indices,
        options2.max_tweens,
        required_indices_size,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_indices_size
    ) == hwds_ok);

    buffer_offset += required_indices_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(animz__tween_pool));

    ANIMZ_ENSURE(animz__tween_pools_init(
        &(*api)->pools,
        options2.max_tween_pools,
        required_tween_pools_size,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_tween_pools_size
    ) == hwds_ok);

    buffer_offset += required_tween_pools_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(animz__node_exec));

    ANIMZ_ENSURE(animz__node_exec_init(
        &(*api)->exec,
        options2.max_nodes,
        options2.nodes_capacity,
        required_exec_size,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_exec_size
    ) == animz_ok);

    buffer_offset += required_exec_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(animz__node_complete));

    ANIMZ_ENSURE(animz__node_completes_init(
        &(*api)->node_completes,
        options2.max_nodes,
        required_node_completes_size,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_node_completes_size
    ) == hwds_ok);

    buffer_offset += required_node_completes_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGN_DEFAULT);

    ANIMZ_ENSURE(animz__easing_init(
        &(*api)->easing,
        options2.max_eases,
        options2.ease_lut_capacity,
        required_easing_size,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_easing_size
    ) == animz_ok);

    buffer_offset += required_easing_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGN_DEFAULT);

    mems_bump_init(
        &(*api)->tween_arena,
        options2.tween_capacity,
        (void *)((mems_ptr)buffer + buffer_offset)
    );

    buffer_offset += options2.tween_capacity;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGN_DEFAULT);

    mems_pool_init_buffer(
        &(*api)->tween_chunk_pool,
        MEMS_ALIGN_DEFAULT,
        options2.tween_chunk_size,
        required_tween_chunk_pool_size,
        (void *)((mems_ptr)buffer + buffer_offset)
    );

    buffer_offset += required_tween_chunk_pool_size;
    ANIMZ_ASSERT(buffer_offset == *required_size);

    if (!options2.disable_default_eases)
    {
        ANIMZ_TRY(animz__easing_register_builtin(&(*api)->easing));
    }

    return animz_ok;
}

ANIMZ_EXPORT animz_result animz_api_init_alloc(
    animz_api ** const api,
    const animz_options * const options,
    const mems_allocator * const allocator
)
{
    animz_size required_size;

    ANIMZ_ENSURE(animz_api_init(
        ANIMZ_NULL,
        options,
        0,
        ANIMZ_NULL,
        &required_size
    ) == animz_alloc);

    void * const buffer = mems_allocator_alloc(allocator, MEMS_ALIGN_DEFAULT, required_size);
    if (buffer == ANIMZ_NULL) return animz_alloc;

    ANIMZ_ENSURE(animz_api_init(
        api,
        options,
        required_size,
        buffer,
        &required_size
    ) == animz_ok);

    return animz_ok;
}

ANIMZ_EXPORT void animz_api_deinit_alloc(
    animz_api * const api,
    const mems_allocator * const allocator
)
{
    mems_allocator_free(allocator, api);
}

ANIMZ_EXPORT animz_result animz_add_ease(
    animz_api * const api,
    const animz_ease * const ease,
    animz_u16 * const ease_id
)
{
    return animz__easing_append(
        &api->easing,
        ease,
        ease_id
    );
}

static int animz__tween_pool_col_compare(const void * const a, const void * const b)
{
    const animz__tween_pool_col * const a_col = (const animz__tween_pool_col *)a;
    const animz__tween_pool_col * const b_col = (const animz__tween_pool_col *)b;

    if (a_col->align > b_col->align) return -1;
    else if (a_col->align < b_col->align) return 1;
    else if (a_col->size > b_col->size) return -1;
    else if (a_col->size < b_col->size) return 1;
    return 0;
}

#define ANIMZ_TWEEN_POOL_DEFAULT_MAX_CHUNKS 16

static animz_result animz__tween_pool_init(
    animz__tween_pool * const pool,
    const animz_tween_pool_options * const options,
    mems_pool * const chunk_pool,
    const animz_size buffer_len,
    void * const buffer,
    animz_size * const required_size
)
{
    animz_tween_pool_options options2 = *options;
    options2.input_align = options2.input_align == 0 ? MEMS_ALIGN_DEFAULT : options2.input_align;
    options2.state_align = options2.state_align == 0 ? MEMS_ALIGN_DEFAULT : options2.state_align;
    options2.output_align = options2.output_align == 0 ? MEMS_ALIGN_DEFAULT : options2.output_align;
    options2.max_chunks = options2.max_chunks == 0 ? ANIMZ_TWEEN_POOL_DEFAULT_MAX_CHUNKS : options2.max_chunks;

    animz_size required_chunks_size;

    ANIMZ_ENSURE(!mems_chunks_init(
        ANIMZ_NULL,
        options2.max_chunks,
        chunk_pool->size,
        0,
        ANIMZ_NULL,
        &required_chunks_size
    ));

    *required_size = 0;
    *required_size += required_chunks_size;

    if (buffer_len < *required_size) return animz_alloc;

    animz__tween_pool_col cols[] = {
        { MEMS_ALIGNOF(animz__tween_complete), sizeof(animz__tween_complete ), animz__tween_pool_col_complete }, // complete
        { MEMS_ALIGNOF(animz_u64), sizeof(animz_u64 ), animz__tween_pool_col_tag }, // tag
        { MEMS_ALIGNOF(animz_u64), sizeof(animz_u64 ), animz__tween_pool_col_elapsed }, // elapsed
        { MEMS_ALIGNOF(animz_u64), sizeof(animz_u64 ), animz__tween_pool_col_duration }, // duration
        { MEMS_ALIGNOF(animz_u64), sizeof(animz_u64 ), animz__tween_pool_col_deadline }, // deadline
        { MEMS_ALIGNOF(animz_u32), sizeof(animz_u32 ), animz__tween_pool_col_record }, // record
        { MEMS_ALIGNOF(animz_u32), sizeof(animz_u32 ), animz__tween_pool_col_parent }, // parent
        { MEMS_ALIGNOF(animz_u32), sizeof(animz_u32 ), animz__tween_pool_col_parent_slot }, // parent slot
        { MEMS_ALIGNOF(animz_u32), sizeof(animz_u32 ), animz__tween_pool_col_loop }, // loop
        { MEMS_ALIGNOF(animz_u32), sizeof(animz_u32 ), animz__tween_pool_col_flag }, // flag
        { MEMS_ALIGNOF(float), sizeof(float), animz__tween_pool_col_t }, // t
        { MEMS_ALIGNOF(animz_u16), sizeof(animz_u16 ), animz__tween_pool_col_ease }, // ease
        { options2.state_align, options2.state_size, animz__tween_pool_col_state }, // state
        { options2.output_align, options2.output_size, animz__tween_pool_col_output }, // output
    };

    const mems_size n_cols = sizeof(cols) / sizeof(animz__tween_pool_col);
    ANIMZ_QSORT(cols, n_cols, sizeof(animz__tween_pool_col), animz__tween_pool_col_compare);

    mems_size row_size = 0;
    for (mems_size i = 0; i < n_cols; i++)
    {
        animz__tween_pool_col col = cols[i];
        row_size += col.size;
    }

    const mems_size alignment_adjust = cols[0].align > MEMS_ALIGN_DEFAULT ? cols[0].align - MEMS_ALIGN_DEFAULT : 0;
    const mems_size rows_per_chunk = (chunk_pool->size - alignment_adjust) / row_size;

    animz_size complete_offset,
        record_offset,
        parent_offset,
        parent_slot_offset,
        loop_offset,
        flag_offset,
        tag_offset,
        elapsed_offset,
        duration_offset,
        deadline_offset,
        ease_offset,
        t_offset,
        state_offset,
        output_offset;

    mems_size col_offset = 0;
    for (mems_size i = 0; i < n_cols; i++)
    {
        animz__tween_pool_col col = cols[i];

        switch (col.kind)
        {
            case animz__tween_pool_col_complete: complete_offset = col_offset; break;
            case animz__tween_pool_col_tag: tag_offset = col_offset; break;
            case animz__tween_pool_col_elapsed: elapsed_offset = col_offset; break;
            case animz__tween_pool_col_duration: duration_offset = col_offset; break;
            case animz__tween_pool_col_deadline: deadline_offset = col_offset; break;
            case animz__tween_pool_col_record: record_offset = col_offset; break;
            case animz__tween_pool_col_parent: parent_offset = col_offset; break;
            case animz__tween_pool_col_parent_slot: parent_slot_offset = col_offset; break;
            case animz__tween_pool_col_loop: loop_offset = col_offset; break;
            case animz__tween_pool_col_flag: flag_offset = col_offset; break;
            case animz__tween_pool_col_t: t_offset = col_offset; break;
            case animz__tween_pool_col_ease: ease_offset = col_offset; break;
            case animz__tween_pool_col_state: state_offset = col_offset; break;
            case animz__tween_pool_col_output: output_offset = col_offset; break;
            default: ANIMZ_PANIC("invalid tween column");
        }

        col_offset += rows_per_chunk * col.size;
    }

    animz_size buffer_offset = 0;

    *pool = (animz__tween_pool){
        .sample = options2.sample,
        .encode = options2.encode,
        .update = options2.update,
        .userdata = options2.userdata,

        .input_size = options2.input_size,
        .input_align = options2.input_align,
        .state_size = options2.state_size,
        .state_align = options2.state_align,
        .output_size = options2.output_size,
        .output_align = options2.output_align,

        .complete_offset = complete_offset,
        .record_offset = record_offset,
        .parent_offset = parent_offset,
        .parent_slot_offset = parent_slot_offset,
        .loop_offset = loop_offset,
        .flag_offset = flag_offset,
        .tag_offset = tag_offset,
        .elapsed_offset = elapsed_offset,
        .duration_offset = duration_offset,
        .deadline_offset = deadline_offset,
        .ease_offset = ease_offset,
        .t_offset = t_offset,
        .state_offset = state_offset,
        .output_offset = output_offset,

        .rows_per_chunk = rows_per_chunk,
        .chunk_pool = chunk_pool,
        .chunk_align = cols[0].align,
    };

    ANIMZ_ENSURE(mems_chunks_init(
        &pool->chunks,
        options2.max_chunks,
        chunk_pool->size,
        required_chunks_size,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_chunks_size
    ));

    buffer_offset += required_chunks_size;
    ANIMZ_ASSERT(buffer_offset == *required_size);

    return animz_ok;
}

static animz_result animz__tween_pool_init_alloc(
    animz__tween_pool * const pool,
    const animz_tween_pool_options * const options,
    mems_pool * const chunk_pool,
    const mems_allocator * const allocator
)
{
    animz_size required_size;

    ANIMZ_ENSURE(animz__tween_pool_init(
        ANIMZ_NULL,
        options,
        chunk_pool,
        0,
        ANIMZ_NULL,
        &required_size
    ) == animz_alloc);

    void * const buffer = mems_allocator_alloc(allocator, MEMS_ALIGN_DEFAULT, required_size);
    if (buffer == ANIMZ_NULL) return animz_alloc;

    ANIMZ_ENSURE(animz__tween_pool_init(
        pool,
        options,
        chunk_pool,
        required_size,
        buffer,
        &required_size
    ) == animz_ok);

    return animz_ok;
}

ANIMZ_EXPORT animz_result animz_register_tween(
    animz_api * const api,
    const animz_tween_pool_options * const options,
    animz_u32 * const pool_id
)
{
    animz_result result = animz_ok;
    const animz_size old_tween_pools_len = api->pools.len;
    const mems_bump old_tween_arena = api->tween_arena;

    animz__tween_pool * const pool = animz__tween_pools_append(&api->pools);
    if (pool == ANIMZ_NULL)
    {
        result = animz_alloc;
        goto fail;
    }

    mems_allocator allocator;
    mems_bump_allocator_init(&api->tween_arena, &allocator);

    result = animz__tween_pool_init_alloc(
        pool,
        options,
        &api->tween_chunk_pool,
        &allocator
    );
    if (result != animz_ok) goto fail;

    *pool_id = (animz_u32)old_tween_pools_len;

    return animz_ok;

    fail:
    {
        api->pools.len = old_tween_pools_len;
        api->tween_arena = old_tween_arena;
        return result;
    }
}

static animz__phase animz__phase_at(
    const animz_u64 elapsed,
    const animz_u64 deadline,
    const animz_u64 duration,
    const animz_u32 loop,
    const animz_tween_flag flag
)
{
    animz__phase out = (animz__phase){0};
    const animz_bool pingpong = (flag & animz_tween_flag_pingpong) != 0;
    animz_bool reversed = (flag & animz_tween_flag_reversed) != 0;

    if (duration == 0)
    {
        out.t = reversed ? 0.0f : 1.0f;
        out.complete = animz_true;
        out.leftover = elapsed;
        return out;
    }

    const animz_u64 deadline_elapsed = elapsed < deadline ? elapsed : deadline;
    const animz_u64 cycles = deadline_elapsed / duration;
    animz_u64 loop_elapsed = deadline_elapsed % duration;

    if (pingpong && (cycles & 1)) reversed = !reversed;

    if (elapsed >= deadline)
    {
        out.complete = animz_true;
        out.leftover = elapsed - deadline;

        // end at upper boundary, t=1.0
        if (loop_elapsed == 0) loop_elapsed = duration;
    }
    else
    {
        out.complete = animz_false;
    }

    float t = (float)loop_elapsed / (float)duration;
    if (reversed) t = 1.0f - t;
    out.t = t;

    return out;
}

static float animz__apply_ease(
    const animz__easing * const easing,
    const animz_u16 ease,
    const float t
)
{
    return ease == 0 ? t : animz__easing_apply(easing, ease, t);
}

static animz_result animz__tween_pool_ensure_chunk(
    animz__tween_pool * const pool,
    animz__tween_chunk * const chunk,
    const animz_size index
)
{
    const animz_size chunk_index = index / pool->rows_per_chunk;
    const animz_size chunk_len = index % pool->rows_per_chunk;

    if (chunk_index >= pool->chunks.len)
    {
        void * const add_chunk = mems_chunks_append_pool(&pool->chunks, pool->chunk_pool);
        if (add_chunk == ANIMZ_NULL) return animz_alloc;
    }

    *chunk = (animz__tween_chunk){
        .pool = pool,
        .chunk = animz__tween_pool_get_raw_chunk(pool, chunk_index),
        .base_index = chunk_index * pool->rows_per_chunk,
        .len = chunk_len,
    };

    return animz_ok;
}

static void animz__tween_pool_get_chunk(
    animz__tween_pool * const pool,
    animz__tween_chunk * const chunk,
    const animz_size index
)
{
    ANIMZ_ASSERT(index < pool->len);

    const animz_size chunk_index = index / pool->rows_per_chunk;
    const animz_size chunk_len = index % pool->rows_per_chunk;

    ANIMZ_ASSERT(chunk_index < pool->chunks.len);

    *chunk = (animz__tween_chunk){
        .pool = pool,
        .chunk = animz__tween_pool_get_raw_chunk(pool, chunk_index),
        .base_index = chunk_index * pool->rows_per_chunk,
        .len = chunk_len,
    };
}

static void animz__tween_pool_get_row(
    animz__tween_pool * const pool,
    animz__tween_chunk * const chunk,
    const animz_size index
)
{
    ANIMZ_ASSERT(index < pool->len);

    const animz_size chunk_index = index / pool->rows_per_chunk;
    const animz_size chunk_len = index % pool->rows_per_chunk;

    ANIMZ_ASSERT(chunk_index < pool->chunks.len);

    *chunk = (animz__tween_chunk){
        .pool = pool,
        .chunk = animz__tween_pool_get_raw_chunk(pool, chunk_index),
        .base_index = chunk_index * pool->rows_per_chunk + chunk_len,
        .offset = chunk_len,
        .len = 1,
    };
}

static animz_result animz__tween_pool_append(
    animz__tween_pool * const pool,
    animz__tween_chunk * const chunk
)
{
    ANIMZ_ENSURE(animz__tween_pool_ensure_chunk(pool, chunk, pool->len++));
    chunk->offset = chunk->len;
    chunk->len = 1;

    return animz_ok;
}

static inline animz__tween_complete * animz__tween_chunk_get_complete(const animz__tween_chunk * const chunk)
{
    return (animz__tween_complete *)((mems_ptr)chunk->chunk + chunk->pool->complete_offset) + chunk->offset;
}

static inline animz_u64 * animz__tween_chunk_get_tag(const animz__tween_chunk * const chunk)
{
    return (animz_u64 *)((mems_ptr)chunk->chunk + chunk->pool->tag_offset) + chunk->offset;
}

static inline animz_u64 * animz__tween_chunk_get_elapsed(const animz__tween_chunk * const chunk)
{
    return (animz_u64 *)((mems_ptr)chunk->chunk + chunk->pool->elapsed_offset) + chunk->offset;
}

static inline animz_u64 * animz__tween_chunk_get_duration(const animz__tween_chunk * const chunk)
{
    return (animz_u64 *)((mems_ptr)chunk->chunk + chunk->pool->duration_offset) + chunk->offset;
}

static inline animz_u64 * animz__tween_chunk_get_deadline(const animz__tween_chunk * const chunk)
{
    return (animz_u64 *)((mems_ptr)chunk->chunk + chunk->pool->deadline_offset) + chunk->offset;
}

static inline animz_u32 * animz__tween_chunk_get_record(const animz__tween_chunk * const chunk)
{
    return (animz_u32 *)((mems_ptr)chunk->chunk + chunk->pool->record_offset) + chunk->offset;
}

static inline animz_u32 * animz__tween_chunk_get_parent(const animz__tween_chunk * const chunk)
{
    return (animz_u32 *)((mems_ptr)chunk->chunk + chunk->pool->parent_offset) + chunk->offset;
}

static inline animz_u32 * animz__tween_chunk_get_parent_slot(const animz__tween_chunk * const chunk)
{
    return (animz_u32 *)((mems_ptr)chunk->chunk + chunk->pool->parent_slot_offset) + chunk->offset;
}

static inline animz_u32 * animz__tween_chunk_get_loop(const animz__tween_chunk * const chunk)
{
    return (animz_u32 *)((mems_ptr)chunk->chunk + chunk->pool->loop_offset) + chunk->offset;
}

static inline animz_u32 * animz__tween_chunk_get_flag(const animz__tween_chunk * const chunk)
{
    return (animz_u32 *)((mems_ptr)chunk->chunk + chunk->pool->flag_offset) + chunk->offset;
}

static inline float * animz__tween_chunk_get_t(const animz__tween_chunk * const chunk)
{
    return (float *)((mems_ptr)chunk->chunk + chunk->pool->t_offset) + chunk->offset;
}

static inline animz_u16 * animz__tween_chunk_get_ease(const animz__tween_chunk * const chunk)
{
    return (animz_u16 *)((mems_ptr)chunk->chunk + chunk->pool->ease_offset) + chunk->offset;
}

static inline void * animz__tween_chunk_get_state(const animz__tween_chunk * const chunk)
{
    return (void *)((mems_ptr)chunk->chunk + chunk->pool->state_offset + (chunk->offset * chunk->pool->state_size));
}

static inline void * animz__tween_chunk_get_output(const animz__tween_chunk * const chunk)
{
    return (void *)((mems_ptr)chunk->chunk + chunk->pool->output_offset + (chunk->offset * chunk->pool->output_size));
}

static animz_result animz__tween_pool_append_complete(
    animz__tween_pool * const pool,
    animz__tween_complete ** const complete
)
{
    animz__tween_chunk chunk;
    ANIMZ_TRY(animz__tween_pool_ensure_chunk(pool, &chunk, pool->complete_len));

    pool->complete_len++;
    *complete = animz__tween_chunk_get_complete(&chunk) + chunk.len;

    return animz_ok;
}

static void animz__tween_pool_exec(
    const animz_api * const api,
    animz__tween_pool * const pool,
    const animz_u64 dt
)
{
    pool->complete_len = 0;

    animz__tween_iter iter;
    animz__tween_iter_init(&iter, pool);

    animz__tween_chunk chunk;
    while (animz__tween_iter_next(&iter, &chunk))
    {
        animz_u64 * const elapsed = animz__tween_chunk_get_elapsed(&chunk);
        animz_u64 * const duration = animz__tween_chunk_get_duration(&chunk);
        animz_u64 * const deadline = animz__tween_chunk_get_deadline(&chunk);
        animz_u32 * const loop = animz__tween_chunk_get_loop(&chunk);
        animz_u32 * const flag = animz__tween_chunk_get_flag(&chunk);
        animz_u32 * const parent = animz__tween_chunk_get_parent(&chunk);
        animz_u32 * const parent_slot = animz__tween_chunk_get_parent_slot(&chunk);
        animz_u16 * const ease = animz__tween_chunk_get_ease(&chunk);
        float * const t = animz__tween_chunk_get_t(&chunk);
        void * state = animz__tween_chunk_get_state(&chunk);
        void * output = animz__tween_chunk_get_output(&chunk);

        for (animz_size i = 0; i < chunk.len; i++)
        {
            elapsed[i] += dt;

            const animz__phase phase = animz__phase_at(
                elapsed[i],
                deadline[i],
                duration[i],
                loop[i],
                flag[i]
            );

            t[i] =animz__apply_ease(&api->easing, ease[i], phase.t);

            if (phase.complete)
            {
                animz__tween_complete * complete;
                ANIMZ_ENSURE(animz__tween_pool_append_complete(pool, &complete) == animz_ok);

                *complete = (animz__tween_complete){
                    .index = chunk.base_index + i,
                    .elapsed = deadline[i],
                    .leftover = phase.leftover,
                    .node_index = parent[i],
                    .slot = parent_slot[i],
                };
            }
        }

        pool->sample(chunk.len, t, state, output);
    }

    animz__tween_iter_init_at(&iter, pool, pool->last_len);

    if (pool->update != ANIMZ_NULL)
    {
        while (animz__tween_iter_next(&iter, &chunk))
        {
            animz_u64 * const tag = animz__tween_chunk_get_tag(&chunk);
            void * const output = animz__tween_chunk_get_output(&chunk);

            pool->update(
                pool->userdata,
                chunk.len,
                tag,
                output
            );
        }
    }
    else
    {
        while (animz__tween_iter_next(&iter, &chunk))
        {
            animz_u64 * const tag = animz__tween_chunk_get_tag(&chunk);
            void * const output = animz__tween_chunk_get_output(&chunk);

            for (animz_size i = 0; i < chunk.len; i++)
            {
                void * const target = (void *)(mems_ptr)tag[i];
                if (target != ANIMZ_NULL)
                {
                    ANIMZ_MEMMOVE(
                        target,
                        (void *)((mems_ptr)output + (i * pool->output_size)),
                        pool->output_size
                    );
                }
            }
        }
    }
}

static animz_bool animz__tween_pool_run_completes(
    animz_api * const api,
    animz__tween_pool * const pool
)
{
    animz__tween_iter iter;
    animz__tween_iter_init_complete(&iter, pool);

    animz__tween_chunk chunk;
    while (animz__tween_iter_previous(&iter, &chunk))
    {
        animz__tween_complete * const complete = animz__tween_chunk_get_complete(&chunk);

        for (animz_size i = chunk.len; i-- > 0;)
        {
            animz__tween_chunk row;
            animz__tween_pool_get_row(pool, &row, complete[i].index);

            animz__api_delete_tween_internal(api, *animz__tween_chunk_get_record(&row));
            animz__node_child_complete(
                api,
                complete[i].node_index,
                complete[i].slot,
                complete[i].elapsed,
                complete[i].leftover
            );
        }
    }

    const animz_bool has_completions = pool->complete_len > 0;
    pool->complete_len = 0;

    const animz_size required_chunks = (pool->len + pool->rows_per_chunk - 1) / pool->rows_per_chunk;
    ANIMZ_ASSERT(pool->chunks.len >= required_chunks);
    const animz_size remove_chunks = pool->chunks.len - required_chunks;

    for (animz_size i = 0; i < remove_chunks; i++)
    {
        mems_chunks_pop_pool(&pool->chunks, pool->chunk_pool);
    }

    return has_completions;
}

static void animz__node_child_complete(
    animz_api * const api,
    const animz_u32 node_index,
    const animz_u32 slot,
    const animz_u64 elapsed,
    const animz_u64 leftover
)
{
    if (node_index == (animz_u32)-1) return;

    animz__run_node * const run_node = animz__run_nodes_get_index(&api->exec.nodes, node_index);
    const animz__run_header * const header = (const animz__run_header *)run_node->node;

    ANIMZ_ASSERT(header->deadline >= elapsed);

    animz_u32 * const offsets = (animz_u32 *)(header + 1);
    animz_u32 * const child_offsets = (animz_u32 *)((mems_ptr)run_node->node + offsets[0]);
    animz_u64 * const children = (animz_u64 *)((mems_ptr)run_node->node + offsets[1]);

    switch (header->kind)
    {
        case animz_node_kind_tween:
        case animz_node_kind_delay:
        {
            run_node->elapsed = elapsed;
            animz__complete_node(api, node_index, elapsed, leftover);
        } break;
        case animz_node_kind_parallel:
        {
            children[slot] = (animz_u32)-1; // has_node is now false
            run_node->leftover = run_node->leftover > leftover ? run_node->leftover : leftover;
            run_node->elapsed = run_node->elapsed > elapsed ? run_node->elapsed : elapsed;
            if (--run_node->remaining == 0)
            {
                animz__complete_node(api, node_index, run_node->elapsed, run_node->leftover);
            }
        } break;
        case animz_node_kind_sequence:
        {
            run_node->elapsed += elapsed;
            run_node->cursor++;
            if (run_node->cursor < header->children_len)
            {
                ANIMZ_ASSERT(header->deadline > run_node->elapsed);

                const animz_u64 deadline = header->deadline == (animz_u64)-1 ?
                    (animz_u64)-1 :
                    (header->deadline - run_node->elapsed);
                const void * const child = (const void *)((mems_ptr)run_node->node + child_offsets[run_node->cursor]);
                animz__run_node_internal(
                    api,
                    child,
                    (animz_u32)-1,
                    node_index,
                    0,
                    leftover,
                    deadline,
                    0,
                    0,
                    &children[0]
                );
            }
            else
            {
                animz__complete_node(api, node_index, run_node->elapsed, leftover);
            }
        } break;
    }
}

static void animz__complete_node(
    animz_api * const api,
    const animz_u32 node_index,
    const animz_u64 elapsed,
    const animz_u64 leftover
)
{
    animz__run_node * const run_node = animz__run_nodes_get_index(&api->exec.nodes, node_index);
    const animz__run_header * const header = (const animz__run_header *)run_node->node;

    const animz_u32 parent = run_node->parent;
    const animz_u32 slot = run_node->parent_slot;

    if (header->leftover != ANIMZ_NULL) *header->leftover = leftover;

    if (
        header->on_complete != ANIMZ_NULL
#ifdef ANIMZ_COROZ_ENABLED
        || header->fiber != 0
#endif
    )
    {
        animz__node_complete * const complete = animz__node_completes_append(&api->node_completes);
        ANIMZ_ASSERT(complete != ANIMZ_NULL);

        *complete = (animz__node_complete){

#ifdef ANIMZ_COROZ_ENABLED
            .fiber = header->fiber,
#endif

            .userdata = header->userdata,
            .on_complete = header->on_complete,
            .status = animz_complete,
        };
    }

    if (parent == (animz_u32)-1)
    {
        animz__indices_remove_index(&api->indices, run_node->index);
    }

    animz__node_exec_remove_index(&api->exec, node_index);

    if (parent != (animz_u32)-1)
    {
        animz__node_child_complete(api, parent, slot, elapsed, leftover);
    }
}

static void animz__fix_node(animz__run_nodes * const nodes, const animz_u32 node_index, const animz_size offset)
{
    animz__run_node * const run_node = animz__run_nodes_get_index(nodes, node_index);
    run_node->node = (void *)((mems_ptr)run_node->node - offset);
    const animz__run_header * const header = (const animz__run_header *)run_node->node;
    animz_u32 * const offsets = ((animz_u32 *)(header + 1));

    switch (run_node->kind)
    {
        case animz_node_kind_parallel:
        {
            const animz_u64 * const children = (const animz_u64 *)((mems_ptr)run_node->node + offsets[1]);
            for (animz_size i = 0; i < header->children_len; i++)
            {
                const animz_bool has_node = (animz_bool)(children[i] >> 32);

                if (has_node)
                {
                    animz__fix_node(nodes, (animz_u32)(children[i] & 0xFFFFFFFFu), offset);
                }
            }
        } break;
        case animz_node_kind_sequence:
        {
            const animz_u64 * const children = (const animz_u64 *)((mems_ptr)run_node->node + offsets[1]);
            const animz_bool has_node = (animz_bool)(children[0] >> 32);

            if (has_node)
            {
                animz__fix_node(nodes, (animz_u32)(children[0] & 0xFFFFFFFFu), offset);
            }
        } break;
        default: break;
    }
}

static void animz__node_exec_maintain(animz__node_exec * const exec)
{
    mems_bump arena = exec->arena;
    mems_bump_reset(&arena);

    animz_size removed_roots = 0;
    animz_size root_index = 0;
    for (animz_size i = 0; i < exec->roots.len; i++)
    {
        const animz__root_node root = exec->roots.items[i];

        if (root.index == (animz_u32)-1)
        {
            removed_roots++;
            continue;
        }

        void * const node = mems_bump_alloc(
            &arena,
            root.align,
            root.size
        );

        if (removed_roots > 0)
        {
            animz__run_node * const run_node = exec->nodes.items + root.index;

            ANIMZ_MEMMOVE(
                node,
                run_node->node,
                root.size
            );

            animz__fix_node(&exec->nodes, root.index, (animz_size)((mems_ptr)run_node->node - (mems_ptr)node));
            exec->roots.items[root_index] = exec->roots.items[i];
            run_node->active_index = root_index;
        }

        root_index++;
    }

    exec->arena = arena;
    exec->roots.len -= removed_roots;
}

static void animz__flush_completes(animz_api * const api)
{
    for (animz_size i = 0; i < api->node_completes.len; i++)
    {
        const animz__node_complete * complete = api->node_completes.items + i;

        if (complete->on_complete != ANIMZ_NULL)
        {
            complete->on_complete(api, complete->userdata, complete->status);
        }

#ifdef ANIMZ_COROZ_ENABLED
        if (complete->fiber != 0) animz__coroz_on_complete(api, complete->fiber, complete->status);
#endif
    }

    animz__node_completes_reset(&api->node_completes);
}

static animz_bool animz__tick_internal(animz_api * const api, const animz_u64 dt)
{
    animz_bool has_completions = animz_false;
    for (animz_size i = 0; i < api->pools.len; i++)
    {
        animz__tween_pool * const pool = api->pools.items + i;
        animz__tween_pool_exec(api, pool, dt);
        pool->last_len = pool->len - pool->complete_len;

        has_completions |= animz__tween_pool_run_completes(api, pool);
    }

    {
        const animz__timer * timer;

        while (
            (timer = animz__timers_peek(&api->exec.timers)) != ANIMZ_NULL &&
            timer->deadline <= api->clock
        )
        {
            animz__timer pop_timer;
            ANIMZ_ENSURE(animz__timers_pop(&api->exec.timers, &pop_timer));

            const animz__run_node * const run_node = animz__run_nodes_get(&api->exec.nodes, pop_timer.node_id);
            if (run_node == ANIMZ_NULL) continue;

            const animz__run_header * const header = (const animz__run_header *)run_node->node;

            has_completions = animz_true;
            animz__node_child_complete(
                api,
                (animz_u32)pop_timer.node_id,
                run_node->parent_slot,
                header->deadline,
                api->clock - pop_timer.deadline
            );
        }
    }

    animz__flush_completes(api);

#ifdef ANIMZ_COROZ_ENABLED
    coroz_tick(api->cz);
#endif

    return has_completions;
}

ANIMZ_EXPORT void animz_tick(animz_api * const api, const animz_u64 dt)
{
    ANIMZ_ASSERT(api->state == animz__api_state_init);

#ifdef ANIMZ_COROZ_ENABLED
    coroz_tick(api->cz);
#endif

    api->clock += dt;
    api->state = animz__api_state_tick;

    animz__flush_completes(api);

    for (animz_size i = 0; i < api->pools.len; i++)
    {
        animz__tween_pool * const pool = api->pools.items + i;
        pool->last_len = 0;
    }

    animz_bool has_completions = animz__tick_internal(api, dt);
    while (has_completions)
    {
        has_completions = animz__tick_internal(api, 0);
    }

    api->state = animz__api_state_init;
}

static void animz__tween_pool_delete(
    animz__tween_pool * const pool,
    const animz_u32 index,
    animz_u32 * const record_index
)
{
    const animz_u32 last_index = (animz_u32)(pool->len - 1);

    if (index == last_index)
    {
        pool->len--;
        *record_index = (animz_u32)-1;
        return;
    }

    animz__tween_chunk row, last_row;
    animz__tween_pool_get_row(pool, &row, index);
    animz__tween_pool_get_row(pool, &last_row, last_index);
    pool->len--;

    *animz__tween_chunk_get_record(&row) = *animz__tween_chunk_get_record(&last_row);
    *animz__tween_chunk_get_parent(&row) = *animz__tween_chunk_get_parent(&last_row);
    *animz__tween_chunk_get_parent_slot(&row) = *animz__tween_chunk_get_parent_slot(&last_row);
    *animz__tween_chunk_get_loop(&row) = *animz__tween_chunk_get_loop(&last_row);
    *animz__tween_chunk_get_flag(&row) = *animz__tween_chunk_get_flag(&last_row);
    *animz__tween_chunk_get_tag(&row) = *animz__tween_chunk_get_tag(&last_row);
    *animz__tween_chunk_get_elapsed(&row) = *animz__tween_chunk_get_elapsed(&last_row);
    *animz__tween_chunk_get_duration(&row) = *animz__tween_chunk_get_duration(&last_row);
    *animz__tween_chunk_get_deadline(&row) = *animz__tween_chunk_get_deadline(&last_row);
    *animz__tween_chunk_get_ease(&row) = *animz__tween_chunk_get_ease(&last_row);
    *animz__tween_chunk_get_t(&row) = *animz__tween_chunk_get_t(&last_row);

    ANIMZ_MEMMOVE(
        animz__tween_chunk_get_state(&row),
        animz__tween_chunk_get_state(&last_row),
        pool->state_size
    );

    ANIMZ_MEMMOVE(
        animz__tween_chunk_get_output(&row),
        animz__tween_chunk_get_output(&last_row),
        pool->output_size
    );

    *record_index = *animz__tween_chunk_get_record(&row);
}

static animz_result animz__api_append_tween(
    animz_api * const api,
    const animz_tween * const tween,
    animz_u64 * const tween_id,
    animz__tween_chunk * const row
)
{
    animz_result result = animz_ok;
    animz__index * index = ANIMZ_NULL;
    animz__tween_pool * pool = ANIMZ_NULL;

    index = animz__indices_append(
        &api->indices,
        tween_id
    );
    if (index == ANIMZ_NULL) goto fail;

    pool = &api->pools.items[tween->pool_id];
    const animz_size old_tween_pool_len = pool->len;
    result = animz__tween_pool_append(pool, row);
    if (result != animz_ok) goto fail;

    index->tween = tween->pool_id;
    index->index = old_tween_pool_len;

    return animz_ok;

    fail:
    {
        if (index != ANIMZ_NULL) animz__indices_remove(&api->indices, *tween_id);
        if (pool != ANIMZ_NULL) pool->len = old_tween_pool_len;
        return result;
    }
}

static void animz__api_delete_tween_internal(
    animz_api * const api,
    const animz_u32 index
)
{
    animz__index * const _index = animz__indices_get_index(&api->indices, index);

    animz__tween_pool * const pool = &api->pools.items[_index->tween];
    animz_u32 record_index;
    animz__tween_pool_delete(pool, _index->index, &record_index);

    if (record_index != (animz_u32)-1)
    {
        animz__indices_get_index(&api->indices, record_index)->index = _index->index;
    }

    animz__indices_remove_index(&api->indices, index);
}

static void animz__tween_deadline_loops(
    const animz_tween * const tween,
    animz_u32 * const loops,
    animz_u64 * const deadline
)
{
    *loops = tween->loops == 0 ? 1 : tween->loops;
    *deadline = (*loops) * tween->duration;
    *deadline = tween->deadline == 0 ?
        *deadline :
        *deadline < tween->deadline ?
            *deadline :
            tween->deadline;
}

static animz_result animz__run_tween_internal(
    animz_api * const api,
    const animz_tween * const tween,
    const animz_u32 parent_node,
    const animz_u32 parent_slot,
    animz_u64 * const tween_id
)
{
    animz_result result = animz_ok;
    animz__tween_pool * const pool = &api->pools.items[tween->pool_id];

    animz__tween_chunk row;
    result = animz__api_append_tween(
        api,
        tween,
        tween_id,
        &row
    );
    if (result != animz_ok) goto fail;

    animz_u32 loops;
    animz_u64 deadline;
    animz__tween_deadline_loops(tween, &loops, &deadline);

    *animz__tween_chunk_get_record(&row) = (animz_u32)(*tween_id & 0xFFFFFFFFu);
    *animz__tween_chunk_get_parent(&row) = parent_node;
    *animz__tween_chunk_get_parent_slot(&row) = parent_slot;
    *animz__tween_chunk_get_loop(&row) = loops;
    *animz__tween_chunk_get_flag(&row) = animz__tween_flags(tween);
    *animz__tween_chunk_get_tag(&row) = tween->tag;
    *animz__tween_chunk_get_elapsed(&row) = tween->elapsed;
    *animz__tween_chunk_get_duration(&row) = tween->duration;
    *animz__tween_chunk_get_deadline(&row) = deadline;
    *animz__tween_chunk_get_ease(&row) = tween->ease;
    *animz__tween_chunk_get_t(&row) = 0.0f;

    void * const state = (void *)((mems_ptr)animz__tween_chunk_get_state(&row));

    if (pool->encode != ANIMZ_NULL)
    {
        pool->encode(tween->values, state);
    }
    else
    {
        ANIMZ_MEMMOVE(state, tween->values, pool->state_size);
    }

    return animz_ok;

    fail:
    {
        return result;
    }
}

ANIMZ_EXPORT animz_result animz_run_tween(
    animz_api * const api,
    const animz_tween * const tween,
    animz_u64 * const instance_id
)
{
    return animz__run_tween_internal(
        api,
        tween,
        (animz_u32)-1,
        0,
        instance_id
    );
}

static void animz__stop_run_node(animz_api * const api, const animz_u32 node_index, const animz_status status)
{
    const animz__run_node * const run_node = animz__run_nodes_get_index(&api->exec.nodes, node_index);
    const animz__run_header * const header = (const animz__run_header *)run_node->node;
    animz_u32 * const offsets = ((animz_u32 *)(header + 1));

    if (header->on_complete != ANIMZ_NULL)
    {
        // queue the on_complete
        animz__node_complete * const complete = animz__node_completes_append(&api->node_completes);
        ANIMZ_ASSERT(complete != ANIMZ_NULL);

        *complete = (animz__node_complete){

#ifdef ANIMZ_COROZ_ENABLED
            .fiber = header->fiber,
#endif

            .userdata = header->userdata,
            .on_complete = header->on_complete,
            .status = animz_cancelled,
        };
    }

    switch (run_node->kind)
    {
        case animz_node_kind_tween:
        {
            animz__api_delete_tween_internal(api, run_node->tween_index);
        } break;
        case animz_node_kind_parallel:
        {
            const animz_u64 * const children = (const animz_u64 *)((mems_ptr)run_node->node + offsets[1]);
            for (animz_size i = 0; i < header->children_len; i++)
            {
                const animz_bool has_node = (animz_bool)(children[i] >> 32);
                const animz_u32 child_index = (animz_u32)(children[i]);

                if (has_node)
                {
                    animz__delete_run_node(api, child_index, status);
                }
                else if (child_index != (animz_u32)-1)
                {
                    animz__api_delete_tween_internal(api, child_index);
                }
            }
        } break;
        case animz_node_kind_sequence:
        {
            const animz_u64 * const children = (const animz_u64 *)((mems_ptr)run_node->node + offsets[1]);
            const animz_bool has_node = (animz_bool)(children[0] >> 32);
            const animz_u32 child_index = (animz_u32)(children[0]);

            if (has_node)
            {
                animz__delete_run_node(api, child_index, status);
            }
            else if (child_index != (animz_u32)-1)
            {
                animz__api_delete_tween_internal(api, child_index);
            }
        } break;
        case animz_node_kind_delay: break;
        default: ANIMZ_PANIC("invalid node kind");
    }

    animz__node_exec_remove_index(&api->exec, node_index);
}

static void animz__delete_run_node(animz_api * const api, const animz_u32 node_index, const animz_status status)
{
    if (node_index == (animz_u32)-1) return;
    animz__stop_run_node(api, node_index, status);
    animz__node_exec_remove_index(&api->exec, node_index);
}


static animz_result animz__run_node_internal(
    animz_api * const api,
    const void * node,
    const animz_u32 index,
    const animz_u32 parent_node,
    const animz_u32 parent_slot,
    const animz_u64 elapsed,
    animz_u64 deadline,
    const animz_size size,
    const animz_size align,
    animz_u64 * const child_index
)
{
    animz_result result = animz_ok;
    const animz_size old_roots_len = api->exec.roots.len;
    animz__run_node * run_node = ANIMZ_NULL;
    animz_size children_len = 0;
    animz_u64 * children = ANIMZ_NULL;
    animz_u32 node_index = (animz_u32)-1;
    animz_u64 node_id;

    const animz__run_header * const header = (const animz__run_header *)node;
    animz_u32 * const offsets = ((animz_u32 *)(header + 1));

    deadline = deadline < header->deadline ? deadline : header->deadline;

    const animz_bool needs_node = header->kind != animz_node_kind_tween ||
        parent_node == (animz_u32)-1 ||
        header->on_complete != ANIMZ_NULL;

    switch (header->kind)
    {
        case animz_node_kind_tween:
        {
            const animz__run_tween * const run_tween = (const animz__run_tween *)MEMS_ALIGN_FORWARD(
                (mems_ptr)(header + 1),
                MEMS_ALIGNOF(animz__run_tween)
            );

            const void * const values = (void *)MEMS_ALIGN_FORWARD(
                (mems_ptr)(run_tween + 1),
                api->pools.items[run_tween->pool_id].input_align
            );

            if (needs_node)
            {
                run_node = animz__node_exec_append(
                    &api->exec,
                    &(animz__run_node){
                        .index = index,
                        .kind = animz_node_kind_tween,
                        .node = node,
                        .parent = parent_node,
                        .parent_slot = parent_slot,
                        .cursor = 0,
                        .leftover = 0,
                        .remaining = 1,
                    },
                    size,
                    align,
                    &node_id
                );
                if (run_node == ANIMZ_NULL)
                {
                    result = animz_alloc;
                    goto fail;
                }

                node_index = (animz_u32)node_id;
            }

            animz_u64 tween_id;
            result = animz__run_tween_internal( 
                api,
                &(animz_tween){
                    .elapsed = run_tween->elapsed + elapsed,
                    .loops = run_tween->loops,
                    .duration = run_tween->duration,
                    .deadline = deadline,
                    .values = values,
                    .tag = run_tween->tag,
                    .pool_id = run_tween->pool_id,
                    .pingpong = (run_tween->flags & animz_tween_flag_pingpong) != 0,
                    .ease = run_tween->ease,
                },
                needs_node ? node_index : parent_node,
                parent_slot,
                &tween_id
            );
            if (result != animz_ok) goto fail;

            if (needs_node)
            {
                run_node->tween_index = (animz_u32)tween_id;
                *child_index = (animz_u64)(node_id & 0xFFFFFFFFu) |
                    (animz_u64)needs_node << 32;
            }
            else
            {
                *child_index = (animz_u64)(tween_id & 0xFFFFFFFFu);
            }
        } break;
        case animz_node_kind_parallel:
        {
            run_node = animz__node_exec_append(
                &api->exec,
                &(animz__run_node){
                    .index = index,
                    .kind = animz_node_kind_parallel,
                    .node = node,
                    .parent = parent_node,
                    .parent_slot = parent_slot,
                    .cursor = 0,
                    .leftover = 0,
                    .remaining = header->children_len,
                },
                size,
                align,
                &node_id
            );
            if (run_node == ANIMZ_NULL)
            {
                result = animz_alloc;
                goto fail;
            }

            node_index = (animz_u32)node_id;

            const animz_u32 * const child_offsets = (animz_u32 *)((mems_ptr)run_node->node + offsets[0]);
            children = (animz_u64 *)((mems_ptr)run_node->node + offsets[1]);

            for (animz_u32 i = 0; i < header->children_len; i++)
            {
                result = animz__run_node_internal(
                    api,
                    (const void *)((mems_ptr)node + child_offsets[i]),
                    (animz_u32)-1,
                    node_index,
                    i,
                    elapsed,
                    deadline,
                    0,
                    0,
                    &children[i]
                );
                if (result != animz_ok) goto fail;

                children_len++;
            }

            *child_index = (animz_u64)(node_id & 0xFFFFFFFFu) | (animz_u64)needs_node << 32;
        } break;
        case animz_node_kind_sequence:
        {
            run_node = animz__node_exec_append(
                &api->exec,
                &(animz__run_node){
                    .index = index,
                    .kind = animz_node_kind_sequence,
                    .node = node,
                    .parent = parent_node,
                    .parent_slot = parent_slot,
                    .cursor = 0,
                    .leftover = 0,
                    .remaining = 1,
                },
                size,
                align,
                &node_id
            );
            if (run_node == ANIMZ_NULL)
            {
                result = animz_alloc;
                goto fail;
            }

            node_index = (animz_u32)node_id;

            const animz_u32 * const child_offsets = (animz_u32 *)((mems_ptr)run_node->node + offsets[0]);
            children = (animz_u64 *)((mems_ptr)run_node->node + offsets[1]);

            result = animz__run_node_internal(
                api,
                (const void *)((mems_ptr)node + child_offsets[0]),
                (animz_u32)-1,
                node_index,
                0,
                elapsed,
                deadline,
                0,
                0,
                children
            );
            if (result != animz_ok) goto fail;
            children_len++;

            *child_index = (animz_u64)(node_id & 0xFFFFFFFFu) | (animz_u64)needs_node << 32;

        } break;
        case animz_node_kind_delay:
        {
            run_node = animz__node_exec_append(
                &api->exec,
                &(animz__run_node){
                    .index = index,
                    .kind = animz_node_kind_delay,
                    .node = node,
                    .parent = parent_node,
                    .parent_slot = parent_slot,
                    .cursor = 0,
                    .leftover = 0,
                    .remaining = 0,
                },
                0,
                0,
                &node_id
            );

            const animz_u64 clock_deadline = api->clock + deadline;
            animz__timers_push(&api->exec.timers, &(animz__timer){
                .deadline = clock_deadline,
                .node_id = node_id,
            });

            node_index = (animz_u32)node_id;
            *child_index = (animz_u64)(node_id & 0xFFFFFFFFu) | (animz_u64)needs_node << 32;
        } break;
        default: ANIMZ_PANIC("invalid node kind");
    }

    return animz_ok;

    fail:
    {
        if (run_node != ANIMZ_NULL) animz__run_nodes_remove_index(&api->exec.nodes, node_index);
        for (animz_size i = 0; i < children_len; i++)
        {
            const animz_bool has_node = (animz_bool)(children[i] >> 32);
            const animz_u32 child_index = (animz_u32)children[i];

            if (has_node)
            {
                animz__delete_run_node(api, child_index, animz_cancelled);
            }
            else
            {
                animz__api_delete_tween_internal(api, child_index);
            }
        }
        api->exec.roots.len = old_roots_len;

        return result;
    }
}

ANIMZ_EXPORT animz_result animz_run(
    animz_api * const api,
    const animz_node * const node,
    animz_u64 * const instance_id
)
{
    animz_result result = animz_ok;

    mems_bump old_arena = api->exec.arena;
    animz_u64 node_index = (animz_u32)-1;
    animz__index * index = ANIMZ_NULL;

    index = animz__indices_append(&api->indices, instance_id);
    if (index == ANIMZ_NULL)
    {
        result = animz_alloc;
        goto fail;
    }

    void * encoded_node;
    animz_size size;
    animz_size max_align;
    result = animz__node_exec_clone_node(api, node, &encoded_node, &size, &max_align);
    if (result == animz_alloc)
    {
        animz__node_exec_maintain(&api->exec);
        old_arena = api->exec.arena;
        result = animz__node_exec_clone_node(api, node, &encoded_node, &size, &max_align);
    }
    if (result != animz_ok) goto fail;

    const animz__run_header * const header = (const animz__run_header *)encoded_node;
    animz_u32 * const offsets = ((animz_u32 *)(header + 1));

    const animz_u64 leftover = node->leftover != ANIMZ_NULL ? *node->leftover : 0;
    result = animz__run_node_internal(
        api,
        encoded_node,
        (animz_u32)*instance_id,
        (animz_u32)-1,
        0,
        leftover,
        header->deadline,
        size,
        max_align,
        &node_index
    );
    if (result != animz_ok) goto fail;

    index->index = node_index;
    index->tween = (animz_u32)-1;

    return animz_ok;

    fail:
    {
        if (index != ANIMZ_NULL) animz__indices_remove_index(&api->indices, (animz_u32)*instance_id);
        api->exec.arena = old_arena;

        return result;
    }
}

ANIMZ_EXPORT void animz_stop(animz_api * const api, const animz_u64 instance_id)
{
    const animz__index * const index = animz__indices_get(&api->indices, instance_id);
    if (index == ANIMZ_NULL) return;

    if (index->tween == (animz_u32)-1)
    {
        const animz__run_node * const run_node = animz__run_nodes_get_index(&api->exec.nodes, index->index);
        const animz__run_header * const header = (const animz__run_header *)run_node->node;

        animz__stop_run_node(api, index->index, animz_cancelled);
        animz__indices_remove_index(&api->indices, (animz_u32)instance_id);
    }
    else
    {
        animz__api_delete_tween_internal(api, (animz_u32)instance_id);
    }
}

#ifdef ANIMZ_COROZ_ENABLED

static void animz__coroz_on_complete(
    animz_api * const api,
    const coroz_fiber fiber,
    const animz_status status
)
{
    if (status == animz_complete)
    {
        COROZ_ENSURE(coroz_resume_fiber(api->cz, fiber));
    }
    else
    {
        COROZ_ENSURE(coroz_cancel_fiber(api->cz, fiber));
    }
}

static void animz__coroz_release(
    const coroz_fiber fiber,
    const coroz_u64 fiber_userdata,
    const coroz_u64 userdata1,
    const coroz_u64 userdata2,
    const coroz_status status
)
{
    animz_api * const api = (animz_api *)userdata1;
    const coroz_u64 instance_id = userdata2;
    animz_stop(api, instance_id);
}

ANIMZ_EXPORT animz_result animz_spawn(
    animz_api * const api,
    const animz_node * const node,
    animz_u64 * const instance_id
)
{
    animz_result result = animz_ok;

    animz_node node2 = *node;
    node2.fiber = coroz_self();

    result = animz_run(api, &node2, instance_id);
    if (result != animz_ok) return result;

    if (coroz_attach(&(coroz_resource){
        .release = animz__coroz_release,
        .userdata1 = (coroz_u64)api,
        .userdata2 = (coroz_u64)*instance_id,
    }) != coroz_ok)
    {
        animz_stop(api, *instance_id);
    }

    coroz_yield();

    return animz_ok;
}

#endif

#endif // ANIMZ_IMPLEMENTATION
#endif // ANIMZ_IMPLEMENTED

#ifndef ANIMZ_LICENSE
#define ANIMZ_LICENSE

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

#endif // ANIMZ_LICENSE
