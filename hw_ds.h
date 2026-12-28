// Copyright (C) 2026 Hollin Wilkins
// SPDX-License-Identifier: Zlib

#ifndef HWDS_H
#define HWDS_H

/*

hw_ds.h v1.0.0 - useful data structures
by Hollin Wilkins

SECURITY
    This library provides NO SECURITY GUARANTEES whatsoever.

WHAT DOES THIS LIBRARY DO?
    There are very common data structures that are required to write programs,
    such as array lists and hash maps. C does not provide these in the standard
    library, and so programmers are required to provide their own implementations.
    There are also some data structures that are reusable and useful in certain
    circumstances, for example the chunk list, for when you need a list that
    does not ever move memory.

    This library provides common data structures that are useful to a wide array
    of programming tasks. In addition, there are some data structures that are
    helpful for programming using a single buffer allocation.

    For each data type you want to create, you include this header twice: once
    for the declarations, and once for the actual implementation. Before
    including the header, you configure the data type using macro definitions.

FEATURE OVERVIEW
    - no malloc - users of this library pass buffers into library functions
        to manage memory
    - hash map - a hash map
    - list - an array list of items
    - chunk list - an list of chunks of items, the chunk capacity grows
        exponentially

COMPILING & LINKING
    This library requires C99, though it may be refactored to support C89 in the future.

    In one C/C++ file that includes this file, do this:
        #define HWDS_IMPLEMENTATION
    before the include, that will create the implementation in that file.

    If you also do this:
        #define HWDS_STATIC
    then all of the functions will be declared as static.

EXAMPLES
    Hash map
        uint32_t string_hash(const char * const key);
        hwds_bool string_equal(const char * const a, const char * const b);

        // create a hash map of string -> string
        // include this in your declarations
        #define HWDS_HM_DECLARATION
        #define HWDS_NAME string_map
        #define HWDS_KEY const char *
        #define HWDS_VALUE char *
        #define HWDS_HASH string_hash
        #define HWDS_EQUAL string_equal
        #include "hw_ds.h"

        // include again for the implementation
        #define HWDS_HM_IMPLEMENTATION
        #define HWDS_NAME string_map
        #define HWDS_KEY const char *
        #define HWDS_VALUE char *
        #define HWDS_HASH string_hash
        #define HWDS_EQUAL string_equal
        #include "hw_ds.h"

        hwds_size capacity = 1024;
        hwds_size required_size;
        string_map map;

        // first init to determine required buffer size
        hwds_result result = string_map_init(
            HWDS_NULL,
            capacity * 2,
            capacity,
            0,
            HWDS_NULL,
            &required_size
        );
        HWDS_ASSERT(result == hwds_alloc);

        // allocate buffer and run init again
        // with the same parameters
        void * const buffer = malloc(required_size);
        result = string_map_init(
            &map,
            capacity * 2,
            capacity,
            required_size,
            buffer,
            &required_size
        );
        HWDS_ASSERT(result == hwds_ok);

        // get or put (gop) a key into the hash map
        string_map_gop_result gop;
        result = string_map_get_or_put(&map, "key1", &gop);
        HWDS_ASSERT(result == hwds_ok);
        HWDS_ASSERT(gop.found_existing == hwds_false);
        *gop.value = "value1";

        // run again, and it will already have the value
        result = string_map_get_or_put(&map, "key1", &gop);
        HWDS_ASSERT(gop.found_existing == hwds_true);
    List
        // create an array list of chars
        // include this in your declarations
        #define HWDS_LIST_DECLARATION
        #define HWDS_NAME char_list
        #define HWDS_ITEM char
        #include "hw_ds.h" // HWDS_* definitions are cleared automatically

        // include again for the implementation
        #define HWDS_LIST_IMPLEMENTATION
        #define HWDS_NAME char_list
        #define HWDS_ITEM char
        #include "hw_ds.h" // HWDS_* definitions are cleared automatically

        hwds_size capacity = 1024;
        char_list list;
        hwds_size required_size;

        // run init to determine required buffer size
        hwds_result result = char_list_init(
            HWDS_NULL,
            capacity,
            0,
            HWDS_NULL,
            &required_size
        );
        HWDS_ASSERT(result == hwds_alloc);

        // allocate buffer and run init again
        // with the same parameters
        void * buffer = malloc(required_size);
        result = char_list_init(
            &list,
            capacity,
            required_size,
            buffer,
            &required_size
        );
        HWDS_ASSERT(result == hwds_ok);

        // append a single value
        char * const add = char_list_append(&list);
        HWDS_ASSERT(add != HWDS_NULL);
        *add = 42;

        // append 10 values
        char * const addmany = char_list_append_many(&list, 10);
        for (char i = 0; i < 10; i++) addmany[i] = i + 100;

        // move list to a new buffer
        capacity *= 2;
        result = char_list_init(
            HWDS_NULL,
            capacity,
            0,
            HWDS_NULL,
            &required_size
        );
        HWDS_ASSERT(result == hwds_alloc);
        buffer = malloc(required_size);
        hwds_bool success = char_list_update_buffer(&list, required_size, buffer);
        HWDS_ASSERT(success);

    Chunk list
        // create a chunk list of chars
        // include this in your declarations
        #define HWDS_SEGMENT_LIST_DECLARATION
        #define HWDS_NAME char_list
        #define HWDS_ITEM char
        // customize number of chunks to skip before allocating chunks
        #define HWDS_SKIP_SEGMENTS 10
        // customize number of chunks
        #define HWDS_SEGMENTS 10
        #include "hw_ds.h" // HWDS_* definitions are cleared automatically

        // include again for the implementation
        #define HWDS_SEGMENT_LIST_IMPLEMENTATION
        #define HWDS_NAME char_list
        #define HWDS_ITEM char
        // make sure these match declaration
        #define HWDS_SKIP_SEGMENTS 10
        #define HWDS_SEGMENTS 10
        #include "hw_ds.h" // HWDS_* definitions are cleared automatically

        hwds_size capacity = 1024;
        char_list list;
        hwds_size required_size;
        hwds_bool success;

        char_list_init(&list);

        // ensure list has a certain capacity
        // determine additional buffer size required for capacity
        if (!char_list_ensure_capacity(&list, capacity, &required_size))
        {
            void * const add_buffer = malloc(required_size);
            hwds_u8 added_count = char_list_add_buffer(&list, required_size, add_buffer);
            HWDS_ASSERT(added_count > 0);
            success = char_list_ensure_capacity(&list, capacity, &required_size);
            HWDS_ASSERT(success == hwds_true);
        }

        // append a single value
        char * const add = char_list_append(&list);
        HWDS_ASSERT(add != HWDS_NULL);
        *add = 42;

        // append 10 values
        // need to use an iterator, because the values
        // may span across multiple chunks
        char_list_iter addmany;
        char * item;
        success = char_list_append_many(&list, 10, &addmany);
        HWDS_ASSERT(success == hwds_true);

        int i = 0;
        while (char_list_iter_next(&addmany, &item))
        {
            *item = i + 100;
            i++;
        }

*/

#ifndef HWDS_NO_CRT
#   include <stddef.h>
#   include <stdint.h>
#   include <stdbool.h>
#   include <string.h>
#   include <assert.h>
#endif

#ifndef HWDS_NO_CRT
#   ifndef hwds_size
#       define hwds_size size_t
#   endif
#   ifndef hwds_ptr
#       define hwds_ptr uintptr_t
#   endif
#   ifndef hwds_u8
#       define hwds_u8 uint8_t
#   endif
#   ifndef hwds_u32
#       define hwds_u32 uint32_t
#   endif
#   ifndef hwds_u64
#       define hwds_u64 uint64_t
#   endif
#   ifndef hwds_bool
#       define hwds_bool bool
#   endif
#   ifndef hwds_true
#       define hwds_true true
#   endif
#   ifndef hwds_false
#       define hwds_false false
#   endif
#   ifndef HWDS_NULL
#       define HWDS_NULL NULL
#   endif
#else
#ifndef hwds_size
#   if defined(__SIZE_TYPE__)
#       define hwds_size __SIZE_TYPE__
#   elif defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || \
    defined(__LP64__) || defined(_LP64) || (defined(__WORDSIZE) && __WORDSIZE == 64)
#       define hwds_size unsigned long long
#   elif defined(__i386__) || defined(_M_IX86) || defined(__arm__) || \
    defined(__ILP32__) || (defined(__WORDSIZE) && __WORDSIZE == 32)
#       define hwds_size unsigned int
#   else
#       define hwds_size unsigned long
#   endif
#endif
#   ifndef hwds_ptr
#       if defined(__UINTPTR_TYPE__)
#           define hwds_ptr __UINTPTR_TYPE__
#       elif defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || \
        defined(__LP64__) || defined(_LP64) || defined(_WIND64)
#           define hwds_ptr unsigned long long
#       elif defined(__i386__) || defined(_M_IX86) || defined(__arm__) || \
        defined(__ILP32__) || defined(_WIN32)
#           define hwds_ptr unsigned int
#       else
#           define hwds_ptr unsigned long
#       endif
#   endif
#   ifndef hwds_u8
#      define hwds_u8 unsigned char
#   endif
#   ifndef hwds_u32
#      define hwds_u32 unsigned
#   endif
#   ifndef hwds_u64
#      define hwds_u64 unsigned long long
#   endif
#   ifndef hwds_bool
#       define hwds_bool int
#   endif
#   ifndef hwds_true
#       define hwds_true 1
#   endif
#   ifndef hwds_false
#       define hwds_false 0
#   endif
#   ifndef HWDS_NULL
#      define HWDS_NULL 0
#   endif
#endif

#ifndef HWDS_EXPORT
#   ifdef HWDS_STATIC
#       define HWDS_EXPORT static
#   else
#       ifdef __cplusplus
#           define HWDS_EXPORT extern "C"
#       else
#           define HWDS_EXPORT extern
#       endif
#   endif
#endif

#ifdef _MSC_VER
#   define HWDS_INLINE static __forceinline
#   define HWDS_NOINLINE static __declspec(noinline)
#   define HWDS_ALIGNOF __alignof
#else
#   ifdef __has_attribute
#       if __has_attribute(always_inline)
#           define HWDS_INLINE static inline __attribute__((always_inline))
#       endif
#       if __has_attribute(noinline)
#           define HWDS_NOINLINE static __attribute__((noinline))
#       endif
#   endif
#   define HWDS_ALIGNOF __alignof__
#endif

#ifndef HWDS_INLINE
#   define HWDS_INLINE static inline
#endif

#ifndef HWDS_MAX
#   define HWDS_MAX(a, b) ((a) > (b) ? (a) : (b))
#endif

#ifndef HWDS_MIN
#   define HWDS_MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

#ifndef HWDS_NO_CRT
#   ifndef HWDS_MEMSET
#       define HWDS_MEMSET(ptr, value, size) memset(ptr, value, size)
#   endif
#   ifndef HWDS_MEMCPY
#       define HWDS_MEMCPY(dst, src, size) memcpy(dst, src, size)
#   endif
#   ifndef HWDS_ASSERT
#       if defined(HWDS_NO_ASSERT) || defined(NDEBUG)
#           define HWDS_ASSERT(condition) ((void)(condition))
#       else
#           define HWDS_ASSERT(condition) assert(condition)
#       endif
#   endif
#   ifndef HWDS_ABORT
#       define HWDS_ABORT() abort()
#   endif
#else
#   ifndef HWDS_MEMSET
#       define HWDS_MEMSET(ptr, value, size) do { \
    for (hwds_size hwds__memset_i = 0; hwds__memset_i < size; hwds__memset_i++) \
        { ((int *)ptr)[hwds__memset_i] = value; } \
} while (0)
#   endif
#   ifndef HWDS_MEMCPY
#       define HWDS_MEMCPY(dst, src, size) do { \
    for (hwds_size hwds__memcpy_i = 0; hwds__memcpy_i < (size); hwds__memcpy_i++) \
        { ((hwds_u8 *)(dst))[hwds__memcpy_i] = ((const hwds_u8 *)(src))[hwds__memcpy_i]; } \
} while (0)
#   endif
#   ifndef HWDS_ASSERT
#       define HWDS_ASSERT(condition) ((void)condition)
#   endif
#endif

#ifndef HWDS_ENSURE
#   define HWDS_ENSURE(condition) if (!(condition)) { \
    HWDS_ABORT(); \
}
#endif

#ifndef HWDS_ALIGN_FORWARD
#   define HWDS_ALIGN_FORWARD(address, alignment) ((address + (alignment - 1)) & ~(alignment - 1))
#endif

#if defined(MEMS_H) && !defined(HWDS_MEMS_DISABLED)
#   define HWDS_MEMS_ENABLED
#endif

#ifdef HWDS_MEMS_ENABLED

#include "hw_mems.h"

#endif // HWDS_MEMS_ENABLED

#if defined(__GNUC__) || defined(__clang__)
#define HWDS_UNUSED __attribute__((unused))
#else
#define HWDS_UNUSED
#endif

#define HWDS_CONCAT_RAW(a, b) a##_##b
#define HWDS_CONCAT(a, b) HWDS_CONCAT_RAW(a, b)
#define HWDS_NAME_(b) HWDS_CONCAT(HWDS_NAME, b)

#define HWDS_HEAP_PARENT(i) ((i - 1) / 2)
#define HWDS_HEAP_LEFT(i) (2 * i + 1)
#define HWDS_HEAP_RIGHT(i) (2 * i + 2)

typedef hwds_u32 hwds_result;
typedef enum hwds_result_enum
{
    hwds_ok = 0x0000000,
    hwds_error = 0x0000001,
    hwds_alloc = 0x0000002,
} hwds_result_enum;

HWDS_EXPORT hwds_u32 hwds_jenkins32(const void * key, hwds_size length);
HWDS_EXPORT void hwds_jenkins32_update(hwds_u32 * hash, const void * key, hwds_size length);

typedef hwds_u32 hwds__hm_slot_state;

#endif // HWDS_H

#ifdef HWDS_IMPLEMENTATION
#ifndef HWDS_IMPLEMENTED
#define HWDS_IMPLEMENTED

static hwds__hm_slot_state hwds__hm_get_state(const hwds_u32 * sets, hwds_u32 index);
static void hwds__hm_set_state(hwds_u32 * sets, hwds_u32 index, hwds__hm_slot_state state);

static hwds_size hwds__hm_get_keys_offset(const hwds_size capacity, const hwds_size key_alignment);
static hwds_size hwds__hm_get_values_offset(
    const hwds_size capacity,
    const hwds_size key_alignment,
    const hwds_size key_size,
    const hwds_size value_alignment
);
static hwds_size hwds__hm_get_required_size(
    const hwds_size capacity,
    const hwds_size key_alignment,
    const hwds_size key_size,
    const hwds_size value_alignment,
    const hwds_size value_size
);

