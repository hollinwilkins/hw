// Copyright (C) 2026 Hollin Wilkins
// SPDX-License-Identifier: Zlib

#ifndef KOI_ALGO_H
#define KOI_ALGO_H

/*

koi_algo.h v0.1.0 - generic data-parallel algorithms for koi
by Hollin Wilkins

WHAT DOES THIS LIBRARY DO?
    Generic GPU algorithms written as koi kernels, instantiated per element
    and monoid type with macros, like hw_ds.h.

    For each instance you include this header twice: once for the
    declarations, and once for the implementation (kernels and host code).
    Before including the header, you configure the instance using macro
    definitions. The configuration macros are cleared after every include.

FEATURE OVERVIEW
    - prefix sum - an exclusive scan of a monoid over an array of opaque
        inputs. The monoid needs only to be associative: combine is never
        asked to commute, so non-commutative monoids (bicyclic, function
        composition, ...) work. Includes a sequential host version of the
        same scan, for contexts where launching kernels is slower than a loop.
    - radix sort - a stable LSD sort of opaque items by a key the instance
        reads 4 bits at a time, over only the key bits in use. Its histograms
        are scanned with a prefix sum instance. The item count is read on the
        device, so a kernel before it can choose it without the host
        waiting. Includes a sequential host version.

PREFIX SUM
    Configuration:
        KOI_ALGO_NAME           prefix for the generated names (required)
        KOI_ALGO_INPUT          input element type (required)
        KOI_ALGO_MONOID         monoid type (required)
        KOI_ALGO_IDENTITY       KOI_ALGO_MONOID f(void): the identity (required)
        KOI_ALGO_COMBINE        KOI_ALGO_MONOID f(a, b): a then b, associative
                                (required)
        KOI_ALGO_FROM_INPUT     KOI_ALGO_MONOID f(KOI_ALGO_INPUT input,
                                unsigned index): one input's monoid; index is
                                its position in the array (required)
        KOI_ALGO_WORKGROUP_SIZE invocations per workgroup, a power of two
                                (default 256); must match between the
                                declaration and the implementation

        KOI_ALGO_PREFIX_SUM_U8_TAG
                                optional, define to treat each input as a u32
                                word of 4 u8 tags (KOI_ALGO_INPUT unsigned)
                                and generate the per-tag helpers below;
                                FROM_INPUT(word, word_index) must give a zero
                                byte the identity's contribution

        IDENTITY, COMBINE and FROM_INPUT must be __host__ __device__.

    Generated:
        unsigned NAME_prefix_groups_n(unsigned n)
            workgroups for n inputs: the length of the reduced buffer
        koi_result NAME_prefix_sum(inputs, reduced, monoids, n)
            launches the scan on the current koi context: monoids[i] is the
            combine of inputs [0, i), in order. reduced holds groups_n
            monoids of scratch. Any n: past KOI_ALGO_MAX_GROUPS workgroups,
            the launches are rows of them (koi_algo_grid_write). Returns the
            first failing koi_launch's result.
        koi_result NAME_prefix_sum_indirect(inputs, reduced, monoids,
                                            capacity, count, dispatch)
            the same scan over the first min(*count, capacity) inputs, with
            count in device memory, read when the kernels run, so a kernel
            before it can choose n without the host waiting. The launches
            are sized by n, through dispatch (three
            koi_dispatch_indirect_args of scratch, in a buffer none of the
            other arguments are in: WebGPU forbids binding a dispatch's
            indirect buffer to it); reduced holds
            NAME_prefix_groups_n(capacity) monoids.
        koi_result NAME_prefix_sum_indirect_dispatched(inputs, reduced,
                                monoids, capacity, count, dispatch)
            the same, its dispatch already written on the device by a
            kernel before it (NAME_prefix_write_dispatch(n, dispatch, at),
            n the count it sets, at most capacity): one launch fewer.
        KOI_ALGO_MONOID NAME_prefix_sum_sequential(inputs, monoids, n)
            the same exclusive scan as a host loop over host memory; returns
            the total. monoids may be NULL to only compute the total.
        kernels NAME_prefix_reduce, NAME_prefix_scan_reduced, NAME_prefix_scan,
            NAME_prefix_scan_single, NAME_prefix_setup and the _indirect
            versions of the first four

    Up to KOI_ALGO_SCAN_SINGLE_GROUPS workgroups of inputs (default 4) are
    scanned by one workgroup in one launch, looping over them with a carry,
    rather than by three launches: past a few workgroups the launches cost
    more than the loop. The indirect scan picks on the device.

        with KOI_ALGO_PREFIX_SUM_U8_TAG, in the declaration (__host__ __device__):
        unsigned NAME_prefix_tag_words_n(unsigned tags_n)
            words for tags_n tags: the n to scan
        KOI_ALGO_MONOID NAME_prefix_tag_monoid(tag_words, word_monoids, tag_i)
            exclusive monoid of one tag: the combine of tags [0, tag_i)
        KOI_ALGO_MONOID NAME_prefix_tag_monoid_inclusive(tag_words, word_monoids, tag_i)
            the combine of tags [0, tag_i]

    Example:
        #define KOI_ALGO_PREFIX_SUM_DECLARATION
        #define KOI_ALGO_NAME u32_sum
        #define KOI_ALGO_INPUT unsigned
        #define KOI_ALGO_MONOID unsigned
        #define KOI_ALGO_IDENTITY u32_zero
        #define KOI_ALGO_COMBINE u32_add
        #define KOI_ALGO_FROM_INPUT u32_from_input
        #include "koi_algo.h"

        // again for the implementation, in one file
        #define KOI_ALGO_PREFIX_SUM_IMPLEMENTATION
        ... the same configuration ...
        #include "koi_algo.h"

        koi_result r = u32_sum_prefix_sum(d_in, d_reduced, d_out, n);

    Algorithm: three launches. reduce gives each workgroup's total with an
    ordered upsweep; scan_reduced turns the totals into exclusive workgroup
    prefixes in one workgroup, chunk by chunk with a carry; scan runs an
    inclusive Hillis-Steele scan per workgroup and prepends its prefix.
    Every combine takes the earlier range as its left operand.

RADIX SORT
    Configuration:
        KOI_ALGO_NAME           prefix for the generated names (required)
        KOI_ALGO_ITEM           item type (required)
        KOI_ALGO_RADIX_DIGIT    unsigned f(KOI_ALGO_ITEM item, unsigned shift,
                                unsigned param): the item's key bits from
                                shift up (only the low 4 are used); param is
                                passed through from the sort, for keys laid
                                out per call (required, __host__ __device__)
        KOI_ALGO_RADIX_SCAN     the KOI_ALGO_NAME of a prefix sum instance
                                summing unsigned inputs to unsigned (required
                                for the implementation)
        KOI_ALGO_WORKGROUP_SIZE invocations per workgroup, a power of two of
                                at least 16 (default 256)

    Generated:
        unsigned NAME_radix_groups_n(unsigned capacity)
            workgroups for capacity items
        unsigned NAME_radix_histograms_n(unsigned capacity)
            the length of the histograms and offsets buffers (16 per
            workgroup); the scan's reduced buffer holds
            SCAN_prefix_groups_n(NAME_radix_histograms_n(capacity))
        koi_result NAME_radix_sort(items, scratch, histograms, offsets,
                                   reduced, capacity, count, dispatch,
                                   histograms_count, key_bits, param, sorted)
            sorts the first min(*count, capacity) items by key bits
            [0, key_bits), stably, ping-ponging between items and scratch
            (both capacity long); *sorted is the one that ends up sorted.
            count points to device memory, read when the kernels run, and
            every launch is sized by it, through dispatch
            (NAME_radix_dispatch_n koi_dispatch_indirect_args of scratch,
            in a buffer none of the other arguments are in): the items',
            and the scan of the 16 histograms a workgroup of them fills
            (histograms_count, one unsigned of scratch in a buffer none of
            the others are in, its count). Any capacity: its launches are
            rows of workgroups, as the scan's.
        unsigned NAME_radix_dispatch_n(void)
            the sort's dispatch slots (4)
        void NAME_radix_sort_sequential(items, scratch, n, key_bits, param)
            the same sort as a host loop over host memory, into items
        kernels NAME_radix_setup, NAME_radix_histogram, NAME_radix_scatter

    Algorithm: 4 bits per pass, three launches each. histogram counts each
    workgroup's digits, written digit-major (digit * groups + workgroup) so
    one exclusive scan gives every (digit, workgroup) its first output slot.
    scatter sorts each workgroup's items by digit in workgroup memory (four
    stable 1-bit splits, each a workgroup scan) and writes each to its slot
    plus its rank among its digit.

COMPILING & LINKING
    Requires koi.h and a koi compiler (koicc) for the kernels. Define
    KOI_ALGO_STATIC to declare the generated host functions static.

*/

