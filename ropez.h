// Copyright (C) 2026 Hollin Wilkins
// SPDX-License-Identifier: Zlib

#ifndef ROPEZ_H
#define ROPEZ_H

/*

ropez.h v0.1.0 - a rope for editing text
by Hollin Wilkins

SECURITY
    This library provides no security guarantees whatsoever.

WHAT DOES THIS LIBRARY DO?
    A rope holds text as a balanced tree of chunks, so that editing anywhere in
    a large text, finding a line, or converting between byte, UTF-16 and code
    point offsets costs O(log n), not O(n). It follows xi-editor's "rope
    science" (https://xi-editor.io/docs/rope_science_00.html) and its rope:

    -   a B-tree: leaves of ROPEZ_MIN_LEAF to ROPEZ_MAX_LEAF bytes of UTF-8,
        internal nodes of ROPEZ_MIN_CHILDREN to ROPEZ_MAX_CHILDREN children
    -   each node caches a summary of its text (ropez_info): bytes, UTF-16
        code units, code points, lines and flags, which combine by addition,
        so every measure and conversion descends the tree once
    -   nodes are immutable and reference counted: an edit makes a new rope
        sharing everything it didn't change, so an old rope (a snapshot) stays
        valid and costs nothing to keep

FEATURES
    -   no hidden allocations: nodes come from a pool, in a buffer the caller
        sizes, or grown from a mems_allocator (hw_mems.h)
    -   persistent ropes: ropez_retain is a snapshot in O(1)
    -   slice, concatenate, replace in O(log n)
    -   measures and conversions between bytes, UTF-16 code units, code points
        and lines in O(log n); lines end at '\n' (so "\r\n" ends one line; a
        lone '\r' is an ordinary character), as xi's
    -   cursors: a rope's chunks in order, forward and backward

LIMITS
    Text is UTF-8 and is not validated: invalid bytes are kept, and counted as
    best they can be (a lead byte starts a code point).

COMPILING & LINKING
    In one C file:
        #define ROPEZ_IMPLEMENTATION
        #include "ropez.h"
    ROPEZ_STATIC makes every function static. hw_mems.h must be on the include
    path. ROPEZ_ATOMIC makes reference counts atomic (C11), for ropes shared
    between threads.

MEMORY
    Every rope operation that makes nodes reserves the most it could need
    first; if the pool can't supply them it returns ropez_alloc and changes
    nothing. So an operation never fails halfway.

OWNERSHIP
    A ropez_rope owns one reference to its root. Functions taking a rope as
    input borrow it; functions with an `out` rope give the caller a new
    reference, released with ropez_release. Cursors borrow their rope.

*/

#include "hw_mems.h"

#ifndef ROPEZ_NO_CRT
#   include <stddef.h>
#   include <stdint.h>
#   include <stdbool.h>
#   include <string.h>
#   ifndef ROPEZ_MEMCPY
#       define ROPEZ_MEMCPY memcpy
#   endif
#   ifndef ROPEZ_MEMMOVE
#       define ROPEZ_MEMMOVE memmove
#   endif
#endif

#ifndef ROPEZ_ASSERT
#   ifdef ROPEZ_NO_CRT
#       define ROPEZ_ASSERT(x) ((void)0)
#   else
#       include <assert.h>
#       define ROPEZ_ASSERT(x) assert(x)
#   endif
#endif

#ifdef ROPEZ_STATIC
#   define ROPEZ_EXPORT static
#else
#   ifdef __cplusplus
#       define ROPEZ_EXPORT extern "C"
#   else
#       define ROPEZ_EXPORT extern
#   endif
#endif

typedef size_t ropez_size;
typedef uint8_t ropez_u8;
typedef uint32_t ropez_u32;
typedef bool ropez_bool;

// leaves' bytes, and internal nodes' children (xi's)
#define ROPEZ_MIN_LEAF 511
#define ROPEZ_MAX_LEAF 1024
#define ROPEZ_MIN_CHILDREN 4
#define ROPEZ_MAX_CHILDREN 8
// deeper than any rope fits in memory (4^32 leaves)
#define ROPEZ_MAX_HEIGHT 32

typedef enum ropez_result_enum
{
    ropez_ok = 0,
    ropez_error = 1,
    // the pool couldn't supply the nodes it needed: nothing was changed
    ropez_alloc = 2,
} ropez_result_enum;
typedef ropez_u32 ropez_result;

// what a text holds, for fast paths (bytes, code points and UTF-16 agree when
// it's all ASCII)
typedef enum ropez_flag_enum
{
    ropez_flag_non_ascii = 1u << 0,
    // code points past U+FFFF (two UTF-16 code units)
    ropez_flag_non_bmp = 1u << 1,
    ropez_flag_cr = 1u << 2,
    ropez_flag_tab = 1u << 3,
    // other C0 controls and DEL
    ropez_flag_control = 1u << 4,
} ropez_flag_enum;

// a text's summary: its measures, which add, and its flags, which or
typedef struct ropez_info
{
    ropez_size bytes;
    ropez_size utf16;
    ropez_size codepoints;
    // '\n's: the lines are one more
    ropez_size lines;
    ropez_u32 flags;
} ropez_info;

typedef enum ropez_metric_enum
{
    ropez_metric_bytes = 0,
    ropez_metric_utf16 = 1,
    ropez_metric_codepoints = 2,
    // a line's offset is its start: just after the '\n' before it
    ropez_metric_lines = 3,
} ropez_metric_enum;
typedef ropez_u32 ropez_metric;

typedef struct ropez__node ropez__node;
typedef struct ropez_pool ropez_pool;

// a rope: its root (NULL: empty)
typedef struct ropez_rope
{
    ropez__node * root;
} ropez_rope;

// a position in a rope's chunks (it borrows the rope)
typedef struct ropez_cursor
{
    ropez_rope rope;
    // the current leaf, and its first byte's offset
    const ropez__node * leaf;
    ropez_size start;
    // the path to it: each level's node and the child taken
    const ropez__node * nodes[ROPEZ_MAX_HEIGHT];
    ropez_u32 indices[ROPEZ_MAX_HEIGHT];
    ropez_u32 depth;
} ropez_cursor;

/* ---- pools ---- */

// a pool in buffer (buffer_len bytes) for at most max_nodes nodes; NULL
// buffer: required_size is the bytes it needs
ROPEZ_EXPORT ropez_result ropez_pool_init(
    ropez_pool ** pool,
    ropez_size max_nodes,
    ropez_size buffer_len,
    void * buffer,
    ropez_size * required_size
);
// a pool that grows from allocator
ROPEZ_EXPORT ropez_result ropez_pool_init_alloc(ropez_pool ** pool, const mems_allocator * allocator);
ROPEZ_EXPORT void ropez_pool_deinit_alloc(ropez_pool * pool, const mems_allocator * allocator);
// the nodes in use (a rope of n bytes takes about n / 768 leaves and a few
// more for the nodes above them)
ROPEZ_EXPORT ropez_size ropez_pool_nodes_used(const ropez_pool * pool);
// a node's bytes in a pool
ROPEZ_EXPORT ropez_size ropez_pool_node_size(void);

/* ---- ropes ---- */

ROPEZ_EXPORT ropez_result ropez_from_utf8(ropez_pool * pool, const char * text, ropez_size len, ropez_rope * out);
// another reference to rope: a snapshot
ROPEZ_EXPORT ropez_rope ropez_retain(ropez_rope rope);
ROPEZ_EXPORT void ropez_release(ropez_pool * pool, ropez_rope rope);

ROPEZ_EXPORT ropez_size ropez_len(ropez_rope rope);
ROPEZ_EXPORT ropez_info ropez_get_info(ropez_rope rope);
// whether two ropes share their root (a cheap "unchanged")
ROPEZ_EXPORT ropez_bool ropez_same(ropez_rope a, ropez_rope b);