#if defined(_MSC_VER) && !defined(__clang__)
#   include <intrin.h>
#endif

static hwds_u8 hwds__top_bit(const unsigned long long n) {
#if defined(__GNUC__) || defined(__clang__)
    return (hwds_u8)(63 - __builtin_clzll(n));
#elif defined(_MSC_VER) && (defined(_M_X64) || defined(_M_ARM64))
    unsigned long i;
    _BitScanReverse64(&i, n);
    return (hwds_u8)i;
#else
    hwds_u8 b = 0;
    unsigned long long v = n;
    while (v >>= 1) b++;
    return b;
#endif
}

static hwds_size hwds__round_pow2(hwds_size a) {
    if (a <= 1) return 1;
    a--;
    a |= a >> 1; a |= a >> 2; a |= a >> 4;
    a |= a >> 8; a |= a >> 16;
    // (64-bit sizes only: shifting a 32-bit one, wasm32's, by 32 is undefined)
#if (defined(__SIZEOF_SIZE_T__) && __SIZEOF_SIZE_T__ > 4) || defined(_WIN64)
    a |= a >> 32;
#endif
    return a + 1;
}

typedef enum hwds__hm_slot_state_enum
{
    hwds__hm_slot_state_empty = 0x00000000,
    hwds__hm_slot_state_occupied = 0x00000001,
    hwds__hm_slot_state_tombstone = 0x00000002,
} hwds__hm_slot_state_enum;

HWDS_EXPORT hwds_u32 hwds_jenkins32(const void * const key, const hwds_size length) {
    hwds_u32 hash = 0;
    hwds_jenkins32_update(&hash, key, length);
    return hash;
}

HWDS_EXPORT void hwds_jenkins32_update(hwds_u32 * const hash, const void * const key, const hwds_size length)
{
    const hwds_u8 * const bytes = (hwds_u8 *)key;
    hwds_size i = 0;
    while (i != length) {
        *hash += bytes[i++];
        *hash += *hash << 10;
        *hash ^= *hash >> 6;
    }

    *hash += *hash << 3;
    *hash ^= *hash >> 11;
    *hash += *hash << 15;
}

static hwds__hm_slot_state hwds__hm_get_state(const hwds_u32 * const sets, const hwds_u32 index)
{
    return (hwds__hm_slot_state)((sets[index >> 4] >> ((index & 15) << 1)) & 0x3u);
}

static void hwds__hm_set_state(hwds_u32 * const sets, const hwds_u32 index, const hwds__hm_slot_state state)
{
    const hwds_u32 shift = (index & 15) << 1;
    sets[index >> 4] = (sets[index >> 4] & ~(0x3u << shift)) | ((hwds_u32)state << shift);
}

static hwds_size hwds__hm_get_keys_offset(const hwds_size capacity, const hwds_size key_alignment)
{
    return HWDS_ALIGN_FORWARD((((capacity - 1) >> 4) + 1) * sizeof(hwds_u32), key_alignment);
}

static hwds_size hwds__hm_get_values_offset(
    const hwds_size capacity,
    const hwds_size key_alignment,
    const hwds_size key_size,
    const hwds_size value_alignment
)
{
    return HWDS_ALIGN_FORWARD(hwds__hm_get_keys_offset(capacity, key_alignment) + (capacity * key_size), value_alignment);
}

static hwds_size hwds__hm_get_required_size(
    const hwds_size capacity,
    const hwds_size key_alignment,
    const hwds_size key_size,
    const hwds_size value_alignment,
    const hwds_size value_size)
{
    return HWDS_ALIGN_FORWARD(hwds__hm_get_keys_offset(capacity, key_alignment) +
        (capacity * key_size), value_alignment) +
        (capacity * value_size);
}

#endif // HWDS_IMPLEMENTED
#endif // HWDS_IMPLEMENTATION

#ifdef HWDS_HM_DECLARATION

typedef struct HWDS_NAME
{
    hwds_u32 capacity;
    hwds_u32 allowed;
    hwds_u32 len;
    void * buffer;
} HWDS_NAME;

typedef struct HWDS_NAME_(entry)
{
    HWDS_KEY key;
    HWDS_VALUE value;
} HWDS_NAME_(entry);

typedef struct HWDS_NAME_(entry_ptr)
{
    HWDS_KEY * key;
    HWDS_VALUE * value;
} HWDS_NAME_(entry_ptr);

typedef struct HWDS_NAME_(gop_result)
{
    HWDS_KEY * key;
    HWDS_VALUE * value;
    hwds_bool found_existing;
} HWDS_NAME_(gop_result);

typedef struct HWDS_NAME_(iter)
{
    const HWDS_NAME * map;
    hwds_u32 index;
} HWDS_NAME_(iter);

HWDS_EXPORT hwds_result HWDS_NAME_(init)(
    HWDS_NAME * const hm,
    hwds_size capacity,
    hwds_size allowed,
    hwds_size buffer_len,
    void * buffer,
    hwds_size * required_size
);

HWDS_EXPORT hwds_result HWDS_NAME_(put)(
    HWDS_NAME * hm,
    HWDS_KEY key,
    HWDS_VALUE value,
    HWDS_NAME_(entry) ** old_entry
);

HWDS_EXPORT hwds_result HWDS_NAME_(get_or_put)(
    HWDS_NAME * hm,
    HWDS_KEY key,
    HWDS_NAME_(gop_result) * gop
);

HWDS_EXPORT HWDS_VALUE * HWDS_NAME_(get)(
    const HWDS_NAME * hm,
    HWDS_KEY key
);

HWDS_EXPORT void HWDS_NAME_(remove)(
    HWDS_NAME * hm,
    HWDS_KEY key,
    HWDS_NAME_(entry) ** old_entry
);

HWDS_EXPORT void HWDS_NAME_(reset)(HWDS_NAME * hm);

HWDS_EXPORT hwds_bool HWDS_NAME_(has_key)(
    HWDS_NAME * hm,
    HWDS_KEY key
);

HWDS_EXPORT void HWDS_NAME_(iter_init)(
    HWDS_NAME_(iter) * iter,
    const HWDS_NAME * map
);

HWDS_EXPORT hwds_bool HWDS_NAME_(iter_next)(
    HWDS_NAME_(iter) * iter,
    HWDS_NAME_(entry_ptr) * entry
);

#ifdef HWDS_MEMS_ENABLED

HWDS_EXPORT hwds_bool HWDS_NAME_(init_alloc)(
    HWDS_NAME * const hm,
    const mems_allocator * allocator,
    hwds_size capacity,
    hwds_size allowed
);

#endif // HWDS_MEMS_ENABLED

#endif // HWDS_HM_DECLARATION


#ifdef HWDS_HM_IMPLEMENTATION

static hwds_u32 * HWDS_NAME_(get_states)(const HWDS_NAME * const hm)
{
    return (hwds_u32 *)(hm->buffer);
}

static HWDS_KEY * HWDS_NAME_(get_keys)(const HWDS_NAME * const hm)
{
    return (HWDS_KEY *)((hwds_u8 *)hm->buffer + hwds__hm_get_keys_offset(hm->capacity, HWDS_ALIGNOF(HWDS_KEY)));
}

static HWDS_VALUE * HWDS_NAME_(get_values)(const HWDS_NAME * const hm)
{
    return (HWDS_VALUE *)((hwds_u8 *)hm->buffer + hwds__hm_get_values_offset(hm->capacity, HWDS_ALIGNOF(HWDS_KEY), sizeof(HWDS_KEY), HWDS_ALIGNOF(HWDS_VALUE)));
}

HWDS_EXPORT hwds_result HWDS_NAME_(init)(
    HWDS_NAME * const hm,
    hwds_size capacity,
    const hwds_size allowed,
    const hwds_size buffer_len,
    void * const buffer,
    hwds_size * const required_size
)
{
    HWDS_ASSERT(capacity > 0);
    capacity = hwds__round_pow2(capacity);

    *required_size = hwds__hm_get_required_size(
        capacity,
        HWDS_ALIGNOF(HWDS_KEY),
        sizeof(HWDS_KEY),
        HWDS_ALIGNOF(HWDS_VALUE),
        sizeof(HWDS_VALUE)
    );
    if (buffer_len < *required_size) return hwds_alloc;

    hm->capacity = capacity;
    hm->allowed = allowed;
    hm->len = 0;
    hm->buffer = buffer;

    memset(HWDS_NAME_(get_states)(hm), 0, (((capacity - 1) >> 4) + 1) * sizeof(hwds_u32));

    return hwds_ok;
}

HWDS_EXPORT hwds_result HWDS_NAME_(put)(
    HWDS_NAME * const hm,
    const HWDS_KEY key,
    const HWDS_VALUE value,
    HWDS_NAME_(entry) ** const old_entry
)
{
    if (hm->len >= hm->allowed) return hwds_alloc;

    hwds_u32 hash = HWDS_HASH(key);
    hwds_u32 start_slot = hash & (hm->capacity - 1);
    hwds_u32 end_slot = start_slot + hm->capacity;
    hwds_u32 * states = HWDS_NAME_(get_states)(hm);
    HWDS_KEY * keys = HWDS_NAME_(get_keys)(hm);
    HWDS_VALUE * values = HWDS_NAME_(get_values)(hm);
    hwds_u32 tombstone = ((hwds_u32)0 - 1);

    for (hwds_u32 i = start_slot; i < end_slot; i++)
    {
        hwds_u32 slot = i & (hm->capacity - 1);

        switch (hwds__hm_get_state(states, slot))
        {
            case hwds__hm_slot_state_tombstone:
            {
                if (tombstone == ((hwds_u32)0 - 1)) tombstone = slot;
            } continue;
            case hwds__hm_slot_state_empty:
            {
                if (tombstone != ((hwds_u32)0 - 1)) slot = tombstone;

                hm->len++;
                hwds__hm_set_state(states, slot, hwds__hm_slot_state_occupied);
                if (old_entry != HWDS_NULL) *old_entry = HWDS_NULL;
                keys[slot] = key;
                values[slot] = value;
                return hwds_ok;
            } break;
            case hwds__hm_slot_state_occupied:
            {
                if (HWDS_EQUAL(key, keys[slot]))
                {
                    if (old_entry != HWDS_NULL)
                    {
                        (*old_entry)->key = keys[slot];
                        (*old_entry)->value = values[slot];
                    }
                    keys[slot] = key;
                    values[slot] = value;
                    return hwds_ok;
                }
            } break;
        }
    }

    if (tombstone != ((hwds_u32)0 - 1))
    {
        hm->len++;
        hwds__hm_set_state(states, tombstone, hwds__hm_slot_state_occupied);
        *old_entry = HWDS_NULL;
        keys[tombstone] = key;
        values[tombstone] = value;
        return hwds_ok;
    }

    return hwds_alloc;
}

HWDS_EXPORT hwds_result HWDS_NAME_(get_or_put)(
    HWDS_NAME * const hm,
    const HWDS_KEY key,
    HWDS_NAME_(gop_result) * gop
)
{
    hwds_u32 hash = HWDS_HASH(key);
    hwds_u32 start_slot = hash & (hm->capacity - 1);
    hwds_u32 end_slot = start_slot + hm->capacity;
    hwds_u32 * states = HWDS_NAME_(get_states)(hm);
    HWDS_KEY * keys = HWDS_NAME_(get_keys)(hm);
    hwds_u32 tombstone = ((hwds_u32)0 - 1);

    for (hwds_u32 i = start_slot; i < end_slot; i++)
    {
        hwds_u32 slot = i & (hm->capacity - 1);

        switch (hwds__hm_get_state(states, slot))
        {
            case hwds__hm_slot_state_tombstone:
            {
                if (tombstone == ((hwds_u32)0 - 1)) tombstone = slot;
            } continue;
            case hwds__hm_slot_state_empty:
            {
                if (tombstone != ((hwds_u32)0 - 1)) slot = tombstone;
                HWDS_VALUE * values = HWDS_NAME_(get_values)(hm);
                hwds__hm_set_state(states, slot, hwds__hm_slot_state_occupied);
                hm->len++;
                keys[slot] = key;
                gop->key = &(keys[slot]);
                gop->value = &(values[slot]);
                gop->found_existing = hwds_false;
                return hwds_ok;
            } break;
            case hwds__hm_slot_state_occupied:
            {
                if (HWDS_EQUAL(key, keys[slot]))
                {
                    HWDS_VALUE * values = HWDS_NAME_(get_values)(hm);
                    gop->key = &(keys[slot]);
                    gop->value = &(values[slot]);
                    gop->found_existing = hwds_true;
                    return hwds_ok;
                }
            } break;
        }
    }

    if (tombstone != ((hwds_u32)0 - 1))
    {
        HWDS_VALUE * values = HWDS_NAME_(get_values)(hm);
        hwds__hm_set_state(states, tombstone, hwds__hm_slot_state_occupied);
        hm->len++;
        keys[tombstone] = key;
        gop->key = &(keys[tombstone]);
        gop->value = &(values[tombstone]);
        gop->found_existing = hwds_false;
        return hwds_ok;
    }

    return hwds_alloc;
}

HWDS_EXPORT HWDS_VALUE * HWDS_NAME_(get)(
    const HWDS_NAME * const hm,
    const HWDS_KEY key
)
{
    hwds_u32 hash = HWDS_HASH(key);
    hwds_u32 start_slot = hash & (hm->capacity - 1);
    hwds_u32 end_slot = start_slot + hm->capacity;
    hwds_u32 * states = HWDS_NAME_(get_states)(hm);
    const HWDS_KEY * const keys = HWDS_NAME_(get_keys)(hm);

    for (hwds_u32 i = start_slot; i < end_slot; i++)
    {
        const hwds_u32 slot = i & (hm->capacity - 1);

        switch (hwds__hm_get_state(states, slot))
        {
            case hwds__hm_slot_state_empty:
            {
                return HWDS_NULL;
            } break;
            case hwds__hm_slot_state_tombstone: continue;
            case hwds__hm_slot_state_occupied:
            {
                if (HWDS_EQUAL(key, keys[slot]))
                {
                    HWDS_VALUE * const values = HWDS_NAME_(get_values)(hm);
                    return &(values[slot]);
                }
            } break;
        }
    }

    return HWDS_NULL;
}