#include "koi.h"
#include <stdatomic.h>

#ifndef KOI_ALGO_EXPORT
#   ifdef KOI_ALGO_STATIC
#       define KOI_ALGO_EXPORT static
#   else
#       ifdef __cplusplus
#           define KOI_ALGO_EXPORT extern "C"
#       else
#           define KOI_ALGO_EXPORT extern
#       endif
#   endif
#endif

#ifndef KOI_ALGO_NULL
#   define KOI_ALGO_NULL ((void *)0)
#endif

// koi checks maxComputeWorkgroupsPerDimension at launch
#ifndef KOI_ALGO_MAX_GROUPS
#   define KOI_ALGO_MAX_GROUPS 65535u
#endif

// scans of up to this many workgroups of inputs are one launch (see above)
#ifndef KOI_ALGO_SCAN_SINGLE_GROUPS
#   define KOI_ALGO_SCAN_SINGLE_GROUPS 4u
#endif

#define KOI_ALGO_CONCAT_RAW(a, b) a##_##b
#define KOI_ALGO_CONCAT(a, b) KOI_ALGO_CONCAT_RAW(a, b)
#define KOI_ALGO_NAME_(b) KOI_ALGO_CONCAT(KOI_ALGO_NAME, b)

// koi_launch pastes its kernel argument (__koi_stub_##kernel), which would
// stop a generated name like KOI_ALGO_NAME_(x) from expanding: go through a
// macro that expands it first
#define KOI_ALGO_LAUNCH(kernel, ...) koi_launch(kernel, __VA_ARGS__)

#define KOI_ALGO_RADIX_BITS 4u
#define KOI_ALGO_RADIX_BINS 16u

#define KOI_ALGO_LAUNCH_INDIRECT(kernel, ...) koi_launch_indirect(kernel, __VA_ARGS__)

__host__ __device__ static unsigned koi_algo_groups_for(const unsigned n, const unsigned workgroup_size)
{
    return n / workgroup_size + (n % workgroup_size != 0u ? 1u : 0u);
}

// A dispatch of `groups` workgroups in rows of at most KOI_ALGO_MAX_GROUPS
// (a launch's limit a dimension), so any count reaches: x the row, y the
// rows (none for no workgroups). Its kernels number their workgroups with
// koi_algo_workgroup_index; the last row's past `groups` do nothing.
__host__ __device__ static void koi_algo_grid_write(const unsigned groups, unsigned * const dispatch)
{
    dispatch[0] = groups < KOI_ALGO_MAX_GROUPS ? groups : KOI_ALGO_MAX_GROUPS;
    dispatch[1] = groups == 0u ? 0u : koi_algo_groups_for(groups, KOI_ALGO_MAX_GROUPS);
    dispatch[2] = groups == 0u ? 0u : 1u;
}

// a workgroup's number in a koi_algo_grid_write dispatch
__device__ static unsigned koi_algo_workgroup_index(void)
{
    return koi_workgroup_id.x + koi_workgroup_id.y * koi_num_workgroups.x;
}

#endif // KOI_ALGO_H

/************** PREFIX SUM ****************/

#if defined(KOI_ALGO_PREFIX_SUM_DECLARATION) || defined(KOI_ALGO_PREFIX_SUM_IMPLEMENTATION)

#ifndef KOI_ALGO_WORKGROUP_SIZE
#   define KOI_ALGO_WORKGROUP_SIZE 256u
#endif

#endif

