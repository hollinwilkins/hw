// Copyright (C) 2026 Hollin Wilkins
// SPDX-License-Identifier: Zlib

#ifndef COROZ_H
#define COROZ_H

/*

coroz.h v0.1.0 - fiber library for structured concurrency
by Hollin Wilkins

SECURITY
    This library provides no security guarantees whatsoever.

WHAT DOES THIS LIBRARY DO?
    Fibers are used to execute operation concurrently, they are coroutines with a scheduler.
    Stack coroutines offer a powerful concurrency models for programs, as execution can
    pass between coroutines while the code itself looks exactly like normal code with normal
    control flow.

API
    There are 2 main objects that drive the API:
        1.  coroz_api       -   context for driving all of the coroz API
        2.  coroz_fiber     -   a coroutine with its own stack and managed by
                                the coroz-api scheduler

API DOCUMENTATION

    THE BUILDER API

        coroz_result coroz_api_init(
            coroz_api ** api,                   // builder api
            const coroz_options * options,      // options (memory capacity)
            coroz_size buffer_len,              // length of `buffer` in bytes, 0 for "dry-run"
            void * buffer,                      // allocated buffer, ANIMZ_NULL for "dry-run"
            coroz_size * required_size          // required `buffer_len` for the api
        )
            Places and initializes a builder API.
            Returns coroz_alloc if buffer is not large enough. Use `required_size` to allocate a properly-sized
            buffer.

        coroz_result coroz_api_init_alloc(
            coroz_api ** api,                   // builder api
            const coroz_options * options,      // options (memory capacity)
            const mems_allocator * allocator    // memory allocator
        )
            Places and initializes a builder API.
            Uses `allocator` to allocate memory.

        void coroz_api_deinit_alloc(
            coroz_api * api,                        // builder api
            const mems_allocator * allocator        // memory allocator
        )
            Frees memory allocated by `coroz_api_init_alloc`.

        void coroz_tick(
            coroz_api * api                     // builder api
        )
            Run scheduled fibers, which include running, cancelled, and completed fibers.

        coroz_result coroz_run(
            coroz_api * api,                    // builder api
            const coroz_desc * desc,            // fiber descriptor
            coroz_fiber * fiber                 // output fiber handle
        )
            Schedules a fiber to run at the next `coroz_tick`.
            If this is executed from within a fiber, the spawned fiber attaches as a child.

        coroz_result coroz_run_daemon(
            coroz_api * api,                    // builder api
            const coroz_desc * desc,            // fiber descriptor
            coroz_fiber * fiber                 // output fiber handle
        )
            Schedules a fiber to run at the next `coroz_tick`.
            Does not attach to currently-running fiber as a child.

        coroz_u64 coroz_get_fiber_userdata(
            coroz_api * api,                    // builder api
            coroz_fiber fiber                   // fiber handle
        )
            Gets the userdata for a fiber.
            Returns null if fiber is stopped.

        coroz_bool coroz_resume_fiber(
            coroz_api * api,                    // builder api
            coroz_fiber fiber                   // fiber handle
        )
            Resumes a fiber that has yielded.
            This function must be called on a yielded fiber, or it will leak.

        coroz_result coroz_cancel_fiber(
            coroz_api * api,                    // builder api
            coroz_fiber fiber                   // fiber handle
        )

    THE FIBER API

        coroz_result coroz_spawn(
            const coroz_desc * desc,            // fiber descriptor
            coroz_fiber * fiber                 // output fiber handle
        )
            See `coroz_run`.

        coroz_result coroz_spawn_daemon(
            const coroz_desc * desc,            // fiber descriptor
            coroz_fiber * fiber                 // output fiber handle
        )
            See `coroz_run_daemon`.

        void coroz_yield()
            Suspend execution of this fiber.
            Must call `coroz_fiber_resume` later or this fiber will leak.

        void coroz_join(
            const coroz_fiber join_fiber,       // join fiber handle
            coroz_status * status               // completion status
        )
            Waits for `join_fiber` to complete before resuming execution.

        void coroz_join_n(
            coroz_size n,                       // length of `join_fibers`
            const coroz_fiber * join_fibers,    // fibers to join
            coroz_status * statuses             // completion statuses
        )
            Waits for all `join_fibers` to complete before resumign execution.

        coroz_result coroz_attach(
            const coroz_resource * resource     // resource finalizer
        )
            Attaches a resource for cleanup when this fiber ends execution

        coroz_fiber coroz_self()
            Returns the fiber handle of the currently-running fiber.

        coroz_u64 coroz_get_userdata()
            Gets the userdata for the currently-running fiber.

        void coroz_stop()
            Stops the currently-running fiber. Completion status will be `coroz_complete`.
            Waits for children to successfully stop before stopping.

        void coroz_cancel()
            Immediately cancels the currently-running fiber. Completion status will be `coroz_cancelled`.
            Cancels all running children as well.

COMPILING & LINKING
    This library requires C99 or later to compile.

    This library depends on several other C libraries and files found in this repository.

    The dependencies are contained in this project and are also structured as single C
    header files. Read the documentation in the dependent libraries for compiling/linking
    instructions.

    In one C/C++ file that includes this file, do this:
        #define COROZ_IMPLEMENTATION
    before the include, that will create the implementation in that file.

    If you also do this:
        #define COROZ_STATIC
    then all of the functions will be declared as static.

    If you do this:
        #define COROZ_NO_CRT
    then we do not use the C standard library.
    In that case, if you want the system allocator implementation,
    you will need to provide your own defines for:
        COROZ_LOG_ERROR
            defaults to fprintf otherwise
        COROZ_SPRINTF
            defaults to sprintf otherwise
        COROZ_ABORT
            defaults to abort otherwise
*/