HWDS_EXPORT void HWDS_NAME_(remove)(
    HWDS_NAME * const hm,
    const HWDS_KEY key,
    HWDS_NAME_(entry) ** const old_entry
)
{
    hwds_u32 hash = HWDS_HASH(key);
    hwds_u32 start_slot = hash & (hm->capacity - 1);
    hwds_u32 end_slot = start_slot + hm->capacity;
    hwds_u32 * states = HWDS_NAME_(get_states)(hm);
    const HWDS_KEY * const keys = HWDS_NAME_(get_keys)(hm);

    for (hwds_u32 i = start_slot; i < end_slot; i++)
    {
        const hwds_u32 slot = i & (hm->capacity - 1);

        switch (hwds__hm_get_state(states, slot))
        {
            case hwds__hm_slot_state_empty:
            {
                if (old_entry != HWDS_NULL)
                {
                    *old_entry = HWDS_NULL;
                }

                return;
            } break;
            case hwds__hm_slot_state_tombstone: continue;
            case hwds__hm_slot_state_occupied:
            {
                if (HWDS_EQUAL(key, keys[slot]))
                {
                    hm->len -= 1;
                    const HWDS_VALUE * const values = HWDS_NAME_(get_values)(hm);
                    if (old_entry != HWDS_NULL)
                    {
                        (*old_entry)->key = keys[slot];
                        (*old_entry)->value = values[slot];
                    }
                    hwds__hm_set_state(states, slot, hwds__hm_slot_state_tombstone);
                    return;
                }
            } break;
        }
    }
}

HWDS_EXPORT void HWDS_NAME_(reset)(HWDS_NAME * const hm)
{
    const hwds_size buffer_len = hwds__hm_get_required_size(
        hm->capacity,
        HWDS_ALIGNOF(HWDS_KEY),
        sizeof(HWDS_KEY),
        HWDS_ALIGNOF(HWDS_VALUE),
        sizeof(HWDS_VALUE)
    );

    HWDS_MEMSET(hm->buffer, 0, buffer_len);
    hm->len = 0;
}

HWDS_EXPORT hwds_bool HWDS_NAME_(has_key)(
    HWDS_NAME * const hm,
    const HWDS_KEY key
)
{
    hwds_u32 hash = HWDS_HASH(key);
    hwds_u32 start_slot = hash & (hm->capacity - 1);
    hwds_u32 end_slot = start_slot + hm->capacity;
    hwds_u32 * states = HWDS_NAME_(get_states)(hm);
    HWDS_KEY * keys = HWDS_NAME_(get_keys)(hm);

    for (hwds_u32 i = start_slot; i < end_slot; i++)
    {
        const hwds_u32 slot = i & (hm->capacity - 1);

        switch (hwds__hm_get_state(states, slot))
        {
            case hwds__hm_slot_state_empty: return hwds_false;
            case hwds__hm_slot_state_tombstone: continue;
            case hwds__hm_slot_state_occupied:
            {
                if (HWDS_EQUAL(key, keys[slot])) return hwds_true;
            } break;
        }
    }

    return hwds_false;
}

HWDS_EXPORT void HWDS_NAME_(iter_init)(
    HWDS_NAME_(iter) * const iter,
    const HWDS_NAME * const map
)
{
    *iter = (HWDS_NAME_(iter)){
        .index = 0,
        .map = map,
    };
}

HWDS_EXPORT hwds_bool HWDS_NAME_(iter_next)(
    HWDS_NAME_(iter) * const iter,
    HWDS_NAME_(entry_ptr) * const entry
)
{
    const hwds_u32 * const states = HWDS_NAME_(get_states)(iter->map);
    const hwds_u32 capacity = iter->map->capacity;
    for (hwds_u32 i = iter->index; i < capacity; i++)
    {
        const hwds__hm_slot_state state = hwds__hm_get_state(states, i);

        if (state == hwds__hm_slot_state_occupied)
        {
            *entry = (HWDS_NAME_(entry_ptr)){
                .key = HWDS_NAME_(get_keys)(iter->map) + i,
                .value = HWDS_NAME_(get_values)(iter->map) + i,
            };
            iter->index = i + 1;
            return hwds_true;
        }
    }
    iter->index = capacity;

    return hwds_false;
}

#ifdef HWDS_MEMS_ENABLED

HWDS_EXPORT hwds_bool HWDS_NAME_(init_alloc)(
    HWDS_NAME * const hm,
    const mems_allocator * const allocator,
    hwds_size capacity,
    hwds_size allowed
)
{
    hwds_size required_size;
    hwds_result result = HWDS_NAME_(init)(
        hm,
        capacity,
        allowed,
        0,
        HWDS_NULL,
        &required_size
    );
    HWDS_ASSERT(result == hwds_alloc);

    void * const buffer = mems_allocator_alloc(allocator, HWDS_ALIGNOF(hwds_size), required_size);
    if (buffer == HWDS_NULL) return hwds_false;

    result = HWDS_NAME_(init)(
        hm,
        capacity,
        allowed,
        required_size,
        buffer,
        &required_size
    );
    HWDS_ASSERT(result == hwds_ok);

    return hwds_true;
}

#endif // HWDS_MEMS_ENABLED

#endif // HWDS_HM_IMPLEMENTATION

#ifdef HWDS_LIST_DECLARATION

typedef struct HWDS_NAME
{
    hwds_size capacity;
    hwds_size len;
    HWDS_ITEM * items;
} HWDS_NAME;

HWDS_EXPORT hwds_result HWDS_NAME_(init)(
    HWDS_NAME * list,
    hwds_size items_capacity,
    hwds_size buffer_len,
    void * buffer,
    hwds_size * required_size
);

HWDS_EXPORT void HWDS_NAME_(init_buffer)(
    HWDS_NAME * list,
    hwds_size buffer_len,
    void * buffer
);

HWDS_EXPORT hwds_bool HWDS_NAME_(update_buffer)(
    HWDS_NAME * list,
    hwds_size buffer_len,
    void * buffer
);

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append)(HWDS_NAME * list);
HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append_many)(HWDS_NAME * list, hwds_size n);
HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(pop)(HWDS_NAME * list);

#ifdef HWDS_MEMS_ENABLED

HWDS_EXPORT hwds_bool HWDS_NAME_(init_alloc)(
    HWDS_NAME * list,
    const mems_allocator * allocator,
    hwds_size items_capacity
);

HWDS_EXPORT hwds_bool HWDS_NAME_(init_align_alloc)(
    HWDS_NAME * list,
    const mems_allocator * allocator,
    hwds_size alignment,
    hwds_size items_capacity
);

HWDS_EXPORT void HWDS_NAME_(deinit_alloc)(
    HWDS_NAME * list,
    const mems_allocator * allocator
);

HWDS_EXPORT hwds_bool HWDS_NAME_(ensure_capacity_alloc)(
    HWDS_NAME * list,
    const mems_allocator * allocator,
    hwds_size items_capacity
);

HWDS_EXPORT hwds_bool HWDS_NAME_(ensure_capacity_align_alloc)(
    HWDS_NAME * list,
    const mems_allocator * allocator,
    hwds_size alignment,
    hwds_size items_capacity
);

HWDS_EXPORT void HWDS_NAME_(expand_to_capacity)(HWDS_NAME * list);

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append_align_alloc)(HWDS_NAME * list, const mems_allocator * allocator, hwds_size alignment);
HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append_alloc)(HWDS_NAME * list, const mems_allocator * allocator);
HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append_many_align_alloc)(HWDS_NAME * list, const mems_allocator * allocator, hwds_size alignment, hwds_size n);
HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append_many_alloc)(HWDS_NAME * list, const mems_allocator * allocator, hwds_size n);

#endif // HWDS_MEMS_ENABLED

HWDS_EXPORT void HWDS_NAME_(reverse)(HWDS_NAME * list);
HWDS_EXPORT void HWDS_NAME_(reset)(HWDS_NAME * list);
HWDS_EXPORT hwds_size HWDS_NAME_(grow_capacity)(const HWDS_NAME * list, hwds_size capacity);
HWDS_EXPORT hwds_size HWDS_NAME_(grow_additional_capacity)(const HWDS_NAME * list, hwds_size n);

#endif // HWDS_LIST_DECLARATION

#ifdef HWDS_LIST_IMPLEMENTATION

HWDS_EXPORT hwds_result HWDS_NAME_(init)(
    HWDS_NAME * const list,
    const hwds_size items_capacity,
    const hwds_size buffer_len,
    void * const buffer,
    hwds_size * const required_size
)
{
    *required_size = items_capacity * sizeof(HWDS_ITEM);
    if (buffer_len < *required_size) return hwds_alloc;

    list->capacity = items_capacity;
    list->len = 0;
    list->items = (HWDS_ITEM *)buffer;

    return hwds_ok;
}

HWDS_EXPORT void HWDS_NAME_(init_buffer)(
    HWDS_NAME * const list,
    const hwds_size buffer_len,
    void * const buffer
)
{
    const hwds_ptr aligned_buffer = HWDS_ALIGN_FORWARD((hwds_ptr)buffer, HWDS_ALIGNOF(HWDS_ITEM));
    const hwds_size items_capacity = (hwds_size)(((hwds_ptr)buffer + buffer_len) - aligned_buffer) / sizeof(HWDS_ITEM);

    list->capacity = items_capacity;
    list->len = 0;
    list->items = (HWDS_ITEM *)aligned_buffer;
}

HWDS_EXPORT hwds_bool HWDS_NAME_(update_buffer)(
    HWDS_NAME * const list,
    const hwds_size buffer_len,
    void * buffer
)
{
    const hwds_size items_capacity = buffer_len / sizeof(HWDS_ITEM);
    if (items_capacity < list->len) return hwds_false;

    list->capacity = items_capacity;
    list->items = (HWDS_ITEM *)buffer;

    return hwds_true;
}

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append)(HWDS_NAME * const list)
{
    if (list->len >= list->capacity) return HWDS_NULL;
    return list->items + list->len++;
}

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append_many)(HWDS_NAME * const list, const hwds_size n)
{
    if (list->len + n > list->capacity) return HWDS_NULL;
    list->len += n;
    return list->items + (list->len - n);
}

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(pop)(HWDS_NAME * const list)
{
    if (list->len == 0) return HWDS_NULL;
    return list->items + (--list->len);
}

#ifdef HWDS_MEMS_ENABLED

HWDS_EXPORT hwds_bool HWDS_NAME_(init_alloc)(
    HWDS_NAME * const list,
    const mems_allocator * const allocator,
    const hwds_size items_capacity
)
{
    return HWDS_NAME_(init_align_alloc)(
        list,
        allocator,
        HWDS_ALIGNOF(HWDS_ITEM),
        items_capacity
    );
}

HWDS_EXPORT hwds_bool HWDS_NAME_(init_align_alloc)(
    HWDS_NAME * const list,
    const mems_allocator * allocator,
    const hwds_size alignment,
    const hwds_size items_capacity
)
{
    hwds_result result;
    hwds_size required_size;

    result = HWDS_NAME_(init)(
        list,
        items_capacity,
        0,
        HWDS_NULL,
        &required_size
    );
    HWDS_ASSERT(result == hwds_alloc);

    void * const buffer = mems_allocator_alloc(
        allocator,
        alignment,
        required_size
    );
    if (buffer == HWDS_NULL) return hwds_false;

    result = HWDS_NAME_(init)(
        list,
        items_capacity,
        required_size,
        buffer,
        &required_size
    );
    HWDS_ASSERT(result == hwds_ok);

    return hwds_true;
}

HWDS_EXPORT void HWDS_NAME_(deinit_alloc)(
    HWDS_NAME * const list,
    const mems_allocator * const allocator
)
{
    mems_allocator_free(allocator, list->items);
}

HWDS_EXPORT hwds_bool HWDS_NAME_(ensure_capacity_alloc)(
    HWDS_NAME * const list,
    const mems_allocator * const allocator,
    const hwds_size items_capacity
)
{
    return HWDS_NAME_(ensure_capacity_align_alloc)(
        list,
        allocator,
        HWDS_ALIGNOF(HWDS_ITEM),
        items_capacity
    );
}

HWDS_EXPORT hwds_bool HWDS_NAME_(ensure_capacity_align_alloc)(
    HWDS_NAME * const list,
    const mems_allocator * const allocator,
    const hwds_size alignment,
    const hwds_size items_capacity
)
{
    if (list->capacity >= items_capacity) return hwds_true;
    const hwds_size new_capacity = HWDS_NAME_(grow_capacity)(list, items_capacity);
    HWDS_ITEM * const new_items = (HWDS_ITEM *)mems_allocator_realloc(
        allocator,
        (void *)list->items,
        alignment,
        new_capacity * sizeof(HWDS_ITEM)
    );
    if (new_items == HWDS_NULL) return hwds_false;

    list->capacity = new_capacity;
    list->items = new_items;

    return hwds_true;
}

HWDS_EXPORT void HWDS_NAME_(expand_to_capacity)(HWDS_NAME * const list)
{
    list->len = list->capacity;
}

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append_align_alloc)(HWDS_NAME * const list, const mems_allocator * const allocator, const hwds_size alignment)
{
    HWDS_ITEM * item = HWDS_NAME_(append)(list);

    if (item == HWDS_NULL)
    {
        const hwds_size new_capacity = HWDS_NAME_(grow_additional_capacity)(list, 1) * sizeof(HWDS_ITEM);
        void * const new_buffer = mems_allocator_realloc(
            allocator,
            (void *)list->items,
            alignment,
            new_capacity
        );
        if (new_buffer == HWDS_NULL) return HWDS_NULL;

        HWDS_NAME_(update_buffer)(list, new_capacity, new_buffer);
        item = HWDS_NAME_(append)(list);
    }

    return item;
}

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append_alloc)(HWDS_NAME * const list, const mems_allocator * const allocator)
{
    return HWDS_NAME_(append_align_alloc)(list, allocator, HWDS_ALIGNOF(HWDS_ITEM));
}

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append_many_align_alloc)(HWDS_NAME * const list, const mems_allocator * const allocator, const hwds_size alignment, const hwds_size n)
{
    HWDS_ITEM * items = HWDS_NAME_(append_many)(list, n);

    if (items == HWDS_NULL)
    {
        const hwds_size new_capacity = HWDS_NAME_(grow_additional_capacity)(list, n) * sizeof(HWDS_ITEM);
        void * const new_buffer = mems_allocator_realloc(
            allocator,
            (void *)list->items,
            alignment,
            new_capacity
        );
        if (new_buffer == HWDS_NULL) return HWDS_NULL;

        HWDS_NAME_(update_buffer)(list, new_capacity, new_buffer);
        items = HWDS_NAME_(append_many)(list, n);
    }

    return items;
}


HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append_many_alloc)(HWDS_NAME * const list, const mems_allocator * const allocator, const hwds_size n)
{
    return HWDS_NAME_(append_many_align_alloc)(list, allocator, HWDS_ALIGNOF(HWDS_ITEM), n);
}

#endif // HWDS_MEMS_ENABLED

HWDS_EXPORT void HWDS_NAME_(reverse)(HWDS_NAME * list)
{
    for (hwds_size i = 0; i < list->len / 2; i++)
    {
        HWDS_ITEM tmp = list->items[i];
        list->items[i] = list->items[list->len - i - 1];
        list->items[list->len - i - 1] = tmp;
    }
}

HWDS_EXPORT void HWDS_NAME_(reset)(HWDS_NAME * list)
{
    list->len = 0;
}