#ifdef KOI_ALGO_PREFIX_SUM_DECLARATION

KOI_ALGO_EXPORT unsigned KOI_ALGO_NAME_(prefix_groups_n)(unsigned n);

KOI_ALGO_EXPORT koi_result KOI_ALGO_NAME_(prefix_sum)(
    koi_dptr(KOI_ALGO_INPUT) inputs,
    koi_dptr(KOI_ALGO_MONOID) reduced,
    koi_dptr(KOI_ALGO_MONOID) monoids,
    unsigned n
);

KOI_ALGO_EXPORT koi_result KOI_ALGO_NAME_(prefix_sum_indirect)(
    koi_dptr(KOI_ALGO_INPUT) inputs,
    koi_dptr(KOI_ALGO_MONOID) reduced,
    koi_dptr(KOI_ALGO_MONOID) monoids,
    unsigned capacity,
    koi_dptr(unsigned) count,
    koi_dptr(koi_dispatch_indirect_args) dispatch
);

KOI_ALGO_EXPORT koi_result KOI_ALGO_NAME_(prefix_sum_indirect_dispatched)(
    koi_dptr(KOI_ALGO_INPUT) inputs,
    koi_dptr(KOI_ALGO_MONOID) reduced,
    koi_dptr(KOI_ALGO_MONOID) monoids,
    unsigned capacity,
    koi_dptr(unsigned) count,
    koi_dptr(koi_dispatch_indirect_args) dispatch
);

KOI_ALGO_EXPORT KOI_ALGO_MONOID KOI_ALGO_NAME_(prefix_sum_sequential)(
    const KOI_ALGO_INPUT * inputs,
    KOI_ALGO_MONOID * monoids,
    unsigned n
);

#ifdef KOI_ALGO_PREFIX_SUM_U8_TAG

// Inputs are u32 words of 4 u8 tags (tag i in byte i & 3, little-endian), so
// the scan gives one exclusive monoid per word. These read one tag's monoid
// from the word monoids, on the host or the device. They need FROM_INPUT to
// treat a zero byte as the identity: the word is masked to the tags before
// (or through) tag_i, and the padding after the last tag must be zero too.

// words holding tags_n tags
__host__ __device__ static unsigned KOI_ALGO_NAME_(prefix_tag_words_n)(const unsigned tags_n)
{
    // no 64-bit integers in device code, and no overflow near UINT_MAX
    return (tags_n >> 2u) + ((tags_n & 3u) != 0u ? 1u : 0u);
}

// combine of tags [0, tag_i)
__host__ __device__ static KOI_ALGO_MONOID KOI_ALGO_NAME_(prefix_tag_monoid)(
    const unsigned * const tag_words,
    const KOI_ALGO_MONOID * const word_monoids,
    const unsigned tag_i
)
{
    const unsigned word_i = tag_i >> 2u;
    const unsigned below = (1u << ((tag_i & 3u) * 8u)) - 1u;
    return KOI_ALGO_COMBINE(
        word_monoids[word_i],
        KOI_ALGO_FROM_INPUT(tag_words[word_i] & below, word_i)
    );
}

// combine of tags [0, tag_i]
__host__ __device__ static KOI_ALGO_MONOID KOI_ALGO_NAME_(prefix_tag_monoid_inclusive)(
    const unsigned * const tag_words,
    const KOI_ALGO_MONOID * const word_monoids,
    const unsigned tag_i
)
{
    const unsigned word_i = tag_i >> 2u;
    // 0xff, 0xffff, 0xffffff, 0xffffffff without shifting by 32
    const unsigned through = 0xffffffffu >> ((3u - (tag_i & 3u)) * 8u);
    return KOI_ALGO_COMBINE(
        word_monoids[word_i],
        KOI_ALGO_FROM_INPUT(tag_words[word_i] & through, word_i)
    );
}

#endif // KOI_ALGO_PREFIX_SUM_U8_TAG

#endif // KOI_ALGO_PREFIX_SUM_DECLARATION

#ifdef KOI_ALGO_PREFIX_SUM_IMPLEMENTATION

// the upsweep pairs (2sl, 2sl + s) and relies on the size being a power of two
typedef char KOI_ALGO_NAME_(prefix_workgroup_size_is_power_of_two)[
    (KOI_ALGO_WORKGROUP_SIZE & (KOI_ALGO_WORKGROUP_SIZE - 1u)) == 0u ? 1 : -1
];

// Inclusive Hillis-Steele scan of one value per invocation; sh[l] holds the
// inclusive value afterwards (visible to the whole workgroup).
__device__ static KOI_ALGO_MONOID KOI_ALGO_NAME_(prefix_workgroup_scan)(
    KOI_ALGO_MONOID * const sh,
    KOI_ALGO_MONOID agg
)
{
    const unsigned l = koi_local_index;
    sh[l] = agg;
    for (unsigned offset = 1u; offset < KOI_ALGO_WORKGROUP_SIZE; offset <<= 1u)
    {
        koi_workgroup_barrier();
        if (l >= offset)
        {
            agg = KOI_ALGO_COMBINE(sh[l - offset], agg);
        }
        koi_workgroup_barrier();
        sh[l] = agg;
    }
    koi_workgroup_barrier();
    return agg;
}

// reduced[wg] = combine of the workgroup's inputs, in order
__device__ static void KOI_ALGO_NAME_(prefix_reduce_body)(
    KOI_ALGO_MONOID * const sh,
    const KOI_ALGO_INPUT * const inputs,
    KOI_ALGO_MONOID * const reduced,
    const unsigned n
)
{
    const unsigned l = koi_local_index;
    const unsigned wg = koi_algo_workgroup_index();
    const unsigned i = wg * KOI_ALGO_WORKGROUP_SIZE + l;

    sh[l] = i < n ? KOI_ALGO_FROM_INPUT(inputs[i], i) : KOI_ALGO_IDENTITY();

    // Ordered upsweep: at stride s, invocation l combines the adjacent pair
    // (2sl, 2sl + s), left operand first. Active invocations stay contiguous
    // (l < WG / 2s). idx + s < WG because idx is a multiple of 2s and WG is a
    // power of two.
    for (unsigned s = 1u; s < KOI_ALGO_WORKGROUP_SIZE; s <<= 1u)
    {
        koi_workgroup_barrier();
        const unsigned idx = 2u * s * l;
        if (idx < KOI_ALGO_WORKGROUP_SIZE)
        {
            sh[idx] = KOI_ALGO_COMBINE(sh[idx], sh[idx + s]);
        }
    }

    // invocation 0 wrote sh[0] at every step, so it reads its own write
    // (the grid's last row past the inputs writes nothing)
    if (l == 0u && wg < koi_algo_groups_for(n, KOI_ALGO_WORKGROUP_SIZE)) reduced[wg] = sh[0];
}