#ifndef COROZ_NO_CRT
#   include <stddef.h>
#   include <stdint.h>
#   include <stdbool.h>
#   include <string.h>
#   include <stdio.h>
#   include <math.h>
#endif

#ifndef COROZ_NO_CRT
#   ifndef coroz_size
#       define coroz_size size_t
#   endif
#   ifndef coroz_ptr
#       define coroz_ptr uintptr_t
#   endif
#   ifndef coroz_u8
#       define coroz_u8 uint8_t
#   endif
#   ifndef coroz_u16
#       define coroz_u16 uint16_t
#   endif
#   ifndef coroz_u32
#       define coroz_u32 uint32_t
#   endif
#   ifndef coroz_u64
#       define coroz_u64 uint64_t
#   endif
#   ifndef coroz_i8
#       define coroz_i8 int8_t
#   endif
#   ifndef coroz_i16
#       define coroz_i16 int16_t
#   endif
#   ifndef coroz_i32
#       define coroz_i32 int32_t
#   endif
#   ifndef coroz_i64
#       define coroz_i64 int64_t
#   endif
#   ifndef coroz_bool
#       define coroz_bool bool
#   endif
#   ifndef coroz_true
#       define coroz_true true
#   endif
#   ifndef coroz_false
#       define coroz_false false
#   endif
#   ifndef COROZ_NULL
#       define COROZ_NULL NULL
#   endif
#else
#   ifndef coroz_size
#      if defined(__SIZE_TYPE__)
#          define coroz_size __SIZE_TYPE__
#      elif defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || \
       defined(__LP64__) || defined(_LP64) || (defined(__WORDSIZE) && __WORDSIZE == 64)
#          define coroz_size unsigned long long
#      elif defined(__i386__) || defined(_M_IX86) || defined(__arm__) || \
       defined(__ILP32__) || (defined(__WORDSIZE) && __WORDSIZE == 32)
#          define coroz_size unsigned int
#      else
#          define coroz_size unsigned long
#      endif
#   endif
#   ifndef coroz_ptr
#       if defined(__UINTPTR_TYPE__)
#           define coroz_ptr __UINTPTR_TYPE__
#       elif defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || \
        defined(__LP64__) || defined(_LP64) || defined(_WIND64)
#           define coroz_ptr unsigned long long
#       elif defined(__i386__) || defined(_M_IX86) || defined(__arm__) || \
        defined(__ILP32__) || defined(_WIN32)
#           define coroz_ptr unsigned int
#       else
#           define coroz_ptr unsigned long
#       endif
#   endif
#   ifndef coroz_u8
#      define coroz_u8 unsigned char
#   endif
#   ifndef coroz_u16
#       define coroz_u16 unsigned short
#   endif
#   ifndef coroz_u32
#      define coroz_u32 unsigned
#   endif
#   ifndef coroz_u64
#      define coroz_u64 unsigned long long
#   endif
#   ifndef coroz_i8
#      define coroz_i8 char
#   endif
#   ifndef coroz_i16
#       define coroz_i16 short
#   endif
#   ifndef coroz_i32
#      define coroz_i32 int
#   endif
#   ifndef coroz_i64
#      define coroz_i64 long long
#   endif
#   ifndef coroz_bool
#       define coroz_bool int
#   endif
#   ifndef coroz_true
#       define coroz_true 1
#   endif
#   ifndef coroz_false
#       define coroz_false 0
#   endif
#   ifndef COROZ_NULL
#      define COROZ_NULL 0
#   endif
#endif

#ifndef COROZ_EXPORT
#   ifdef COROZ_STATIC
#       define COROZ_EXPORT static
#   else
#       ifdef __cplusplus
#           define COROZ_EXPORT extern "C"
#       else
#           define COROZ_EXPORT extern
#       endif
#   endif
#endif

#ifdef _MSC_VER
#   define COROZ_INLINE static __forceinline
#   define COROZ_NOINLINE static __declspec(noinline)
#   define COROZ_ALIGNOF __alignof
#else
#   ifdef __has_attribute
#       if __has_attribute(always_inline)
#           define COROZ_INLINE static inline __attribute__((always_inline))
#       endif
#       if __has_attribute(noinline)
#           define COROZ_NOINLINE static __attribute__((noinline))
#       endif
#   endif
#   define COROZ_ALIGNOF __alignof__
#endif