HWDS_EXPORT hwds_size HWDS_NAME_(grow_capacity)(const HWDS_NAME * const list, const hwds_size capacity)
{
    const hwds_size minimum = HWDS_MAX(list->len, capacity);
    const hwds_size init_capacity = HWDS_MAX(1, 128 / sizeof(HWDS_ITEM));
    return minimum + (minimum / 2 + init_capacity);
}

HWDS_EXPORT hwds_size HWDS_NAME_(grow_additional_capacity)(const HWDS_NAME * const list, const hwds_size n)
{
    const hwds_size minimum = list->len + n;
    const hwds_size init_capacity = HWDS_MAX(1, 128 / sizeof(HWDS_ITEM));
    return minimum + (minimum / 2 + init_capacity);
}

#endif // HWDS_LIST_IMPLEMENTATION

#ifdef HWDS_SEGMENT_LIST_DECLARATION

#ifndef HWDS_SKIP_SEGMENTS
#   define HWDS_SKIP_SEGMENTS 6
#endif // HWDS_SKIP_SEGMENTS

#ifndef HWDS_SEGMENTS
#   define HWDS_SEGMENTS 26
#endif // HWDS_SEGMENTS

typedef struct HWDS_NAME
{
    hwds_size len;
    HWDS_ITEM * segments[HWDS_SEGMENTS];
    hwds_u8 used_segments;
} HWDS_NAME;

typedef struct HWDS_NAME_(iter)
{
    const HWDS_NAME * list;
    hwds_size index;
    hwds_size segment_capacity;
    hwds_size segment;
    hwds_size slot;
} HWDS_NAME_(iter);

// a list's items as contiguous runs, a segment's each: from index (its
// first run from there in its segment) to the list's end
typedef struct HWDS_NAME_(segment_iter)
{
    const HWDS_NAME * list;
    hwds_size segment_capacity;
    hwds_size segment;
    hwds_size slot; // where the next run starts in its segment
} HWDS_NAME_(segment_iter);

HWDS_INLINE hwds_u8 HWDS_NAME_(segment_for_slot)(const hwds_size slot)
{
    return hwds__top_bit((unsigned long long)(slot >> HWDS_SKIP_SEGMENTS) + 1u);
}

HWDS_INLINE hwds_size HWDS_NAME_(capacity_for_segments)(const hwds_size segments)
{
    return (((hwds_size)1 << HWDS_SKIP_SEGMENTS) << segments) - ((hwds_size)1 << HWDS_SKIP_SEGMENTS);
}

HWDS_INLINE hwds_size HWDS_NAME_(capacity_for_segment)(const hwds_size segment)
{
    return ((hwds_size)1 << HWDS_SKIP_SEGMENTS) << segment;
}

HWDS_EXPORT void HWDS_NAME_(init)(HWDS_NAME * list);
HWDS_EXPORT void HWDS_NAME_(reset)(HWDS_NAME * list);

HWDS_EXPORT hwds_bool HWDS_NAME_(ensure_capacity)(
    HWDS_NAME * list,
    hwds_size items_capacity,
    hwds_size * required_size
);
HWDS_EXPORT hwds_bool HWDS_NAME_(ensure_capacity_align)(
    HWDS_NAME * list,
    hwds_size alignment,
    hwds_size items_capacity,
    hwds_size * required_size
);

HWDS_EXPORT hwds_u8 HWDS_NAME_(add_buffer)(
    HWDS_NAME * const list,
    hwds_size buffer_len,
    void * buffer
);
HWDS_EXPORT hwds_u8 HWDS_NAME_(add_buffer_align)(
    HWDS_NAME * list,
    hwds_size alignment,
    hwds_size buffer_len,
    void * buffer
);

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append)(HWDS_NAME * list);
HWDS_EXPORT hwds_bool HWDS_NAME_(append_many)(HWDS_NAME * list, hwds_size n, HWDS_NAME_(iter) * iter);
// n items reserved at the end, their runs in runs
HWDS_EXPORT hwds_bool HWDS_NAME_(append_runs)(HWDS_NAME * list, hwds_size n, HWDS_NAME_(segment_iter) * runs);
// n items copied from items (contiguous)
HWDS_EXPORT hwds_bool HWDS_NAME_(append_items)(HWDS_NAME * list, hwds_size n, const HWDS_ITEM * items);
HWDS_EXPORT hwds_bool HWDS_NAME_(append_list)(HWDS_NAME * list, const HWDS_NAME * other);
HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(get)(const HWDS_NAME * list, hwds_size index);
HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(get_last)(const HWDS_NAME * list);
HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(pop)(HWDS_NAME * list);

HWDS_EXPORT void HWDS_NAME_(iter_init)(HWDS_NAME_(iter) * iter, const HWDS_NAME * list);
HWDS_EXPORT void HWDS_NAME_(iter_init_end)(HWDS_NAME_(iter) * iter, const HWDS_NAME * list);
HWDS_EXPORT void HWDS_NAME_(iter_init_at)(HWDS_NAME_(iter) * iter, const HWDS_NAME * list, hwds_size index);
HWDS_EXPORT hwds_bool HWDS_NAME_(iter_next)(HWDS_NAME_(iter) * iter, HWDS_ITEM ** item);

HWDS_EXPORT void HWDS_NAME_(segment_iter_init)(HWDS_NAME_(segment_iter) * iter, const HWDS_NAME * list);
HWDS_EXPORT void HWDS_NAME_(segment_iter_init_at)(HWDS_NAME_(segment_iter) * iter, const HWDS_NAME * list, hwds_size index);
HWDS_EXPORT hwds_bool HWDS_NAME_(segment_iter_next)(HWDS_NAME_(segment_iter) * iter, hwds_size * len, HWDS_ITEM ** items);


#ifdef HWDS_MEMS_ENABLED

HWDS_EXPORT hwds_bool HWDS_NAME_(ensure_capacity_alloc)(
    HWDS_NAME * list,
    const mems_allocator * allocator,
    hwds_size items_capacity
);

HWDS_EXPORT hwds_bool HWDS_NAME_(ensure_capacity_align_alloc)(
    HWDS_NAME * list,
    const mems_allocator * allocator,
    hwds_size alignment,
    hwds_size items_capacity
);

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append_align_alloc)(HWDS_NAME * list, const mems_allocator * allocator, hwds_size alignment);
HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append_alloc)(HWDS_NAME * list, const mems_allocator * allocator);
HWDS_EXPORT hwds_bool HWDS_NAME_(append_many_align_alloc)(HWDS_NAME * list, const mems_allocator * allocator, hwds_size alignment, hwds_size n, HWDS_NAME_(iter) * iter);
HWDS_EXPORT hwds_bool HWDS_NAME_(append_many_alloc)(HWDS_NAME * list, const mems_allocator * allocator, hwds_size n, HWDS_NAME_(iter) * iter);
HWDS_EXPORT hwds_bool HWDS_NAME_(append_list_align_alloc)(HWDS_NAME * list, const mems_allocator * allocator, hwds_size alignment, const HWDS_NAME * other);
HWDS_EXPORT hwds_bool HWDS_NAME_(append_list_alloc)(HWDS_NAME * list, const mems_allocator * allocator, const HWDS_NAME * other);
HWDS_EXPORT hwds_bool HWDS_NAME_(append_runs_align_alloc)(HWDS_NAME * list, const mems_allocator * allocator, hwds_size alignment, hwds_size n, HWDS_NAME_(segment_iter) * runs);
HWDS_EXPORT hwds_bool HWDS_NAME_(append_runs_alloc)(HWDS_NAME * list, const mems_allocator * allocator, hwds_size n, HWDS_NAME_(segment_iter) * runs);
HWDS_EXPORT hwds_bool HWDS_NAME_(append_items_align_alloc)(HWDS_NAME * list, const mems_allocator * allocator, hwds_size alignment, hwds_size n, const HWDS_ITEM * items);
HWDS_EXPORT hwds_bool HWDS_NAME_(append_items_alloc)(HWDS_NAME * list, const mems_allocator * allocator, hwds_size n, const HWDS_ITEM * items);

#endif // HWDS_MEMS_ENABLED

#endif // HWDS_SEGMENT_LIST_DECLARATION

#ifdef HWDS_SEGMENT_LIST_IMPLEMENTATION

#ifndef HWDS_SKIP_SEGMENTS
#   define HWDS_SKIP_SEGMENTS 6
#endif // HWDS_SKIP_SEGMENTS

#ifndef HWDS_SEGMENTS
#   define HWDS_SEGMENTS 26
#endif // HWDS_SEGMENTS

HWDS_EXPORT void HWDS_NAME_(init)(HWDS_NAME * const list)
{
    *list = (HWDS_NAME){0};
}

HWDS_EXPORT void HWDS_NAME_(reset)(HWDS_NAME * const list)
{
    list->len = 0;
}

HWDS_EXPORT hwds_bool HWDS_NAME_(ensure_capacity)(
    HWDS_NAME * const list,
    const hwds_size items_capacity,
    hwds_size * const required_size
)
{
    return HWDS_NAME_(ensure_capacity_align)(
        list,
        HWDS_ALIGNOF(HWDS_ITEM),
        items_capacity,
        required_size
    );
}

HWDS_EXPORT hwds_bool HWDS_NAME_(ensure_capacity_align)(
    HWDS_NAME * const list,
    const hwds_size alignment,
    const hwds_size items_capacity,
    hwds_size * const required_size
)
{
    HWDS_ASSERT(alignment >= HWDS_ALIGNOF(HWDS_ITEM));
    if (items_capacity == 0) return hwds_true;

    const hwds_u8 segment = HWDS_NAME_(segment_for_slot)(items_capacity - 1);

    if (list->used_segments < segment + 1)
    {
        *required_size = 0;

        for (hwds_u8 i = list->used_segments; i < segment + 1; i ++)
        {
            *required_size = HWDS_ALIGN_FORWARD(*required_size, alignment);
            *required_size += HWDS_NAME_(capacity_for_segment)(i) * sizeof(HWDS_ITEM);
        }

        return hwds_false;
    }

    return hwds_true;
}

HWDS_EXPORT hwds_u8 HWDS_NAME_(add_buffer)(
    HWDS_NAME * const list,
    const hwds_size buffer_len,
    void * buffer
)
{
    return HWDS_NAME_(add_buffer_align)(
        list,
        HWDS_ALIGNOF(HWDS_ITEM),
        buffer_len,
        buffer
    );
}

HWDS_EXPORT hwds_u8 HWDS_NAME_(add_buffer_align)(
    HWDS_NAME * const list,
    const hwds_size alignment,
    const hwds_size buffer_len,
    void * buffer
)
{
    HWDS_ASSERT(alignment >= HWDS_ALIGNOF(HWDS_ITEM));

    hwds_u8 added_buffers = 0;
    hwds_size offset = 0;
    hwds_u8 * bytes = (hwds_u8 *)buffer;

    for (hwds_u8 i = list->used_segments; i < HWDS_SEGMENTS; i++)
    {
        offset = HWDS_ALIGN_FORWARD(offset, alignment);
        const hwds_size segment_bytes = HWDS_NAME_(capacity_for_segment)(i) * sizeof(HWDS_ITEM);

        if (offset + segment_bytes > buffer_len) break;

        list->segments[i] = (HWDS_ITEM *)(bytes + offset);
        list->used_segments++;
        offset += segment_bytes;
        added_buffers++;
    }

    return added_buffers;
}

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append)(HWDS_NAME * const list)
{
    const hwds_u8 segment = HWDS_NAME_(segment_for_slot)(list->len);
    const hwds_size slot = list->len - HWDS_NAME_(capacity_for_segments)(segment);

    if (list->used_segments < segment + 1)
    {
        return HWDS_NULL;
    }

    list->len++;
    return &(list->segments[segment][slot]);
}

HWDS_EXPORT hwds_bool HWDS_NAME_(append_many)(
    HWDS_NAME * const list,
    const hwds_size n,
    HWDS_NAME_(iter) * const iter
)
{
    if (n == 0)
    {
        HWDS_NAME_(iter_init_at)(iter, list, list->len);
        return hwds_true;
    }

    const hwds_u8 end_segment = HWDS_NAME_(segment_for_slot)(list->len + n - 1);

    if (list->used_segments <= end_segment)
    {
        return hwds_false;
    }

    HWDS_NAME_(iter_init_at)(iter, list, list->len);
    list->len += n;

    return hwds_true;
}

HWDS_EXPORT hwds_bool HWDS_NAME_(append_list)(
    HWDS_NAME * const list,
    const HWDS_NAME * const other
)
{
    // (other's runs read before list grows: other may be list)
    const hwds_size n = other->len;
    HWDS_NAME_(segment_iter) to, from;
    if (!HWDS_NAME_(append_runs)(list, n, &to)) return hwds_false;
    HWDS_NAME_(segment_iter_init)(&from, other);
    hwds_size to_len = 0, from_len = 0, copied = 0;
    HWDS_ITEM * to_items = HWDS_NULL;
    HWDS_ITEM * from_items = HWDS_NULL;
    while (copied < n)
    {
        if (to_len == 0 && !HWDS_NAME_(segment_iter_next)(&to, &to_len, &to_items)) break;
        if (from_len == 0 && !HWDS_NAME_(segment_iter_next)(&from, &from_len, &from_items)) break;
        const hwds_size k = HWDS_MIN(HWDS_MIN(to_len, from_len), n - copied);
        HWDS_MEMCPY(to_items, from_items, k * sizeof(HWDS_ITEM));
        to_items += k, to_len -= k;
        from_items += k, from_len -= k;
        copied += k;
    }

    return hwds_true;
}

HWDS_EXPORT hwds_bool HWDS_NAME_(append_runs)(
    HWDS_NAME * const list,
    const hwds_size n,
    HWDS_NAME_(segment_iter) * const runs
)
{
    const hwds_size start = list->len;
    if (n > 0 && list->used_segments <= HWDS_NAME_(segment_for_slot)(start + n - 1)) return hwds_false;
    list->len += n;
    HWDS_NAME_(segment_iter_init_at)(runs, list, start);
    return hwds_true;
}

HWDS_EXPORT hwds_bool HWDS_NAME_(append_items)(
    HWDS_NAME * const list,
    const hwds_size n,
    const HWDS_ITEM * items
)
{
    HWDS_NAME_(segment_iter) runs;
    if (!HWDS_NAME_(append_runs)(list, n, &runs)) return hwds_false;
    hwds_size len;
    HWDS_ITEM * to;
    while (HWDS_NAME_(segment_iter_next)(&runs, &len, &to))
    {
        HWDS_MEMCPY(to, items, len * sizeof(HWDS_ITEM));
        items += len;
    }
    return hwds_true;
}

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(get)(const HWDS_NAME * const list, const hwds_size index)
{
    if (index >= list->len) return HWDS_NULL;

    const hwds_u8 segment = HWDS_NAME_(segment_for_slot)(index);
    const hwds_size slot = index - HWDS_NAME_(capacity_for_segments)(segment);

    return &(list->segments[segment][slot]);
}

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(get_last)(const HWDS_NAME * const list)
{
    if (list->len == 0) return HWDS_NULL;

    return HWDS_NAME_(get)(list, list->len - 1);
}

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(pop)(HWDS_NAME * const list)
{
    if (list->len == 0) return HWDS_NULL;

    HWDS_ITEM * const item = HWDS_NAME_(get)(list, list->len - 1);
    list->len--;

    return item;
}