__compute__ koi_workgroup_size(KOI_ALGO_WORKGROUP_SIZE, 1, 1)
void KOI_ALGO_NAME_(prefix_reduce)(
    const KOI_ALGO_INPUT * const inputs,
    KOI_ALGO_MONOID * const reduced,
    const unsigned n
)
{
    __workgroup__ KOI_ALGO_MONOID sh[KOI_ALGO_WORKGROUP_SIZE];
    KOI_ALGO_NAME_(prefix_reduce_body)(sh, inputs, reduced, n);
}

// Turns the workgroup totals into exclusive workgroup prefixes, in place.
// Launched as a single workgroup; loops over chunks with a carry.
__device__ static void KOI_ALGO_NAME_(prefix_scan_reduced_body)(
    KOI_ALGO_MONOID * const sh,
    KOI_ALGO_MONOID * const reduced,
    const unsigned groups_n
)
{
    const unsigned l = koi_local_index;
    KOI_ALGO_MONOID carry = KOI_ALGO_IDENTITY();

    for (unsigned base = 0u; base < groups_n; base += KOI_ALGO_WORKGROUP_SIZE)
    {
        const unsigned i = base + l;
        const KOI_ALGO_MONOID value = i < groups_n ? reduced[i] : KOI_ALGO_IDENTITY();

        KOI_ALGO_NAME_(prefix_workgroup_scan)(sh, value);

        const KOI_ALGO_MONOID exclusive = l > 0u ? sh[l - 1u] : KOI_ALGO_IDENTITY();
        if (i < groups_n) reduced[i] = KOI_ALGO_COMBINE(carry, exclusive);

        carry = KOI_ALGO_COMBINE(carry, sh[KOI_ALGO_WORKGROUP_SIZE - 1u]);

        // everyone has read sh before the next chunk overwrites it
        koi_workgroup_barrier();
    }
}

__compute__ koi_workgroup_size(KOI_ALGO_WORKGROUP_SIZE, 1, 1)
void KOI_ALGO_NAME_(prefix_scan_reduced)(
    KOI_ALGO_MONOID * const reduced,
    const unsigned groups_n
)
{
    __workgroup__ KOI_ALGO_MONOID sh[KOI_ALGO_WORKGROUP_SIZE];
    KOI_ALGO_NAME_(prefix_scan_reduced_body)(sh, reduced, groups_n);
}

// monoids[i] = reduced[wg] then the workgroup's inputs before i
__device__ static void KOI_ALGO_NAME_(prefix_scan_body)(
    KOI_ALGO_MONOID * const sh,
    const KOI_ALGO_INPUT * const inputs,
    const KOI_ALGO_MONOID * const reduced,
    KOI_ALGO_MONOID * const monoids,
    const unsigned n
)
{
    const unsigned l = koi_local_index;
    const unsigned wg = koi_algo_workgroup_index();
    const unsigned i = wg * KOI_ALGO_WORKGROUP_SIZE + l;

    KOI_ALGO_NAME_(prefix_workgroup_scan)(
        sh,
        i < n ? KOI_ALGO_FROM_INPUT(inputs[i], i) : KOI_ALGO_IDENTITY()
    );

    if (i >= n) return;
    KOI_ALGO_MONOID prefix = reduced[wg];
    if (l > 0u) prefix = KOI_ALGO_COMBINE(prefix, sh[l - 1u]);

    monoids[i] = prefix;
}

__compute__ koi_workgroup_size(KOI_ALGO_WORKGROUP_SIZE, 1, 1)
void KOI_ALGO_NAME_(prefix_scan)(
    const KOI_ALGO_INPUT * const inputs,
    const KOI_ALGO_MONOID * const reduced,
    KOI_ALGO_MONOID * const monoids,
    const unsigned n
)
{
    __workgroup__ KOI_ALGO_MONOID sh[KOI_ALGO_WORKGROUP_SIZE];
    KOI_ALGO_NAME_(prefix_scan_body)(sh, inputs, reduced, monoids, n);
}

// monoids[i] = the inputs before i, by one workgroup looping over them in
// chunks with a carry
__device__ static void KOI_ALGO_NAME_(prefix_scan_single_body)(
    KOI_ALGO_MONOID * const sh,
    const KOI_ALGO_INPUT * const inputs,
    KOI_ALGO_MONOID * const monoids,
    const unsigned n
)
{
    const unsigned l = koi_local_index;
    KOI_ALGO_MONOID carry = KOI_ALGO_IDENTITY();

    for (unsigned base = 0u; base < n; base += KOI_ALGO_WORKGROUP_SIZE)
    {
        const unsigned i = base + l;
        KOI_ALGO_NAME_(prefix_workgroup_scan)(
            sh,
            i < n ? KOI_ALGO_FROM_INPUT(inputs[i], i) : KOI_ALGO_IDENTITY()
        );

        const KOI_ALGO_MONOID exclusive = l > 0u ? sh[l - 1u] : KOI_ALGO_IDENTITY();
        if (i < n) monoids[i] = KOI_ALGO_COMBINE(carry, exclusive);

        carry = KOI_ALGO_COMBINE(carry, sh[KOI_ALGO_WORKGROUP_SIZE - 1u]);

        // everyone has read sh before the next chunk overwrites it
        koi_workgroup_barrier();
    }
}

