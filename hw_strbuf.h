// Copyright (C) 2026 Hollin Wilkins
// SPDX-License-Identifier: Zlib

#ifndef HWSB_H
#define HWSB_H

/*

hw_strbuf.h v0.1.0 - basic string buffer
by Hollin Wilkins

SECURITY
    This library provides NO SECURITY GUARANTEES whatsoever.

WHAT DOES THIS LIBRARY DO?
    Allows for easily building strings.

COMPILING & LINKING
    This library requires C99, though it may be refactored to support C89 in the future.

    In one C/C++ file that includes this file, do this:
        #define HWSB_IMPLEMENTATION
    before the include, that will create the implementation in that file.

    If you also do this:
        #define HWSB_STATIC
    then all of the functions will be declared as static.

    If you do this:
        #define HWSB_NO_CRT
    then we do not use the C standard library.

CONFIGURATION
    HWSB_STATIC           - make all symbols static
    HWSB_NO_CRT           - disable all C standard library dependencies
    HWSB_MEMCPY           - override memcpy
    HWSB_STRLEN           - override strlen
    HWSB_NULL             - override null pointer value
    HWSB_MEMS_ENABLED     - enable hw_mems.h integration for alloc functions
*/

#ifndef hwsb_size
#   if defined(__SIZE_TYPE__)
#       define hwsb_size __SIZE_TYPE__
#   elif defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || \
    defined(__LP64__) || defined(_LP64) || (defined(__WORDSIZE) && __WORDSIZE == 64)
#       define hwsb_size unsigned long long
#   elif defined(__i386__) || defined(_M_IX86) || defined(__arm__) || \
    defined(__ILP32__) || (defined(__WORDSIZE) && __WORDSIZE == 32)
#       define hwsb_size unsigned int
#   else
#       define hwsb_size unsigned long
#   endif
#endif

#ifndef hwsb_u8
#   define hwsb_u8 unsigned char
#endif
#ifndef hwsb_u32
#   define hwsb_u32 unsigned
#endif
#ifndef hwsb_bool
#   define hwsb_bool int
#endif
#ifndef hwsb_true
#   define hwsb_true 1
#endif
#ifndef hwsb_false
#   define hwsb_false 0
#endif
#ifndef HWSB_NULL
#   define HWSB_NULL 0
#endif

#ifndef HWSB_EXPORT
#   ifdef HWSB_STATIC
#       define HWSB_EXPORT static
#   else
#       ifdef __cplusplus
#           define HWSB_EXPORT extern "C"
#       else
#           define HWSB_EXPORT extern
#       endif
#   endif
#endif

#ifdef _MSC_VER
#   define HWSB_INLINE static __forceinline
#   define HWSB_NOINLINE static __declspec(noinline)
#   define HWSB_ALIGNOF __alignof
#else
#   ifdef __has_attribute
#       if __has_attribute(always_inline)
#           define HWSB_INLINE static inline __attribute__((always_inline))
#       endif
#       if __has_attribute(noinline)
#           define HWSB_NOINLINE static __attribute__((noinline))
#       endif
#   endif
#   define HWSB_ALIGNOF __alignof__
#endif

#ifndef HWSB_INLINE
#   define HWSB_INLINE static inline
#endif

#ifndef HWSB_NO_CRT
#   ifndef HWSB_MEMCPY
#       include <string.h>
#       define HWSB_MEMCPY(dst, src, size) memcpy(dst, src, size)
#   endif
#   ifndef HWSB_STRLEN
#       include <string.h>
#       define HWSB_STRLEN(str) strlen(str)
#   endif
#else
#   ifndef HWSB_MEMCPY
#       define HWSB_MEMCPY(dst, src, size) do { \
    for (hwsb_size hwsb__memcpy_i = 0; hwsb__memcpy_i < size; hwsb__memcpy_i++) \
        { ((hwsb_u8 *)dst)[hwsb__memcpy_i] = ((hwsb_u8 *)src)[hwsb__memcpy_i]; } \
} while (0)
#   endif
#   ifndef HWSB_STRLEN
HWSB_INLINE hwsb_size hwsb__strlen(const char * str)
{
    hwsb_size size = 0;
    char * cur = str;
    while (*cur != 0)
    {
        cur++;
        size++;
    }

    return size;
}
#   define HWSB_STRLEN(str) hwsb__strlen(str)
#   endif
#endif

#if defined(MEMS_H) && !defined(HWSB_MEMS_DISABLED)
#   define HWSB_MEMS_ENABLED
#endif

#ifdef HWSB_MEMS_ENABLED

#include "hw_mems.h"