#ifndef COROZ_INLINE
#   define COROZ_INLINE static inline
#endif

#ifndef COROZ_NOINLINE
#   define COROZ_NOINLINE static
#endif

#ifndef COROZ_NO_CRT
#   ifndef COROZ_LOG_ERROR
#       define COROZ_LOG_ERROR(...) fprintf(stderr, __VA_ARGS__)
#   endif
#   ifndef COROZ_SPRINTF
#       define COROZ_SPRINTF(...) sprintf(__VA_ARGS__)
#   endif
#   ifndef COROZ_ABORT
#       define COROZ_ABORT() abort()
#   endif
#   ifndef COROZ_ASSERT
#       if defined(COROZ_NO_ASSERT) || defined(NDEBUG)
#           define COROZ_ASSERT(condition) ((void)(condition))
#       else
#           define COROZ_ASSERT(condition) do { \
    if (!(condition)) { \
        COROZ_LOG_ERROR("Assertion failed: %s, file %s:%d\n\n", \
                #condition, __FILE__, __LINE__); \
        COROZ_ABORT(); \
    } \
} while (0)
#       endif
#   endif
#else
#   ifndef COROZ_ASSERT
#       if defined(COROZ_NO_ASSERT) || defined(NDEBUG)
#           define COROZ_ASSERT(condition) ((void)(condition))
#       else
#           define COROZ_ASSERT(condition) do { \
    if (!(condition)) { \
        COROZ_LOG_ERROR("Assertion failed: %s, file %s:%d\n\n", \
                #condition, __FILE__, __LINE__); \
        COROZ_ABORT(); \
    } \
} while (0)
#       endif
#   endif
#endif

#ifndef COROZ_PANIC
#   define COROZ_PANIC(...) do { \
    COROZ_LOG_ERROR(__VA_ARGS__); \
    abort(); \
} while(0)
#endif

#ifndef COROZ_ENSURE
#   define COROZ_ENSURE(condition) do { \
    if (!(condition)) { \
        COROZ_LOG_ERROR("Assertion failed: %s, file %s:%d\n", \
                #condition, __FILE__, __LINE__); \
        COROZ_ABORT(); \
    } \
} while (0)
#endif

#ifndef COROZ_TRY
#   define COROZ_TRY(expr) do { \
    const coroz_result __try_result = (expr); \
    if (__try_result != coroz_ok) return __try_result; \
} while (0)
#endif

#define COROZ_GUARD(ctx) do { \
    if (ctx->last_error != coroz_ok) return ctx->last_error; \
} while (0)

#define COROZ_SET_ERROR(ctx, error) do { \
    abort(); \
    ctx->last_error = error; \
    return ctx->last_error; \
} while (0)

#include "minicoro.h"
#include "hw_mems.h"
#include "hw_ds.h"

typedef coroz_u32 coroz_result;
typedef enum coroz_result_enum
{
    coroz_ok = 1,
    coroz_error = 2,
    coroz_alloc = 3,
} coroz_result_enum;

typedef coroz_u64 coroz_fiber;

typedef coroz_u32 coroz_status;
typedef enum coroz_status_enum
{
    coroz_status_init = 0,
    coroz_complete = 1,
    coroz_cancelled = 2,
} coroz_status_enum;

typedef struct coroz_options
{
    coroz_size max_fibers;
    coroz_size max_links;
    coroz_size max_resources;
    coroz_bool is_initialized;
} coroz_options;

typedef struct coroz_api coroz_api;

typedef void (*coroz_fiber_on_complete_cb)(coroz_fiber fiber, coroz_u64 userdata, coroz_status status);

typedef void (*coroz_fiber_run_cb)(coroz_fiber fiber);

typedef void (*coroz_resource_release_cb)(
    coroz_fiber fiber,
    coroz_u64 fiber_userdata,
    coroz_u64 resource_userdata1,
    coroz_u64 resource_userdata2,
    coroz_status status
);

typedef struct coroz_resource
{
    coroz_u64 userdata1;
    coroz_u64 userdata2;
    coroz_resource_release_cb release;
} coroz_resource;

typedef struct coroz_desc
{
    coroz_u64 userdata;
    coroz_fiber_run_cb run;
    coroz_fiber_on_complete_cb on_complete;
} coroz_desc;

COROZ_EXPORT void coroz_options_init(coroz_options * options);

COROZ_EXPORT coroz_result coroz_api_init(
    coroz_api ** api,
    const coroz_options * options,
    coroz_size buffer_len,
    void * buffer,
    coroz_size * required_size
);

COROZ_EXPORT coroz_result coroz_api_init_alloc(
    coroz_api ** api,
    const coroz_options * options,
    const mems_allocator * allocator
);