__compute__ koi_workgroup_size(KOI_ALGO_WORKGROUP_SIZE, 1, 1)
void KOI_ALGO_NAME_(prefix_scan_single)(
    const KOI_ALGO_INPUT * const inputs,
    KOI_ALGO_MONOID * const monoids,
    const unsigned n
)
{
    __workgroup__ KOI_ALGO_MONOID sh[KOI_ALGO_WORKGROUP_SIZE];
    KOI_ALGO_NAME_(prefix_scan_single_body)(sh, inputs, monoids, n);
}

// the indirect scan's kernels read n from count, capped at capacity
__device__ static unsigned KOI_ALGO_NAME_(prefix_count)(const unsigned * const count, const unsigned capacity)
{
    const unsigned n = count[0];
    return n < capacity ? n : capacity;
}

// The indirect scan's three dispatches for n inputs (already at most its
// capacity), from dispatch[at]: the three-launch scan's workgroups (none when
// it's one launch); its scan_reduced's one; the one-launch scan's one. A
// kernel that sets the count can write them itself, for
// NAME_prefix_sum_indirect_dispatched.
__device__ static void KOI_ALGO_NAME_(prefix_write_dispatch)(const unsigned n, unsigned * const dispatch, const unsigned at)
{
    const unsigned groups = koi_algo_groups_for(n, KOI_ALGO_WORKGROUP_SIZE);
    const unsigned single = groups <= KOI_ALGO_SCAN_SINGLE_GROUPS ? 1u : 0u;
    koi_algo_grid_write(single != 0u ? 0u : groups, dispatch + at);
    dispatch[at + 3u] = 1u - single;
    dispatch[at + 4u] = 1u;
    dispatch[at + 5u] = 1u;
    dispatch[at + 6u] = single;
    dispatch[at + 7u] = 1u;
    dispatch[at + 8u] = 1u;
}

__compute__ koi_workgroup_size(1, 1, 1)
void KOI_ALGO_NAME_(prefix_setup)(
    const unsigned * const count,
    unsigned * const dispatch,
    const unsigned capacity
)
{
    KOI_ALGO_NAME_(prefix_write_dispatch)(KOI_ALGO_NAME_(prefix_count)(count, capacity), dispatch, 0u);
}

__compute__ koi_workgroup_size(KOI_ALGO_WORKGROUP_SIZE, 1, 1)
void KOI_ALGO_NAME_(prefix_reduce_indirect)(
    const KOI_ALGO_INPUT * const inputs,
    KOI_ALGO_MONOID * const reduced,
    const unsigned * const count,
    const unsigned capacity
)
{
    __workgroup__ KOI_ALGO_MONOID sh[KOI_ALGO_WORKGROUP_SIZE];
    KOI_ALGO_NAME_(prefix_reduce_body)(sh, inputs, reduced, KOI_ALGO_NAME_(prefix_count)(count, capacity));
}

__compute__ koi_workgroup_size(KOI_ALGO_WORKGROUP_SIZE, 1, 1)
void KOI_ALGO_NAME_(prefix_scan_reduced_indirect)(
    KOI_ALGO_MONOID * const reduced,
    const unsigned * const count,
    const unsigned capacity
)
{
    __workgroup__ KOI_ALGO_MONOID sh[KOI_ALGO_WORKGROUP_SIZE];
    KOI_ALGO_NAME_(prefix_scan_reduced_body)(
        sh,
        reduced,
        koi_algo_groups_for(KOI_ALGO_NAME_(prefix_count)(count, capacity), KOI_ALGO_WORKGROUP_SIZE)
    );
}

__compute__ koi_workgroup_size(KOI_ALGO_WORKGROUP_SIZE, 1, 1)
void KOI_ALGO_NAME_(prefix_scan_single_indirect)(
    const KOI_ALGO_INPUT * const inputs,
    KOI_ALGO_MONOID * const monoids,
    const unsigned * const count,
    const unsigned capacity
)
{
    __workgroup__ KOI_ALGO_MONOID sh[KOI_ALGO_WORKGROUP_SIZE];
    KOI_ALGO_NAME_(prefix_scan_single_body)(sh, inputs, monoids, KOI_ALGO_NAME_(prefix_count)(count, capacity));
}

__compute__ koi_workgroup_size(KOI_ALGO_WORKGROUP_SIZE, 1, 1)
void KOI_ALGO_NAME_(prefix_scan_indirect)(
    const KOI_ALGO_INPUT * const inputs,
    const KOI_ALGO_MONOID * const reduced,
    KOI_ALGO_MONOID * const monoids,
    const unsigned * const count,
    const unsigned capacity
)
{
    __workgroup__ KOI_ALGO_MONOID sh[KOI_ALGO_WORKGROUP_SIZE];
    KOI_ALGO_NAME_(prefix_scan_body)(sh, inputs, reduced, monoids, KOI_ALGO_NAME_(prefix_count)(count, capacity));
}

KOI_ALGO_EXPORT unsigned KOI_ALGO_NAME_(prefix_groups_n)(const unsigned n)
{
    return (unsigned)(((unsigned long long)n + KOI_ALGO_WORKGROUP_SIZE - 1u) / KOI_ALGO_WORKGROUP_SIZE);
}

KOI_ALGO_EXPORT koi_result KOI_ALGO_NAME_(prefix_sum)(
    koi_dptr(KOI_ALGO_INPUT) inputs,
    koi_dptr(KOI_ALGO_MONOID) reduced,
    koi_dptr(KOI_ALGO_MONOID) monoids,
    const unsigned n
)
{
    if (n == 0u) return KOI_SUCCESS;

    const unsigned groups_n = KOI_ALGO_NAME_(prefix_groups_n)(n);

    if (groups_n <= KOI_ALGO_SCAN_SINGLE_GROUPS)
    {
        return KOI_ALGO_LAUNCH(KOI_ALGO_NAME_(prefix_scan_single), koi_dim3_make(1, 1, 1), inputs, monoids, n);
    }

    unsigned grid[3];
    koi_algo_grid_write(groups_n, grid);
    const koi_dim3 groups = koi_dim3_make(grid[0], grid[1], grid[2]);
    koi_result result;

    result = KOI_ALGO_LAUNCH(KOI_ALGO_NAME_(prefix_reduce), groups, inputs, reduced, n);
    if (result != KOI_SUCCESS) return result;

    result = KOI_ALGO_LAUNCH(KOI_ALGO_NAME_(prefix_scan_reduced), koi_dim3_make(1, 1, 1), reduced, groups_n);
    if (result != KOI_SUCCESS) return result;

    return KOI_ALGO_LAUNCH(KOI_ALGO_NAME_(prefix_scan), groups, inputs, reduced, monoids, n);
}