#endif // HWSB_MEMS_ENABLED

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hwsb_buffer
{
    hwsb_size capacity;
    hwsb_size len;
    char * buffer;
} hwsb_buffer;

HWSB_EXPORT void hwsb_buffer_init(
    hwsb_buffer * sbuf,
    hwsb_size buffer_len,
    char * buffer
);

HWSB_EXPORT hwsb_bool hwsb_buffer_move(
    hwsb_buffer * sbuf,
    hwsb_size buffer_len,
    char * buffer
);

HWSB_EXPORT hwsb_bool hwsb_buffer_append(
    hwsb_buffer * sbuf,
    const char * data,
    hwsb_size * required_size
);

HWSB_EXPORT hwsb_bool hwsb_buffer_nappend(
    hwsb_buffer * sbuf,
    const char * data,
    hwsb_size n,
    hwsb_size * required_size
);

HWSB_EXPORT const char * hwsb_buffer_finish(hwsb_buffer * sbuf);

#ifdef HWSB_MEMS_ENABLED

HWSB_EXPORT hwsb_bool hwsb_buffer_append_alloc(
    hwsb_buffer * sbuf,
    const mems_allocator * allocator,
    const char * data
);

HWSB_EXPORT hwsb_bool hwsb_buffer_nappend_alloc(
    hwsb_buffer * sbuf,
    const mems_allocator * allocator,
    hwsb_size n,
    const char * data
);

#endif // HWSB_MEMS_ENABLED

#ifdef __cplusplus
}
#endif

#endif // STRBUF

#ifdef HWSB_IMPLEMENTATION
#ifndef HWSB_IMPLEMENTED
#define HWSB_IMPLEMENTED

HWSB_EXPORT void hwsb_buffer_init(
    hwsb_buffer * const sbuf,
    const hwsb_size buffer_len,
    char * const buffer
)
{
    sbuf->len = 0;
    sbuf->capacity = buffer_len;
    sbuf->buffer = buffer;
}

HWSB_EXPORT hwsb_bool hwsb_buffer_move(
    hwsb_buffer * const sbuf,
    const hwsb_size buffer_len,
    char * const buffer
)
{
    if (buffer_len < sbuf->capacity) return hwsb_false;
    HWSB_MEMCPY(buffer, sbuf->buffer, sbuf->len * sizeof(char));
    sbuf->capacity = buffer_len;
    sbuf->buffer = buffer;

    return hwsb_true;
}

HWSB_EXPORT hwsb_bool hwsb_buffer_append(
    hwsb_buffer * const sbuf,
    const char * const data,
    hwsb_size * const required_size
)
{
    const hwsb_size n = HWSB_STRLEN(data);
    return hwsb_buffer_nappend(sbuf, data, n, required_size);
}

HWSB_EXPORT hwsb_bool hwsb_buffer_nappend(
    hwsb_buffer * const sbuf,
    const char * const data,
    const hwsb_size n,
    hwsb_size * const required_size
)
{
    *required_size = sbuf->len + n + 1;

    if (*required_size > sbuf->capacity) return hwsb_false;
    HWSB_MEMCPY(sbuf->buffer + sbuf->len, data, n);
    sbuf->len += n;

    return hwsb_true;
}

HWSB_EXPORT const char * hwsb_buffer_finish(hwsb_buffer * const sbuf)
{
    sbuf->buffer[sbuf->len] = 0;
    return sbuf->buffer;
}

#ifdef HWSB_MEMS_ENABLED

HWSB_EXPORT hwsb_bool hwsb_buffer_append_alloc(
    hwsb_buffer * const sbuf,
    const mems_allocator * const allocator,
    const char * const data
)
{
    return hwsb_buffer_nappend_alloc(
        sbuf,
        allocator,
        HWSB_STRLEN(data),
        data
    );
}

HWSB_EXPORT hwsb_bool hwsb_buffer_nappend_alloc(
    hwsb_buffer * const sbuf,
    const mems_allocator * const allocator,
    const hwsb_size n,
    const char * const data
)
{
    hwsb_size required_size;
    if (!hwsb_buffer_nappend(sbuf, data, n, &required_size))
    {
        char * const new_buffer = (char *)mems_allocator_alloc(
            allocator,
            MEMS_ALIGNOF(char),
            required_size * sizeof(char)
        );
        if (new_buffer == HWSB_NULL) return hwsb_false;

        if (!hwsb_buffer_move(sbuf, required_size, new_buffer)) return hwsb_false;
    }

    return hwsb_buffer_nappend(sbuf, data, n, &required_size);
}

#endif // HWSB_MEMS_ENABLED

#endif
#endif

#ifndef HWSB_LICENSE
#define HWSB_LICENSE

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

#endif // HWSB_LICENSE