HWDS_EXPORT void HWDS_NAME_(iter_init)(HWDS_NAME_(iter) * const iter, const HWDS_NAME * const list)
{
    iter->list = list;
    iter->index = 0;
    iter->segment_capacity = HWDS_NAME_(capacity_for_segments)(1);
    iter->segment = 0;
    iter->slot = 0;
}

HWDS_EXPORT void HWDS_NAME_(iter_init_end)(HWDS_NAME_(iter) * const iter, const HWDS_NAME * const list)
{
    HWDS_NAME_(iter_init_at)(iter, list, list->len);
}

HWDS_EXPORT void HWDS_NAME_(iter_init_at)(HWDS_NAME_(iter) * const iter, const HWDS_NAME * const list, hwds_size index)
{
    index = HWDS_MIN(index, list->len);
    const hwds_u8 segment = HWDS_NAME_(segment_for_slot)(index);
    const hwds_size slot = index - HWDS_NAME_(capacity_for_segments)(segment);

    iter->list = list;
    iter->index = index;
    iter->segment_capacity = HWDS_NAME_(capacity_for_segment)(segment);
    iter->segment = segment;
    iter->slot = slot;
}

HWDS_EXPORT hwds_bool HWDS_NAME_(iter_next)(HWDS_NAME_(iter) * const iter, HWDS_ITEM ** const item)
{
    while (iter->index < iter->list->len)
    {
        while (iter->slot < iter->segment_capacity)
        {
            iter->index++;
            *item = &(iter->list->segments[iter->segment][iter->slot++]);
            return hwds_true;
        }

        iter->slot = 0;
        iter->segment++;
        iter->segment_capacity = HWDS_NAME_(capacity_for_segment)(iter->segment);
    }

    return hwds_false;
}

HWDS_EXPORT void HWDS_NAME_(segment_iter_init)(HWDS_NAME_(segment_iter) * const iter, const HWDS_NAME * const list)
{
    HWDS_NAME_(segment_iter_init_at)(iter, list, 0);
}

HWDS_EXPORT void HWDS_NAME_(segment_iter_init_at)(HWDS_NAME_(segment_iter) * const iter, const HWDS_NAME * const list, hwds_size index)
{
    index = HWDS_MIN(index, list->len);
    const hwds_u8 segment = HWDS_NAME_(segment_for_slot)(index);
    *iter = (HWDS_NAME_(segment_iter)){
        .list = list,
        .segment_capacity = HWDS_NAME_(capacity_for_segment)(segment),
        .segment = segment,
        .slot = index - HWDS_NAME_(capacity_for_segments)(segment),
    };
}

HWDS_EXPORT hwds_bool HWDS_NAME_(segment_iter_next)(HWDS_NAME_(segment_iter) * const iter, hwds_size * const len, HWDS_ITEM ** const items)
{
    while (iter->segment < iter->list->used_segments)
    {
        const hwds_size start = HWDS_NAME_(capacity_for_segments)(iter->segment) + iter->slot;
        if (start >= iter->list->len) break;

        *len = HWDS_MIN(iter->segment_capacity - iter->slot, iter->list->len - start);
        *items = iter->list->segments[iter->segment] + iter->slot;

        iter->segment++;
        iter->segment_capacity = HWDS_NAME_(capacity_for_segment)(iter->segment);
        iter->slot = 0;
        return hwds_true;
    }

    return hwds_false;
}

HWDS_EXPORT hwds_bool HWDS_NAME_(iter_previous)(HWDS_NAME_(iter) * const iter, HWDS_ITEM ** const item)
{
    while (iter->index > 0)
    {
        while (iter->slot > 0)
        {
            iter->index--;
            *item = &(iter->list->segments[iter->segment][--iter->slot]);
            return hwds_true;
        }

        iter->segment--;
        iter->segment_capacity = HWDS_NAME_(capacity_for_segment)(iter->segment);
        iter->slot = iter->segment_capacity;
    }

    return hwds_false;
}

#ifdef HWDS_MEMS_ENABLED

HWDS_EXPORT hwds_bool HWDS_NAME_(ensure_capacity_alloc)(
    HWDS_NAME * const list,
    const mems_allocator * const allocator,
    const hwds_size items_capacity
)
{
    return HWDS_NAME_(ensure_capacity_align_alloc)(
        list,
        allocator,
        HWDS_ALIGNOF(HWDS_ITEM),
        items_capacity
    );
}

HWDS_EXPORT hwds_bool HWDS_NAME_(ensure_capacity_align_alloc)(
    HWDS_NAME * const list,
    const mems_allocator * const allocator,
    const hwds_size alignment,
    const hwds_size items_capacity
)
{
    hwds_size required_size;

    if (!HWDS_NAME_(ensure_capacity_align)(
        list,
        alignment,
        items_capacity,
        &required_size
    ))
    {
        void * const buffer = mems_allocator_alloc(allocator, alignment, required_size);
        if (buffer == HWDS_NULL) return hwds_false;
        const hwds_u8 added_buffers = HWDS_NAME_(add_buffer_align)(
            list,
            alignment,
            required_size,
            buffer
        );
        HWDS_ASSERT(added_buffers > 0);
    }

    return hwds_true;
}

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append_align_alloc)(
    HWDS_NAME * const list,
    const mems_allocator * const allocator,
    const hwds_size alignment
)
{
    if (!HWDS_NAME_(ensure_capacity_align_alloc)(
        list,
        allocator,
        alignment,
        list->len + 1
    ))
    {
        return HWDS_NULL;
    }

    list->len++;

    return HWDS_NAME_(get)(list, list->len - 1);
}

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append_alloc)(HWDS_NAME * const list, const mems_allocator * const allocator)
{
    return HWDS_NAME_(append_align_alloc)(list, allocator, HWDS_ALIGNOF(HWDS_ITEM));
}

HWDS_EXPORT hwds_bool HWDS_NAME_(append_many_align_alloc)(
    HWDS_NAME * const list,
    const mems_allocator * const allocator,
    const hwds_size alignment,
    const hwds_size n,
    HWDS_NAME_(iter) * const iter
)
{
    if (!HWDS_NAME_(ensure_capacity_align_alloc)(
        list,
        allocator,
        alignment,
        list->len + n
    ))
    {
        return hwds_false;
    }

    return HWDS_NAME_(append_many)(list, n, iter);
}

HWDS_EXPORT hwds_bool HWDS_NAME_(append_many_alloc)(
    HWDS_NAME * const list,
    const mems_allocator * const allocator,
    const hwds_size n,
    HWDS_NAME_(iter) * const iter
)
{
    return HWDS_NAME_(append_many_align_alloc)(
        list,
        allocator,
        HWDS_ALIGNOF(HWDS_ITEM),
        n,
        iter
    );
}

HWDS_EXPORT hwds_bool HWDS_NAME_(append_list_align_alloc)(
    HWDS_NAME * list,
    const mems_allocator * const allocator,
    const hwds_size alignment,
    const HWDS_NAME * const other
)
{
    if (!HWDS_NAME_(ensure_capacity_align_alloc)(
        list,
        allocator,
        alignment,
        list->len + other->len
    ))
    {
        return hwds_false;
    }

    return HWDS_NAME_(append_list)(list, other);
}

HWDS_EXPORT hwds_bool HWDS_NAME_(append_list_alloc)(
    HWDS_NAME * const list,
    const mems_allocator * const allocator,
    const HWDS_NAME * const other
)
{
    return HWDS_NAME_(append_list_align_alloc)(
        list,
        allocator,
        HWDS_ALIGNOF(HWDS_ITEM),
        other
    );
}

HWDS_EXPORT hwds_bool HWDS_NAME_(append_runs_align_alloc)(
    HWDS_NAME * const list,
    const mems_allocator * const allocator,
    const hwds_size alignment,
    const hwds_size n,
    HWDS_NAME_(segment_iter) * const runs
)
{
    if (!HWDS_NAME_(ensure_capacity_align_alloc)(list, allocator, alignment, list->len + n)) return hwds_false;
    return HWDS_NAME_(append_runs)(list, n, runs);
}

HWDS_EXPORT hwds_bool HWDS_NAME_(append_runs_alloc)(
    HWDS_NAME * const list,
    const mems_allocator * const allocator,
    const hwds_size n,
    HWDS_NAME_(segment_iter) * const runs
)
{
    return HWDS_NAME_(append_runs_align_alloc)(list, allocator, HWDS_ALIGNOF(HWDS_ITEM), n, runs);
}

HWDS_EXPORT hwds_bool HWDS_NAME_(append_items_align_alloc)(
    HWDS_NAME * const list,
    const mems_allocator * const allocator,
    const hwds_size alignment,
    const hwds_size n,
    const HWDS_ITEM * const items
)
{
    if (!HWDS_NAME_(ensure_capacity_align_alloc)(list, allocator, alignment, list->len + n)) return hwds_false;
    return HWDS_NAME_(append_items)(list, n, items);
}

HWDS_EXPORT hwds_bool HWDS_NAME_(append_items_alloc)(
    HWDS_NAME * const list,
    const mems_allocator * const allocator,
    const hwds_size n,
    const HWDS_ITEM * const items
)
{
    return HWDS_NAME_(append_items_align_alloc)(list, allocator, HWDS_ALIGNOF(HWDS_ITEM), n, items);
}

#endif // HWDS_MEMS_ENABLED

#endif // HWDS_SEGMENT_LIST_IMPLEMENTATION

#ifdef HWDS_SLOT_MAP_DECLARATION

typedef struct HWDS_NAME
{
    hwds_size capacity;
    hwds_size len;
    hwds_size free_len;
    hwds_u32 * generations;
    hwds_u32 * free_indices;
    HWDS_ITEM * items;
} HWDS_NAME;

HWDS_EXPORT hwds_result HWDS_NAME_(init)(
    HWDS_NAME * list,
    hwds_u32 capacity,
    hwds_size buffer_len,
    void * buffer,
    hwds_size * required_size
);

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append)(HWDS_NAME * list, hwds_u64 * id);

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(get)(HWDS_NAME * list, hwds_u64 id);
HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(get_index)(HWDS_NAME * list, hwds_u32 index);

HWDS_EXPORT void HWDS_NAME_(remove)(HWDS_NAME * list, hwds_u64 id);
HWDS_EXPORT void HWDS_NAME_(remove_index)(HWDS_NAME * list, hwds_u32 index);

#ifdef HWDS_MEMS_ENABLED

HWDS_EXPORT hwds_result HWDS_NAME_(init_alloc)(
    HWDS_NAME * list,
    hwds_u32 capacity,
    const mems_allocator * allocator
);

HWDS_EXPORT void HWDS_NAME_(deinit_alloc)(
    HWDS_NAME * list,
    const mems_allocator * allocator
);

#endif // HWDS_MEMS_ENABLED

#endif // HWDS_SLOT_MAP_DECLARATION

#ifdef HWDS_SLOT_MAP_IMPLEMENTATION

HWDS_EXPORT hwds_result HWDS_NAME_(init)(
    HWDS_NAME * const list,
    hwds_u32 capacity,
    const hwds_size buffer_len,
    void * const buffer,
    hwds_size * const required_size
)
{
    *required_size = 0;
    *required_size += capacity * sizeof(hwds_u32);
    *required_size += capacity * sizeof(hwds_u32);
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(HWDS_ITEM));
    *required_size += capacity * sizeof(HWDS_ITEM);

    if (buffer_len < *required_size) return hwds_alloc;

    hwds_size buffer_offset = 0;

    *list = (HWDS_NAME){
        .capacity = capacity,
    };

    list->generations = (hwds_u32 *)((hwds_ptr)buffer + buffer_offset);

    buffer_offset += capacity * sizeof(hwds_u32);

    list->free_indices = (hwds_u32 *)((hwds_ptr)buffer + buffer_offset);

    buffer_offset += capacity * sizeof(hwds_u32);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(HWDS_ITEM));

    list->items = (HWDS_ITEM *)((hwds_ptr)buffer + buffer_offset);

    buffer_offset += capacity * sizeof(HWDS_ITEM);
    HWDS_ASSERT(buffer_offset == *required_size);

    return hwds_ok;
}

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(append)(HWDS_NAME * const list, hwds_u64 * const id)
{
    hwds_u32 * const free_index = list->free_len > 0 ?
        list->free_indices + --list->free_len :
        HWDS_NULL;
    
    hwds_u32 index = free_index != HWDS_NULL ?
        *free_index :
        list->len;

    if (index >= list->capacity) return HWDS_NULL;
    HWDS_ITEM * const item = list->items + index;

    if (free_index == HWDS_NULL)
    {
        list->len++;

        // start at generation 1 so that zero initialization is a dead handle
        list->generations[index] = 1;
    }

    *id = (hwds_u64)index | ((hwds_u64)list->generations[index] << 32);
    return item;
}

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(get)(HWDS_NAME * const list, const hwds_u64 id)
{
    const hwds_u32 generation = (hwds_u32)(id >> 32);
    const hwds_u32 index = (hwds_u32)(id & 0xFFFFFFFFu);
    if (generation != list->generations[index]) return HWDS_NULL;

    return list->items + index;
}

HWDS_EXPORT HWDS_ITEM * HWDS_NAME_(get_index)(HWDS_NAME * const list, const hwds_u32 index)
{
    return list->items + index;
}

HWDS_EXPORT void HWDS_NAME_(remove)(HWDS_NAME * const list, const hwds_u64 id)
{
    const hwds_u32 generation = (hwds_u32)(id >> 32);
    const hwds_u32 index = (hwds_u32)(id & 0xFFFFFFFFu);
    if (generation != list->generations[index]) return;

    HWDS_NAME_(remove_index)(list, index);
}

HWDS_EXPORT void HWDS_NAME_(remove_index)(HWDS_NAME * const list, const hwds_u32 index)
{
    list->generations[index]++;
    list->free_indices[list->free_len++] = index;
}

#ifdef HWDS_MEMS_ENABLED