KOI_ALGO_EXPORT koi_result KOI_ALGO_NAME_(prefix_sum_indirect)(
    koi_dptr(KOI_ALGO_INPUT) inputs,
    koi_dptr(KOI_ALGO_MONOID) reduced,
    koi_dptr(KOI_ALGO_MONOID) monoids,
    const unsigned capacity,
    koi_dptr(unsigned) count,
    koi_dptr(koi_dispatch_indirect_args) dispatch
)
{
    if (capacity == 0u) return KOI_SUCCESS;

    const koi_result result = KOI_ALGO_LAUNCH(
        KOI_ALGO_NAME_(prefix_setup), koi_dim3_make(1, 1, 1),
        count, (koi_dptr(unsigned))dispatch, capacity
    );
    if (result != KOI_SUCCESS) return result;

    return KOI_ALGO_NAME_(prefix_sum_indirect_dispatched)(inputs, reduced, monoids, capacity, count, dispatch);
}

KOI_ALGO_EXPORT koi_result KOI_ALGO_NAME_(prefix_sum_indirect_dispatched)(
    koi_dptr(KOI_ALGO_INPUT) inputs,
    koi_dptr(KOI_ALGO_MONOID) reduced,
    koi_dptr(KOI_ALGO_MONOID) monoids,
    const unsigned capacity,
    koi_dptr(unsigned) count,
    koi_dptr(koi_dispatch_indirect_args) dispatch
)
{
    if (capacity == 0u) return KOI_SUCCESS;

    koi_result result = KOI_ALGO_LAUNCH_INDIRECT(
        KOI_ALGO_NAME_(prefix_reduce_indirect), dispatch,
        inputs, reduced, count, capacity
    );
    if (result != KOI_SUCCESS) return result;

    result = KOI_ALGO_LAUNCH_INDIRECT(
        KOI_ALGO_NAME_(prefix_scan_reduced_indirect), dispatch + 1,
        reduced, count, capacity
    );
    if (result != KOI_SUCCESS) return result;

    result = KOI_ALGO_LAUNCH_INDIRECT(
        KOI_ALGO_NAME_(prefix_scan_indirect), dispatch,
        inputs, reduced, monoids, count, capacity
    );
    if (result != KOI_SUCCESS) return result;

    return KOI_ALGO_LAUNCH_INDIRECT(
        KOI_ALGO_NAME_(prefix_scan_single_indirect), dispatch + 2,
        inputs, monoids, count, capacity
    );
}

KOI_ALGO_EXPORT KOI_ALGO_MONOID KOI_ALGO_NAME_(prefix_sum_sequential)(
    const KOI_ALGO_INPUT * const inputs,
    KOI_ALGO_MONOID * const monoids,
    const unsigned n
)
{
    KOI_ALGO_MONOID agg = KOI_ALGO_IDENTITY();
    for (unsigned i = 0u; i < n; i++)
    {
        if (monoids != KOI_ALGO_NULL) monoids[i] = agg;
        agg = KOI_ALGO_COMBINE(agg, KOI_ALGO_FROM_INPUT(inputs[i], i));
    }
    return agg;
}

#endif // KOI_ALGO_PREFIX_SUM_IMPLEMENTATION

/************** RADIX SORT ****************/

#if defined(KOI_ALGO_RADIX_SORT_DECLARATION) || defined(KOI_ALGO_RADIX_SORT_IMPLEMENTATION)

#ifndef KOI_ALGO_WORKGROUP_SIZE
#   define KOI_ALGO_WORKGROUP_SIZE 256u
#endif

#endif

#ifdef KOI_ALGO_RADIX_SORT_DECLARATION

KOI_ALGO_EXPORT unsigned KOI_ALGO_NAME_(radix_groups_n)(unsigned capacity);
KOI_ALGO_EXPORT unsigned KOI_ALGO_NAME_(radix_histograms_n)(unsigned capacity);

KOI_ALGO_EXPORT unsigned KOI_ALGO_NAME_(radix_dispatch_n)(void);

KOI_ALGO_EXPORT koi_result KOI_ALGO_NAME_(radix_sort)(
    koi_dptr(KOI_ALGO_ITEM) items,
    koi_dptr(KOI_ALGO_ITEM) scratch,
    koi_dptr(unsigned) histograms,
    koi_dptr(unsigned) offsets,
    koi_dptr(unsigned) reduced,
    unsigned capacity,
    koi_dptr(unsigned) count,
    koi_dptr(koi_dispatch_indirect_args) dispatch,
    koi_dptr(unsigned) histograms_count,
    unsigned key_bits,
    unsigned param,
    koi_dptr(KOI_ALGO_ITEM) * sorted
);

KOI_ALGO_EXPORT void KOI_ALGO_NAME_(radix_sort_sequential)(
    KOI_ALGO_ITEM * items,
    KOI_ALGO_ITEM * scratch,
    unsigned n,
    unsigned key_bits,
    unsigned param
);

#endif // KOI_ALGO_RADIX_SORT_DECLARATION

#ifdef KOI_ALGO_RADIX_SORT_IMPLEMENTATION

typedef char KOI_ALGO_NAME_(radix_workgroup_size_check)[
    (KOI_ALGO_WORKGROUP_SIZE & (KOI_ALGO_WORKGROUP_SIZE - 1u)) == 0u &&
    KOI_ALGO_WORKGROUP_SIZE >= KOI_ALGO_RADIX_BINS ? 1 : -1
];

#define KOI_ALGO_RADIX_SCAN_(b) KOI_ALGO_CONCAT(KOI_ALGO_RADIX_SCAN, b)

__device__ static unsigned KOI_ALGO_NAME_(radix_count)(const unsigned * const count, const unsigned capacity)
{
    const unsigned n = count[0];
    return n < capacity ? n : capacity;
}

