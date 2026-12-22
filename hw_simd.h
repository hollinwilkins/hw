// Copyright (C) 2026 Hollin Wilkins
// SPDX-License-Identifier: Zlib

#ifndef HWSIMD_H
#define HWSIMD_H

/*

hw_simd.h v0.1.0 - SIMD instructions with scalar fallbacks
by Hollin Wilkins

SECURITY
    This library provides NO SECURITY GUARANTEES whatsoever.

WHAT DOES THIS LIBRARY DO?
    Single instruction, multiple data (SIMD) is a parallelization technique
    that modern hardware leverages to perform a single operation on multiple values
    at once. This can drastically improve performance for procedures that can
    be parallelized. Different CPU architectures have different SIMD libraries and
    support, but can generally perform the same tasks.

    This library provides a set of commonly-used SIMD functions and abstracts them
    over CPU architecture and SIMD availability.

COMPILING & LINKING
    This library is entirely made of inline functions. Just include this file!

CONFIGURATION
    HWSIMD_ENABLED     - enable SIMD intrinsics, auto-detects NEON/WASM/SSE4.1
    HWSIMD_STATIC         - make all symbols static
    HWSIMD_NO_CRT         - disable all C standard library dependencies
    HWSIMD_NO_ASSERT      - disable HWSIMD_ASSERT checks
    HWSIMD_ASSERT         - override the assertion macro
    HWSIMD_FMAF           - override fmaf
    HWSIMD_MAXF           - override fmaxf
    HWSIMD_MINF           - override fminf
    HWSIMD_FABSF          - override fabsf, required when setting HWSIMD_NO_CRT
    HWSIMD_MEMCPY         - override memcpy (a byte loop with HWSIMD_NO_CRT)
*/

#ifndef HWSIMD_NO_CRT
#   include <assert.h>
#   include <math.h>
#   include <string.h>
#endif

#ifndef hwsimd_u16
#   define hwsimd_u16 unsigned short
#endif
#ifndef hwsimd_u32
#   define hwsimd_u32 unsigned int
#endif
#ifndef hwsimd_i32
#   define hwsimd_i32 int
#endif

#ifndef HWSIMD_EXPORT
#   ifdef HWSIMD_STATIC
#       define HWSIMD_EXPORT static
#   else
#       ifdef __cplusplus
#           define HWSIMD_EXPORT extern "C"
#       else
#           define HWSIMD_EXPORT extern
#       endif
#   endif
#endif

#ifdef _MSC_VER
#   define HWSIMD_INLINE static __forceinline
#   define HWSIMD_NOINLINE static __declspec(noinline)
#   define HWSIMD_ALIGNOF __alignof
#else
#   ifdef __has_attribute
#       if __has_attribute(always_inline)
#           define HWSIMD_INLINE static inline __attribute__((always_inline))
#       endif
#       if __has_attribute(noinline)
#           define HWSIMD_NOINLINE static __attribute__((noinline))
#       endif
#   endif
#   define HWSIMD_ALIGNOF __alignof__
#endif

#ifndef HWSIMD_INLINE
#   define HWSIMD_INLINE static inline
#endif

#ifndef HWSIMD_NO_CRT
#   ifndef HWSIMD_ASSERT
#       if !defined(HWSIMD_NO_ASSERT) && !defined(NDEBUG)
#           include <assert.h>
#           define HWSIMD_ASSERT(condition) assert(condition)
#       else
#           define HWSIMD_ASSERT(condition) ((void)condition)
#       endif
#   endif
#   ifndef HWSIMD_MEMCPY
#       define HWSIMD_MEMCPY(dst, src, size) memcpy(dst, src, size)
#   endif
#else
#   ifndef HWSIMD_ASSERT
#       define HWSIMD_ASSERT(condition) ((void)condition)
#   endif
#   ifndef HWSIMD_MEMCPY
HWSIMD_INLINE void hwsimd__memcpy(void * const dst, const void * const src, const unsigned long size) {
    for (unsigned long i = 0; i < size; i++) ((unsigned char *)dst)[i] = ((const unsigned char *)src)[i];
}
#       define HWSIMD_MEMCPY(dst, src, size) hwsimd__memcpy(dst, src, size)
#   endif
#endif