HWDS_EXPORT hwds_result HWDS_NAME_(init_alloc)(
    HWDS_NAME * const list,
    const hwds_u32 capacity,
    const mems_allocator * const allocator
)
{
    hwds_size required_size;

    HWDS_ENSURE(HWDS_NAME_(init)(
        HWDS_NULL,
        capacity,
        0,
        HWDS_NULL,
        &required_size
    ) == hwds_alloc);

    void * const buffer = mems_allocator_alloc(allocator, MEMS_ALIGNOF(HWDS_ITEM), required_size);
    if (buffer == HWDS_NULL) return hwds_alloc;

    HWDS_ENSURE(HWDS_NAME_(init)(
        list,
        capacity,
        required_size,
        buffer,
        &required_size
    ) == hwds_ok)

    return hwds_ok;
}

HWDS_EXPORT void HWDS_NAME_(deinit_alloc)(
    HWDS_NAME * const list,
    const mems_allocator * const allocator
)
{
    mems_allocator_free(allocator, list->generations);
}

#endif // HWDS_MEMS_ENABLED

#endif // HWDS_SLOT_MAP_IMPLEMENTATION

#ifdef HWDS_HEAP_DECLARATION

typedef struct HWDS_NAME
{
    hwds_size len;
    hwds_size capacity;
    HWDS_ITEM * items;
} HWDS_NAME;

HWDS_EXPORT hwds_result HWDS_NAME_(init)(
    HWDS_NAME * heap,
    hwds_size capacity,
    hwds_size buffer_len,
    void * buffer,
    hwds_size * required_size
);

#ifdef HWDS_MEMS_ENABLED

HWDS_EXPORT hwds_result HWDS_NAME_(init_alloc)(
    HWDS_NAME * heap,
    hwds_size capacity,
    const mems_allocator * allocator
);

HWDS_EXPORT void HWDS_NAME_(deinit_alloc)(
    HWDS_NAME * heap,
    const mems_allocator * allocator
);

HWDS_EXPORT hwds_result HWDS_NAME_(push)(
    HWDS_NAME * heap,
    const HWDS_ITEM * item
);

HWDS_EXPORT const HWDS_ITEM * HWDS_NAME_(peek)(HWDS_NAME * heap);

HWDS_EXPORT hwds_bool HWDS_NAME_(pop)(HWDS_NAME * heap, HWDS_ITEM * item);

#endif // HWDS_MEMS_ENABLED

#endif // HWDS_HEAP_DECLARATION

#ifdef HWDS_HEAP_IMPLEMENTATION

HWDS_EXPORT hwds_result HWDS_NAME_(init)(
    HWDS_NAME * const heap,
    const hwds_size capacity,
    const hwds_size buffer_len,
    void * const buffer,
    hwds_size * const required_size
)
{
    // must be power of 2
    HWDS_ASSERT((capacity > 0) && capacity == (capacity & ~(capacity - 1)));

    *required_size = 0;
    *required_size += capacity * sizeof(HWDS_ITEM);

    if (buffer_len < *required_size) return hwds_alloc;

    *heap = (HWDS_NAME){
        .capacity = capacity,
        .items = (HWDS_ITEM *)buffer,
    };

    return hwds_ok;
}

HWDS_EXPORT hwds_result HWDS_NAME_(push)(
    HWDS_NAME * const heap,
    const HWDS_ITEM * const item
)
{
    if (heap->len >= heap->capacity) return hwds_alloc;

    heap->len++;
    heap->items[heap->len - 1] = *item;

    hwds_size current = heap->len - 1;
    while (
        current > 0 &&
        HWDS_COMPARE(&heap->items[HWDS_HEAP_PARENT(current)], item) > 0
    )
    {
        const HWDS_ITEM tmp = heap->items[HWDS_HEAP_PARENT(current)];
        heap->items[HWDS_HEAP_PARENT(current)] = heap->items[current];
        heap->items[current] = tmp;
        current = HWDS_HEAP_PARENT(current);
    }

    return hwds_ok;
}

HWDS_EXPORT const HWDS_ITEM * HWDS_NAME_(peek)(HWDS_NAME * const heap)
{
    if (heap->len == 0) return HWDS_NULL;
    return &heap->items[0];
}

static void HWDS_NAME_(heapify)(HWDS_NAME * const heap, const hwds_size index)
{
    if (heap->len <= 1) return;

    const hwds_size left = HWDS_HEAP_LEFT(index);
    const hwds_size right = HWDS_HEAP_RIGHT(index);
    hwds_size smallest = index;

    if (
        left < heap->len &&
        HWDS_COMPARE(&heap->items[left], &heap->items[index]) < 0
    )
    {
        smallest = left;
    }

    if (
        right < heap->len &&
        HWDS_COMPARE(&heap->items[right], &heap->items[smallest]) < 0
    )
    {
        smallest = right;
    }

    if (smallest != index)
    {
        const HWDS_ITEM tmp = heap->items[index];
        heap->items[index] = heap->items[smallest];
        heap->items[smallest] = tmp;
        HWDS_NAME_(heapify)(heap, smallest);
    }
}

HWDS_EXPORT hwds_bool HWDS_NAME_(pop)(HWDS_NAME * const heap, HWDS_ITEM * const item)
{
    if (heap->len == 0) return hwds_false;

    const HWDS_ITEM last_element = heap->items[heap->len - 1];
    *item = heap->items[0];
    heap->items[0] = last_element;

    heap->len--;
    
    HWDS_NAME_(heapify)(heap, 0);

    return hwds_true;
}

#ifdef HWDS_MEMS_ENABLED

HWDS_EXPORT hwds_result HWDS_NAME_(init_alloc)(
    HWDS_NAME * const heap,
    const hwds_size capacity,
    const mems_allocator * const allocator
)
{
    hwds_size required_size;

    HWDS_ENSURE(HWDS_NAME_(init)(
        HWDS_NULL,
        capacity,
        0,
        HWDS_NULL,
        &required_size
    ) == hwds_alloc);

    void * const buffer = mems_allocator_alloc(allocator, MEMS_ALIGNOF(HWDS_ITEM), required_size);
    if (buffer == HWDS_NULL) return hwds_alloc;

    HWDS_ENSURE(HWDS_NAME_(init)(
        heap,
        capacity,
        required_size,
        buffer,
        &required_size
    ) == hwds_ok);

    return hwds_ok;
}

HWDS_EXPORT void HWDS_NAME_(deinit_alloc)(
    HWDS_NAME * const heap,
    const mems_allocator * const allocator
)
{
    mems_allocator_free(allocator, heap->items);
}

#endif // HWDS_MEMS_ENABLED

#endif // HWDS_HEAP_IMPLEMENTATION

#undef HWDS_HM_DECLARATION
#undef HWDS_HM_IMPLEMENTATION

#ifdef HWDS_BTREE_DECLARATION

/*
    A persistent B-tree of items with a summary in every node (xi-editor's
    rope tree, generalized): leaves of HWDS_BTREE_LEAF_ITEMS items (at least
    half full), nodes of 4 to 8 children. Nodes are reference counted, so an
    edit makes a new tree sharing what it didn't change, and keeping an old
    one (a snapshot) costs a retain. Each node caches the summary of its items
    (HWDS_SUMMARY_OF each, combined in order by HWDS_SUMMARY_COMBINE, which
    may be non-commutative), so a prefix's summary, or the first item where a
    monotonic condition on the running summary holds, is found in O(log n).

    Configure:
        HWDS_NAME, HWDS_ITEM
        HWDS_SUMMARY                     the summary type
        HWDS_SUMMARY_IDENTITY()          the empty summary
        HWDS_SUMMARY_OF(item)            an item's (item: const HWDS_ITEM *)
        HWDS_SUMMARY_COMBINE(a, b)       a then b
        HWDS_BTREE_LEAF_ITEMS            items a leaf (default 32)

    Nodes come from a NAME_pool: a buffer the caller sizes, or grown from a
    mems_allocator. An operation reserves the most nodes it can make first;
    if the pool can't supply them it returns hwds_alloc and changes nothing.
    Functions borrow their input trees; an `out` tree is a new reference,
    released with NAME_release.
*/

#ifndef HWDS_BTREE_LEAF_ITEMS
#   define HWDS_BTREE_LEAF_ITEMS 32
#endif

typedef struct HWDS_NAME_(node) HWDS_NAME_(node);
typedef struct HWDS_NAME_(pool) HWDS_NAME_(pool);

typedef struct HWDS_NAME
{
    HWDS_NAME_(node) * root;
} HWDS_NAME;

// whether the target is within the items summarized by `with` (everything
// before and including the candidate): false then true as items are added
typedef hwds_bool (*HWDS_NAME_(predicate))(void * context, const HWDS_SUMMARY * with);

HWDS_EXPORT hwds_result HWDS_NAME_(pool_init)(
    HWDS_NAME_(pool) ** pool, hwds_size max_nodes, hwds_size buffer_len, void * buffer, hwds_size * required_size
);
HWDS_EXPORT hwds_size HWDS_NAME_(pool_nodes_used)(const HWDS_NAME_(pool) * pool);

HWDS_EXPORT hwds_result HWDS_NAME_(from_items)(HWDS_NAME_(pool) * pool, const HWDS_ITEM * items, hwds_size n, HWDS_NAME * out);
HWDS_EXPORT HWDS_NAME HWDS_NAME_(retain)(HWDS_NAME tree);
HWDS_EXPORT void HWDS_NAME_(release)(HWDS_NAME_(pool) * pool, HWDS_NAME tree);

HWDS_EXPORT hwds_size HWDS_NAME_(count)(HWDS_NAME tree);
HWDS_EXPORT HWDS_SUMMARY HWDS_NAME_(summary)(HWDS_NAME tree);
// item i (NULL past the end)
HWDS_EXPORT const HWDS_ITEM * HWDS_NAME_(get)(HWDS_NAME tree, hwds_size i);
// the summary of items [0, i)
HWDS_EXPORT HWDS_SUMMARY HWDS_NAME_(prefix)(HWDS_NAME tree, hwds_size i);
// the first item where predicate holds over everything up to and including
// it (count when none); before: the summary of the items before it
HWDS_EXPORT hwds_size HWDS_NAME_(find)(HWDS_NAME tree, HWDS_NAME_(predicate) predicate, void * context, HWDS_SUMMARY * before);

// items [i, j)
HWDS_EXPORT hwds_result HWDS_NAME_(slice)(HWDS_NAME_(pool) * pool, HWDS_NAME tree, hwds_size i, hwds_size j, HWDS_NAME * out);
HWDS_EXPORT hwds_result HWDS_NAME_(concat)(HWDS_NAME_(pool) * pool, HWDS_NAME a, HWDS_NAME b, HWDS_NAME * out);
// items [i, j) replaced by `with`'s, or by n items
HWDS_EXPORT hwds_result HWDS_NAME_(replace)(HWDS_NAME_(pool) * pool, HWDS_NAME tree, hwds_size i, hwds_size j, HWDS_NAME with, HWDS_NAME * out);
HWDS_EXPORT hwds_result HWDS_NAME_(replace_items)(
    HWDS_NAME_(pool) * pool, HWDS_NAME tree, hwds_size i, hwds_size j, const HWDS_ITEM * items, hwds_size n, HWDS_NAME * out
);

// whether the tree keeps its invariants (sizes, heights; for tests)
HWDS_EXPORT hwds_bool HWDS_NAME_(check)(HWDS_NAME tree);

#ifdef HWDS_MEMS_ENABLED
HWDS_EXPORT hwds_result HWDS_NAME_(pool_init_alloc)(HWDS_NAME_(pool) ** pool, const mems_allocator * allocator);
HWDS_EXPORT void HWDS_NAME_(pool_deinit_alloc)(HWDS_NAME_(pool) * pool, const mems_allocator * allocator);
#endif

#endif // HWDS_BTREE_DECLARATION

#ifdef HWDS_BTREE_IMPLEMENTATION

#ifndef HWDS_BTREE_LEAF_ITEMS
#   define HWDS_BTREE_LEAF_ITEMS 32
#endif
#define HWDS__BT_MIN_LEAF (HWDS_BTREE_LEAF_ITEMS / 2)
#define HWDS__BT_MIN_CHILDREN 4u
#define HWDS__BT_MAX_CHILDREN 8u
#define HWDS__BT_MAX_HEIGHT 40u
#define HWDS__BT_CHUNK 32u

struct HWDS_NAME_(node)
{
    hwds_u32 refs;
    // 0: a leaf
    hwds_u32 height;
    // items, or children
    hwds_u32 n;
    // the items under it
    hwds_size count;
    HWDS_SUMMARY summary;
    union
    {
        HWDS_ITEM items[HWDS_BTREE_LEAF_ITEMS];
        HWDS_NAME_(node) * children[HWDS__BT_MAX_CHILDREN];
    } u;
};

typedef struct HWDS_NAME_(_free)
{
    struct HWDS_NAME_(_free) * next;
} HWDS_NAME_(_free);

struct HWDS_NAME_(pool)
{
    HWDS_NAME_(_free) * free;
    hwds_size free_n;
    hwds_size used;
    // the most in use at once (for sizing pools)
    hwds_size peak;
#ifdef HWDS_MEMS_ENABLED
    const mems_allocator * allocator;
#endif
    void * chunks;
};

HWDS_EXPORT hwds_result HWDS_NAME_(pool_init)(
    HWDS_NAME_(pool) ** const pool, const hwds_size max_nodes, const hwds_size buffer_len, void * const buffer, hwds_size * const required_size
)
{
    const hwds_size header = HWDS_ALIGN_FORWARD(sizeof(HWDS_NAME_(pool)), sizeof(void *) * 2u);
    const hwds_size need = header + max_nodes * sizeof(HWDS_NAME_(node));
    if (required_size != HWDS_NULL) *required_size = need;
    if (buffer == HWDS_NULL) return hwds_ok;
    if (pool == HWDS_NULL || buffer_len < need) return hwds_alloc;
    HWDS_NAME_(pool) * const p = (HWDS_NAME_(pool) *)buffer;
    HWDS_MEMSET(p, 0, sizeof(*p));
    HWDS_NAME_(node) * const nodes = (HWDS_NAME_(node) *)((hwds_u8 *)buffer + header);
    for (hwds_size i = max_nodes; i > 0; i--)
    {
        HWDS_NAME_(_free) * const f = (HWDS_NAME_(_free) *)&nodes[i - 1u];
        f->next = p->free;
        p->free = f;
    }
    p->free_n = max_nodes;
    *pool = p;
    return hwds_ok;
}

HWDS_EXPORT hwds_size HWDS_NAME_(pool_nodes_used)(const HWDS_NAME_(pool) * const pool)
{
    return pool != HWDS_NULL ? pool->used : 0u;
}

#ifdef HWDS_MEMS_ENABLED
HWDS_EXPORT hwds_result HWDS_NAME_(pool_init_alloc)(HWDS_NAME_(pool) ** const pool, const mems_allocator * const allocator)
{
    if (pool == HWDS_NULL || allocator == HWDS_NULL) return hwds_error;
    HWDS_NAME_(pool) * const p = (HWDS_NAME_(pool) *)mems_allocator_alloc(allocator, MEMS_ALIGNOF(HWDS_NAME_(pool)), sizeof(HWDS_NAME_(pool)));
    if (p == HWDS_NULL) return hwds_alloc;
    HWDS_MEMSET(p, 0, sizeof(*p));
    p->allocator = allocator;
    *pool = p;
    return hwds_ok;
}