// a + b
ROPEZ_EXPORT ropez_result ropez_concat(ropez_pool * pool, ropez_rope a, ropez_rope b, ropez_rope * out);
// bytes [start, end) (clamped to the rope)
ROPEZ_EXPORT ropez_result ropez_slice(ropez_pool * pool, ropez_rope rope, ropez_size start, ropez_size end, ropez_rope * out);
// bytes [start, end) replaced by with's text
ROPEZ_EXPORT ropez_result ropez_replace(
    ropez_pool * pool, ropez_rope rope, ropez_size start, ropez_size end, ropez_rope with, ropez_rope * out
);
// bytes [start, end) replaced by text
ROPEZ_EXPORT ropez_result ropez_replace_utf8(
    ropez_pool * pool, ropez_rope rope, ropez_size start, ropez_size end, const char * text, ropez_size len, ropez_rope * out
);

// bytes [start, end) copied into out (clamped; returns the bytes copied)
ROPEZ_EXPORT ropez_size ropez_copy(ropez_rope rope, ropez_size start, ropez_size end, char * out);

/* ---- measures ---- */

ROPEZ_EXPORT ropez_size ropez_measure(ropez_rope rope, ropez_metric metric);
// the position `offset` (in `from`'s units from the start) in `to`'s units;
// an offset past the end is the end. Offsets are expected at their units'
// boundaries (a code point's first byte).
ROPEZ_EXPORT ropez_size ropez_convert(ropez_rope rope, ropez_size offset, ropez_metric from, ropez_metric to);
// line `line`'s first byte (the end past the last line)
ROPEZ_EXPORT ropez_size ropez_line_start(ropez_rope rope, ropez_size line);
// the line holding byte `offset`
ROPEZ_EXPORT ropez_size ropez_line_of(ropez_rope rope, ropez_size offset);
// the lines: '\n's plus one
ROPEZ_EXPORT ropez_size ropez_line_count(ropez_rope rope);
// `offset` moved back to the first byte of its code point
ROPEZ_EXPORT ropez_size ropez_codepoint_floor(ropez_rope rope, ropez_size offset);

/* ---- cursors ---- */

// at the chunk holding byte offset (the last chunk at the end)
ROPEZ_EXPORT void ropez_cursor_init(ropez_cursor * cursor, ropez_rope rope, ropez_size offset);
// the current chunk: its bytes, length and first byte's offset (false: none,
// an empty rope)
ROPEZ_EXPORT ropez_bool ropez_cursor_chunk(const ropez_cursor * cursor, const char ** bytes, ropez_size * len, ropez_size * start);
// to the next or previous chunk (false: none; the cursor stays)
ROPEZ_EXPORT ropez_bool ropez_cursor_next(ropez_cursor * cursor);
ROPEZ_EXPORT ropez_bool ropez_cursor_prev(ropez_cursor * cursor);

/* ---- deltas ---- */

// An edit as a whole (xi's Delta): the new text, as ranges copied from the
// old text (in order, not overlapping) and ropes inserted between them. What
// isn't copied is deleted. A delta holds references to its inserted ropes
// and grows its list from its allocator.
typedef struct ropez_delta_el
{
    // an inserted rope (insert), or copied old bytes [start, end)
    ropez_bool is_insert;
    ropez_size start;
    ropez_size end;
    ropez_rope insert;
} ropez_delta_el;

typedef struct ropez_delta
{
    ropez_delta_el * els;
    ropez_size n;
    ropez_size cap;
    // the old text's length (the text it applies to)
    ropez_size base_len;
    // the end of the last range copied (the next starts there or after)
    ropez_size copied;
    const mems_allocator * allocator;
} ropez_delta;

// where a position at an insertion goes: before the inserted text, or after
typedef enum ropez_bias_enum
{
    ropez_bias_before = 0,
    ropez_bias_after = 1,
} ropez_bias_enum;
typedef ropez_u32 ropez_bias;

ROPEZ_EXPORT void ropez_delta_init(ropez_delta * delta, ropez_size base_len, const mems_allocator * allocator);
// its inserted ropes released, its list freed
ROPEZ_EXPORT void ropez_delta_deinit(ropez_pool * pool, ropez_delta * delta);
// appended: old bytes [start, end) (after the last copied range), or a rope
// (a new reference is taken)
ROPEZ_EXPORT ropez_result ropez_delta_copy(ropez_delta * delta, ropez_size start, ropez_size end);
ROPEZ_EXPORT ropez_result ropez_delta_insert(ropez_delta * delta, ropez_rope rope);
// a delta replacing old bytes [start, end) with rope (in a delta made with
// ropez_delta_init)
ROPEZ_EXPORT ropez_result ropez_delta_replace(ropez_delta * delta, ropez_size start, ropez_size end, ropez_rope rope);
// the new text's length
ROPEZ_EXPORT ropez_size ropez_delta_new_len(const ropez_delta * delta);

// the delta applied to base (whose length is its base_len)
ROPEZ_EXPORT ropez_result ropez_apply(ropez_pool * pool, ropez_rope base, const ropez_delta * delta, ropez_rope * out);
// old offset -> new offset: copied bytes keep their place; deleted ones go
// to where their deletion is; at an insertion, `bias` picks its side
ROPEZ_EXPORT ropez_size ropez_delta_map(const ropez_delta * delta, ropez_size offset, ropez_bias bias);
// the delta undoing `delta` (base: the text it applied to), into out (made
// here, with delta's allocator; deinit it, also after a failure)
ROPEZ_EXPORT ropez_result ropez_delta_invert(ropez_pool * pool, const ropez_delta * delta, ropez_rope base, ropez_delta * out);
// a then b, as one delta (b applies to a's new text), into out (as invert's)
ROPEZ_EXPORT ropez_result ropez_delta_compose(ropez_pool * pool, const ropez_delta * a, const ropez_delta * b, ropez_delta * out);
// b, made against the same text as a, moved to apply after a. Where both
// insert at one place, a_first puts a's text first. b's deletions take text a
// inserted strictly inside them, not at their edges (xi's intervals). Into
// out (as invert's).
ROPEZ_EXPORT ropez_result ropez_delta_transform(
    ropez_pool * pool, const ropez_delta * b, const ropez_delta * a, ropez_bool a_first, ropez_delta * out
);

/* ---- checks ---- */

// whether rope's tree keeps its invariants: sizes, heights and summaries
// (for tests)
ROPEZ_EXPORT ropez_bool ropez_check(ropez_rope rope);

#endif // ROPEZ_H

#ifdef ROPEZ_IMPLEMENTATION
#ifndef ROPEZ_IMPLEMENTATION_DONE
#define ROPEZ_IMPLEMENTATION_DONE

#ifdef ROPEZ_ATOMIC
#   include <stdatomic.h>
typedef _Atomic ropez_u32 ropez__refs;
#   define ROPEZ__REF_INC(r) atomic_fetch_add_explicit(&(r), 1u, memory_order_relaxed)
#   define ROPEZ__REF_DEC(r) (atomic_fetch_sub_explicit(&(r), 1u, memory_order_acq_rel) - 1u)
#   define ROPEZ__REF_GET(r) atomic_load_explicit(&(r), memory_order_acquire)
#else
typedef ropez_u32 ropez__refs;
#   define ROPEZ__REF_INC(r) ((r)++)
#   define ROPEZ__REF_DEC(r) (--(r))
#   define ROPEZ__REF_GET(r) (r)
#endif

struct ropez__node
{
    ropez__refs refs;
    // 0: a leaf
    ropez_u32 height;
    // a leaf's bytes, or an internal node's children
    ropez_u32 n;
    ropez_info info;
    union
    {
        char text[ROPEZ_MAX_LEAF];
        ropez__node * children[ROPEZ_MAX_CHILDREN];
    } u;
};

// a free node: the next one
typedef struct ropez__free
{
    struct ropez__free * next;
} ropez__free;

// the nodes a pool grows by
#define ROPEZ__CHUNK_NODES 64u

typedef struct ropez__chunk
{
    struct ropez__chunk * next;
} ropez__chunk;