// Inclusive Hillis-Steele scan of one unsigned per invocation; sh[l] holds the
// inclusive value afterwards, visible to the whole workgroup.
__device__ static unsigned KOI_ALGO_NAME_(radix_workgroup_scan)(unsigned * const sh, unsigned value)
{
    const unsigned l = koi_local_index;
    sh[l] = value;
    for (unsigned offset = 1u; offset < KOI_ALGO_WORKGROUP_SIZE; offset <<= 1u)
    {
        koi_workgroup_barrier();
        if (l >= offset) value += sh[l - offset];
        koi_workgroup_barrier();
        sh[l] = value;
    }
    koi_workgroup_barrier();
    return value;
}

// histograms[digit * groups_n + workgroup] = the workgroup's items with digit
__compute__ koi_workgroup_size(KOI_ALGO_WORKGROUP_SIZE, 1, 1)
void KOI_ALGO_NAME_(radix_histogram)(
    const KOI_ALGO_ITEM * const items,
    const unsigned * const count,
    unsigned * const histograms,
    const unsigned capacity,
    const unsigned shift,
    const unsigned param
)
{
    __workgroup__ _Atomic unsigned bins[KOI_ALGO_RADIX_BINS];

    const unsigned l = koi_local_index;
    const unsigned wg = koi_algo_workgroup_index();
    const unsigned i = wg * KOI_ALGO_WORKGROUP_SIZE + l;
    const unsigned n = KOI_ALGO_NAME_(radix_count)(count, capacity);
    const unsigned groups_n = koi_algo_groups_for(n, KOI_ALGO_WORKGROUP_SIZE);

    if (l < KOI_ALGO_RADIX_BINS) atomic_store_explicit(&bins[l], 0u, memory_order_relaxed);
    koi_workgroup_barrier();
    if (i < n)
    {
        const unsigned digit = KOI_ALGO_RADIX_DIGIT(items[i], shift, param) & (KOI_ALGO_RADIX_BINS - 1u);
        atomic_fetch_add_explicit(&bins[digit], 1u, memory_order_relaxed);
    }
    koi_workgroup_barrier();
    // (the grid's last row past the items writes nothing)
    if (l < KOI_ALGO_RADIX_BINS && wg < groups_n)
    {
        histograms[l * groups_n + wg] = atomic_load_explicit(&bins[l], memory_order_relaxed);
    }
}

// Sorts the workgroup's items by digit in workgroup memory, then writes each
// to its (digit, workgroup) offset plus its rank among its digit (its
// position less its digit's first). Invocations past the count are sorted
// along (as the last digit) but never written; they come after every real
// item of that digit, so they don't change any rank.
__compute__ koi_workgroup_size(KOI_ALGO_WORKGROUP_SIZE, 1, 1)
void KOI_ALGO_NAME_(radix_scatter)(
    const KOI_ALGO_ITEM * const in,
    KOI_ALGO_ITEM * const out,
    const unsigned * const count,
    const unsigned * const offsets,
    const unsigned capacity,
    const unsigned shift,
    const unsigned param
)
{
    __workgroup__ KOI_ALGO_ITEM sh_item[KOI_ALGO_WORKGROUP_SIZE];
    __workgroup__ unsigned sh_digit[KOI_ALGO_WORKGROUP_SIZE];
    __workgroup__ unsigned sh_src[KOI_ALGO_WORKGROUP_SIZE];
    __workgroup__ unsigned sh_scan[KOI_ALGO_WORKGROUP_SIZE];
    __workgroup__ unsigned sh_start[KOI_ALGO_RADIX_BINS];

    const unsigned l = koi_local_index;
    const unsigned wg = koi_algo_workgroup_index();
    const unsigned base = wg * KOI_ALGO_WORKGROUP_SIZE;
    const unsigned n = KOI_ALGO_NAME_(radix_count)(count, capacity);
    const unsigned groups_n = koi_algo_groups_for(n, KOI_ALGO_WORKGROUP_SIZE);

    unsigned digit = KOI_ALGO_RADIX_BINS - 1u;
    if (base + l < n)
    {
        const KOI_ALGO_ITEM item = in[base + l];
        sh_item[l] = item;
        digit = KOI_ALGO_RADIX_DIGIT(item, shift, param) & (KOI_ALGO_RADIX_BINS - 1u);
    }
    sh_digit[l] = digit;
    sh_src[l] = l;
    koi_workgroup_barrier();

    // stable splits on the digit's bits, low to high: invocation l holds the
    // item at position l
    for (unsigned bit = 0u; bit < KOI_ALGO_RADIX_BITS; bit++)
    {
        const unsigned d = sh_digit[l];
        const unsigned src = sh_src[l];
        const unsigned zero = ((d >> bit) & 1u) == 0u ? 1u : 0u;
        const unsigned zeros_through = KOI_ALGO_NAME_(radix_workgroup_scan)(sh_scan, zero);
        const unsigned zeros = sh_scan[KOI_ALGO_WORKGROUP_SIZE - 1u];
        const unsigned zeros_before = zeros_through - zero;
        const unsigned to = zero != 0u ? zeros_before : zeros + (l - zeros_before);
        koi_workgroup_barrier();
        sh_digit[to] = d;
        sh_src[to] = src;
        koi_workgroup_barrier();
    }

    const unsigned d = sh_digit[l];
    const unsigned src = sh_src[l];
    if (l == 0u || sh_digit[l - 1u] != d) sh_start[d] = l;
    koi_workgroup_barrier();

    if (base + src < n)
    {
        out[offsets[d * groups_n + wg] + (l - sh_start[d])] = sh_item[src];
    }
}

// the sort's dispatches: the items' workgroups (dispatch[0]), and its
// histograms' scan, 16 per workgroup of the items: their count and the
// scan's three dispatches (dispatch[1] to [3])
__compute__ koi_workgroup_size(1, 1, 1)
void KOI_ALGO_NAME_(radix_setup)(
    const unsigned * const count,
    unsigned * const dispatch,
    unsigned * const histograms_count,
    const unsigned capacity
)
{
    const unsigned groups = koi_algo_groups_for(KOI_ALGO_NAME_(radix_count)(count, capacity), KOI_ALGO_WORKGROUP_SIZE);
    koi_algo_grid_write(groups, dispatch);
    histograms_count[0] = groups * KOI_ALGO_RADIX_BINS;
    KOI_ALGO_RADIX_SCAN_(prefix_write_dispatch)(groups * KOI_ALGO_RADIX_BINS, dispatch, 3u);
}