COROZ_EXPORT void coroz_api_deinit_alloc(
    coroz_api * api,
    const mems_allocator * allocator
);

COROZ_EXPORT void coroz_tick(coroz_api * api);

COROZ_EXPORT coroz_result coroz_run(
    coroz_api * api,
    const coroz_desc * desc,
    coroz_fiber * fiber
);

COROZ_EXPORT coroz_result coroz_run_daemon(
    coroz_api * api,
    const coroz_desc * desc,
    coroz_fiber * fiber
);

COROZ_EXPORT coroz_u64 coroz_get_fiber_userdata(coroz_api * api, coroz_fiber fiber);
COROZ_EXPORT coroz_bool coroz_resume_fiber(coroz_api * api, coroz_fiber fiber);
COROZ_EXPORT coroz_result coroz_cancel_fiber(coroz_api * api, coroz_fiber fiber);

COROZ_EXPORT coroz_result coroz_spawn(
    const coroz_desc * desc,
    coroz_fiber * fiber
);

COROZ_EXPORT coroz_result coroz_spawn_daemon(
    const coroz_desc * desc,
    coroz_fiber * fiber
);

COROZ_EXPORT void coroz_yield();

COROZ_EXPORT void coroz_join(
    const coroz_fiber join_fiber,
    coroz_status * status
);

COROZ_EXPORT void coroz_join_n(
    coroz_size n,
    const coroz_fiber * join_fibers,
    coroz_status * statuses
);

COROZ_EXPORT coroz_result coroz_attach(const coroz_resource * resource);
COROZ_EXPORT coroz_fiber coroz_self();
COROZ_EXPORT coroz_u64 coroz_get_userdata();
COROZ_EXPORT void coroz_stop();
COROZ_EXPORT void coroz_cancel();

#endif // COROZ_H

#ifdef COROZ_IMPLEMENTATION
#ifndef COROZ_IMPLEMENTED
#define COROZ_IMPLEMENTED

typedef enum coroz__fiber_status
{
    coroz__fiber_status_running = 0,
    coroz__fiber_status_waiting = 1,
    coroz__fiber_status_stopping = 2,
    coroz__fiber_status_stopped = 3,
} coroz__fiber_status;

typedef struct coroz__link coroz__link;
typedef struct coroz__resource coroz__resource;

struct coroz__resource
{
    coroz_u64 userdata1;
    coroz_u64 userdata2;
    coroz_resource_release_cb release;
    coroz__resource * next;
};

typedef struct coroz__fiber coroz__fiber;
struct coroz__fiber {
    coroz_api * api;
    mco_coro * coro;
    coroz_fiber_run_cb run;
    coroz_fiber_on_complete_cb on_complete;
    coroz_u64 userdata;
    coroz_u64 id;
    coroz__fiber * parent;
    coroz__link * link;
    coroz__link * waiters;
    coroz__link * waiting;
    coroz__link * children;
    coroz__resource * resources;
    coroz__fiber_status fiber_status;
    coroz_status status;
};

struct coroz__link {
    coroz__fiber * fiber;
    coroz_status * status;
    coroz__link * other;
    coroz__link * next;
    coroz__link * prev;
};

#define HWDS_SLOT_MAP_DECLARATION
#define HWDS_SLOT_MAP_IMPLEMENTATION
#define HWDS_NAME coroz__fibers
#define HWDS_ITEM coroz__fiber
#include "hw_ds.h"

struct coroz_api
{
    coroz__fibers fibers;
    mems_pool links;
    mems_pool resources;
    coroz__link * root;
};

static coroz__link * coroz__link_push(
    coroz_api * const api,
    coroz__fiber * const fiber,
    coroz__link ** const root
)
{
    coroz__link * const link = (coroz__link *)mems_pool_alloc(&api->links);
    if (link == COROZ_NULL) return COROZ_NULL;

    *link = (coroz__link){
        .fiber = fiber,
        .next = *root,
    };

    if (*root != COROZ_NULL) (*root)->prev = link;
    *root = link;

    return link;
}

static coroz_bool coroz__link_pop(
    coroz_api * const api,
    coroz__link ** const root,
    coroz__link * const link
)
{
    if (*root == COROZ_NULL) return coroz_false;

    if (link != COROZ_NULL) *link = **root;

    coroz__link * const root_link = *root;
    *root = (*root)->next;
    if (*root != COROZ_NULL) (*root)->prev = COROZ_NULL;
    root_link->next = COROZ_NULL;

    mems_pool_free(&api->links, root_link);

    return coroz_true;
}

static void coroz__link_remove(
    coroz_api * const api,
    coroz__link ** const root,
    coroz__link * const link
)
{
    if (*root == link) *root = link->next;
    if (link->prev != COROZ_NULL) link->prev->next = link->next;
    if (link->next != COROZ_NULL) link->next->prev = link->prev;

    mems_pool_free(&api->links, link);
}