struct ropez_pool
{
    ropez__free * free;
    ropez_size free_n;
    ropez_size used;
    // the most in use at once (for sizing pools)
    ropez_size peak;
    // grown from allocator (NULL: a fixed buffer)
    const mems_allocator * allocator;
    ropez__chunk * chunks;
};

/* ---- pools ---- */

ROPEZ_EXPORT ropez_size ropez_pool_node_size(void)
{
    return sizeof(ropez__node);
}

ROPEZ_EXPORT ropez_result ropez_pool_init(
    ropez_pool ** const pool,
    const ropez_size max_nodes,
    const ropez_size buffer_len,
    void * const buffer,
    ropez_size * const required_size
)
{
    const ropez_size header = MEMS_ALIGN_FORWARD(sizeof(ropez_pool), MEMS_ALIGNOF(ropez__node));
    const ropez_size need = header + max_nodes * sizeof(ropez__node);
    if (required_size != NULL) *required_size = need;
    if (buffer == NULL) return ropez_ok;
    if (pool == NULL || buffer_len < need) return ropez_alloc;
    if (((uintptr_t)buffer & (MEMS_ALIGNOF(ropez__node) - 1u)) != 0u) return ropez_error;
    ropez_pool * const p = (ropez_pool *)buffer;
    p->free = NULL;
    p->free_n = 0;
    p->used = 0;
    p->peak = 0;
    p->allocator = NULL;
    p->chunks = NULL;
    ropez__node * const nodes = (ropez__node *)((ropez_u8 *)buffer + header);
    // (last first, so they're taken in order)
    for (ropez_size i = max_nodes; i > 0; i--)
    {
        ropez__free * const f = (ropez__free *)&nodes[i - 1u];
        f->next = p->free;
        p->free = f;
    }
    p->free_n = max_nodes;
    *pool = p;
    return ropez_ok;
}

ROPEZ_EXPORT ropez_result ropez_pool_init_alloc(ropez_pool ** const pool, const mems_allocator * const allocator)
{
    if (pool == NULL || allocator == NULL) return ropez_error;
    ropez_pool * const p = (ropez_pool *)mems_allocator_alloc(allocator, MEMS_ALIGNOF(ropez_pool), sizeof(ropez_pool));
    if (p == NULL) return ropez_alloc;
    p->free = NULL;
    p->free_n = 0;
    p->used = 0;
    p->peak = 0;
    p->allocator = allocator;
    p->chunks = NULL;
    *pool = p;
    return ropez_ok;
}

ROPEZ_EXPORT void ropez_pool_deinit_alloc(ropez_pool * const pool, const mems_allocator * const allocator)
{
    if (pool == NULL) return;
    ropez__chunk * c = pool->chunks;
    while (c != NULL)
    {
        ropez__chunk * const next = c->next;
        mems_allocator_free(allocator, c);
        c = next;
    }
    mems_allocator_free(allocator, pool);
}

ROPEZ_EXPORT ropez_size ropez_pool_nodes_used(const ropez_pool * const pool)
{
    return pool != NULL ? pool->used : 0u;
}

// at least n free nodes (grown from the allocator if it has one)
static ropez_bool ropez__reserve(ropez_pool * const pool, const ropez_size n)
{
    while (pool->free_n < n)
    {
        if (pool->allocator == NULL) return false;
        const ropez_size header = MEMS_ALIGN_FORWARD(sizeof(ropez__chunk), MEMS_ALIGNOF(ropez__node));
        ropez_u8 * const block = (ropez_u8 *)mems_allocator_alloc(
            pool->allocator, MEMS_ALIGNOF(ropez__node), header + ROPEZ__CHUNK_NODES * sizeof(ropez__node)
        );
        if (block == NULL) return false;
        ropez__chunk * const c = (ropez__chunk *)block;
        c->next = pool->chunks;
        pool->chunks = c;
        ropez__node * const nodes = (ropez__node *)(block + header);
        for (ropez_size i = ROPEZ__CHUNK_NODES; i > 0; i--)
        {
            ropez__free * const f = (ropez__free *)&nodes[i - 1u];
            f->next = pool->free;
            pool->free = f;
        }
        pool->free_n += ROPEZ__CHUNK_NODES;
    }
    return true;
}

// a node, from those reserved (one with a count of 1)
static ropez__node * ropez__node_new(ropez_pool * const pool)
{
    // (reserved first; a pool with an allocator grows if that fell short)
    if (pool->free == NULL && !ropez__reserve(pool, 1u)) ROPEZ_ASSERT(!"ropez: the pool ran out inside an operation");
    ropez__free * const f = pool->free;
    pool->free = f->next;
    pool->free_n--;
    pool->used++;
    if (pool->used > pool->peak) pool->peak = pool->used;
    ropez__node * const node = (ropez__node *)f;
    node->refs = 1u;
    node->height = 0;
    node->n = 0;
    node->info = (ropez_info){ 0 };
    return node;
}

static ropez__node * ropez__retain(ropez__node * const node)
{
    if (node != NULL) ROPEZ__REF_INC(node->refs);
    return node;
}

static void ropez__release(ropez_pool * const pool, ropez__node * const node)
{
    if (node == NULL) return;
    if (ROPEZ__REF_DEC(node->refs) != 0u) return;
    if (node->height > 0)
    {
        for (ropez_u32 i = 0; i < node->n; i++) ropez__release(pool, node->u.children[i]);
    }
    ropez__free * const f = (ropez__free *)node;
    f->next = pool->free;
    pool->free = f;
    pool->free_n++;
    pool->used--;
}

/* ---- summaries ---- */

static ropez_bool ropez__continuation(const ropez_u8 b)
{
    return (b & 0xc0u) == 0x80u;
}

static ropez_info ropez__info_of(const char * const text, const ropez_size len)
{
    ropez_info info = { 0 };
    info.bytes = len;
    const ropez_u8 * const s = (const ropez_u8 *)text;
    for (ropez_size i = 0; i < len; i++)
    {
        const ropez_u8 b = s[i];
        if (b < 0x80u)
        {
            info.codepoints++;
            info.utf16++;
            if (b == '\n') info.lines++;
            else if (b == '\r') info.flags |= ropez_flag_cr;
            else if (b == '\t') info.flags |= ropez_flag_tab;
            else if (b < 0x20u || b == 0x7fu) info.flags |= ropez_flag_control;
            continue;
        }
        info.flags |= ropez_flag_non_ascii;
        if (ropez__continuation(b)) continue;
        info.codepoints++;
        // (a 4-byte sequence: two UTF-16 code units)
        if (b >= 0xf0u)
        {
            info.utf16 += 2u;
            info.flags |= ropez_flag_non_bmp;
        }
        else info.utf16++;
    }
    return info;
}

static void ropez__info_add(ropez_info * const a, const ropez_info * const b)
{
    a->bytes += b->bytes;
    a->utf16 += b->utf16;
    a->codepoints += b->codepoints;
    a->lines += b->lines;
    a->flags |= b->flags;
}

static ropez_bool ropez__info_eq(const ropez_info * const a, const ropez_info * const b)
{
    return a->bytes == b->bytes && a->utf16 == b->utf16 && a->codepoints == b->codepoints && a->lines == b->lines &&
        a->flags == b->flags;
}

static ropez_size ropez__info_measure(const ropez_info * const info, const ropez_metric metric)
{
    switch (metric)
    {
        case ropez_metric_utf16: return info->utf16;
        case ropez_metric_codepoints: return info->codepoints;
        case ropez_metric_lines: return info->lines;
        default: return info->bytes;
    }
}

/* ---- nodes ---- */

static ropez_size ropez__len(const ropez__node * const node)
{
    return node != NULL ? node->info.bytes : 0u;
}