KOI_ALGO_EXPORT unsigned KOI_ALGO_NAME_(radix_dispatch_n)(void)
{
    return 4u;
}

KOI_ALGO_EXPORT unsigned KOI_ALGO_NAME_(radix_groups_n)(const unsigned capacity)
{
    return (unsigned)(((unsigned long long)capacity + KOI_ALGO_WORKGROUP_SIZE - 1u) / KOI_ALGO_WORKGROUP_SIZE);
}

KOI_ALGO_EXPORT unsigned KOI_ALGO_NAME_(radix_histograms_n)(const unsigned capacity)
{
    return KOI_ALGO_NAME_(radix_groups_n)(capacity) * KOI_ALGO_RADIX_BINS;
}

KOI_ALGO_EXPORT koi_result KOI_ALGO_NAME_(radix_sort)(
    koi_dptr(KOI_ALGO_ITEM) items,
    koi_dptr(KOI_ALGO_ITEM) scratch,
    koi_dptr(unsigned) histograms,
    koi_dptr(unsigned) offsets,
    koi_dptr(unsigned) reduced,
    const unsigned capacity,
    koi_dptr(unsigned) count,
    koi_dptr(koi_dispatch_indirect_args) dispatch,
    koi_dptr(unsigned) histograms_count,
    const unsigned key_bits,
    const unsigned param,
    koi_dptr(KOI_ALGO_ITEM) * const sorted
)
{
    *sorted = items;
    if (capacity == 0u || key_bits == 0u) return KOI_SUCCESS;

    const unsigned histograms_n = KOI_ALGO_NAME_(radix_histograms_n)(capacity);

    koi_result result = KOI_ALGO_LAUNCH(
        KOI_ALGO_NAME_(radix_setup), koi_dim3_make(1, 1, 1),
        count, (koi_dptr(unsigned))dispatch, histograms_count, capacity
    );
    if (result != KOI_SUCCESS) return result;

    koi_dptr(KOI_ALGO_ITEM) src = items;
    koi_dptr(KOI_ALGO_ITEM) dst = scratch;
    for (unsigned shift = 0u; shift < key_bits; shift += KOI_ALGO_RADIX_BITS)
    {
        result = KOI_ALGO_LAUNCH_INDIRECT(
            KOI_ALGO_NAME_(radix_histogram), dispatch,
            src, count, histograms, capacity, shift, param
        );
        if (result != KOI_SUCCESS) return result;

        // (the histograms the items fill, histograms_count of them)
        result = KOI_ALGO_RADIX_SCAN_(prefix_sum_indirect_dispatched)(
            histograms, reduced, offsets, histograms_n, histograms_count, dispatch + 1
        );
        if (result != KOI_SUCCESS) return result;

        result = KOI_ALGO_LAUNCH_INDIRECT(
            KOI_ALGO_NAME_(radix_scatter), dispatch,
            src, dst, count, offsets, capacity, shift, param
        );
        if (result != KOI_SUCCESS) return result;

        koi_dptr(KOI_ALGO_ITEM) const t = src;
        src = dst;
        dst = t;
    }

    *sorted = src;
    return KOI_SUCCESS;
}

KOI_ALGO_EXPORT void KOI_ALGO_NAME_(radix_sort_sequential)(
    KOI_ALGO_ITEM * const items,
    KOI_ALGO_ITEM * const scratch,
    const unsigned n,
    const unsigned key_bits,
    const unsigned param
)
{
    KOI_ALGO_ITEM * src = items;
    KOI_ALGO_ITEM * dst = scratch;
    for (unsigned shift = 0u; shift < key_bits; shift += KOI_ALGO_RADIX_BITS)
    {
        unsigned starts[KOI_ALGO_RADIX_BINS] = { 0u };
        for (unsigned i = 0u; i < n; i++)
        {
            starts[KOI_ALGO_RADIX_DIGIT(src[i], shift, param) & (KOI_ALGO_RADIX_BINS - 1u)]++;
        }
        unsigned sum = 0u;
        for (unsigned d = 0u; d < KOI_ALGO_RADIX_BINS; d++)
        {
            const unsigned c = starts[d];
            starts[d] = sum;
            sum += c;
        }
        for (unsigned i = 0u; i < n; i++)
        {
            dst[starts[KOI_ALGO_RADIX_DIGIT(src[i], shift, param) & (KOI_ALGO_RADIX_BINS - 1u)]++] = src[i];
        }
        KOI_ALGO_ITEM * const t = src;
        src = dst;
        dst = t;
    }
    if (src != items)
    {
        for (unsigned i = 0u; i < n; i++) items[i] = src[i];
    }
}

#undef KOI_ALGO_RADIX_SCAN_

#endif // KOI_ALGO_RADIX_SORT_IMPLEMENTATION

#undef KOI_ALGO_PREFIX_SUM_DECLARATION
#undef KOI_ALGO_PREFIX_SUM_IMPLEMENTATION

#undef KOI_ALGO_NAME
#undef KOI_ALGO_INPUT
#undef KOI_ALGO_MONOID
#undef KOI_ALGO_IDENTITY
#undef KOI_ALGO_COMBINE
#undef KOI_ALGO_FROM_INPUT
#undef KOI_ALGO_WORKGROUP_SIZE
#undef KOI_ALGO_PREFIX_SUM_U8_TAG
#undef KOI_ALGO_RADIX_SORT_DECLARATION
#undef KOI_ALGO_RADIX_SORT_IMPLEMENTATION
#undef KOI_ALGO_ITEM
#undef KOI_ALGO_RADIX_DIGIT
#undef KOI_ALGO_RADIX_SCAN

#ifndef KOI_ALGO_LICENSE
#define KOI_ALGO_LICENSE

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

#endif // KOI_ALGO_LICENSE