static coroz__resource * coroz__resource_push(
    coroz_api * const api,
    const coroz_resource * const resource,
    coroz__resource ** const root
)
{
    coroz__resource * const _resource = (coroz__resource *)mems_pool_alloc(&api->resources);
    if (_resource == COROZ_NULL) return COROZ_NULL;

    *_resource = (coroz__resource){
        .next = *root,
        .userdata1 = resource->userdata1,
        .userdata2 = resource->userdata2,
        .release = resource->release,
    };

    *root = _resource;

    return _resource;
}

static coroz_bool coroz__resource_pop(
    coroz_api * const api,
    coroz__resource ** const root,
    coroz__resource * const resource
)
{
    if (*root == COROZ_NULL) return coroz_false;

    *resource = **root;
    coroz__resource * const next = (*root)->next;

    mems_pool_free(&api->resources, *root);
    *root = next;

    return coroz_true;
}

#define COROZ_OPTIONS_DEFAULT_MAX_FIBERS 1024
#define COROZ_OPTIONS_DEFAULT_MAX_LINKS 1024
#define COROZ_OPTIONS_DEFAULT_MAX_RESOURCES 1024

COROZ_EXPORT void coroz_options_init(coroz_options * const options)
{
    if (options->is_initialized) return;

    options->max_fibers = options->max_fibers == 0 ? COROZ_OPTIONS_DEFAULT_MAX_FIBERS : options->max_fibers;
    options->max_links = options->max_links == 0 ? COROZ_OPTIONS_DEFAULT_MAX_LINKS : options->max_links;
    options->max_resources = options->max_resources == 0 ? COROZ_OPTIONS_DEFAULT_MAX_RESOURCES : options->max_resources;

    options->is_initialized = coroz_true;
}

COROZ_EXPORT coroz_result coroz_api_init(
    coroz_api ** const api,
    const coroz_options * const options,
    const coroz_size buffer_len,
    void * const buffer,
    coroz_size * const required_size
)
{
    coroz_options options2 = options == COROZ_NULL ? (coroz_options){0} : *options;
    coroz_options_init(&options2);

    coroz_size required_fibers_size,
        required_links_size,
        required_resources_size;

    COROZ_ENSURE(coroz__fibers_init(
        COROZ_NULL,
        options2.max_fibers,
        0,
        COROZ_NULL,
        &required_fibers_size
    ) == hwds_alloc);

    required_links_size = mems_pool_required_chunk_size(
        MEMS_ALIGNOF(coroz__link),
        sizeof(coroz__link),
        options2.max_links
    );

    required_resources_size = mems_pool_required_chunk_size(
        MEMS_ALIGNOF(coroz__resource),
        sizeof(coroz__resource),
        options2.max_resources
    );

    *required_size = 0;
    *required_size += sizeof(coroz_api);
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGN_DEFAULT);
    *required_size += required_fibers_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(coroz__link));
    *required_size += required_links_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(coroz__resource));
    *required_size += required_resources_size;

    if (buffer_len < *required_size) return coroz_alloc;

    coroz_size buffer_offset = 0;

    *api = (coroz_api *)((mems_ptr)buffer + buffer_offset);
    **api = (coroz_api){0};

    buffer_offset += sizeof(coroz_api);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGN_DEFAULT);

    COROZ_ENSURE(coroz__fibers_init(
        &(*api)->fibers,
        options2.max_fibers,
        required_fibers_size,
        (void *)((mems_ptr)buffer + buffer_offset),
        &required_fibers_size
    ) == hwds_ok);

    buffer_offset += required_fibers_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(coroz__link));

    mems_pool_init_buffer(
        &(*api)->links,
        MEMS_ALIGNOF(coroz__link),
        sizeof(coroz__link),
        required_links_size,
        (void *)((mems_ptr)buffer + buffer_offset)
    );

    buffer_offset += required_links_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(coroz__resource));

    mems_pool_init_buffer(
        &(*api)->resources,
        MEMS_ALIGNOF(coroz__resource),
        sizeof(coroz__resource),
        required_resources_size,
        (void *)((mems_ptr)buffer + buffer_offset)
    );

    buffer_offset += required_resources_size;
    COROZ_ASSERT(buffer_offset == *required_size);

    return coroz_ok;
}

COROZ_EXPORT coroz_result coroz_api_init_alloc(
    coroz_api ** const api,
    const coroz_options * const options,
    const mems_allocator * const allocator
)
{
    coroz_size required_size;

    COROZ_ENSURE(coroz_api_init(
        COROZ_NULL,
        options,
        0,
        COROZ_NULL, 
        &required_size
    ) == coroz_alloc);

    void * const buffer = mems_allocator_alloc(allocator, MEMS_ALIGN_DEFAULT, required_size);
    if (buffer == COROZ_NULL) return coroz_alloc;

    COROZ_ENSURE(coroz_api_init(
        api,
        options,
        required_size,
        buffer, 
        &required_size
    ) == coroz_ok);

    return coroz_ok;
}