static ropez__node * ropez__leaf_new(ropez_pool * const pool, const char * const text, const ropez_size len)
{
    ROPEZ_ASSERT(len <= ROPEZ_MAX_LEAF);
    ropez__node * const leaf = ropez__node_new(pool);
    leaf->height = 0;
    leaf->n = (ropez_u32)len;
    if (len > 0) ROPEZ_MEMCPY(leaf->u.text, text, len);
    leaf->info = ropez__info_of(text, len);
    return leaf;
}

// a node of the children (n of them, owned: taken over), all one height
static ropez__node * ropez__from_nodes(ropez_pool * const pool, ropez__node * const * const children, const ropez_u32 n)
{
    ROPEZ_ASSERT(n >= 1u && n <= ROPEZ_MAX_CHILDREN);
    if (n == 1u) return children[0];
    ropez__node * const node = ropez__node_new(pool);
    node->height = children[0]->height + 1u;
    node->n = n;
    for (ropez_u32 i = 0; i < n; i++)
    {
        ROPEZ_ASSERT(children[i]->height + 1u == node->height);
        node->u.children[i] = children[i];
        ropez__info_add(&node->info, &children[i]->info);
    }
    return node;
}

// fit to be a child: a leaf with its minimum, a node with its children's
static ropez_bool ropez__ok_child(const ropez__node * const node)
{
    return node->height == 0 ? node->n >= ROPEZ_MIN_LEAF : node->n >= ROPEZ_MIN_CHILDREN;
}

// node, owned, made unshared (copied if another holds it)
static ropez__node * ropez__make_mut(ropez_pool * const pool, ropez__node * const node)
{
    if (ROPEZ__REF_GET(node->refs) == 1u) return node;
    ropez__node * copy;
    if (node->height == 0) copy = ropez__leaf_new(pool, node->u.text, node->n);
    else
    {
        copy = ropez__node_new(pool);
        copy->height = node->height;
        copy->n = node->n;
        copy->info = node->info;
        for (ropez_u32 i = 0; i < node->n; i++) copy->u.children[i] = ropez__retain(node->u.children[i]);
    }
    ropez__release(pool, node);
    return copy;
}

// Where a leaf's text (len bytes, over ROPEZ_MAX_LEAF) splits: after the last
// '\n' from minsplit, else at a code point (xi's).
static ropez_size ropez__leaf_split(const char * const s, const ropez_size len, const ropez_size minsplit)
{
    ropez_size split = len - ROPEZ_MIN_LEAF < ROPEZ_MAX_LEAF ? len - ROPEZ_MIN_LEAF : ROPEZ_MAX_LEAF;
    for (ropez_size i = split; i >= minsplit; i--)
    {
        if (s[i - 1u] == '\n') return i;
    }
    while (split > minsplit && ropez__continuation((ropez_u8)s[split])) split--;
    return split;
}

// leaf (owned, made unshared) with text appended; returns the leaf split off
// its end when they don't fit in one (else NULL)
static ropez__node * ropez__leaf_push(ropez_pool * const pool, ropez__node ** const leaf, const char * const text, const ropez_size len)
{
    ropez__node * const l = ropez__make_mut(pool, *leaf);
    *leaf = l;
    const ropez_size total = l->n + len;
    if (total <= ROPEZ_MAX_LEAF)
    {
        ROPEZ_MEMCPY(l->u.text + l->n, text, len);
        l->n = (ropez_u32)total;
        l->info = ropez__info_of(l->u.text, total);
        return NULL;
    }
    char joined[2u * ROPEZ_MAX_LEAF];
    ROPEZ_MEMCPY(joined, l->u.text, l->n);
    ROPEZ_MEMCPY(joined + l->n, text, len);
    const ropez_size minsplit = total - ROPEZ_MAX_LEAF > ROPEZ_MIN_LEAF ? total - ROPEZ_MAX_LEAF : ROPEZ_MIN_LEAF;
    const ropez_size split = ropez__leaf_split(joined, total, minsplit);
    ROPEZ_MEMCPY(l->u.text, joined, split);
    l->n = (ropez_u32)split;
    l->info = ropez__info_of(l->u.text, split);
    return ropez__leaf_new(pool, joined + split, total - split);
}

// the children (owned, n of them, all one height) under one node, or two
// when they don't fit in one (xi's merge_nodes)
static ropez__node * ropez__merge_nodes(ropez_pool * const pool, ropez__node * const * const children, const ropez_u32 n)
{
    if (n <= ROPEZ_MAX_CHILDREN) return ropez__from_nodes(pool, children, n);
    const ropez_u32 split = n - ROPEZ_MIN_CHILDREN < ROPEZ_MAX_CHILDREN ? n - ROPEZ_MIN_CHILDREN : ROPEZ_MAX_CHILDREN;
    ropez__node * const both[2] = { ropez__from_nodes(pool, children, split), ropez__from_nodes(pool, children + split, n - split) };
    return ropez__from_nodes(pool, both, 2u);
}

static ropez__node * ropez__merge_leaves(ropez_pool * const pool, ropez__node * a, ropez__node * const b)
{
    if (ropez__ok_child(a) && ropez__ok_child(b))
    {
        ropez__node * const both[2] = { a, b };
        return ropez__from_nodes(pool, both, 2u);
    }
    ropez__node * const split = ropez__leaf_push(pool, &a, b->u.text, b->n);
    ropez__release(pool, b);
    if (split == NULL) return a;
    ropez__node * const both[2] = { a, split };
    return ropez__from_nodes(pool, both, 2u);
}

// a then b (both owned), balanced (xi's concat)
static ropez__node * ropez__concat(ropez_pool * const pool, ropez__node * const a, ropez__node * const b)
{
    if (a == NULL) return b;
    if (b == NULL) return a;
    const ropez_u32 ha = a->height;
    const ropez_u32 hb = b->height;
    ropez__node * list[2u * ROPEZ_MAX_CHILDREN];
    ropez_u32 n = 0;
    if (ha < hb)
    {
        if (ha + 1u == hb && ropez__ok_child(a))
        {
            list[n++] = a;
            for (ropez_u32 i = 0; i < b->n; i++) list[n++] = ropez__retain(b->u.children[i]);
            ropez__release(pool, b);
            return ropez__merge_nodes(pool, list, n);
        }
        ropez__node * const joined = ropez__concat(pool, a, ropez__retain(b->u.children[0]));
        if (joined->height + 1u == hb) list[n++] = joined;
        else
        {
            for (ropez_u32 i = 0; i < joined->n; i++) list[n++] = ropez__retain(joined->u.children[i]);
            ropez__release(pool, joined);
        }
        for (ropez_u32 i = 1; i < b->n; i++) list[n++] = ropez__retain(b->u.children[i]);
        ropez__release(pool, b);
        return ropez__merge_nodes(pool, list, n);
    }
    if (ha == hb)
    {
        if (ropez__ok_child(a) && ropez__ok_child(b))
        {
            list[0] = a;
            list[1] = b;
            return ropez__from_nodes(pool, list, 2u);
        }
        if (ha == 0) return ropez__merge_leaves(pool, a, b);
        for (ropez_u32 i = 0; i < a->n; i++) list[n++] = ropez__retain(a->u.children[i]);
        for (ropez_u32 i = 0; i < b->n; i++) list[n++] = ropez__retain(b->u.children[i]);
        ropez__release(pool, a);
        ropez__release(pool, b);
        return ropez__merge_nodes(pool, list, n);
    }
    if (hb + 1u == ha && ropez__ok_child(b))
    {
        for (ropez_u32 i = 0; i < a->n; i++) list[n++] = ropez__retain(a->u.children[i]);
        list[n++] = b;
        ropez__release(pool, a);
        return ropez__merge_nodes(pool, list, n);
    }
    const ropez_u32 last = a->n - 1u;
    ropez__node * const joined = ropez__concat(pool, ropez__retain(a->u.children[last]), b);
    for (ropez_u32 i = 0; i < last; i++) list[n++] = ropez__retain(a->u.children[i]);
    if (joined->height + 1u == ha) list[n++] = joined;
    else
    {
        for (ropez_u32 i = 0; i < joined->n; i++) list[n++] = ropez__retain(joined->u.children[i]);
        ropez__release(pool, joined);
    }
    ropez__release(pool, a);
    return ropez__merge_nodes(pool, list, n);
}