#if defined(HWSIMD_ENABLED)
#   if defined(__ARM_NEON) || defined(__ARM_NEON__)
#       define HWSIMD_NEON 1
#       include <arm_neon.h>
#   elif defined(__EMSCRIPTEN__) && defined(__wasm_simd128__)
#       define HWSIMD_WASM 1
#       include <wasm_simd128.h>
#   elif defined(__SSE4_1__)
#      define HWSIMD_SSE 1
#      if defined(__FMA__)
#          define HWSIMD_FMA 1
#      endif
#      include <immintrin.h>
#   endif
#endif

#if defined(__GNUC__) || defined(__clang__)
#define HWSIMD_UNUSED __attribute__((unused))
#else
#define HWSIMD_UNUSED
#endif

#ifdef __cplusplus
extern "C" {
#endif

#if defined(HWSIMD_NEON)
    typedef float16x4_t hwsimd_f16x4;
    typedef float32x4_t hwsimd_f32x4;
    typedef uint32x4_t hwsimd_u32x4;
#elif defined(HWSIMD_WASM)
    typedef v128_t hwsimd_f32x4;
    typedef v128_t hwsimd_f16x4;
    typedef v128_t hwsimd_u32x4;
#elif defined(HWSIMD_SSE)
    typedef __m128 hwsimd_f32x4;
    typedef __m128i hwsimd_f16x4;
    typedef __m128i hwsimd_u32x4;
#else
    typedef struct hwsimd_f32x4
    {
        float v[4];
    } hwsimd_f32x4;

    typedef struct hwsimd_f16x4
    {
        hwsimd_u16 v[4];
    } hwsimd_f16x4;

    typedef struct hwsimd_u32x4
    {
        hwsimd_u32 v[4];
    } hwsimd_u32x4;
#endif

HWSIMD_INLINE hwsimd_u16 hwsimd_float_to_half(float value)
{
    hwsimd_u32 x;
    HWSIMD_MEMCPY(&x, &value, 4);
    const hwsimd_u32 sign = (x >> 16) & 0x8000u;
    const hwsimd_u32 abs = x & 0x7FFFFFFFu;

    if (abs >= 0x7F800000u)
    {
        if (abs == 0x7F800000u) return (hwsimd_u16)(sign | 0x7C00u);
        return (hwsimd_u16)(sign | 0x7E00u | ((abs >> 13) & 0x03FFu));
    }

    if (abs >= 0x477FF000u) return (hwsimd_u16)(sign | 0x7C00u);

    if (abs >= 0x38800000u)
    {
        const hwsimd_u32 rounded = abs + 0x0FFFu + ((abs >> 13) & 1u);
        return (hwsimd_u16)(sign | ((rounded - 0x38000000u) >> 13));
    }

    if (abs <= 0x33000000u) return (hwsimd_u16)sign;

    const hwsimd_u32 exponent = abs >> 23;
    const hwsimd_u32 mant = (abs & 0x007FFFFFu) | 0x00800000u;
    const hwsimd_u32 shift = 126u - exponent; // 14..24
    hwsimd_u32 half = mant >> shift;
    const hwsimd_u32 rest = mant & ((1u << shift) - 1u);
    const hwsimd_u32 halfway = 1u << (shift - 1u);
    if (rest > halfway || (rest == halfway && (half & 1u))) half++;

    return (hwsimd_u16)(sign | half);
}

HWSIMD_INLINE float hwsimd_half_to_float(hwsimd_u16 value)
{
    const hwsimd_u32 sign = (hwsimd_u32)(value & 0x8000u) << 16;
    hwsimd_u32 exponent = (value >> 10) & 0x1Fu;
    hwsimd_u32 mant = value & 0x03FFu;

    hwsimd_u32 x;
    if (exponent == 0x1Fu)
    {
        x = mant == 0 ? sign | 0x7F800000u : sign | 0x7FC00000u | (mant << 13);
    }
    else if (exponent != 0)
    {
        x = sign | ((exponent + 127u - 15u) << 23) | (mant << 13);
    }
    else if (mant == 0)
    {
        x = sign;
    }
    else
    {
        exponent = 127u - 14u;
        while ((mant & 0x0400u) == 0)
        {
            mant <<= 1;
            exponent--;
        }
        x = sign | (exponent << 23) | ((mant & 0x03FFu) << 13);
    }

    float result;
    HWSIMD_MEMCPY(&result, &x, 4);
    return result;
}

#if defined(HWSIMD_NEON)

HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_load(const float p[4]) { return (hwsimd_f32x4)vld1q_f32(p); }
HWSIMD_INLINE void hwsimd_f32x4_store(float p[4], const hwsimd_f32x4 v) { vst1q_f32(p, v); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_splat(const float s) { return (hwsimd_f32x4)vdupq_n_f32(s); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_set(const float a, const float b, const float c, const float d) { return (hwsimd_f32x4){ a, b, c, d }; }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_add(const hwsimd_f32x4 a, const hwsimd_f32x4 b) { return (hwsimd_f32x4)vaddq_f32(a, b); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_sub(const hwsimd_f32x4 a, const hwsimd_f32x4 b) { return (hwsimd_f32x4)vsubq_f32(a, b); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_mul(const hwsimd_f32x4 a, const hwsimd_f32x4 b) { return (hwsimd_f32x4)vmulq_f32(a, b); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_muladd(const hwsimd_f32x4 a, const hwsimd_f32x4 b, const hwsimd_f32x4 c) { return (hwsimd_f32x4)vmlaq_f32(c, a, b); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_max(const hwsimd_f32x4 a, const hwsimd_f32x4 b) { return (hwsimd_f32x4)vmaxq_f32(a, b); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_min(const hwsimd_f32x4 a, const hwsimd_f32x4 b) { return (hwsimd_f32x4)vminq_f32(a, b); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_safemax(const hwsimd_f32x4 a, const hwsimd_f32x4 b) { return (hwsimd_f32x4)vmaxnmq_f32(a, b); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_safemin(const hwsimd_f32x4 a, const hwsimd_f32x4 b) { return (hwsimd_f32x4)vminnmq_f32(a, b); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_abs(const hwsimd_f32x4 a) { return (hwsimd_f32x4)vabsq_f32(a); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_floor(const hwsimd_f32x4 a) { return (hwsimd_f32x4)vrndmq_f32(a); }

HWSIMD_INLINE hwsimd_f16x4 hwsimd_f16x4_load(const hwsimd_u16 p[4]) { return vld1_f16((const __fp16 *)p); }
HWSIMD_INLINE void hwsimd_f16x4_store(hwsimd_u16 p[4], const hwsimd_f16x4 v) { vst1_f16((__fp16 *)p, v); }

#elif defined(HWSIMD_WASM)

HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_load(const float p[4]) { return (hwsimd_f32x4)wasm_v128_load(p); }
HWSIMD_INLINE void hwsimd_f32x4_store(float p[4], const hwsimd_f32x4 v) { wasm_v128_store(p, v); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_splat(const float s) { return (hwsimd_f32x4)wasm_f32x4_splat(s); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_set(const float a, const float b, const float c, const float d) { return (hwsimd_f32x4)wasm_f32x4_make(a, b, c, d); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_add(const hwsimd_f32x4 a, const hwsimd_f32x4 b) { return (hwsimd_f32x4)wasm_f32x4_add(a, b); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_sub(const hwsimd_f32x4 a, const hwsimd_f32x4 b) { return (hwsimd_f32x4)wasm_f32x4_sub(a, b); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_mul(const hwsimd_f32x4 a, const hwsimd_f32x4 b) { return (hwsimd_f32x4)wasm_f32x4_mul(a, b); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_muladd(const hwsimd_f32x4 a, const hwsimd_f32x4 b, const hwsimd_f32x4 c) { return (hwsimd_f32x4)wasm_f32x4_add(wasm_f32x4_mul(a, b), c); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_max(const hwsimd_f32x4 a, const hwsimd_f32x4 b) { return (hwsimd_f32x4)wasm_f32x4_max(a, b); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_min(const hwsimd_f32x4 a, const hwsimd_f32x4 b) { return (hwsimd_f32x4)wasm_f32x4_min(a, b); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_safemax(const hwsimd_f32x4 a, const hwsimd_f32x4 b) {
    v128_t nan_a = wasm_f32x4_ne(a, a);
    v128_t nan_b = wasm_f32x4_ne(b, b);
    v128_t result = wasm_f32x4_max(a, b);
    result = wasm_v128_bitselect(b, result, nan_a);
    result = wasm_v128_bitselect(a, result, nan_b);
    return (hwsimd_f32x4)result;
}
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_safemin(const hwsimd_f32x4 a, const hwsimd_f32x4 b) {
    v128_t nan_a = wasm_f32x4_ne(a, a);
    v128_t nan_b = wasm_f32x4_ne(b, b);
    v128_t result = wasm_f32x4_min(a, b);
    result = wasm_v128_bitselect(b, result, nan_a);
    result = wasm_v128_bitselect(a, result, nan_b);
    return (hwsimd_f32x4)result;
}
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_abs(const hwsimd_f32x4 a) { return (hwsimd_f32x4)wasm_f32x4_abs(a); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_floor(const hwsimd_f32x4 a) { return (hwsimd_f32x4)wasm_f32x4_floor(a); }

HWSIMD_INLINE hwsimd_f16x4 hwsimd_f16x4_load(const hwsimd_u16 p[4]) { return wasm_v128_load64_zero((const void *)p); }
HWSIMD_INLINE void hwsimd_f16x4_store(hwsimd_u16 p[4], const hwsimd_f16x4 v) { wasm_v128_store64_lane(p, v, 0); }

#elif defined(HWSIMD_SSE)

HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_load(const float p[4]) { return (hwsimd_f32x4)_mm_loadu_ps(p); }
HWSIMD_INLINE void hwsimd_f32x4_store(float p[4], const hwsimd_f32x4 v) { _mm_storeu_ps(p, v); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_splat(const float s) { return (hwsimd_f32x4)_mm_set1_ps(s); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_set(const float a, const float b, const float c, const float d) { return (hwsimd_f32x4)_mm_setr_ps(a, b, c, d); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_add(const hwsimd_f32x4 a, const hwsimd_f32x4 b) { return (hwsimd_f32x4)_mm_add_ps(a, b); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_sub(const hwsimd_f32x4 a, const hwsimd_f32x4 b) { return (hwsimd_f32x4)_mm_sub_ps(a, b); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_mul(const hwsimd_f32x4 a, const hwsimd_f32x4 b) { return (hwsimd_f32x4)_mm_mul_ps(a, b); }

#   if defined(HWSIMD_FMA)
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_muladd(const hwsimd_f32x4 a, const hwsimd_f32x4 b, const hwsimd_f32x4 c) { return (hwsimd_f32x4)_mm_fmadd_ps(a, b, c); }
#   else
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_muladd(const hwsimd_f32x4 a, const hwsimd_f32x4 b, const hwsimd_f32x4 c) { return (hwsimd_f32x4)_mm_add_ps(_mm_mul_ps(a, b), c); }
#   endif

HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_max(const hwsimd_f32x4 a, const hwsimd_f32x4 b) { return (hwsimd_f32x4)_mm_max_ps(a, b); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_min(const hwsimd_f32x4 a, const hwsimd_f32x4 b) { return (hwsimd_f32x4)_mm_min_ps(a, b); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_safemax(const hwsimd_f32x4 a, const hwsimd_f32x4 b) {
    __m128 result = _mm_max_ps(a, b);
    result = _mm_blendv_ps(result, b, _mm_cmpunord_ps(a, a));
    result = _mm_blendv_ps(result, a, _mm_cmpunord_ps(b, b));
    return (hwsimd_f32x4)result;
}
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_safemin(const hwsimd_f32x4 a, const hwsimd_f32x4 b) {
    __m128 result = _mm_min_ps(a, b);
    result = _mm_blendv_ps(result, b, _mm_cmpunord_ps(a, a));
    result = _mm_blendv_ps(result, a, _mm_cmpunord_ps(b, b));
    return (hwsimd_f32x4)result;
}
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_abs(const hwsimd_f32x4 a) { return (hwsimd_f32x4)_mm_andnot_ps(_mm_set1_ps(-0.0f), a); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_floor(const hwsimd_f32x4 a) { return (hwsimd_f32x4)_mm_floor_ps(a); }

HWSIMD_INLINE hwsimd_f16x4 hwsimd_f16x4_load(const hwsimd_u16 p[4]) { return _mm_loadl_epi64((const __m128i *)p); }
HWSIMD_INLINE void hwsimd_f16x4_store(hwsimd_u16 p[4], const hwsimd_f16x4 v) { _mm_storel_epi64((__m128i *)p, v); }

#else

#ifndef HWSIMD_NO_CRT
#   ifndef HWSIMD_FMAF
#       define HWSIMD_FMAF(a, b, c) fmaf(a, b, c)
#   endif
#   ifndef HWSIMD_MAXF
#       define HWSIMD_MAXF(a, b) fmaxf(a, b)
#   endif
#   ifndef HWSIMD_MINF
#       define HWSIMD_MINF(a, b) fminf(a, b)
#   endif
#   ifndef HWSIMD_FABSF
#       define HWSIMD_FABSF(a) fabsf(a)
#   endif
#   ifndef HWSIMD_FLOORF
#       define HWSIMD_FLOORF(a) floorf(a)
#   endif
#else
#   ifndef HWSIMD_FMAF
#       define HWSIMD_FMAF(a, b, c) ((a * b) + c)
#   endif
#   ifndef HWSIMD_MAXF
#       define HWSIMD_MAXF(a, b) ((a) > (b) ? (a) : (b))
#   endif
#   ifndef HWSIMD_MINF
#       define HWSIMD_MINF(a, b) ((a) < (b) ? (a) : (b))
#   endif
#   ifndef HWSIMD_FLOORF
#       define HWSIMD_FLOORF(a) ((float)(int)(a) - ((float)(int)(a) > (a) ? 1.0f : 0.0f))
#   endif
#endif

HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_load(const float p[4]) {
    return (hwsimd_f32x4){
        .v = { p[0], p[1], p[2], p[3] }
    };
}
HWSIMD_INLINE void hwsimd_f32x4_store(float p[4], const hwsimd_f32x4 v) {
    p[0] = v.v[0];
    p[1] = v.v[1];
    p[2] = v.v[2];
    p[3] = v.v[3];
}
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_splat(const float s) {
    return (hwsimd_f32x4){
        .v = { s, s, s, s }
    };
}
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_set(const float a, const float b, const float c, const float d) {
    return (hwsimd_f32x4){
        .v = { a, b, c, d }
    };
}
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_add(const hwsimd_f32x4 a, const hwsimd_f32x4 b) {
    return (hwsimd_f32x4){
        .v = {
            a.v[0] + b.v[0],
            a.v[1] + b.v[1],
            a.v[2] + b.v[2],
            a.v[3] + b.v[3],
        }
    };
}
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_sub(const hwsimd_f32x4 a, const hwsimd_f32x4 b) {
    return (hwsimd_f32x4){
        .v = {
            a.v[0] - b.v[0],
            a.v[1] - b.v[1],
            a.v[2] - b.v[2],
            a.v[3] - b.v[3],
        }
    };
}
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_mul(const hwsimd_f32x4 a, const hwsimd_f32x4 b) {
    return (hwsimd_f32x4){
        .v = {
            a.v[0] * b.v[0],
            a.v[1] * b.v[1],
            a.v[2] * b.v[2],
            a.v[3] * b.v[3],
        }
    };
}
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_muladd(const hwsimd_f32x4 a, const hwsimd_f32x4 b, const hwsimd_f32x4 c) {
    return (hwsimd_f32x4){
        .v = {
            HWSIMD_FMAF(a.v[0], b.v[0], c.v[0]),
            HWSIMD_FMAF(a.v[1], b.v[1], c.v[1]),
            HWSIMD_FMAF(a.v[2], b.v[2], c.v[2]),
            HWSIMD_FMAF(a.v[3], b.v[3], c.v[3]),
        }
    };
}
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_max(const hwsimd_f32x4 a, const hwsimd_f32x4 b) {
    return (hwsimd_f32x4){
        .v = {
            HWSIMD_MAXF(a.v[0], b.v[0]),
            HWSIMD_MAXF(a.v[1], b.v[1]),
            HWSIMD_MAXF(a.v[2], b.v[2]),
            HWSIMD_MAXF(a.v[3], b.v[3]),
        }
    };
}
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_min(const hwsimd_f32x4 a, const hwsimd_f32x4 b) {
    return (hwsimd_f32x4){
        .v = {
            HWSIMD_MINF(a.v[0], b.v[0]),
            HWSIMD_MINF(a.v[1], b.v[1]),
            HWSIMD_MINF(a.v[2], b.v[2]),
            HWSIMD_MINF(a.v[3], b.v[3]),
        }
    };
}
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_safemax(const hwsimd_f32x4 a, const hwsimd_f32x4 b) {
    return hwsimd_f32x4_max(a, b);
}
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_safemin(const hwsimd_f32x4 a, const hwsimd_f32x4 b) {
    return hwsimd_f32x4_min(a, b);
}
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_abs(const hwsimd_f32x4 a) {
    return (hwsimd_f32x4){
        .v = {
            HWSIMD_FABSF(a.v[0]),
            HWSIMD_FABSF(a.v[1]),
            HWSIMD_FABSF(a.v[2]),
            HWSIMD_FABSF(a.v[3]),
        }
    };
}
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_floor(const hwsimd_f32x4 a) {
    return (hwsimd_f32x4){
        .v = {
            HWSIMD_FLOORF(a.v[0]),
            HWSIMD_FLOORF(a.v[1]),
            HWSIMD_FLOORF(a.v[2]),
            HWSIMD_FLOORF(a.v[3]),
        }
    };
}

HWSIMD_INLINE hwsimd_f16x4 hwsimd_f16x4_load(const hwsimd_u16 p[4])
{
    return (hwsimd_f16x4){
        .v = { p[0], p[1], p[2], p[3] },
    };
}

HWSIMD_INLINE void hwsimd_f16x4_store(hwsimd_u16 p[4], const hwsimd_f16x4 v)
{
    for (int i = 0; i < 4; i++) p[i] = v.v[i];
}

#endif

// 32-bit unsigned integer lanes: arithmetic wraps, mul keeps the low 32 bits,
// loadu reads 16 bytes at any alignment (lanes little-endian)

#if defined(HWSIMD_NEON)

HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_loadu(const void * p) { return vreinterpretq_u32_u8(vld1q_u8((const uint8_t *)p)); }
HWSIMD_INLINE void hwsimd_u32x4_store(hwsimd_u32 p[4], const hwsimd_u32x4 v) { vst1q_u32(p, v); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_splat(const hwsimd_u32 s) { return vdupq_n_u32(s); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_set(const hwsimd_u32 a, const hwsimd_u32 b, const hwsimd_u32 c, const hwsimd_u32 d) { return (hwsimd_u32x4){ a, b, c, d }; }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_add(const hwsimd_u32x4 a, const hwsimd_u32x4 b) { return vaddq_u32(a, b); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_mul(const hwsimd_u32x4 a, const hwsimd_u32x4 b) { return vmulq_u32(a, b); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_xor(const hwsimd_u32x4 a, const hwsimd_u32x4 b) { return veorq_u32(a, b); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_or(const hwsimd_u32x4 a, const hwsimd_u32x4 b) { return vorrq_u32(a, b); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_shl(const hwsimd_u32x4 a, const int n) { return vshlq_u32(a, vdupq_n_s32(n)); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_shr(const hwsimd_u32x4 a, const int n) { return vshlq_u32(a, vdupq_n_s32(-n)); }

#elif defined(HWSIMD_WASM)

HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_loadu(const void * p) { return wasm_v128_load(p); }
HWSIMD_INLINE void hwsimd_u32x4_store(hwsimd_u32 p[4], const hwsimd_u32x4 v) { wasm_v128_store(p, v); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_splat(const hwsimd_u32 s) { return wasm_u32x4_splat(s); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_set(const hwsimd_u32 a, const hwsimd_u32 b, const hwsimd_u32 c, const hwsimd_u32 d) { return wasm_u32x4_make(a, b, c, d); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_add(const hwsimd_u32x4 a, const hwsimd_u32x4 b) { return wasm_i32x4_add(a, b); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_mul(const hwsimd_u32x4 a, const hwsimd_u32x4 b) { return wasm_i32x4_mul(a, b); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_xor(const hwsimd_u32x4 a, const hwsimd_u32x4 b) { return wasm_v128_xor(a, b); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_or(const hwsimd_u32x4 a, const hwsimd_u32x4 b) { return wasm_v128_or(a, b); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_shl(const hwsimd_u32x4 a, const int n) { return wasm_i32x4_shl(a, (uint32_t)n); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_shr(const hwsimd_u32x4 a, const int n) { return wasm_u32x4_shr(a, (uint32_t)n); }

#elif defined(HWSIMD_SSE)

HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_loadu(const void * p) { return _mm_loadu_si128((const __m128i *)p); }
HWSIMD_INLINE void hwsimd_u32x4_store(hwsimd_u32 p[4], const hwsimd_u32x4 v) { _mm_storeu_si128((__m128i *)p, v); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_splat(const hwsimd_u32 s) { return _mm_set1_epi32((int)s); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_set(const hwsimd_u32 a, const hwsimd_u32 b, const hwsimd_u32 c, const hwsimd_u32 d) { return _mm_setr_epi32((int)a, (int)b, (int)c, (int)d); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_add(const hwsimd_u32x4 a, const hwsimd_u32x4 b) { return _mm_add_epi32(a, b); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_mul(const hwsimd_u32x4 a, const hwsimd_u32x4 b) { return _mm_mullo_epi32(a, b); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_xor(const hwsimd_u32x4 a, const hwsimd_u32x4 b) { return _mm_xor_si128(a, b); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_or(const hwsimd_u32x4 a, const hwsimd_u32x4 b) { return _mm_or_si128(a, b); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_shl(const hwsimd_u32x4 a, const int n) { return _mm_sll_epi32(a, _mm_cvtsi32_si128(n)); }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_shr(const hwsimd_u32x4 a, const int n) { return _mm_srl_epi32(a, _mm_cvtsi32_si128(n)); }

#else

HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_loadu(const void * p) {
    const unsigned char * const b = (const unsigned char *)p;
    hwsimd_u32x4 r;
    for (int i = 0; i < 4; i++) {
        r.v[i] = (hwsimd_u32)b[i * 4] | (hwsimd_u32)b[i * 4 + 1] << 8 | (hwsimd_u32)b[i * 4 + 2] << 16 | (hwsimd_u32)b[i * 4 + 3] << 24;
    }
    return r;
}
HWSIMD_INLINE void hwsimd_u32x4_store(hwsimd_u32 p[4], const hwsimd_u32x4 v) { for (int i = 0; i < 4; i++) p[i] = v.v[i]; }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_splat(const hwsimd_u32 s) { return (hwsimd_u32x4){ .v = { s, s, s, s } }; }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_set(const hwsimd_u32 a, const hwsimd_u32 b, const hwsimd_u32 c, const hwsimd_u32 d) { return (hwsimd_u32x4){ .v = { a, b, c, d } }; }
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_add(const hwsimd_u32x4 a, const hwsimd_u32x4 b) {
    hwsimd_u32x4 r; for (int i = 0; i < 4; i++) r.v[i] = a.v[i] + b.v[i]; return r;
}
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_mul(const hwsimd_u32x4 a, const hwsimd_u32x4 b) {
    hwsimd_u32x4 r; for (int i = 0; i < 4; i++) r.v[i] = a.v[i] * b.v[i]; return r;
}
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_xor(const hwsimd_u32x4 a, const hwsimd_u32x4 b) {
    hwsimd_u32x4 r; for (int i = 0; i < 4; i++) r.v[i] = a.v[i] ^ b.v[i]; return r;
}
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_or(const hwsimd_u32x4 a, const hwsimd_u32x4 b) {
    hwsimd_u32x4 r; for (int i = 0; i < 4; i++) r.v[i] = a.v[i] | b.v[i]; return r;
}
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_shl(const hwsimd_u32x4 a, const int n) {
    hwsimd_u32x4 r; for (int i = 0; i < 4; i++) r.v[i] = a.v[i] << n; return r;
}
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_shr(const hwsimd_u32x4 a, const int n) {
    hwsimd_u32x4 r; for (int i = 0; i < 4; i++) r.v[i] = a.v[i] >> n; return r;
}

#endif

// n in 1..31
HWSIMD_INLINE hwsimd_u32x4 hwsimd_u32x4_rotl(const hwsimd_u32x4 a, const int n) {
    return hwsimd_u32x4_or(hwsimd_u32x4_shl(a, n), hwsimd_u32x4_shr(a, 32 - n));
}

HWSIMD_INLINE hwsimd_u32 hwsimd__hash_fmix(hwsimd_u32 h) {
    h ^= h >> 16; h *= 0x85ebca6bu; h ^= h >> 13; h *= 0xc2b2ae35u;
    return h ^ (h >> 16);
}

// one murmur3 round per lane: four words at a time
HWSIMD_INLINE hwsimd_u32x4 hwsimd__hash_round(hwsimd_u32x4 acc, hwsimd_u32x4 k) {
    k = hwsimd_u32x4_mul(k, hwsimd_u32x4_splat(0xcc9e2d51u));
    k = hwsimd_u32x4_rotl(k, 15);
    k = hwsimd_u32x4_mul(k, hwsimd_u32x4_splat(0x1b873593u));
    acc = hwsimd_u32x4_rotl(hwsimd_u32x4_xor(acc, k), 13);
    return hwsimd_u32x4_add(hwsimd_u32x4_mul(acc, hwsimd_u32x4_splat(5u)), hwsimd_u32x4_splat(0xe6546b64u));
}

// A 32-bit hash of len bytes (for hash tables: not cryptographic). Murmur3
// rounds in four lanes, 16 bytes a step, the lanes mixed together at the end;
// the same on every backend.
HWSIMD_INLINE hwsimd_u32 hwsimd_hash32(const void * const data, const hwsimd_u32 len, const hwsimd_u32 seed) {
    const unsigned char * const bytes = (const unsigned char *)data;
    hwsimd_u32x4 acc = hwsimd_u32x4_set(seed, seed ^ 0x9e3779b9u, seed ^ 0x7f4a7c15u, seed ^ 0x94d049bbu);
    hwsimd_u32 i = 0;
    for (; i + 16u <= len; i += 16u) acc = hwsimd__hash_round(acc, hwsimd_u32x4_loadu(bytes + i));
    if (i < len) {
        unsigned char tail[16] = { 0 };
        for (hwsimd_u32 j = 0; i + j < len; j++) tail[j] = bytes[i + j];
        acc = hwsimd__hash_round(acc, hwsimd_u32x4_loadu(tail));
    }
    hwsimd_u32 lanes[4];
    hwsimd_u32x4_store(lanes, acc);
    hwsimd_u32 h = len;
    for (int l = 0; l < 4; l++) {
        h ^= lanes[l];
        h = ((h << 13) | (h >> 19)) * 5u + 0xe6546b64u;
    }
    return hwsimd__hash_fmix(h);
}

// half floating point precision

#if defined(HWSIMD_NEON)

HWSIMD_INLINE hwsimd_f16x4 hwsimd_f32x4_to_f16x4(hwsimd_f32x4 src) { return vcvt_f16_f32(src); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f16x4_to_f32x4(hwsimd_f16x4 src) { return vcvt_f32_f16(src); }

#elif defined(HWSIMD_SSE) && defined(__F16C__)

HWSIMD_INLINE hwsimd_f16x4 hwsimd_f32x4_to_f16x4(hwsimd_f32x4 src) { return _mm_cvtps_ph(src, _MM_FROUND_TO_NEAREST_INT); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f16x4_to_f32x4(hwsimd_f16x4 src) { return _mm_cvtph_ps(src); }

#else

// scalar fallback, also used by WASM SIMD and SSE without F16C, so it goes
// through load/store instead of touching the vector types directly
HWSIMD_INLINE hwsimd_f16x4 hwsimd_f32x4_to_f16x4(hwsimd_f32x4 src) {
    float f[4];
    hwsimd_u16 h[4];
    hwsimd_f32x4_store(f, src);
    for (int i = 0; i < 4; i++) h[i] = hwsimd_float_to_half(f[i]);
    return hwsimd_f16x4_load(h);
}

HWSIMD_INLINE hwsimd_f32x4 hwsimd_f16x4_to_f32x4(hwsimd_f16x4 src) {
    float f[4];
    hwsimd_u16 h[4];
    hwsimd_f16x4_store(h, src);
    for (int i = 0; i < 4; i++) f[i] = hwsimd_half_to_float(h[i]);
    return hwsimd_f32x4_load(f);
}

#endif

HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_clamp(const hwsimd_f32x4 a, const hwsimd_f32x4 lo, hwsimd_f32x4 hi) { return hwsimd_f32x4_min(hwsimd_f32x4_max(a, lo), hi); }
HWSIMD_INLINE hwsimd_f32x4 hwsimd_f32x4_safeclamp(const hwsimd_f32x4 a, const hwsimd_f32x4 lo, hwsimd_f32x4 hi) { return hwsimd_f32x4_min(hwsimd_f32x4_safemax(a, lo), hi); }


#ifdef __cplusplus
}
#endif

#endif // SIMD

#ifndef HWSIMD_LICENSE
#define HWSIMD_LICENSE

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

#endif // HWSIMD_LICENSE