COROZ_EXPORT void coroz_api_deinit_alloc(
    coroz_api * const api,
    const mems_allocator * const allocator
)
{
    mems_allocator_free(allocator, (void *)api);
}

static void coroz__notify_waiter(coroz_api * const api, coroz__link * const waiter, const coroz_status status)
{
    if (waiter->status != COROZ_NULL) *waiter->status = status;

    // remove waiting link from the waiter
    COROZ_ASSERT(waiter->other != COROZ_NULL);
    coroz__link_remove(api, &waiter->fiber->waiting, waiter->other);

    if (waiter->fiber->waiting == COROZ_NULL)
    {
        coroz__link * const waiter_link = coroz__link_push(api, waiter->fiber, &api->root);
        if (waiter_link == COROZ_NULL) COROZ_PANIC("could not push waiter fiber");
    }
}

static void coroz__notify_parent(coroz_api * const api, coroz__fiber * const fiber)
{
    if (fiber->parent != COROZ_NULL)
    {
        coroz__link_remove(api, &fiber->parent->children, fiber->link);

        if (fiber->parent->children == COROZ_NULL && fiber->parent->fiber_status == coroz__fiber_status_stopping)
        {
            coroz__link_push(api, fiber->parent, &api->root);
        }
    }
}

static void coroz__stop_fiber(coroz__fiber * const fiber)
{
    fiber->fiber_status = coroz__fiber_status_stopping;
    fiber->status = coroz_complete;

    // wait for children to complete
    if (fiber->children != COROZ_NULL)
    {
        if (mco_yield(fiber->coro) != MCO_SUCCESS) COROZ_PANIC("invalid fiber state");
    }

    coroz__link link;
    // notify waiters
    while (coroz__link_pop(fiber->api, &fiber->waiters, &link))
    {
        coroz__notify_waiter(fiber->api, &link, coroz_complete);
    }

    // notify parent
    coroz__notify_parent(fiber->api, fiber);

    if (mco_yield(fiber->coro) != MCO_SUCCESS) COROZ_PANIC("could not yield coroutine");
    COROZ_PANIC("failed to stop fiber");
}

static void coroz__cancel_fiber(coroz__fiber * const fiber)
{
    if (fiber->fiber_status != coroz__fiber_status_running)
    {
        coroz__link_push(fiber->api, fiber, &fiber->api->root);
    }

    // remove all waiter links
    coroz__link link;
    while (coroz__link_pop(fiber->api, &fiber->waiting, &link))
    {
        coroz__link_remove(fiber->api, &link.fiber->waiters, link.other);
    }

    // cancel children
    if (fiber->children != COROZ_NULL)
    {
        while (coroz__link_pop(fiber->api, &fiber->children, &link))
        {
            COROZ_ASSERT(mco_status(link.fiber->coro) == MCO_SUSPENDED);
            coroz__cancel_fiber(link.fiber);
        }
    }

    fiber->fiber_status = coroz__fiber_status_stopping;
    fiber->status = coroz_cancelled;

    // notify waiters
    while (coroz__link_pop(fiber->api, &fiber->waiters, &link))
    {
        coroz__notify_waiter(fiber->api, &link, coroz_cancelled);
    }
}

static void coroz__run_fiber(mco_coro * const coro)
{
    coroz__fiber * const fiber = (coroz__fiber *)mco_get_user_data(coro);
    fiber->run(fiber->id);
    coroz__stop_fiber(fiber);
}

static coroz_result coroz__spawn_internal(
    coroz_api * const api,
    coroz__fiber * const parent_fiber,
    const coroz_desc * const desc,
    coroz_fiber * const fiber
)
{
    coroz_result result = coroz_ok;
    coroz__fiber * _fiber = COROZ_NULL;
    coroz__link * link = COROZ_NULL;
    coroz__link * root_link = COROZ_NULL;
    mco_coro * coro = COROZ_NULL;
    *fiber = (coroz_u64)-1;
    _fiber = coroz__fibers_append(&api->fibers, fiber);

    if (_fiber == COROZ_NULL)
    {
        result = coroz_alloc;
        goto fail;
    }
    *_fiber = (coroz__fiber){
        .api = api,
        .run = desc->run,
        .on_complete = desc->on_complete,
        .userdata = desc->userdata,
        .id = *fiber,
        .fiber_status = coroz__fiber_status_running,
    };

    if (parent_fiber != COROZ_NULL)
    {
        link = coroz__link_push(
            api,
            _fiber,
            &parent_fiber->children
        );
        if (link == COROZ_NULL)
        {
            result = coroz_alloc;
            goto fail;
        }

        _fiber->parent = parent_fiber;
        _fiber->link = link;
    }

    mco_desc mdesc = mco_desc_init(coroz__run_fiber, 0);
    mdesc.user_data = _fiber;

    if (mco_create(&coro, &mdesc) != MCO_SUCCESS)
    {
        result = coroz_error;
        goto fail;
    }

    _fiber->coro = coro;

    root_link = coroz__link_push(
        api,
        _fiber,
        &api->root
    );

    if (root_link == COROZ_NULL)
    {
        result = coroz_alloc;
        goto fail;
    }

    return coroz_ok;

    fail:
    {
        if (coro != COROZ_NULL) mco_destroy(coro);
        if (link != COROZ_NULL) coroz__link_pop(api, &parent_fiber->children, COROZ_NULL);
        if (root_link != COROZ_NULL) coroz__link_pop(api, &api->root, COROZ_NULL);
        if (_fiber != COROZ_NULL) coroz__fibers_remove_index(&api->fibers, (coroz_u32)*fiber);

        return result;
    }
}