/* ---- building (xi's TreeBuilder) ---- */

// partly built trees, by strictly falling height; each level 1 to
// ROPEZ_MAX_CHILDREN - 1 nodes, all fit to be children when more than one
typedef struct ropez__builder
{
    ropez_pool * pool;
    ropez__node * levels[ROPEZ_MAX_HEIGHT + 1u][ROPEZ_MAX_CHILDREN];
    ropez_u32 counts[ROPEZ_MAX_HEIGHT + 1u];
    ropez_u32 depth;
} ropez__builder;

static ropez__node * ropez__builder_pop(ropez__builder * const b)
{
    ROPEZ_ASSERT(b->depth > 0);
    b->depth--;
    return ropez__from_nodes(b->pool, b->levels[b->depth], b->counts[b->depth]);
}

// node (owned) appended
static void ropez__builder_push(ropez__builder * const b, ropez__node * node)
{
    if (node == NULL) return;
    for (;;)
    {
        if (b->depth == 0 || b->levels[b->depth - 1u][0]->height > node->height)
        {
            ROPEZ_ASSERT(b->depth <= ROPEZ_MAX_HEIGHT);
            b->levels[b->depth][0] = node;
            b->counts[b->depth] = 1u;
            b->depth++;
            return;
        }
        if (b->levels[b->depth - 1u][0]->height < node->height)
        {
            node = ropez__concat(b->pool, ropez__builder_pop(b), node);
            continue;
        }
        ropez__node ** const tos = b->levels[b->depth - 1u];
        ropez_u32 * const count = &b->counts[b->depth - 1u];
        ropez__node ** const last = &tos[*count - 1u];
        if (ropez__ok_child(*last) && ropez__ok_child(node))
        {
            tos[(*count)++] = node;
        }
        else if (node->height == 0)
        {
            ropez__node * const split = ropez__leaf_push(b->pool, last, node->u.text, node->n);
            ropez__release(b->pool, node);
            if (split != NULL) tos[(*count)++] = split;
        }
        else
        {
            ropez__node * const prev = *last;
            (*count)--;
            ropez__node * list[2u * ROPEZ_MAX_CHILDREN];
            ropez_u32 n = 0;
            for (ropez_u32 i = 0; i < prev->n; i++) list[n++] = ropez__retain(prev->u.children[i]);
            for (ropez_u32 i = 0; i < node->n; i++) list[n++] = ropez__retain(node->u.children[i]);
            ropez__release(b->pool, prev);
            ropez__release(b->pool, node);
            if (n <= ROPEZ_MAX_CHILDREN) tos[(*count)++] = ropez__from_nodes(b->pool, list, n);
            else
            {
                const ropez_u32 split = n - ROPEZ_MIN_CHILDREN < ROPEZ_MAX_CHILDREN ? n - ROPEZ_MIN_CHILDREN : ROPEZ_MAX_CHILDREN;
                tos[(*count)++] = ropez__from_nodes(b->pool, list, split);
                tos[(*count)++] = ropez__from_nodes(b->pool, list + split, n - split);
            }
        }
        if (*count < ROPEZ_MAX_CHILDREN) return;
        node = ropez__builder_pop(b);
    }
}

// text (any length) appended as leaves
static void ropez__builder_push_text(ropez__builder * const b, const char * text, ropez_size len)
{
    while (len > ROPEZ_MAX_LEAF)
    {
        const ropez_size split = ropez__leaf_split(text, len, ROPEZ_MIN_LEAF);
        ropez__builder_push(b, ropez__leaf_new(b->pool, text, split));
        text += split;
        len -= split;
    }
    if (len > 0) ropez__builder_push(b, ropez__leaf_new(b->pool, text, len));
}

// node's bytes [start, end) appended, sharing whole subtrees
static void ropez__builder_push_slice(ropez__builder * const b, ropez__node * const node, const ropez_size start, const ropez_size end)
{
    if (start >= end) return;
    if (start == 0 && end == ropez__len(node))
    {
        ropez__builder_push(b, ropez__retain(node));
        return;
    }
    if (node->height == 0)
    {
        ropez__builder_push(b, ropez__leaf_new(b->pool, node->u.text + start, end - start));
        return;
    }
    ropez_size offset = 0;
    for (ropez_u32 i = 0; i < node->n && offset < end; i++)
    {
        ropez__node * const child = node->u.children[i];
        const ropez_size len = ropez__len(child);
        const ropez_size s = start > offset ? start - offset : 0u;
        const ropez_size e = end - offset < len ? end - offset : len;
        if (s < e) ropez__builder_push_slice(b, child, s, e);
        offset += len;
    }
}

static ropez__node * ropez__builder_build(ropez__builder * const b)
{
    if (b->depth == 0) return NULL;
    ropez__node * node = ropez__builder_pop(b);
    while (b->depth > 0) node = ropez__concat(b->pool, ropez__builder_pop(b), node);
    return node;
}

static void ropez__builder_init(ropez__builder * const b, ropez_pool * const pool)
{
    b->pool = pool;
    b->depth = 0;
}

// The most nodes a cut or join of ropes of height `height`, adding `bytes`
// of new text, makes at once: leaves for the text, and a few at every level
// for each edge (measured at most 14 at height 2: about 2.5 times that).
static ropez_size ropez__worst_case(const ropez_u32 height, const ropez_size bytes)
{
    return bytes / ROPEZ_MIN_LEAF + 2u + 8u * ((ropez_size)height + 2u);
}

static ropez_u32 ropez__height(const ropez__node * const node)
{
    return node != NULL ? node->height : 0u;
}

// the most nodes a tree of `bytes` of text built from scratch takes: its
// leaves (at least half full), the nodes above them, and slack for the
// builder's joins at every level
static ropez_size ropez__text_nodes(const ropez_size bytes)
{
    ropez_size leaves = bytes / ROPEZ_MIN_LEAF + 1u;
    ropez_size nodes = leaves;
    ropez_u32 height = 0;
    while (leaves > 1u)
    {
        // (each level at most half as many: two children or more a node)
        leaves = (leaves + 1u) / 2u;
        nodes += leaves;
        height++;
    }
    return nodes + ropez__worst_case(height + 1u, 0);
}

/* ---- ropes ---- */

ROPEZ_EXPORT ropez_result ropez_from_utf8(ropez_pool * const pool, const char * const text, const ropez_size len, ropez_rope * const out)
{
    if (pool == NULL || out == NULL || (text == NULL && len > 0)) return ropez_error;
    if (!ropez__reserve(pool, ropez__text_nodes(len))) return ropez_alloc;
    ropez__builder b;
    ropez__builder_init(&b, pool);
    ropez__builder_push_text(&b, text, len);
    out->root = ropez__builder_build(&b);
    return ropez_ok;
}

ROPEZ_EXPORT ropez_rope ropez_retain(const ropez_rope rope)
{
    ropez__retain(rope.root);
    return rope;
}

ROPEZ_EXPORT void ropez_release(ropez_pool * const pool, const ropez_rope rope)
{
    if (pool != NULL) ropez__release(pool, rope.root);
}

ROPEZ_EXPORT ropez_size ropez_len(const ropez_rope rope)
{
    return ropez__len(rope.root);
}

ROPEZ_EXPORT ropez_info ropez_get_info(const ropez_rope rope)
{
    if (rope.root == NULL) return (ropez_info){ 0 };
    return rope.root->info;
}

ROPEZ_EXPORT ropez_bool ropez_same(const ropez_rope a, const ropez_rope b)
{
    return a.root == b.root;
}