HWDS_EXPORT void HWDS_NAME_(pool_deinit_alloc)(HWDS_NAME_(pool) * const pool, const mems_allocator * const allocator)
{
    if (pool == HWDS_NULL) return;
    void * c = pool->chunks;
    while (c != HWDS_NULL)
    {
        void * const next = *(void **)c;
        mems_allocator_free(allocator, c);
        c = next;
    }
    mems_allocator_free(allocator, pool);
}
#endif

static hwds_bool HWDS_NAME_(_reserve)(HWDS_NAME_(pool) * const pool, const hwds_size n)
{
    while (pool->free_n < n)
    {
#ifdef HWDS_MEMS_ENABLED
        if (pool->allocator == HWDS_NULL) return hwds_false;
        const hwds_size header = HWDS_ALIGN_FORWARD(sizeof(void *), MEMS_ALIGNOF(HWDS_NAME_(node)));
        hwds_u8 * const block = (hwds_u8 *)mems_allocator_alloc(
            pool->allocator, MEMS_ALIGNOF(HWDS_NAME_(node)), header + HWDS__BT_CHUNK * sizeof(HWDS_NAME_(node))
        );
        if (block == HWDS_NULL) return hwds_false;
        *(void **)block = pool->chunks;
        pool->chunks = block;
        HWDS_NAME_(node) * const nodes = (HWDS_NAME_(node) *)(block + header);
        for (hwds_size i = HWDS__BT_CHUNK; i > 0; i--)
        {
            HWDS_NAME_(_free) * const f = (HWDS_NAME_(_free) *)&nodes[i - 1u];
            f->next = pool->free;
            pool->free = f;
        }
        pool->free_n += HWDS__BT_CHUNK;
#else
        return hwds_false;
#endif
    }
    return hwds_true;
}

static HWDS_NAME_(node) * HWDS_NAME_(_new)(HWDS_NAME_(pool) * const pool)
{
    if (pool->free == HWDS_NULL && !HWDS_NAME_(_reserve)(pool, 1u)) HWDS_ASSERT(!"hw_ds btree: the pool ran out inside an operation");
    HWDS_NAME_(_free) * const f = pool->free;
    pool->free = f->next;
    pool->free_n--;
    pool->used++;
    if (pool->used > pool->peak) pool->peak = pool->used;
    HWDS_NAME_(node) * const node = (HWDS_NAME_(node) *)f;
    node->refs = 1u;
    node->height = 0;
    node->n = 0;
    node->count = 0;
    node->summary = HWDS_SUMMARY_IDENTITY();
    return node;
}

static HWDS_NAME_(node) * HWDS_NAME_(_retain)(HWDS_NAME_(node) * const node)
{
    if (node != HWDS_NULL) node->refs++;
    return node;
}

static void HWDS_NAME_(_release)(HWDS_NAME_(pool) * const pool, HWDS_NAME_(node) * const node)
{
    if (node == HWDS_NULL || --node->refs != 0u) return;
    if (node->height > 0)
    {
        for (hwds_u32 i = 0; i < node->n; i++) HWDS_NAME_(_release)(pool, node->u.children[i]);
    }
    HWDS_NAME_(_free) * const f = (HWDS_NAME_(_free) *)node;
    f->next = pool->free;
    pool->free = f;
    pool->free_n++;
    pool->used--;
}

static void HWDS_NAME_(_leaf_sum)(HWDS_NAME_(node) * const leaf)
{
    HWDS_SUMMARY s = HWDS_SUMMARY_IDENTITY();
    for (hwds_u32 i = 0; i < leaf->n; i++) s = HWDS_SUMMARY_COMBINE(s, HWDS_SUMMARY_OF(&leaf->u.items[i]));
    leaf->summary = s;
    leaf->count = leaf->n;
}

static HWDS_NAME_(node) * HWDS_NAME_(_leaf_new)(HWDS_NAME_(pool) * const pool, const HWDS_ITEM * const items, const hwds_size n)
{
    HWDS_NAME_(node) * const leaf = HWDS_NAME_(_new)(pool);
    leaf->n = (hwds_u32)n;
    if (n > 0) HWDS_MEMCPY(leaf->u.items, items, n * sizeof(HWDS_ITEM));
    HWDS_NAME_(_leaf_sum)(leaf);
    return leaf;
}

static HWDS_NAME_(node) * HWDS_NAME_(_from_nodes)(HWDS_NAME_(pool) * const pool, HWDS_NAME_(node) * const * const children, const hwds_u32 n)
{
    if (n == 1u) return children[0];
    HWDS_NAME_(node) * const node = HWDS_NAME_(_new)(pool);
    node->height = children[0]->height + 1u;
    node->n = n;
    for (hwds_u32 i = 0; i < n; i++)
    {
        node->u.children[i] = children[i];
        node->summary = HWDS_SUMMARY_COMBINE(node->summary, children[i]->summary);
        node->count += children[i]->count;
    }
    return node;
}

static hwds_bool HWDS_NAME_(_ok)(const HWDS_NAME_(node) * const node)
{
    return node->height == 0 ? node->n >= HWDS__BT_MIN_LEAF : node->n >= HWDS__BT_MIN_CHILDREN;
}

static HWDS_NAME_(node) * HWDS_NAME_(_make_mut)(HWDS_NAME_(pool) * const pool, HWDS_NAME_(node) * const node)
{
    if (node->refs == 1u) return node;
    HWDS_NAME_(node) * copy;
    if (node->height == 0) copy = HWDS_NAME_(_leaf_new)(pool, node->u.items, node->n);
    else
    {
        copy = HWDS_NAME_(_new)(pool);
        *copy = *node;
        copy->refs = 1u;
        for (hwds_u32 i = 0; i < node->n; i++) HWDS_NAME_(_retain)(node->u.children[i]);
    }
    HWDS_NAME_(_release)(pool, node);
    return copy;
}

// leaf (owned, made unshared) with items appended; the leaf split off its end
// when they don't fit (else NULL)
static HWDS_NAME_(node) * HWDS_NAME_(_leaf_push)(HWDS_NAME_(pool) * const pool, HWDS_NAME_(node) ** const leaf, const HWDS_ITEM * const items, const hwds_size n)
{
    HWDS_NAME_(node) * const l = HWDS_NAME_(_make_mut)(pool, *leaf);
    *leaf = l;
    const hwds_size total = l->n + n;
    if (total <= HWDS_BTREE_LEAF_ITEMS)
    {
        HWDS_MEMCPY(l->u.items + l->n, items, n * sizeof(HWDS_ITEM));
        l->n = (hwds_u32)total;
        HWDS_NAME_(_leaf_sum)(l);
        return HWDS_NULL;
    }
    // (half each: both at least half full)
    const hwds_size split = total / 2u;
    HWDS_NAME_(node) * right;
    if (split >= l->n)
    {
        HWDS_MEMCPY(l->u.items + l->n, items, (split - l->n) * sizeof(HWDS_ITEM));
        right = HWDS_NAME_(_leaf_new)(pool, items + (split - l->n), total - split);
    }
    else
    {
        HWDS_ITEM tail[HWDS_BTREE_LEAF_ITEMS];
        const hwds_size from_l = l->n - split;
        HWDS_MEMCPY(tail, l->u.items + split, from_l * sizeof(HWDS_ITEM));
        right = HWDS_NAME_(_leaf_new)(pool, tail, from_l);
        HWDS_NAME_(node) * const more = right;
        HWDS_NAME_(node) * extra = HWDS_NAME_(_leaf_push)(pool, &right, items, n);
        (void)more;
        HWDS_ASSERT(extra == HWDS_NULL);
        (void)extra;
    }
    l->n = (hwds_u32)split;
    HWDS_NAME_(_leaf_sum)(l);
    return right;
}

static HWDS_NAME_(node) * HWDS_NAME_(_merge_nodes)(HWDS_NAME_(pool) * const pool, HWDS_NAME_(node) * const * const children, const hwds_u32 n)
{
    if (n <= HWDS__BT_MAX_CHILDREN) return HWDS_NAME_(_from_nodes)(pool, children, n);
    const hwds_u32 split = n - HWDS__BT_MIN_CHILDREN < HWDS__BT_MAX_CHILDREN ? n - HWDS__BT_MIN_CHILDREN : HWDS__BT_MAX_CHILDREN;
    HWDS_NAME_(node) * const both[2] = { HWDS_NAME_(_from_nodes)(pool, children, split), HWDS_NAME_(_from_nodes)(pool, children + split, n - split) };
    return HWDS_NAME_(_from_nodes)(pool, both, 2u);
}

static HWDS_NAME_(node) * HWDS_NAME_(_concat)(HWDS_NAME_(pool) * const pool, HWDS_NAME_(node) * a, HWDS_NAME_(node) * const b)
{
    if (a == HWDS_NULL) return b;
    if (b == HWDS_NULL) return a;
    const hwds_u32 ha = a->height, hb = b->height;
    HWDS_NAME_(node) * list[2u * HWDS__BT_MAX_CHILDREN];
    hwds_u32 n = 0;
    if (ha < hb)
    {
        if (ha + 1u == hb && HWDS_NAME_(_ok)(a))
        {
            list[n++] = a;
            for (hwds_u32 i = 0; i < b->n; i++) list[n++] = HWDS_NAME_(_retain)(b->u.children[i]);
            HWDS_NAME_(_release)(pool, b);
            return HWDS_NAME_(_merge_nodes)(pool, list, n);
        }
        HWDS_NAME_(node) * const joined = HWDS_NAME_(_concat)(pool, a, HWDS_NAME_(_retain)(b->u.children[0]));
        if (joined->height + 1u == hb) list[n++] = joined;
        else
        {
            for (hwds_u32 i = 0; i < joined->n; i++) list[n++] = HWDS_NAME_(_retain)(joined->u.children[i]);
            HWDS_NAME_(_release)(pool, joined);
        }
        for (hwds_u32 i = 1; i < b->n; i++) list[n++] = HWDS_NAME_(_retain)(b->u.children[i]);
        HWDS_NAME_(_release)(pool, b);
        return HWDS_NAME_(_merge_nodes)(pool, list, n);
    }
    if (ha == hb)
    {
        if (HWDS_NAME_(_ok)(a) && HWDS_NAME_(_ok)(b))
        {
            list[0] = a;
            list[1] = b;
            return HWDS_NAME_(_from_nodes)(pool, list, 2u);
        }
        if (ha == 0)
        {
            HWDS_NAME_(node) * const split = HWDS_NAME_(_leaf_push)(pool, &a, b->u.items, b->n);
            HWDS_NAME_(_release)(pool, b);
            if (split == HWDS_NULL) return a;
            list[0] = a;
            list[1] = split;
            return HWDS_NAME_(_from_nodes)(pool, list, 2u);
        }
        for (hwds_u32 i = 0; i < a->n; i++) list[n++] = HWDS_NAME_(_retain)(a->u.children[i]);
        for (hwds_u32 i = 0; i < b->n; i++) list[n++] = HWDS_NAME_(_retain)(b->u.children[i]);
        HWDS_NAME_(_release)(pool, a);
        HWDS_NAME_(_release)(pool, b);
        return HWDS_NAME_(_merge_nodes)(pool, list, n);
    }
    if (hb + 1u == ha && HWDS_NAME_(_ok)(b))
    {
        for (hwds_u32 i = 0; i < a->n; i++) list[n++] = HWDS_NAME_(_retain)(a->u.children[i]);
        list[n++] = b;
        HWDS_NAME_(_release)(pool, a);
        return HWDS_NAME_(_merge_nodes)(pool, list, n);
    }
    const hwds_u32 last = a->n - 1u;
    HWDS_NAME_(node) * const joined = HWDS_NAME_(_concat)(pool, HWDS_NAME_(_retain)(a->u.children[last]), b);
    for (hwds_u32 i = 0; i < last; i++) list[n++] = HWDS_NAME_(_retain)(a->u.children[i]);
    if (joined->height + 1u == ha) list[n++] = joined;
    else
    {
        for (hwds_u32 i = 0; i < joined->n; i++) list[n++] = HWDS_NAME_(_retain)(joined->u.children[i]);
        HWDS_NAME_(_release)(pool, joined);
    }
    HWDS_NAME_(_release)(pool, a);
    return HWDS_NAME_(_merge_nodes)(pool, list, n);
}

typedef struct HWDS_NAME_(_builder)
{
    HWDS_NAME_(pool) * pool;
    HWDS_NAME_(node) * levels[HWDS__BT_MAX_HEIGHT + 1u][HWDS__BT_MAX_CHILDREN];
    hwds_u32 counts[HWDS__BT_MAX_HEIGHT + 1u];
    hwds_u32 depth;
} HWDS_NAME_(_builder);

static HWDS_NAME_(node) * HWDS_NAME_(_pop)(HWDS_NAME_(_builder) * const b)
{
    b->depth--;
    return HWDS_NAME_(_from_nodes)(b->pool, b->levels[b->depth], b->counts[b->depth]);
}

static void HWDS_NAME_(_push)(HWDS_NAME_(_builder) * const b, HWDS_NAME_(node) * node)
{
    if (node == HWDS_NULL) return;
    for (;;)
    {
        if (b->depth == 0 || b->levels[b->depth - 1u][0]->height > node->height)
        {
            b->levels[b->depth][0] = node;
            b->counts[b->depth] = 1u;
            b->depth++;
            return;
        }
        if (b->levels[b->depth - 1u][0]->height < node->height)
        {
            node = HWDS_NAME_(_concat)(b->pool, HWDS_NAME_(_pop)(b), node);
            continue;
        }
        HWDS_NAME_(node) ** const tos = b->levels[b->depth - 1u];
        hwds_u32 * const count = &b->counts[b->depth - 1u];
        HWDS_NAME_(node) ** const last = &tos[*count - 1u];
        if (HWDS_NAME_(_ok)(*last) && HWDS_NAME_(_ok)(node)) tos[(*count)++] = node;
        else if (node->height == 0)
        {
            HWDS_NAME_(node) * const split = HWDS_NAME_(_leaf_push)(b->pool, last, node->u.items, node->n);
            HWDS_NAME_(_release)(b->pool, node);
            if (split != HWDS_NULL) tos[(*count)++] = split;
        }
        else
        {
            HWDS_NAME_(node) * const prev = *last;
            (*count)--;
            HWDS_NAME_(node) * list[2u * HWDS__BT_MAX_CHILDREN];
            hwds_u32 n = 0;
            for (hwds_u32 i = 0; i < prev->n; i++) list[n++] = HWDS_NAME_(_retain)(prev->u.children[i]);
            for (hwds_u32 i = 0; i < node->n; i++) list[n++] = HWDS_NAME_(_retain)(node->u.children[i]);
            HWDS_NAME_(_release)(b->pool, prev);
            HWDS_NAME_(_release)(b->pool, node);
            if (n <= HWDS__BT_MAX_CHILDREN) tos[(*count)++] = HWDS_NAME_(_from_nodes)(b->pool, list, n);
            else
            {
                const hwds_u32 split = n - HWDS__BT_MIN_CHILDREN < HWDS__BT_MAX_CHILDREN ? n - HWDS__BT_MIN_CHILDREN : HWDS__BT_MAX_CHILDREN;
                tos[(*count)++] = HWDS_NAME_(_from_nodes)(b->pool, list, split);
                tos[(*count)++] = HWDS_NAME_(_from_nodes)(b->pool, list + split, n - split);
            }
        }
        if (*count < HWDS__BT_MAX_CHILDREN) return;
        node = HWDS_NAME_(_pop)(b);
    }
}