static void coroz__fiber_tick(coroz_api * const api, coroz__link * const link)
{
    if (link->fiber->fiber_status != coroz__fiber_status_stopping)
    {
        if (mco_resume(link->fiber->coro) != MCO_SUCCESS) COROZ_PANIC("could not resume coroutine");
    }

    if (link->fiber->fiber_status == coroz__fiber_status_stopping && link->fiber->children == COROZ_NULL)
    {
        if (mco_destroy(link->fiber->coro) != MCO_SUCCESS) COROZ_PANIC("could not destroy coroutine");
        link->fiber->fiber_status = coroz__fiber_status_stopped;

        if (link->fiber->on_complete != COROZ_NULL)
        {
            link->fiber->on_complete(
                link->fiber->id,
                link->fiber->userdata,
                link->fiber->status
            );
        }

        coroz__resource resource;
        while (coroz__resource_pop(api, &link->fiber->resources, &resource))
        {
            resource.release(
                link->fiber->id,
                link->fiber->userdata,
                resource.userdata1,
                resource.userdata2,
                link->fiber->status
            );
        }

        coroz__fibers_remove(&api->fibers, link->fiber->id);
    }
}

COROZ_EXPORT void coroz_tick(coroz_api * const api)
{
    coroz__link link;

    while (coroz__link_pop(api, &api->root, &link))
    {
        coroz__fiber_tick(api, &link);
    }
}

COROZ_EXPORT coroz_result coroz_run(
    coroz_api * const api,
    const coroz_desc * const desc,
    coroz_fiber * const fiber
)
{
    mco_coro * const parent_coro = mco_running();
    coroz__fiber * const parent_fiber = (coroz__fiber *)mco_get_user_data(parent_coro);

    return coroz__spawn_internal(
        api,
        parent_fiber,
        desc,
        fiber
    );
}

COROZ_EXPORT coroz_result coroz_run_daemon(
    coroz_api * const api,
    const coroz_desc * const desc,
    coroz_fiber * const fiber
)
{
    return coroz__spawn_internal(
        api,
        COROZ_NULL,
        desc,
        fiber
    );
}

COROZ_EXPORT coroz_u64 coroz_get_fiber_userdata(coroz_api * const api, const coroz_fiber fiber)
{
    coroz__fiber * const _fiber = coroz__fibers_get(&api->fibers, fiber);
    if (_fiber == COROZ_NULL) return 0;

    return _fiber->userdata;
}

COROZ_EXPORT coroz_result coroz_spawn(
    const coroz_desc * const desc,
    coroz_fiber * const fiber
)
{
    mco_coro * const coro = mco_running();
    if (coro == COROZ_NULL) COROZ_PANIC("not running fiber");

    coroz__fiber * const self = (coroz__fiber *)mco_get_user_data(coro);
    if (self == COROZ_NULL) COROZ_PANIC("invalid fiber");

    return coroz_run(self->api, desc, fiber);
}

COROZ_EXPORT coroz_result coroz_spawn_daemon(
    const coroz_desc * const desc,
    coroz_fiber * const fiber
)
{
    mco_coro * const coro = mco_running();
    if (coro == COROZ_NULL) COROZ_PANIC("not running fiber");

    coroz__fiber * const self = (coroz__fiber *)mco_get_user_data(coro);
    if (self == COROZ_NULL) COROZ_PANIC("invalid fiber");

    return coroz_run_daemon(self->api, desc, fiber);
}

COROZ_EXPORT coroz_bool coroz_resume_fiber(coroz_api * const api, const coroz_fiber fiber)
{
    coroz__fiber * const _fiber = coroz__fibers_get(&api->fibers, fiber);
    if (_fiber == COROZ_NULL) return coroz_false;

    switch (_fiber->fiber_status)
    {
        case coroz__fiber_status_running: return coroz_true;
        case coroz__fiber_status_waiting:
        {
            _fiber->fiber_status = coroz__fiber_status_running;
            coroz__link_push(api, _fiber, &api->root);
            return coroz_true;
        } break;
        case coroz__fiber_status_stopping: return coroz_false;
        case coroz__fiber_status_stopped: return coroz_false;
        default: COROZ_PANIC("invalid fiber state");
    }
}