ROPEZ_EXPORT ropez_result ropez_concat(ropez_pool * const pool, const ropez_rope a, const ropez_rope b, ropez_rope * const out)
{
    if (pool == NULL || out == NULL) return ropez_error;
    const ropez_u32 h = ropez__height(a.root) > ropez__height(b.root) ? ropez__height(a.root) : ropez__height(b.root);
    if (!ropez__reserve(pool, ropez__worst_case(h, 0))) return ropez_alloc;
    out->root = ropez__concat(pool, ropez__retain(a.root), ropez__retain(b.root));
    return ropez_ok;
}

ROPEZ_EXPORT ropez_result ropez_slice(
    ropez_pool * const pool, const ropez_rope rope, ropez_size start, ropez_size end, ropez_rope * const out
)
{
    if (pool == NULL || out == NULL) return ropez_error;
    const ropez_size len = ropez__len(rope.root);
    if (end > len) end = len;
    if (start > end) start = end;
    if (!ropez__reserve(pool, ropez__worst_case(ropez__height(rope.root), 0))) return ropez_alloc;
    ropez__builder b;
    ropez__builder_init(&b, pool);
    if (rope.root != NULL) ropez__builder_push_slice(&b, rope.root, start, end);
    out->root = ropez__builder_build(&b);
    return ropez_ok;
}

ROPEZ_EXPORT ropez_result ropez_replace(
    ropez_pool * const pool, const ropez_rope rope, ropez_size start, ropez_size end, const ropez_rope with, ropez_rope * const out
)
{
    if (pool == NULL || out == NULL) return ropez_error;
    const ropez_size len = ropez__len(rope.root);
    if (end > len) end = len;
    if (start > end) start = end;
    const ropez_u32 h = ropez__height(rope.root) > ropez__height(with.root) ? ropez__height(rope.root) : ropez__height(with.root);
    if (!ropez__reserve(pool, 2u * ropez__worst_case(h + 1u, 0))) return ropez_alloc;
    ropez__builder b;
    ropez__builder_init(&b, pool);
    if (rope.root != NULL) ropez__builder_push_slice(&b, rope.root, 0, start);
    if (with.root != NULL) ropez__builder_push(&b, ropez__retain(with.root));
    if (rope.root != NULL) ropez__builder_push_slice(&b, rope.root, end, len);
    out->root = ropez__builder_build(&b);
    return ropez_ok;
}

ROPEZ_EXPORT ropez_result ropez_replace_utf8(
    ropez_pool * const pool, const ropez_rope rope, ropez_size start, ropez_size end, const char * const text, const ropez_size len,
    ropez_rope * const out
)
{
    if (pool == NULL || out == NULL || (text == NULL && len > 0)) return ropez_error;
    const ropez_size total = ropez__len(rope.root);
    if (end > total) end = total;
    if (start > end) start = end;
    if (!ropez__reserve(pool, ropez__text_nodes(len) + 2u * ropez__worst_case(ropez__height(rope.root) + 1u, 0))) return ropez_alloc;
    ropez__builder b;
    ropez__builder_init(&b, pool);
    if (rope.root != NULL) ropez__builder_push_slice(&b, rope.root, 0, start);
    ropez__builder_push_text(&b, text, len);
    if (rope.root != NULL) ropez__builder_push_slice(&b, rope.root, end, total);
    out->root = ropez__builder_build(&b);
    return ropez_ok;
}

ROPEZ_EXPORT ropez_size ropez_copy(const ropez_rope rope, ropez_size start, ropez_size end, char * const out)
{
    const ropez_size len = ropez__len(rope.root);
    if (end > len) end = len;
    if (start >= end || out == NULL) return 0;
    ropez_cursor c;
    ropez_cursor_init(&c, rope, start);
    ropez_size written = 0;
    const char * bytes;
    ropez_size n, at;
    while (ropez_cursor_chunk(&c, &bytes, &n, &at) && at < end)
    {
        const ropez_size s = start > at ? start - at : 0u;
        const ropez_size e = end - at < n ? end - at : n;
        ROPEZ_MEMCPY(out + written, bytes + s, e - s);
        written += e - s;
        if (!ropez_cursor_next(&c)) break;
    }
    return written;
}

/* ---- measures ---- */

// the byte offset in a leaf's text of `offset` units of `metric` (clamped)
static ropez_size ropez__leaf_to_bytes(const char * const text, const ropez_size len, const ropez_metric metric, ropez_size offset)
{
    const ropez_u8 * const s = (const ropez_u8 *)text;
    if (metric == ropez_metric_bytes) return offset < len ? offset : len;
    ropez_size i = 0;
    if (metric == ropez_metric_lines)
    {
        for (; i < len && offset > 0; i++)
        {
            if (s[i] == '\n') offset--;
        }
        return i;
    }
    for (; i < len; i++)
    {
        if (ropez__continuation(s[i])) continue;
        const ropez_size units = metric == ropez_metric_utf16 && s[i] >= 0xf0u ? 2u : 1u;
        if (offset < units) return i;
        offset -= units;
    }
    return len;
}

// `metric`'s units in a leaf's first `bytes` bytes
static ropez_size ropez__leaf_from_bytes(const char * const text, const ropez_size bytes, const ropez_metric metric)
{
    if (metric == ropez_metric_bytes) return bytes;
    const ropez_info info = ropez__info_of(text, bytes);
    return ropez__info_measure(&info, metric);
}

ROPEZ_EXPORT ropez_size ropez_measure(const ropez_rope rope, const ropez_metric metric)
{
    if (rope.root == NULL) return 0;
    return ropez__info_measure(&rope.root->info, metric);
}

ROPEZ_EXPORT ropez_size ropez_convert(const ropez_rope rope, ropez_size offset, const ropez_metric from, const ropez_metric to)
{
    const ropez__node * node = rope.root;
    if (node == NULL || offset == 0) return 0;
    if (offset >= ropez__info_measure(&node->info, from))
    {
        // (the end, or for lines past the last: the end)
        if (from != ropez_metric_lines || offset > node->info.lines) return ropez__info_measure(&node->info, to);
    }
    ropez_size result = 0;
    while (node->height > 0)
    {
        const ropez__node * next = NULL;
        for (ropez_u32 i = 0; i < node->n; i++)
        {
            const ropez__node * const child = node->u.children[i];
            const ropez_size m = ropez__info_measure(&child->info, from);
            // (a line's boundary is just after its '\n': in the leaf holding it)
            if (from == ropez_metric_lines ? offset <= m : offset < m)
            {
                next = child;
                break;
            }
            result += ropez__info_measure(&child->info, to);
            offset -= m;
        }
        if (next == NULL) return result;
        node = next;
    }
    const ropez_size bytes = ropez__leaf_to_bytes(node->u.text, node->n, from, offset);
    return result + ropez__leaf_from_bytes(node->u.text, bytes, to);
}

ROPEZ_EXPORT ropez_size ropez_line_start(const ropez_rope rope, const ropez_size line)
{
    return ropez_convert(rope, line, ropez_metric_lines, ropez_metric_bytes);
}

ROPEZ_EXPORT ropez_size ropez_line_of(const ropez_rope rope, const ropez_size offset)
{
    return ropez_convert(rope, offset, ropez_metric_bytes, ropez_metric_lines);
}

ROPEZ_EXPORT ropez_size ropez_line_count(const ropez_rope rope)
{
    return ropez_measure(rope, ropez_metric_lines) + 1u;
}

ROPEZ_EXPORT ropez_size ropez_codepoint_floor(const ropez_rope rope, ropez_size offset)
{
    const ropez_size len = ropez__len(rope.root);
    if (offset >= len) return len;
    // (a code point's first byte is at most 3 before)
    const ropez_size from = offset > 3u ? offset - 3u : 0u;
    char bytes[4];
    const ropez_size n = ropez_copy(rope, from, offset + 1u, bytes);
    ropez_size i = offset - from;
    while (i > 0 && i < n && ropez__continuation((ropez_u8)bytes[i])) i--;
    return from + i;
}

/* ---- cursors ---- */