static void HWDS_NAME_(_push_items)(HWDS_NAME_(_builder) * const b, const HWDS_ITEM * items, hwds_size n)
{
    while (n > 0)
    {
        // (full leaves, the last at least half full where it can be)
        hwds_size k = n <= HWDS_BTREE_LEAF_ITEMS ? n : (n < HWDS_BTREE_LEAF_ITEMS + HWDS__BT_MIN_LEAF ? n - HWDS__BT_MIN_LEAF : HWDS_BTREE_LEAF_ITEMS);
        HWDS_NAME_(_push)(b, HWDS_NAME_(_leaf_new)(b->pool, items, k));
        items += k;
        n -= k;
    }
}

static void HWDS_NAME_(_push_slice)(HWDS_NAME_(_builder) * const b, HWDS_NAME_(node) * const node, const hwds_size start, const hwds_size end)
{
    if (start >= end) return;
    if (start == 0 && end == node->count)
    {
        HWDS_NAME_(_push)(b, HWDS_NAME_(_retain)(node));
        return;
    }
    if (node->height == 0)
    {
        HWDS_NAME_(_push)(b, HWDS_NAME_(_leaf_new)(b->pool, node->u.items + start, end - start));
        return;
    }
    hwds_size offset = 0;
    for (hwds_u32 i = 0; i < node->n && offset < end; i++)
    {
        HWDS_NAME_(node) * const child = node->u.children[i];
        const hwds_size len = child->count;
        const hwds_size s = start > offset ? start - offset : 0u;
        const hwds_size e = end - offset < len ? end - offset : len;
        if (s < e) HWDS_NAME_(_push_slice)(b, child, s, e);
        offset += len;
    }
}

static HWDS_NAME_(node) * HWDS_NAME_(_build)(HWDS_NAME_(_builder) * const b)
{
    if (b->depth == 0) return HWDS_NULL;
    HWDS_NAME_(node) * node = HWDS_NAME_(_pop)(b);
    while (b->depth > 0) node = HWDS_NAME_(_concat)(b->pool, HWDS_NAME_(_pop)(b), node);
    return node;
}

static hwds_u32 HWDS_NAME_(_height)(const HWDS_NAME_(node) * const node)
{
    return node != HWDS_NULL ? node->height : 0u;
}

// the most nodes an edit of trees of height h making n new items can make
// at once (generous: as ropez's)
static hwds_size HWDS_NAME_(_worst)(const hwds_u32 h, const hwds_size n)
{
    hwds_size leaves = n / HWDS__BT_MIN_LEAF + 1u, nodes = leaves + 2u;
    hwds_u32 height = h;
    while (leaves > 1u)
    {
        leaves = (leaves + 1u) / 2u;
        nodes += leaves;
        height++;
    }
    return nodes + 8u * ((hwds_size)height + 2u);
}

HWDS_EXPORT hwds_result HWDS_NAME_(from_items)(HWDS_NAME_(pool) * const pool, const HWDS_ITEM * const items, const hwds_size n, HWDS_NAME * const out)
{
    if (pool == HWDS_NULL || out == HWDS_NULL || (items == HWDS_NULL && n > 0)) return hwds_error;
    if (!HWDS_NAME_(_reserve)(pool, HWDS_NAME_(_worst)(0, n))) return hwds_alloc;
    HWDS_NAME_(_builder) b;
    b.pool = pool;
    b.depth = 0;
    HWDS_NAME_(_push_items)(&b, items, n);
    out->root = HWDS_NAME_(_build)(&b);
    return hwds_ok;
}

HWDS_EXPORT HWDS_NAME HWDS_NAME_(retain)(const HWDS_NAME tree)
{
    HWDS_NAME_(_retain)(tree.root);
    return tree;
}

HWDS_EXPORT void HWDS_NAME_(release)(HWDS_NAME_(pool) * const pool, const HWDS_NAME tree)
{
    if (pool != HWDS_NULL) HWDS_NAME_(_release)(pool, tree.root);
}

HWDS_EXPORT hwds_size HWDS_NAME_(count)(const HWDS_NAME tree)
{
    return tree.root != HWDS_NULL ? tree.root->count : 0u;
}

HWDS_EXPORT HWDS_SUMMARY HWDS_NAME_(summary)(const HWDS_NAME tree)
{
    if (tree.root == HWDS_NULL) return HWDS_SUMMARY_IDENTITY();
    return tree.root->summary;
}

HWDS_EXPORT const HWDS_ITEM * HWDS_NAME_(get)(const HWDS_NAME tree, hwds_size i)
{
    const HWDS_NAME_(node) * node = tree.root;
    if (node == HWDS_NULL || i >= node->count) return HWDS_NULL;
    while (node->height > 0)
    {
        hwds_u32 k = 0;
        for (; k + 1u < node->n && i >= node->u.children[k]->count; k++) i -= node->u.children[k]->count;
        node = node->u.children[k];
    }
    return &node->u.items[i];
}

HWDS_EXPORT HWDS_SUMMARY HWDS_NAME_(prefix)(const HWDS_NAME tree, hwds_size i)
{
    HWDS_SUMMARY s = HWDS_SUMMARY_IDENTITY();
    const HWDS_NAME_(node) * node = tree.root;
    if (node == HWDS_NULL) return s;
    if (i >= node->count) return node->summary;
    while (node->height > 0)
    {
        hwds_u32 k = 0;
        for (; k + 1u < node->n && i >= node->u.children[k]->count; k++)
        {
            i -= node->u.children[k]->count;
            s = HWDS_SUMMARY_COMBINE(s, node->u.children[k]->summary);
        }
        node = node->u.children[k];
    }
    for (hwds_size k = 0; k < i; k++) s = HWDS_SUMMARY_COMBINE(s, HWDS_SUMMARY_OF(&node->u.items[k]));
    return s;
}

HWDS_EXPORT hwds_size HWDS_NAME_(find)(const HWDS_NAME tree, const HWDS_NAME_(predicate) predicate, void * const context, HWDS_SUMMARY * const before)
{
    HWDS_SUMMARY s = HWDS_SUMMARY_IDENTITY();
    hwds_size index = 0;
    const HWDS_NAME_(node) * node = tree.root;
    if (node == HWDS_NULL || !predicate(context, &node->summary))
    {
        if (before != HWDS_NULL) *before = node != HWDS_NULL ? node->summary : s;
        return node != HWDS_NULL ? node->count : 0u;
    }
    while (node->height > 0)
    {
        hwds_u32 k = 0;
        for (; k + 1u < node->n; k++)
        {
            const HWDS_SUMMARY with = HWDS_SUMMARY_COMBINE(s, node->u.children[k]->summary);
            if (predicate(context, &with)) break;
            s = with;
            index += node->u.children[k]->count;
        }
        node = node->u.children[k];
    }
    for (hwds_u32 k = 0; k < node->n; k++)
    {
        const HWDS_SUMMARY with = HWDS_SUMMARY_COMBINE(s, HWDS_SUMMARY_OF(&node->u.items[k]));
        if (predicate(context, &with)) break;
        s = with;
        index++;
    }
    if (before != HWDS_NULL) *before = s;
    return index;
}

HWDS_EXPORT hwds_result HWDS_NAME_(slice)(HWDS_NAME_(pool) * const pool, const HWDS_NAME tree, hwds_size i, hwds_size j, HWDS_NAME * const out)
{
    if (pool == HWDS_NULL || out == HWDS_NULL) return hwds_error;
    const hwds_size n = HWDS_NAME_(count)(tree);
    if (j > n) j = n;
    if (i > j) i = j;
    if (!HWDS_NAME_(_reserve)(pool, HWDS_NAME_(_worst)(HWDS_NAME_(_height)(tree.root), 0))) return hwds_alloc;
    HWDS_NAME_(_builder) b;
    b.pool = pool;
    b.depth = 0;
    if (tree.root != HWDS_NULL) HWDS_NAME_(_push_slice)(&b, tree.root, i, j);
    out->root = HWDS_NAME_(_build)(&b);
    return hwds_ok;
}

HWDS_EXPORT hwds_result HWDS_NAME_(concat)(HWDS_NAME_(pool) * const pool, const HWDS_NAME a, const HWDS_NAME b, HWDS_NAME * const out)
{
    if (pool == HWDS_NULL || out == HWDS_NULL) return hwds_error;
    const hwds_u32 h = HWDS_NAME_(_height)(a.root) > HWDS_NAME_(_height)(b.root) ? HWDS_NAME_(_height)(a.root) : HWDS_NAME_(_height)(b.root);
    if (!HWDS_NAME_(_reserve)(pool, HWDS_NAME_(_worst)(h, 0))) return hwds_alloc;
    out->root = HWDS_NAME_(_concat)(pool, HWDS_NAME_(_retain)(a.root), HWDS_NAME_(_retain)(b.root));
    return hwds_ok;
}

static hwds_result HWDS_NAME_(_replace)(
    HWDS_NAME_(pool) * const pool, const HWDS_NAME tree, hwds_size i, hwds_size j, const HWDS_NAME with, const HWDS_ITEM * const items,
    const hwds_size n, HWDS_NAME * const out
)
{
    if (pool == HWDS_NULL || out == HWDS_NULL || (items == HWDS_NULL && n > 0)) return hwds_error;
    const hwds_size total = HWDS_NAME_(count)(tree);
    if (j > total) j = total;
    if (i > j) i = j;
    const hwds_u32 h = HWDS_NAME_(_height)(tree.root) > HWDS_NAME_(_height)(with.root) ? HWDS_NAME_(_height)(tree.root) : HWDS_NAME_(_height)(with.root);
    if (!HWDS_NAME_(_reserve)(pool, 2u * HWDS_NAME_(_worst)(h + 1u, n))) return hwds_alloc;
    HWDS_NAME_(_builder) b;
    b.pool = pool;
    b.depth = 0;
    if (tree.root != HWDS_NULL) HWDS_NAME_(_push_slice)(&b, tree.root, 0, i);
    if (with.root != HWDS_NULL) HWDS_NAME_(_push)(&b, HWDS_NAME_(_retain)(with.root));
    HWDS_NAME_(_push_items)(&b, items, n);
    if (tree.root != HWDS_NULL) HWDS_NAME_(_push_slice)(&b, tree.root, j, total);
    out->root = HWDS_NAME_(_build)(&b);
    return hwds_ok;
}

HWDS_EXPORT hwds_result HWDS_NAME_(replace)(HWDS_NAME_(pool) * const pool, const HWDS_NAME tree, const hwds_size i, const hwds_size j, const HWDS_NAME with, HWDS_NAME * const out)
{
    return HWDS_NAME_(_replace)(pool, tree, i, j, with, HWDS_NULL, 0, out);
}

HWDS_EXPORT hwds_result HWDS_NAME_(replace_items)(
    HWDS_NAME_(pool) * const pool, const HWDS_NAME tree, const hwds_size i, const hwds_size j, const HWDS_ITEM * const items, const hwds_size n,
    HWDS_NAME * const out
)
{
    const HWDS_NAME none = { HWDS_NULL };
    return HWDS_NAME_(_replace)(pool, tree, i, j, none, items, n, out);
}

static hwds_bool HWDS_NAME_(_check)(const HWDS_NAME_(node) * const node, const hwds_bool root)
{
    if (node->height == 0)
    {
        if (node->n == 0 || node->n > HWDS_BTREE_LEAF_ITEMS || node->count != node->n) return hwds_false;
        return root || node->n >= HWDS__BT_MIN_LEAF;
    }
    if (node->n < 2u || node->n > HWDS__BT_MAX_CHILDREN || (!root && node->n < HWDS__BT_MIN_CHILDREN)) return hwds_false;
    hwds_size count = 0;
    for (hwds_u32 i = 0; i < node->n; i++)
    {
        const HWDS_NAME_(node) * const child = node->u.children[i];
        if (child == HWDS_NULL || child->height + 1u != node->height || child->refs == 0u) return hwds_false;
        if (!HWDS_NAME_(_check)(child, hwds_false)) return hwds_false;
        count += child->count;
    }
    return count == node->count;
}

HWDS_EXPORT hwds_bool HWDS_NAME_(check)(const HWDS_NAME tree)
{
    return tree.root == HWDS_NULL || HWDS_NAME_(_check)(tree.root, hwds_true);
}

#undef HWDS__BT_MIN_LEAF
#undef HWDS__BT_MIN_CHILDREN
#undef HWDS__BT_MAX_CHILDREN
#undef HWDS__BT_MAX_HEIGHT
#undef HWDS__BT_CHUNK

#endif // HWDS_BTREE_IMPLEMENTATION


#undef HWDS_HEAP_DECLARATION
#undef HWDS_HEAP_IMPLEMENTATION

#undef HWDS_LIST_DECLARATION
#undef HWDS_LIST_IMPLEMENTATION

#undef HWDS_SEGMENT_LIST_DECLARATION
#undef HWDS_SEGMENT_LIST_IMPLEMENTATION

#undef HWDS_SLOT_MAP_DECLARATION
#undef HWDS_SLOT_MAP_IMPLEMENTATION

#undef HWDS_BTREE_DECLARATION
#undef HWDS_BTREE_IMPLEMENTATION
#undef HWDS_SUMMARY
#undef HWDS_SUMMARY_IDENTITY
#undef HWDS_SUMMARY_OF
#undef HWDS_SUMMARY_COMBINE
#undef HWDS_BTREE_LEAF_ITEMS


#undef HWDS_NAME
#undef HWDS_ITEM
#undef HWDS_KEY
#undef HWDS_VALUE
#undef HWDS_HASH
#undef HWDS_EQUAL
#undef HWDS_COMPARE
#undef HWDS_SEGMENTS
#undef HWDS_SKIP_SEGMENTS

#ifndef HWDS_LICENSE
#define HWDS_LICENSE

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

#endif // HWDS_LICENSE