COROZ_EXPORT coroz_result coroz_cancel_fiber(coroz_api * const api, const coroz_fiber fiber)
{
    coroz__fiber * const _fiber = coroz__fibers_get(&api->fibers, fiber);
    if (_fiber == COROZ_NULL) return coroz_ok;

    COROZ_ASSERT(_fiber->fiber_status != coroz__fiber_status_stopped);
    if (_fiber->fiber_status == coroz__fiber_status_stopping) return coroz_ok;

    coroz__cancel_fiber(_fiber);
    coroz__notify_parent(api, _fiber);

    return coroz_ok;
}

COROZ_EXPORT void coroz_yield()
{
    mco_coro * const coro = mco_running();
    if (coro == COROZ_NULL) COROZ_PANIC("not running fiber");

    coroz__fiber * const self = (coroz__fiber *)mco_get_user_data(coro);
    if (self == COROZ_NULL) COROZ_PANIC("invalid fiber");

    self->fiber_status = coroz__fiber_status_waiting;
    if (mco_yield(coro) != MCO_SUCCESS) COROZ_PANIC("failed to yield fiber");
}

COROZ_EXPORT void coroz_join(
    const coroz_fiber join_fiber,
    coroz_status * const status
)
{
    coroz_join_n(1, &join_fiber, status);
}

COROZ_EXPORT void coroz_join_n(
    const coroz_size n,
    const coroz_fiber * const join_fibers,
    coroz_status * const statuses
)
{
    mco_coro * const coro = mco_running();
    if (coro == COROZ_NULL) COROZ_PANIC("not running fiber");

    coroz__fiber * const self = (coroz__fiber *)mco_get_user_data(coro);
    if (self == COROZ_NULL) COROZ_PANIC("invalid fiber");

    coroz_api * const api = self->api;

    for (coroz_size i = 0; i < n; i++)
    {
        const coroz_fiber join_fiber = join_fibers[i];
        coroz__fiber * const _join_fiber = (coroz__fiber *)coroz__fibers_get(&api->fibers, join_fiber);
        if (_join_fiber == COROZ_NULL) continue;

        coroz__link * const link = coroz__link_push(api, self, &_join_fiber->waiters);
        if (link == COROZ_NULL) COROZ_PANIC("too many links");

        coroz__link * const other_link = coroz__link_push(api, _join_fiber, &self->waiting);
        if (other_link == COROZ_NULL) COROZ_PANIC("too many links");

        other_link->other = link;
        link->other = other_link;

        link->status = statuses + i;
    }

    self->fiber_status = coroz__fiber_status_waiting;
    if (mco_yield(self->coro) != MCO_SUCCESS) COROZ_PANIC("invalid fiber state");
    self->fiber_status = coroz__fiber_status_running;
}

COROZ_EXPORT coroz_result coroz_attach(const coroz_resource * const resource)
{
    mco_coro * const coro = mco_running();
    if (coro == COROZ_NULL) COROZ_PANIC("not a running fiber");

    coroz__fiber * const self = (coroz__fiber *)mco_get_user_data(coro);
    COROZ_ASSERT(self != COROZ_NULL);

    coroz__resource * const _resource = coroz__resource_push(self->api, resource, &self->resources);
    if (_resource == COROZ_NULL) return coroz_alloc;

    return coroz_ok;
}

COROZ_EXPORT coroz_fiber coroz_self()
{
    mco_coro * const coro = mco_running();
    if (coro == COROZ_NULL) COROZ_PANIC("not a running fiber");

    coroz__fiber * const self = (coroz__fiber *)mco_get_user_data(coro);
    return self->id;
}

COROZ_EXPORT coroz_u64 coroz_get_userdata()
{
    mco_coro * const coro = mco_running();
    if (coro == COROZ_NULL) return 0;

    coroz__fiber * const self = (coroz__fiber *)mco_get_user_data(coro);
    return self->userdata;
}

COROZ_EXPORT void coroz_stop()
{
    mco_coro * const coro = mco_running();
    if (coro == COROZ_NULL) COROZ_PANIC("not running fiber");

    coroz__fiber * const self = (coroz__fiber *)mco_get_user_data(coro);
    coroz__stop_fiber(self);
}

COROZ_EXPORT void coroz_cancel()
{
    mco_coro * const coro = mco_running();
    if (coro == COROZ_NULL) COROZ_PANIC("not running fiber");

    coroz__fiber * const self = (coroz__fiber *)mco_get_user_data(coro);
    coroz__cancel_fiber(self);
    coroz__notify_parent(self->api, self);

    if (mco_yield(self->coro) != MCO_SUCCESS) COROZ_PANIC("could not yield coroutine");
    COROZ_PANIC("failed to stop fiber");
}

#endif // COROZ_IMPLEMENTATION
#endif // COROZ_IMPLEMENTED

#ifndef COROZ_LICENSE
#define COROZ_LICENSE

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

#endif // COROZ_LICENSE