// from node (at depth), down to the leaf holding offset (relative to node,
// whose first byte is at start)
static void ropez__cursor_descend(ropez_cursor * const c, const ropez__node * node, ropez_size offset, ropez_size start)
{
    while (node->height > 0)
    {
        ropez_u32 i = 0;
        for (; i + 1u < node->n; i++)
        {
            const ropez_size len = ropez__len(node->u.children[i]);
            if (offset < len) break;
            offset -= len;
            start += len;
        }
        c->nodes[c->depth] = node;
        c->indices[c->depth] = i;
        c->depth++;
        node = node->u.children[i];
    }
    c->leaf = node;
    c->start = start;
}

ROPEZ_EXPORT void ropez_cursor_init(ropez_cursor * const c, const ropez_rope rope, ropez_size offset)
{
    c->rope = rope;
    c->leaf = NULL;
    c->start = 0;
    c->depth = 0;
    if (rope.root == NULL) return;
    const ropez_size len = ropez__len(rope.root);
    if (offset >= len) offset = len > 0 ? len - 1u : 0u;
    ropez__cursor_descend(c, rope.root, offset, 0);
}

ROPEZ_EXPORT ropez_bool ropez_cursor_chunk(const ropez_cursor * const c, const char ** const bytes, ropez_size * const len, ropez_size * const start)
{
    if (c->leaf == NULL) return false;
    if (bytes != NULL) *bytes = c->leaf->u.text;
    if (len != NULL) *len = c->leaf->n;
    if (start != NULL) *start = c->start;
    return true;
}

ROPEZ_EXPORT ropez_bool ropez_cursor_next(ropez_cursor * const c)
{
    if (c->leaf == NULL) return false;
    const ropez_size next = c->start + c->leaf->n;
    for (ropez_u32 d = c->depth; d > 0; d--)
    {
        const ropez__node * const node = c->nodes[d - 1u];
        if (c->indices[d - 1u] + 1u < node->n)
        {
            c->indices[d - 1u]++;
            c->depth = d;
            const ropez__node * child = node->u.children[c->indices[d - 1u]];
            ropez__cursor_descend(c, child, 0, next);
            return true;
        }
    }
    return false;
}

ROPEZ_EXPORT ropez_bool ropez_cursor_prev(ropez_cursor * const c)
{
    if (c->leaf == NULL) return false;
    for (ropez_u32 d = c->depth; d > 0; d--)
    {
        const ropez__node * const node = c->nodes[d - 1u];
        if (c->indices[d - 1u] > 0u)
        {
            c->indices[d - 1u]--;
            c->depth = d;
            const ropez__node * const child = node->u.children[c->indices[d - 1u]];
            const ropez_size len = ropez__len(child);
            ropez__cursor_descend(c, child, len - 1u, c->start - len);
            return true;
        }
    }
    return false;
}

/* ---- deltas ---- */

ROPEZ_EXPORT void ropez_delta_init(ropez_delta * const d, const ropez_size base_len, const mems_allocator * const allocator)
{
    d->els = NULL;
    d->n = 0;
    d->cap = 0;
    d->base_len = base_len;
    d->copied = 0;
    d->allocator = allocator;
}

ROPEZ_EXPORT void ropez_delta_deinit(ropez_pool * const pool, ropez_delta * const d)
{
    for (ropez_size i = 0; i < d->n; i++)
    {
        if (d->els[i].is_insert) ropez_release(pool, d->els[i].insert);
    }
    if (d->els != NULL && d->allocator != NULL) mems_allocator_free(d->allocator, d->els);
    d->els = NULL;
    d->n = 0;
    d->cap = 0;
}

// el appended (its rope's reference taken over): copies next to each other
// joined, empty ones dropped
static ropez_result ropez__delta_push(ropez_delta * const d, const ropez_delta_el el)
{
    if (!el.is_insert && el.start >= el.end) return ropez_ok;
    if (el.is_insert && el.insert.root == NULL) return ropez_ok;
    if (!el.is_insert && d->n > 0 && !d->els[d->n - 1u].is_insert && d->els[d->n - 1u].end == el.start)
    {
        d->els[d->n - 1u].end = el.end;
        d->copied = el.end;
        return ropez_ok;
    }
    if (d->n == d->cap)
    {
        if (d->allocator == NULL) return ropez_error;
        const ropez_size cap = d->cap > 0 ? d->cap * 2u : 8u;
        ropez_delta_el * const els = (ropez_delta_el *)mems_allocator_realloc(
            d->allocator, d->els, MEMS_ALIGNOF(ropez_delta_el), cap * sizeof(ropez_delta_el)
        );
        if (els == NULL) return ropez_alloc;
        d->els = els;
        d->cap = cap;
    }
    d->els[d->n++] = el;
    if (!el.is_insert) d->copied = el.end;
    return ropez_ok;
}

ROPEZ_EXPORT ropez_result ropez_delta_copy(ropez_delta * const d, const ropez_size start, const ropez_size end)
{
    if (start > end || end > d->base_len || start < d->copied) return ropez_error;
    return ropez__delta_push(d, (ropez_delta_el){ .is_insert = false, .start = start, .end = end });
}

ROPEZ_EXPORT ropez_result ropez_delta_insert(ropez_delta * const d, const ropez_rope rope)
{
    if (rope.root == NULL) return ropez_ok;
    const ropez_result r = ropez__delta_push(d, (ropez_delta_el){ .is_insert = true, .insert = rope });
    // (the delta's reference, once it holds the rope)
    if (r == ropez_ok) ropez_retain(rope);
    return r;
}

ROPEZ_EXPORT ropez_result ropez_delta_replace(ropez_delta * const d, ropez_size start, ropez_size end, const ropez_rope rope)
{
    if (end > d->base_len) end = d->base_len;
    if (start > end) start = end;
    ropez_result r = ropez_delta_copy(d, d->copied, start);
    if (r == ropez_ok) r = ropez_delta_insert(d, rope);
    if (r == ropez_ok) r = ropez_delta_copy(d, end, d->base_len);
    return r;
}

ROPEZ_EXPORT ropez_size ropez_delta_new_len(const ropez_delta * const d)
{
    ropez_size n = 0;
    for (ropez_size i = 0; i < d->n; i++)
    {
        const ropez_delta_el * const el = &d->els[i];
        n += el->is_insert ? ropez_len(el->insert) : el->end - el->start;
    }
    return n;
}

ROPEZ_EXPORT ropez_result ropez_apply(ropez_pool * const pool, const ropez_rope base, const ropez_delta * const d, ropez_rope * const out)
{
    if (pool == NULL || out == NULL || ropez_len(base) != d->base_len) return ropez_error;
    ropez_u32 h = ropez__height(base.root);
    for (ropez_size i = 0; i < d->n; i++)
    {
        if (d->els[i].is_insert && ropez__height(d->els[i].insert.root) > h) h = ropez__height(d->els[i].insert.root);
    }
    if (!ropez__reserve(pool, (d->n + 2u) * ropez__worst_case(h + 1u, 0))) return ropez_alloc;
    ropez__builder b;
    ropez__builder_init(&b, pool);
    for (ropez_size i = 0; i < d->n; i++)
    {
        const ropez_delta_el * const el = &d->els[i];
        if (el->is_insert) ropez__builder_push(&b, ropez__retain(el->insert.root));
        else ropez__builder_push_slice(&b, base.root, el->start, el->end);
    }
    out->root = ropez__builder_build(&b);
    return ropez_ok;
}

ROPEZ_EXPORT ropez_size ropez_delta_map(const ropez_delta * const d, const ropez_size offset, const ropez_bias bias)
{
    ropez_size at = 0;
    // the new offset just after the last range copied (before what was
    // inserted after it), and that range's old end
    ropez_size after_copy = 0, copied_to = 0;
    for (ropez_size i = 0; i < d->n; i++)
    {
        const ropez_delta_el * const el = &d->els[i];
        if (el->is_insert)
        {
            at += ropez_len(el->insert);
            continue;
        }
        // (deleted: where its deletion is)
        if (offset < el->start) return bias == ropez_bias_before ? after_copy : at;
        // (at the start of a copy that inserts just precede with nothing
        // deleted between: they're at this offset, so before them)
        if (offset == el->start && el->start == copied_to && bias == ropez_bias_before) return after_copy;
        if (offset < el->end) return at + (offset - el->start);
        copied_to = el->end;
        at += el->end - el->start;
        after_copy = at;
        if (offset == el->end && bias == ropez_bias_before) return at;
    }
    // (past the last copy: at it, before what follows it; inside or at the end
    // of a deletion after it, as inside one)
    if (offset <= copied_to) return bias == ropez_bias_before ? after_copy : at;
    return offset < d->base_len && bias == ropez_bias_before ? after_copy : at;
}

ROPEZ_EXPORT ropez_result ropez_delta_invert(ropez_pool * const pool, const ropez_delta * const d, const ropez_rope base, ropez_delta * const out)
{
    if (ropez_len(base) != d->base_len) return ropez_error;
    ropez_delta_init(out, ropez_delta_new_len(d), d->allocator);
    ropez_size at = 0, from = 0;
    ropez_result r = ropez_ok;
    for (ropez_size i = 0; i < d->n && r == ropez_ok; i++)
    {
        const ropez_delta_el * const el = &d->els[i];
        if (el->is_insert)
        {
            at += ropez_len(el->insert);
            continue;
        }
        if (el->start > from)
        {
            ropez_rope piece;
            r = ropez_slice(pool, base, from, el->start, &piece);
            if (r == ropez_ok)
            {
                r = ropez_delta_insert(out, piece);
                ropez_release(pool, piece);
            }
        }
        if (r == ropez_ok) r = ropez_delta_copy(out, at, at + (el->end - el->start));
        at += el->end - el->start;
        from = el->end;
    }
    if (r == ropez_ok && from < d->base_len)
    {
        ropez_rope piece;
        r = ropez_slice(pool, base, from, d->base_len, &piece);
        if (r == ropez_ok)
        {
            r = ropez_delta_insert(out, piece);
            ropez_release(pool, piece);
        }
    }
    return r;
}

ROPEZ_EXPORT ropez_result ropez_delta_compose(ropez_pool * const pool, const ropez_delta * const a, const ropez_delta * const b, ropez_delta * const out)
{
    if (ropez_delta_new_len(a) != b->base_len) return ropez_error;
    ropez_delta_init(out, a->base_len, a->allocator);
    // a's elements, by where each starts in a's new text
    ropez_size ai = 0, a_at = 0;
    ropez_result r = ropez_ok;
    for (ropez_size i = 0; i < b->n && r == ropez_ok; i++)
    {
        const ropez_delta_el * const el = &b->els[i];
        if (el->is_insert)
        {
            r = ropez_delta_insert(out, el->insert);
            continue;
        }
        ropez_size s = el->start;
        while (s < el->end && r == ropez_ok)
        {
            // (a's element holding b's byte s)
            ropez_size len;
            for (;;)
            {
                const ropez_delta_el * const ae = &a->els[ai];
                len = ae->is_insert ? ropez_len(ae->insert) : ae->end - ae->start;
                if (s < a_at + len) break;
                a_at += len;
                ai++;
            }
            const ropez_delta_el * const ae = &a->els[ai];
            const ropez_size lo = s - a_at;
            const ropez_size hi = (el->end - a_at < len ? el->end - a_at : len);
            if (ae->is_insert)
            {
                ropez_rope piece;
                r = ropez_slice(pool, ae->insert, lo, hi, &piece);
                if (r == ropez_ok)
                {
                    r = ropez_delta_insert(out, piece);
                    ropez_release(pool, piece);
                }
            }
            else r = ropez_delta_copy(out, ae->start + lo, ae->start + hi);
            s = a_at + hi;
        }
    }
    return r;
}

// whether old offset p is strictly inside a range d deletes (not at its edges)
static ropez_bool ropez__delta_deletes_inside(const ropez_delta * const d, const ropez_size p)
{
    ropez_size from = 0;
    for (ropez_size i = 0; i < d->n; i++)
    {
        const ropez_delta_el * const el = &d->els[i];
        if (el->is_insert) continue;
        if (p < el->start) return from < p;
        from = el->end;
        if (p <= el->end) return false;
    }
    return from < p && p < d->base_len;
}

ROPEZ_EXPORT ropez_result ropez_delta_transform(
    ropez_pool * const pool, const ropez_delta * const b, const ropez_delta * const a, const ropez_bool a_first, ropez_delta * const out
)
{
    (void)pool;
    if (a->base_len != b->base_len) return ropez_error;
    const ropez_size a_len = ropez_delta_new_len(a);
    ropez_delta_init(out, a_len, b->allocator);
    const ropez_bias insert_bias = a_first ? ropez_bias_after : ropez_bias_before;
    ropez_size at = 0;
    ropez_result r = ropez_ok;
    // b as replacements: old [from, start) deleted and its inserts there
    ropez_size from = 0, inserts = 0;
    for (ropez_size i = 0; i <= b->n && r == ropez_ok; i++)
    {
        const ropez_delta_el * const el = i < b->n ? &b->els[i] : NULL;
        if (el != NULL && el->is_insert) continue;
        const ropez_size to = el != NULL ? el->start : b->base_len;
        const ropez_bool replaces = to > from || i > inserts;
        if (replaces)
        {
            // (positions inside one of a's deletions collapse to one place: kept
            // in order)
            ropez_size ip = ropez_delta_map(a, from, insert_bias);
            if (ip < at) ip = at;
            ropez_size ds = to > from ? ropez_delta_map(a, from, ropez_bias_after) : ip;
            if (ds < ip) ds = ip;
            // (an end strictly inside a's deletion: past what a inserted there,
            // which is inside this deletion too)
            ropez_size de = to > from ?
                ropez_delta_map(a, to, ropez__delta_deletes_inside(a, to) ? ropez_bias_after : ropez_bias_before) : ip;
            if (de < ds) de = ds;
            r = ropez_delta_copy(out, at, ip);
            // (inserted strictly inside a's deletion: deleted with it)
            if (!ropez__delta_deletes_inside(a, from))
            {
                for (ropez_size k = inserts; k < i && r == ropez_ok; k++) r = ropez_delta_insert(out, b->els[k].insert);
            }
            if (r == ropez_ok && ds > ip) r = ropez_delta_copy(out, ip, ds);
            at = de;
        }
        if (el == NULL) break;
        // (what b copies is copied up to its next replacement)
        from = el->end;
        inserts = i + 1u;
    }
    if (r == ropez_ok && at < a_len) r = ropez_delta_copy(out, at, a_len);
    return r;
}

/* ---- checks ---- */

static ropez_bool ropez__check(const ropez__node * const node, const ropez_bool root)
{
    if (node->height == 0)
    {
        if (node->n > ROPEZ_MAX_LEAF || node->n == 0) return false;
        if (!root && node->n < ROPEZ_MIN_LEAF) return false;
        const ropez_info info = ropez__info_of(node->u.text, node->n);
        return ropez__info_eq(&info, &node->info);
    }
    if (node->n > ROPEZ_MAX_CHILDREN || node->n < 2u) return false;
    if (!root && node->n < ROPEZ_MIN_CHILDREN) return false;
    ropez_info info = { 0 };
    for (ropez_u32 i = 0; i < node->n; i++)
    {
        const ropez__node * const child = node->u.children[i];
        if (child == NULL || child->height + 1u != node->height || ROPEZ__REF_GET(child->refs) == 0u) return false;
        if (!ropez__check(child, false)) return false;
        ropez__info_add(&info, &child->info);
    }
    return ropez__info_eq(&info, &node->info);
}

ROPEZ_EXPORT ropez_bool ropez_check(const ropez_rope rope)
{
    return rope.root == NULL || ropez__check(rope.root, true);
}

#endif // ROPEZ_IMPLEMENTATION_DONE
#endif // ROPEZ_IMPLEMENTATION
