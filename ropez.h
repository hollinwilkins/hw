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
    -   deltas (edits as a whole: apply, invert, compose, map, transform) and
        spans kept in step with them
    -   the engine (ROPEZ_ENGINE): xi's history of revisions, so edits made
        against old revisions rebase onto the head, undo by groups, and
        garbage collection

LIMITS
    Text is UTF-8 and is not validated: invalid bytes are kept, and counted as
    best they can be (a lead byte starts a code point).

COMPILING & LINKING
    In one C file:
        #define ROPEZ_IMPLEMENTATION
        #include "ropez.h"
    ROPEZ_ENGINE (defined before the first include) adds the engine.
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
#include "hw_ds.h"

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

/* ---- spans ---- */

// Ranges of the text with an id each (highlights, diagnostics, selections,
// an editor's elements), kept in step with it by ropez_spans_apply. Text
// inserted at a span's start goes before it, at its end after it, so spans
// don't grow at their edges; a span whose text is deleted collapses where it
// was; an empty span (a caret) moves past text inserted at it. Persistent, as
// ropes: on hw_ds.h's summary B-tree, ordered by start.
typedef struct ropez_span
{
    ropez_size start;
    ropez_size end;
    uint64_t id;
} ropez_span;

// (a span in the tree: its start from the one before's, and its length)
typedef struct ropez__span_item
{
    ropez_size gap;
    ropez_size len;
    uint64_t id;
} ropez__span_item;

// (spans' summary: the last one's start, and the furthest end, both from the
// start of the run before them)
typedef struct ropez__span_summary
{
    ropez_size start;
    ropez_size end;
} ropez__span_summary;

#define HWDS_BTREE_DECLARATION
#define HWDS_NAME ropez__spans_tree
#define HWDS_ITEM ropez__span_item
#define HWDS_SUMMARY ropez__span_summary
#include "hw_ds.h"

typedef ropez__spans_tree_pool ropez_spans_pool;

typedef struct ropez_spans
{
    ropez__spans_tree tree;
} ropez_spans;

ROPEZ_EXPORT ropez_result ropez_spans_pool_init(
    ropez_spans_pool ** pool, ropez_size max_nodes, ropez_size buffer_len, void * buffer, ropez_size * required_size
);
ROPEZ_EXPORT ropez_result ropez_spans_pool_init_alloc(ropez_spans_pool ** pool, const mems_allocator * allocator);
ROPEZ_EXPORT void ropez_spans_pool_deinit_alloc(ropez_spans_pool * pool, const mems_allocator * allocator);

// spans (n, ordered by start)
ROPEZ_EXPORT ropez_result ropez_spans_from(ropez_spans_pool * pool, const ropez_span * spans, ropez_size n, ropez_spans * out);
ROPEZ_EXPORT ropez_spans ropez_spans_retain(ropez_spans spans);
ROPEZ_EXPORT void ropez_spans_release(ropez_spans_pool * pool, ropez_spans spans);
ROPEZ_EXPORT ropez_size ropez_spans_count(ropez_spans spans);
// span i (by start)
ROPEZ_EXPORT ropez_bool ropez_spans_get(ropez_spans spans, ropez_size i, ropez_span * out);
// span added (after those starting where it does)
ROPEZ_EXPORT ropez_result ropez_spans_insert(ropez_spans_pool * pool, ropez_spans spans, ropez_span span, ropez_spans * out);
// span i removed
ROPEZ_EXPORT ropez_result ropez_spans_remove(ropez_spans_pool * pool, ropez_spans spans, ropez_size i, ropez_spans * out);
// the spans over [start, end) (an empty one at a position in it included),
// in order: each to visit (return false to stop)
typedef ropez_bool (*ropez_span_visit)(void * context, ropez_size index, const ropez_span * span);
ROPEZ_EXPORT void ropez_spans_query(ropez_spans spans, ropez_size start, ropez_size end, ropez_span_visit visit, void * context);
// the spans moved through delta (old text's offsets to the new's)
ROPEZ_EXPORT ropez_result ropez_spans_apply(ropez_spans_pool * pool, ropez_spans spans, const ropez_delta * delta, ropez_spans * out);

// The lines an edit changed: lines [first, first + old_lines) of the old
// text became [first, first + new_lines) of the new (both 0 when it changed
// nothing). For keeping per-line state (layouts, heights) in step.
ROPEZ_EXPORT void ropez_delta_lines(
    const ropez_delta * delta, ropez_rope old_text, ropez_rope new_text, ropez_size * first, ropez_size * old_lines, ropez_size * new_lines
);

/* ---- the engine (ROPEZ_ENGINE) ---- */

#ifdef ROPEZ_ENGINE

// A text's history, as xi-editor's engine: every character ever inserted
// stays in a "union string" (the text and its tombstones, the deleted text,
// interleaved), and each revision records which characters it inserted and
// deleted, as subsets of the union string at the time. So an edit made
// against an old revision (a parse, a plugin, an agent's edit that took a
// while) rebases onto the head, its inserts placed among those made since by
// priority (higher goes later where both insert at one place, ties after),
// its deletions taking only what its revision saw. Undo is a set of undo
// groups: a group undone has its inserts hidden and its deletions not
// counted, whatever came after it. Garbage collection makes groups
// permanent, dropping the tombstones no undo can bring back.
//
// Single writer (phase 1): every edit goes through one engine.

// a revision's id (the head's after each edit or undo)
typedef uint64_t ropez_rev;

// (a run of a subset: len characters, each in it count times)
typedef struct ropez__segment
{
    ropez_size len;
    ropez_size count;
} ropez__segment;

// (a multiset of a string's characters, as runs)
typedef struct ropez__subset
{
    ropez__segment * segs;
    ropez_size n;
    ropez_size cap;
} ropez__subset;

// (undo groups, sorted)
typedef struct ropez__groups
{
    ropez_u32 * v;
    ropez_size n;
    ropez_size cap;
} ropez__groups;

typedef struct ropez__revision
{
    ropez_rev id;
    // the highest undo group up to this revision
    ropez_u32 max_undo;
    ropez_bool is_undo;
    // an edit's
    ropez_u32 priority;
    ropez_u32 undo_group;
    // an edit's: what it inserted (of the union after it) and deleted (of the
    // union after its inserts); an undo's: the deletions it toggled, in
    // deletes
    ropez__subset inserts;
    ropez__subset deletes;
    // an undo's: the groups it toggled
    ropez__groups toggled;
} ropez__revision;

typedef struct ropez_engine
{
    ropez_pool * pool;
    const mems_allocator * allocator;
    // the visible text, and the deleted text, in union order
    ropez_rope text;
    ropez_rope tombstones;
    // of the union string: which characters are deleted (counted)
    ropez__subset deletes_from_union;
    ropez__groups undone;
    ropez__revision * revs;
    ropez_size revs_n;
    ropez_size revs_cap;
    ropez_rev next_id;
} ropez_engine;

// an engine over text (undo group 0, priority 0: an edit of its own when
// text isn't empty); its lists grow from allocator, its ropes from pool
ROPEZ_EXPORT ropez_result ropez_engine_init(ropez_engine * engine, ropez_pool * pool, const mems_allocator * allocator, ropez_rope text);
ROPEZ_EXPORT void ropez_engine_deinit(ropez_engine * engine);

// the text (borrowed: retain it to keep it past the next change)
ROPEZ_EXPORT ropez_rope ropez_engine_head(const ropez_engine * engine);
ROPEZ_EXPORT ropez_rev ropez_engine_head_rev(const ropez_engine * engine);
// whether rev is still there (garbage collection drops revisions)
ROPEZ_EXPORT ropez_bool ropez_engine_has_rev(const ropez_engine * engine, ropez_rev rev);
// the highest undo group used
ROPEZ_EXPORT ropez_u32 ropez_engine_max_undo_group(const ropez_engine * engine);

// delta, made against revision base's text, rebased onto the head (ropez_error:
// no such revision, or delta isn't of its text's length)
ROPEZ_EXPORT ropez_result ropez_engine_edit(
    ropez_engine * engine, ropez_rev base, const ropez_delta * delta, ropez_u32 undo_group, ropez_u32 priority
);
// the groups undone from now on are exactly groups (n of them): those newly
// in it undone, those no longer in it redone
ROPEZ_EXPORT ropez_result ropez_engine_undo(ropez_engine * engine, const ropez_u32 * groups, ropez_size n);
// revision rev's text, as it was (a new reference)
ROPEZ_EXPORT ropez_result ropez_engine_get_rev(const ropez_engine * engine, ropez_rev rev, ropez_rope * out);
// the delta from revision rev's text to the head's, into out (made here with
// the engine's allocator; deinit it, also after a failure)
ROPEZ_EXPORT ropez_result ropez_engine_delta_since(const ropez_engine * engine, ropez_rev rev, ropez_delta * out);
// groups (n) made permanent: what they deleted (or, undone, inserted) gone
// from the tombstones, their revisions dropped (but the head, and those after
// another group's edit whose inserts stay), and every undo's revision but the
// head's dropped. Don't toggle them afterwards, nor edit against or get a
// revision from before.
ROPEZ_EXPORT ropez_result ropez_engine_gc(ropez_engine * engine, const ropez_u32 * groups, ropez_size n);
// the tombstones' bytes (what garbage collection could free)
ROPEZ_EXPORT ropez_size ropez_engine_tombstones_len(const ropez_engine * engine);

#endif // ROPEZ_ENGINE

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

/* ---- spans ---- */

static ropez__span_summary ropez__span_identity(void)
{
    return (ropez__span_summary){ 0, 0 };
}

static ropez__span_summary ropez__span_of(const ropez__span_item * const item)
{
    return (ropez__span_summary){ item->gap, item->gap + item->len };
}

static ropez__span_summary ropez__span_combine(const ropez__span_summary a, const ropez__span_summary b)
{
    const ropez_size end = a.start + b.end;
    return (ropez__span_summary){ a.start + b.start, a.end > end ? a.end : end };
}

#define HWDS_BTREE_IMPLEMENTATION
#define HWDS_NAME ropez__spans_tree
#define HWDS_ITEM ropez__span_item
#define HWDS_SUMMARY ropez__span_summary
#define HWDS_SUMMARY_IDENTITY() ropez__span_identity()
#define HWDS_SUMMARY_OF(item) ropez__span_of(item)
#define HWDS_SUMMARY_COMBINE(a, b) ropez__span_combine(a, b)
#include "hw_ds.h"

ROPEZ_EXPORT ropez_result ropez_spans_pool_init(
    ropez_spans_pool ** const pool, const ropez_size max_nodes, const ropez_size buffer_len, void * const buffer, ropez_size * const required_size
)
{
    return ropez__spans_tree_pool_init(pool, max_nodes, buffer_len, buffer, required_size);
}

ROPEZ_EXPORT ropez_result ropez_spans_pool_init_alloc(ropez_spans_pool ** const pool, const mems_allocator * const allocator)
{
    return ropez__spans_tree_pool_init_alloc(pool, allocator);
}

ROPEZ_EXPORT void ropez_spans_pool_deinit_alloc(ropez_spans_pool * const pool, const mems_allocator * const allocator)
{
    ropez__spans_tree_pool_deinit_alloc(pool, allocator);
}

ROPEZ_EXPORT ropez_result ropez_spans_from(ropez_spans_pool * const pool, const ropez_span * const spans, const ropez_size n, ropez_spans * const out)
{
    if (out == NULL || (spans == NULL && n > 0)) return ropez_error;
    // (in pieces, so no allocation: items made a chunk at a time)
    ropez__spans_tree tree = { NULL };
    ropez__span_item items[64];
    ropez_size prev = 0;
    for (ropez_size i = 0; i < n;)
    {
        ropez_size k = 0;
        for (; k < 64u && i < n; k++, i++)
        {
            if (spans[i].start < prev || spans[i].end < spans[i].start)
            {
                ropez__spans_tree_release(pool, tree);
                return ropez_error;
            }
            items[k] = (ropez__span_item){ spans[i].start - prev, spans[i].end - spans[i].start, spans[i].id };
            prev = spans[i].start;
        }
        ropez__spans_tree next;
        const ropez_result r = ropez__spans_tree_replace_items(pool, tree, ropez__spans_tree_count(tree), ropez__spans_tree_count(tree), items, k, &next);
        ropez__spans_tree_release(pool, tree);
        if (r != ropez_ok) return r;
        tree = next;
    }
    out->tree = tree;
    return ropez_ok;
}

ROPEZ_EXPORT ropez_spans ropez_spans_retain(const ropez_spans spans)
{
    ropez__spans_tree_retain(spans.tree);
    return spans;
}

ROPEZ_EXPORT void ropez_spans_release(ropez_spans_pool * const pool, const ropez_spans spans)
{
    ropez__spans_tree_release(pool, spans.tree);
}

ROPEZ_EXPORT ropez_size ropez_spans_count(const ropez_spans spans)
{
    return ropez__spans_tree_count(spans.tree);
}

// span i's start (from its run's start: the sum of the gaps up to it)
static ropez_size ropez__span_start(const ropez_spans spans, const ropez_size i)
{
    const ropez__span_summary before = ropez__spans_tree_prefix(spans.tree, i);
    return before.start + ropez__spans_tree_get(spans.tree, i)->gap;
}

ROPEZ_EXPORT ropez_bool ropez_spans_get(const ropez_spans spans, const ropez_size i, ropez_span * const out)
{
    const ropez__span_item * const item = ropez__spans_tree_get(spans.tree, i);
    if (item == NULL || out == NULL) return false;
    const ropez_size start = ropez__span_start(spans, i);
    *out = (ropez_span){ start, start + item->len, item->id };
    return true;
}

typedef struct ropez__span_find
{
    ropez_size start;
    // first past: start > it (else start >= it)
    ropez_bool past;
} ropez__span_find;

static bool ropez__span_at_or_past(void * const context, const ropez__span_summary * const with)
{
    const ropez__span_find * const f = (const ropez__span_find *)context;
    return f->past ? with->start > f->start : with->start >= f->start;
}

// the first span starting at or past (past: after) start
static ropez_size ropez__span_index(const ropez_spans spans, const ropez_size start, const ropez_bool past)
{
    ropez__span_find f = { start, past };
    return ropez__spans_tree_find(spans.tree, ropez__span_at_or_past, &f, NULL);
}

// items [i, j) replaced by the spans in out_spans (absolute, ordered, from
// after span i - 1), and span j's gap made from the last of them
static ropez_result ropez__spans_splice(
    ropez_spans_pool * const pool, const ropez_spans spans, const ropez_size i, const ropez_size j, const ropez_span * const with, const ropez_size n,
    const ropez_size prev_start, const ropez_bool next_moves, const ropez_size next_start, ropez_spans * const out
)
{
    // (the spans, then span j again with its gap from the last)
    ropez__span_item items[66];
    ropez_size prev = prev_start;
    ropez_size k = 0;
    for (ropez_size x = 0; x < n; x++)
    {
        items[k++] = (ropez__span_item){ with[x].start - prev, with[x].end - with[x].start, with[x].id };
        prev = with[x].start;
    }
    ropez_size end = j;
    const ropez__span_item * const next = ropez__spans_tree_get(spans.tree, j);
    if (next != NULL)
    {
        items[k++] = (ropez__span_item){ (next_moves ? next_start : next_start) - prev, next->len, next->id };
        end = j + 1u;
    }
    ropez__spans_tree tree;
    const ropez_result r = ropez__spans_tree_replace_items(pool, spans.tree, i, end, items, k, &tree);
    if (r == ropez_ok) out->tree = tree;
    return r;
}

ROPEZ_EXPORT ropez_result ropez_spans_insert(ropez_spans_pool * const pool, const ropez_spans spans, const ropez_span span, ropez_spans * const out)
{
    if (out == NULL || span.end < span.start) return ropez_error;
    const ropez_size i = ropez__span_index(spans, span.start, true);
    const ropez_size prev = i > 0 ? ropez__span_start(spans, i - 1u) : 0u;
    const ropez_size next = i < ropez_spans_count(spans) ? ropez__span_start(spans, i) : 0u;
    return ropez__spans_splice(pool, spans, i, i, &span, 1u, prev, false, next, out);
}

ROPEZ_EXPORT ropez_result ropez_spans_remove(ropez_spans_pool * const pool, const ropez_spans spans, const ropez_size i, ropez_spans * const out)
{
    if (out == NULL || i >= ropez_spans_count(spans)) return ropez_error;
    const ropez_size prev = i > 0 ? ropez__span_start(spans, i - 1u) : 0u;
    const ropez_size next = i + 1u < ropez_spans_count(spans) ? ropez__span_start(spans, i + 1u) : 0u;
    return ropez__spans_splice(pool, spans, i, i + 1u, NULL, 0, prev, false, next, out);
}

// Spans under node (its run starting at base; index: its first span's) that
// end at or past lo and start at or before hi, each to visit when keep says.
typedef ropez_bool (*ropez__span_keep)(const ropez_span * span, ropez_size lo, ropez_size hi);

static ropez_bool ropez__spans_walk(
    const ropez__spans_tree_node * const node, const ropez_size base, ropez_size index, const ropez_size lo, const ropez_size hi,
    const ropez__span_keep keep, const ropez_span_visit visit, void * const context
)
{
    ropez_size at = base;
    if (node->height == 0)
    {
        for (ropez_u32 k = 0; k < node->n; k++, index++)
        {
            const ropez__span_item * const item = &node->u.items[k];
            at += item->gap;
            if (at > hi) return false;
            const ropez_span span = { at, at + item->len, item->id };
            if (span.end >= lo && keep(&span, lo, hi) && !visit(context, index, &span)) return false;
        }
        return true;
    }
    for (ropez_u32 k = 0; k < node->n; k++)
    {
        const ropez__spans_tree_node * const child = node->u.children[k];
        // (none in it ends at or past lo: skipped)
        if (at + child->summary.end >= lo && !ropez__spans_walk(child, at, index, lo, hi, keep, visit, context)) return false;
        at += child->summary.start;
        index += child->count;
        if (at > hi) return false;
    }
    return true;
}

// over [lo, hi): overlapping it, or empty inside it; an empty range: those
// touching it
static ropez_bool ropez__span_overlaps(const ropez_span * const s, const ropez_size lo, const ropez_size hi)
{
    if (lo == hi) return s->start <= lo && s->end >= lo;
    if (s->start == s->end) return s->start >= lo && s->start < hi;
    return s->start < hi && s->end > lo;
}

ROPEZ_EXPORT void ropez_spans_query(const ropez_spans spans, const ropez_size start, const ropez_size end, const ropez_span_visit visit, void * const context)
{
    if (spans.tree.root == NULL || visit == NULL || end < start) return;
    ropez__spans_walk(spans.tree.root, 0, 0, start, end, ropez__span_overlaps, visit, context);
}

// One replacement's mapping: old [s, e) replaced by k bytes. A start goes
// past text inserted at it, an end before it (as ropez_delta_map's biases).
typedef struct ropez__replacement
{
    ropez_size s, e, k;
} ropez__replacement;

static ropez_size ropez__map_start(const ropez__replacement r, const ropez_size p)
{
    if (p < r.s) return p;
    if (p <= r.e) return r.s + r.k;
    return p - (r.e - r.s) + r.k;
}

static ropez_size ropez__map_end(const ropez__replacement r, const ropez_size p)
{
    if (p <= r.s) return p;
    if (p < r.e) return r.s;
    return p - (r.e - r.s) + r.k;
}

static ropez_span ropez__span_moved(const ropez__replacement r, const ropez_span s)
{
    ropez_span m = s;
    m.start = ropez__map_start(r, s.start);
    m.end = s.end == s.start ? m.start : ropez__map_end(r, s.end);
    if (m.end < m.start) m.end = m.start;
    return m;
}

// (spans starting before s and ending past it: their ends move)
static ropez_bool ropez__span_straddles(const ropez_span * const sp, const ropez_size lo, const ropez_size hi)
{
    (void)hi;
    return sp->start < lo && sp->end > lo;
}

typedef struct ropez__span_list
{
    ropez_span * spans;
    ropez_size * indices;
    ropez_size n, cap;
    const mems_allocator * allocator;
    ropez_bool failed;
} ropez__span_list;

static ropez_bool ropez__span_list_add(void * const context, const ropez_size index, const ropez_span * const span)
{
    ropez__span_list * const l = (ropez__span_list *)context;
    if (l->n == l->cap)
    {
        const ropez_size cap = l->cap > 0 ? l->cap * 2u : 32u;
        ropez_span * const spans = (ropez_span *)mems_allocator_realloc(l->allocator, l->spans, MEMS_ALIGNOF(ropez_span), cap * sizeof(ropez_span));
        if (spans != NULL) l->spans = spans;
        ropez_size * const indices = (ropez_size *)mems_allocator_realloc(l->allocator, l->indices, MEMS_ALIGNOF(ropez_size), cap * sizeof(ropez_size));
        if (indices != NULL) l->indices = indices;
        if (spans == NULL || indices == NULL)
        {
            l->failed = true;
            return false;
        }
        l->cap = cap;
    }
    l->spans[l->n] = *span;
    l->indices[l->n] = index;
    l->n++;
    return true;
}

// spans (owned reference, replaced) moved through one replacement
static ropez_result ropez__spans_replace(ropez_spans_pool * const pool, ropez_spans * const spans, const ropez__replacement r, ropez__span_list * const l)
{
    const ropez_size count = ropez_spans_count(*spans);
    // the spans starting in [s, e]: a block, and the one after it (its gap)
    const ropez_size i0 = ropez__span_index(*spans, r.s, false);
    const ropez_size i1 = ropez__span_index(*spans, r.e, true);
    l->n = 0;
    for (ropez_size i = i0; i < i1 && !l->failed; i++)
    {
        ropez_span sp;
        ropez_spans_get(*spans, i, &sp);
        ropez__span_list_add(l, i, &sp);
    }
    if (l->failed) return ropez_alloc;
    ropez__span_item * const items = (ropez__span_item *)mems_allocator_alloc(
        l->allocator, MEMS_ALIGNOF(ropez__span_item), (l->n + 1u) * sizeof(ropez__span_item)
    );
    if (items == NULL) return ropez_alloc;
    ropez_size prev = i0 > 0 ? ropez__span_start(*spans, i0 - 1u) : 0u;
    ropez_size k = 0;
    for (ropez_size x = 0; x < l->n; x++)
    {
        const ropez_span m = ropez__span_moved(r, l->spans[x]);
        items[k++] = (ropez__span_item){ m.start - prev, m.end - m.start, m.id };
        prev = m.start;
    }
    ropez_size end = i1;
    if (i1 < count)
    {
        ropez_span next;
        ropez_spans_get(*spans, i1, &next);
        const ropez_span m = ropez__span_moved(r, next);
        items[k++] = (ropez__span_item){ m.start - prev, m.end - m.start, m.id };
        end = i1 + 1u;
    }
    ropez_result result = ropez_ok;
    if (k > 0 || end > i0)
    {
        ropez__spans_tree tree;
        result = ropez__spans_tree_replace_items(pool, spans->tree, i0, end, items, k, &tree);
        if (result == ropez_ok)
        {
            ropez__spans_tree_release(pool, spans->tree);
            spans->tree = tree;
        }
    }
    mems_allocator_free(l->allocator, items);
    if (result != ropez_ok) return result;
    // the spans before the block reaching into it: their ends (their
    // starts, before s, stay; their indices are below i0)
    l->n = 0;
    if (spans->tree.root != NULL) ropez__spans_walk(spans->tree.root, 0, 0, r.s, r.s, ropez__span_straddles, ropez__span_list_add, l);
    if (l->failed) return ropez_alloc;
    for (ropez_size x = 0; x < l->n && result == ropez_ok; x++)
    {
        const ropez_size i = l->indices[x];
        if (i >= i0) break;
        const ropez_span m = ropez__span_moved(r, l->spans[x]);
        ropez__span_item item = *ropez__spans_tree_get(spans->tree, i);
        item.len = m.end - m.start;
        ropez__spans_tree tree;
        result = ropez__spans_tree_replace_items(pool, spans->tree, i, i + 1u, &item, 1u, &tree);
        if (result == ropez_ok)
        {
            ropez__spans_tree_release(pool, spans->tree);
            spans->tree = tree;
        }
    }
    return result;
}

ROPEZ_EXPORT ropez_result ropez_spans_apply(ropez_spans_pool * const pool, const ropez_spans spans, const ropez_delta * const d, ropez_spans * const out)
{
    if (out == NULL || d == NULL || d->allocator == NULL) return ropez_error;
    // the delta's replacements, applied right to left: each leaves the
    // offsets left of it as they were, so it maps by itself
    ropez_spans now = ropez_spans_retain(spans);
    ropez__span_list l = { NULL, NULL, 0, 0, d->allocator, false };
    ropez_result r = ropez_ok;
    // (collected left to right in groups of 64, each group applied right to
    // left: groups further right first)
    ropez__replacement * all = NULL;
    ropez_size all_n = 0, all_cap = 0;
    ropez_size from = 0, inserted = 0;
    for (ropez_size i = 0; i <= d->n && r == ropez_ok; i++)
    {
        const ropez_delta_el * const el = i < d->n ? &d->els[i] : NULL;
        if (el != NULL && el->is_insert)
        {
            inserted += ropez_len(el->insert);
            continue;
        }
        const ropez_size to = el != NULL ? el->start : d->base_len;
        if (to > from || inserted > 0)
        {
            if (all_n == all_cap)
            {
                const ropez_size cap = all_cap > 0 ? all_cap * 2u : 16u;
                ropez__replacement * const grown = (ropez__replacement *)mems_allocator_realloc(
                    d->allocator, all, MEMS_ALIGNOF(ropez__replacement), cap * sizeof(ropez__replacement)
                );
                if (grown == NULL)
                {
                    r = ropez_alloc;
                    break;
                }
                all = grown;
                all_cap = cap;
            }
            all[all_n++] = (ropez__replacement){ from, to, inserted };
        }
        inserted = 0;
        if (el == NULL) break;
        from = el->end;
    }
    for (ropez_size i = all_n; i > 0 && r == ropez_ok; i--) r = ropez__spans_replace(pool, &now, all[i - 1u], &l);
    if (all != NULL) mems_allocator_free(d->allocator, all);
    if (l.spans != NULL) mems_allocator_free(d->allocator, l.spans);
    if (l.indices != NULL) mems_allocator_free(d->allocator, l.indices);
    if (r != ropez_ok)
    {
        ropez_spans_release(pool, now);
        return r;
    }
    *out = now;
    return ropez_ok;
}

void ropez_delta_lines(
    const ropez_delta * const d, const ropez_rope old_text, const ropez_rope new_text, ropez_size * const first, ropez_size * const old_lines,
    ropez_size * const new_lines
)
{
    // the first and last old bytes not copied in place
    ropez_size lo = d->base_len, hi = 0, from = 0;
    ropez_bool any = false;
    for (ropez_size i = 0; i <= d->n; i++)
    {
        const ropez_delta_el * const el = i < d->n ? &d->els[i] : NULL;
        if (el != NULL && el->is_insert)
        {
            any = true;
            if (from < lo) lo = from;
            if (from > hi) hi = from;
            continue;
        }
        const ropez_size to = el != NULL ? el->start : d->base_len;
        if (to > from)
        {
            any = true;
            if (from < lo) lo = from;
            if (to > hi) hi = to;
        }
        if (el == NULL) break;
        from = el->end;
    }
    if (!any)
    {
        *first = 0;
        *old_lines = 0;
        *new_lines = 0;
        return;
    }
    const ropez_size line = ropez_line_of(old_text, lo);
    *first = line;
    *old_lines = ropez_line_of(old_text, hi) - line + 1u;
    *new_lines = ropez_line_of(new_text, ropez_delta_map(d, hi, ropez_bias_after)) - line + 1u;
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

/* ---- the engine ---- */

#ifdef ROPEZ_ENGINE

// (xi's multiset.rs, delta.rs's factor, synthesize and insert deltas, and
// engine.rs, in C: subsets are runs, built by a builder whose failure sticks)

enum
{
    ropez__match_zero = 0,
    ropez__match_nonzero = 1,
    ropez__match_all = 2,
};

static ropez_bool ropez__matches(const int m, const ropez__segment * const s)
{
    return m == ropez__match_all || (m == ropez__match_zero) == (s->count == 0);
}

typedef struct ropez__sb
{
    ropez__subset s;
    ropez_size total;
    const mems_allocator * allocator;
    ropez_result result;
} ropez__sb;

static void ropez__sb_init(ropez__sb * const b, const mems_allocator * const allocator)
{
    b->s = (ropez__subset){ 0 };
    b->total = 0;
    b->allocator = allocator;
    b->result = ropez_ok;
}

static void ropez__sb_push(ropez__sb * const b, const ropez_size len, const ropez_size count)
{
    if (len == 0 || b->result != ropez_ok) return;
    b->total += len;
    if (b->s.n > 0 && b->s.segs[b->s.n - 1u].count == count)
    {
        b->s.segs[b->s.n - 1u].len += len;
        return;
    }
    if (b->s.n == b->s.cap)
    {
        const ropez_size cap = b->s.cap > 0 ? b->s.cap * 2u : 8u;
        ropez__segment * const segs = (ropez__segment *)mems_allocator_realloc(
            b->allocator, b->s.segs, MEMS_ALIGNOF(ropez__segment), cap * sizeof(ropez__segment)
        );
        if (segs == NULL)
        {
            b->result = ropez_alloc;
            return;
        }
        b->s.segs = segs;
        b->s.cap = cap;
    }
    b->s.segs[b->s.n++] = (ropez__segment){ len, count };
}

static void ropez__sb_add_range(ropez__sb * const b, const ropez_size begin, const ropez_size end, const ropez_size count)
{
    if (begin >= end) return;
    ROPEZ_ASSERT(begin >= b->total);
    if (begin > b->total) ropez__sb_push(b, begin - b->total, 0);
    ropez__sb_push(b, end - begin, count);
}

static void ropez__sb_pad(ropez__sb * const b, const ropez_size len)
{
    if (len > b->total) ropez__sb_push(b, len - b->total, 0);
}

static void ropez__subset_free(const mems_allocator * const allocator, ropez__subset * const s)
{
    if (s->segs != NULL) mems_allocator_free(allocator, s->segs);
    *s = (ropez__subset){ 0 };
}

// the built subset in place of *s (which is freed), or nothing changed
static ropez_result ropez__sb_into(ropez__sb * const b, ropez__subset * const s)
{
    if (b->result != ropez_ok)
    {
        ropez__subset_free(b->allocator, &b->s);
        return b->result;
    }
    ropez__subset_free(b->allocator, s);
    *s = b->s;
    return ropez_ok;
}

static ropez_size ropez__subset_count(const ropez__subset * const s, const int m)
{
    ropez_size n = 0;
    for (ropez_size i = 0; i < s->n; i++)
    {
        if (ropez__matches(m, &s->segs[i])) n += s->segs[i].len;
    }
    return n;
}

static ropez_bool ropez__subset_is_empty(const ropez__subset * const s)
{
    return s->n == 0 || (s->n == 1u && s->segs[0].count == 0);
}

static ropez_result ropez__subset_copy(const mems_allocator * const allocator, const ropez__subset * const s, ropez__subset * const out)
{
    ropez__sb b;
    ropez__sb_init(&b, allocator);
    for (ropez_size i = 0; i < s->n; i++) ropez__sb_push(&b, s->segs[i].len, s->segs[i].count);
    *out = (ropez__subset){ 0 };
    return ropez__sb_into(&b, out);
}

// two subsets of one string, run by run
typedef struct ropez__zip
{
    const ropez__subset * a;
    const ropez__subset * b;
    ropez_size ai;
    ropez_size bi;
    ropez_size a_end;
    ropez_size b_end;
    ropez_size consumed;
} ropez__zip;

static ropez__zip ropez__zip_init(const ropez__subset * const a, const ropez__subset * const b)
{
    return (ropez__zip){ a, b, 0, 0, 0, 0, 0 };
}

// (false at the end; a: the strings' lengths differ)
static ropez_bool ropez__zip_next(ropez__zip * const z, ropez_size * const len, ropez_size * const a, ropez_size * const b, ropez_bool * const mismatch)
{
    const ropez_bool has_a = z->ai < z->a->n;
    const ropez_bool has_b = z->bi < z->b->n;
    if (!has_a || !has_b)
    {
        if (has_a != has_b) *mismatch = true;
        return false;
    }
    const ropez__segment sa = z->a->segs[z->ai];
    const ropez__segment sb = z->b->segs[z->bi];
    const ropez_size ea = z->a_end + sa.len;
    const ropez_size eb = z->b_end + sb.len;
    if (ea <= eb)
    {
        z->a_end = ea;
        z->ai++;
    }
    if (eb <= ea)
    {
        z->b_end = eb;
        z->bi++;
    }
    const ropez_size end = ea < eb ? ea : eb;
    *len = end - z->consumed;
    z->consumed = end;
    *a = sa.count;
    *b = sb.count;
    return true;
}

enum
{
    ropez__op_union = 0,
    ropez__op_subtract = 1,
    ropez__op_xor = 2,
    // keeps s's runs where other's count is 0
    ropez__op_shrink = 3,
};

// s op other, in place (both of one string)
static ropez_result ropez__subset_zip_op(const mems_allocator * const allocator, ropez__subset * const s, const ropez__subset * const other, const int op)
{
    ropez__sb b;
    ropez__sb_init(&b, allocator);
    ropez__zip z = ropez__zip_init(s, other);
    ropez_size len, ca, cb;
    ropez_bool mismatch = false;
    while (ropez__zip_next(&z, &len, &ca, &cb, &mismatch))
    {
        switch (op)
        {
        case ropez__op_union: ropez__sb_push(&b, len, ca + cb); break;
        case ropez__op_subtract:
            ROPEZ_ASSERT(ca >= cb);
            ropez__sb_push(&b, len, ca >= cb ? ca - cb : 0);
            break;
        case ropez__op_xor: ropez__sb_push(&b, len, ca ^ cb); break;
        default:
            if (cb == 0) ropez__sb_push(&b, len, ca);
            break;
        }
    }
    ROPEZ_ASSERT(!mismatch);
    if (mismatch && b.result == ropez_ok) b.result = ropez_error;
    return ropez__sb_into(&b, s);
}

// s, of the string other's 0 runs are, moved to other's string: other's
// characters left out of it (expand) or put in with their counts (union)
static ropez_result ropez__subset_transform(const mems_allocator * const allocator, ropez__subset * const s, const ropez__subset * const other, const ropez_bool with)
{
    ropez__sb b;
    ropez__sb_init(&b, allocator);
    ropez_size i = 0;
    ropez__segment cur = { 0, 0 };
    ropez_bool mismatch = false;
    for (ropez_size k = 0; k < other->n && !mismatch; k++)
    {
        const ropez__segment o = other->segs[k];
        if (o.count > 0)
        {
            ropez__sb_push(&b, o.len, with ? o.count : 0);
            continue;
        }
        ropez_size left = o.len;
        while (left > 0)
        {
            if (cur.len == 0)
            {
                if (i == s->n)
                {
                    mismatch = true;
                    break;
                }
                cur = s->segs[i++];
            }
            const ropez_size take = cur.len < left ? cur.len : left;
            ropez__sb_push(&b, take, cur.count);
            left -= take;
            cur.len -= take;
        }
    }
    if (cur.len != 0 || i != s->n) mismatch = true;
    ROPEZ_ASSERT(!mismatch);
    if (mismatch && b.result == ropez_ok) b.result = ropez_error;
    return ropez__sb_into(&b, s);
}

static ropez_result ropez__subset_expand(const mems_allocator * const allocator, ropez__subset * const s, const ropez__subset * const other)
{
    return ropez__subset_transform(allocator, s, other, false);
}

static ropez_result ropez__subset_complement(const mems_allocator * const allocator, ropez__subset * const s)
{
    ropez__sb b;
    ropez__sb_init(&b, allocator);
    for (ropez_size i = 0; i < s->n; i++) ropez__sb_push(&b, s->segs[i].len, s->segs[i].count == 0 ? 1u : 0);
    return ropez__sb_into(&b, s);
}

// a subset's runs matching m, as ranges
typedef struct ropez__ranges
{
    const ropez__subset * s;
    ropez_size i;
    ropez_size consumed;
    int m;
} ropez__ranges;

static ropez__ranges ropez__ranges_init(const ropez__subset * const s, const int m)
{
    return (ropez__ranges){ s, 0, 0, m };
}

static ropez_bool ropez__ranges_next(ropez__ranges * const r, ropez_size * const b, ropez_size * const e)
{
    while (r->i < r->s->n)
    {
        const ropez__segment * const seg = &r->s->segs[r->i++];
        r->consumed += seg->len;
        if (ropez__matches(r->m, seg))
        {
            *b = r->consumed - seg->len;
            *e = r->consumed;
            return true;
        }
    }
    return false;
}

// a string's index -> its index among the characters matching m (in
// non-decreasing order)
typedef struct ropez__mapper
{
    ropez__ranges r;
    ropez_size last;
    ropez_size cur_b;
    ropez_size cur_e;
    ropez_size consumed;
} ropez__mapper;

static ropez__mapper ropez__mapper_init(const ropez__subset * const s, const int m)
{
    return (ropez__mapper){ ropez__ranges_init(s, m), 0, 0, 0, 0 };
}

static ropez_size ropez__map_index(ropez__mapper * const m, const ropez_size i)
{
    ROPEZ_ASSERT(i >= m->last);
    m->last = i;
    while (i >= m->cur_e)
    {
        m->consumed += m->cur_e - m->cur_b;
        if (!ropez__ranges_next(&m->r, &m->cur_b, &m->cur_e))
        {
            m->cur_b = m->cur_e = (ropez_size)-1;
            return m->consumed;
        }
    }
    return i >= m->cur_b ? i - m->cur_b + m->consumed : m->consumed;
}

/* ---- deltas, as xi's engine takes them ---- */

// d as an insert delta (its inserts, copying all the old text) and what it
// deletes (of the old text)
static ropez_result ropez__delta_factor(const mems_allocator * const allocator, const ropez_delta * const d, ropez_delta * const ins, ropez__subset * const dels)
{
    ropez_delta_init(ins, d->base_len, allocator);
    ropez__sb b;
    ropez__sb_init(&b, allocator);
    ropez_result r = ropez_ok;
    ropez_size b1 = 0, e1 = 0;
    for (ropez_size i = 0; i < d->n && r == ropez_ok; i++)
    {
        const ropez_delta_el * const el = &d->els[i];
        if (!el->is_insert)
        {
            ropez__sb_add_range(&b, e1, el->start, 1u);
            e1 = el->end;
            continue;
        }
        if (e1 > b1) r = ropez_delta_copy(ins, b1, e1);
        b1 = e1;
        if (r == ropez_ok) r = ropez_delta_insert(ins, el->insert);
    }
    if (r == ropez_ok && b1 < d->base_len) r = ropez_delta_copy(ins, b1, d->base_len);
    ropez__sb_add_range(&b, e1, d->base_len, 1u);
    ropez__sb_pad(&b, d->base_len);
    *dels = (ropez__subset){ 0 };
    const ropez_result rs = ropez__sb_into(&b, dels);
    return r != ropez_ok ? r : rs;
}

// the delta from the text with from deleted to the text with to deleted
// (both of one union string), taking what to keeps that from deletes out of
// tombstones (from's deleted text)
static ropez_result ropez__delta_synthesize(
    ropez_pool * const pool, const mems_allocator * const allocator, const ropez_rope tombstones,
    const ropez__subset * const from, const ropez__subset * const to, ropez_delta * const out
)
{
    ropez_delta_init(out, ropez__subset_count(from, ropez__match_zero), allocator);
    ropez_size x = 0, ib = 0, ie = 0, b, e;
    ropez__ranges old = ropez__ranges_init(from, ropez__match_zero);
    ropez_bool have_old = ropez__ranges_next(&old, &ib, &ie);
    ropez__mapper m = ropez__mapper_init(from, ropez__match_nonzero);
    ropez__ranges keep = ropez__ranges_init(to, ropez__match_zero);
    ropez_result r = ropez_ok;
    while (r == ropez_ok && ropez__ranges_next(&keep, &b, &e))
    {
        ropez_size beg = b;
        while (r == ropez_ok && beg < e)
        {
            while (have_old && ie <= beg)
            {
                x += ie - ib;
                have_old = ropez__ranges_next(&old, &ib, &ie);
            }
            if (have_old && ib <= beg)
            {
                const ropez_size end = e < ie ? e : ie;
                r = ropez_delta_copy(out, beg + x - ib, end + x - ib);
                beg = end;
            }
            else
            {
                ropez_size end = e;
                if (have_old && ib < end) end = ib;
                const ropez_size tb = ropez__map_index(&m, beg);
                const ropez_size te = ropez__map_index(&m, end);
                ropez_rope piece = { NULL };
                r = ropez_slice(pool, tombstones, tb, te, &piece);
                if (r == ropez_ok) r = ropez_delta_insert(out, piece);
                ropez_release(pool, piece);
                beg = end;
            }
        }
    }
    return r;
}

// an insert delta, of the string xform's 0 runs are, moved to xform's
// string; where xform's characters and an insert are at one place, after
// puts the insert after them
static ropez_result ropez__insert_delta_expand(
    const mems_allocator * const allocator, const ropez_delta * const d, const ropez__subset * const xform, const ropez_bool after, ropez_delta * const out
)
{
    const ropez_size l = ropez__subset_count(xform, ropez__match_all);
    ropez_delta_init(out, l, allocator);
    ropez_size x = 0, y = 0, i = 0, b1 = 0, xb = 0, xe = 0;
    ropez__ranges xr = ropez__ranges_init(xform, ropez__match_zero);
    ropez_bool have = ropez__ranges_next(&xr, &xb, &xe);
    ropez_result r = ropez_ok;
    while (r == ropez_ok && (y < l || i < d->n))
    {
        const ropez_size next_beg = have ? xb : l;
        if (after && y < next_beg) y = next_beg;
        while (r == ropez_ok && i < d->n)
        {
            const ropez_delta_el * const el = &d->els[i];
            if (el->is_insert)
            {
                if (y > b1) r = ropez_delta_copy(out, b1, y);
                b1 = y;
                if (r == ropez_ok) r = ropez_delta_insert(out, el->insert);
                i++;
                continue;
            }
            if (y >= next_beg)
            {
                ropez_size next_y = el->end + y - x;
                if (have && xe < next_y) next_y = xe;
                x += next_y - y;
                y = next_y;
                if (x == el->end) i++;
                if (have && y == xe) have = ropez__ranges_next(&xr, &xb, &xe);
            }
            break;
        }
        if (!after && y < next_beg) y = next_beg;
    }
    if (r == ropez_ok && y > b1) r = ropez_delta_copy(out, b1, y);
    return r;
}

// an insert delta, of xform's string, moved to the string of its 0 runs
static ropez_result ropez__insert_delta_shrink(
    const mems_allocator * const allocator, const ropez_delta * const d, const ropez__subset * const xform, ropez_delta * const out
)
{
    ropez_delta_init(out, ropez__subset_count(xform, ropez__match_zero), allocator);
    ropez__mapper m = ropez__mapper_init(xform, ropez__match_zero);
    ropez_result r = ropez_ok;
    for (ropez_size i = 0; i < d->n && r == ropez_ok; i++)
    {
        const ropez_delta_el * const el = &d->els[i];
        if (el->is_insert) r = ropez_delta_insert(out, el->insert);
        else
        {
            const ropez_size b = ropez__map_index(&m, el->start);
            r = ropez_delta_copy(out, b, ropez__map_index(&m, el->end));
        }
    }
    return r;
}

// the characters an insert delta inserts, of its new text
static ropez_result ropez__insert_delta_inserted(const mems_allocator * const allocator, const ropez_delta * const d, ropez__subset * const out)
{
    ropez__sb b;
    ropez__sb_init(&b, allocator);
    for (ropez_size i = 0; i < d->n; i++)
    {
        const ropez_delta_el * const el = &d->els[i];
        if (el->is_insert) ropez__sb_push(&b, ropez_len(el->insert), 1u);
        else ropez__sb_push(&b, el->end - el->start, 0);
    }
    *out = (ropez__subset){ 0 };
    return ropez__sb_into(&b, out);
}

// rope with s's characters deleted
static ropez_result ropez__delete_from(
    ropez_pool * const pool, const mems_allocator * const allocator, const ropez__subset * const s, const ropez_rope rope, ropez_rope * const out
)
{
    ropez_delta d;
    ropez_delta_init(&d, ropez__subset_count(s, ropez__match_all), allocator);
    ropez__ranges keep = ropez__ranges_init(s, ropez__match_zero);
    ropez_size b, e;
    ropez_result r = ropez_ok;
    while (r == ropez_ok && ropez__ranges_next(&keep, &b, &e)) r = ropez_delta_copy(&d, b, e);
    if (r == ropez_ok) r = ropez_apply(pool, rope, &d, out);
    ropez_delta_deinit(pool, &d);
    return r;
}

// the tombstones for new deletions (of one union string), from old's
static ropez_result ropez__shuffle_tombstones(
    ropez_pool * const pool, const mems_allocator * const allocator, const ropez_rope text, const ropez_rope tombstones,
    const ropez__subset * const old_dels, const ropez__subset * const new_dels, ropez_rope * const out
)
{
    ropez__subset old_kept = { 0 }, new_kept = { 0 };
    ropez_delta d;
    ropez_delta_init(&d, 0, allocator);
    ropez_result r = ropez__subset_copy(allocator, old_dels, &old_kept);
    if (r == ropez_ok) r = ropez__subset_complement(allocator, &old_kept);
    if (r == ropez_ok) r = ropez__subset_copy(allocator, new_dels, &new_kept);
    if (r == ropez_ok) r = ropez__subset_complement(allocator, &new_kept);
    if (r == ropez_ok) r = ropez__delta_synthesize(pool, allocator, text, &old_kept, &new_kept, &d);
    if (r == ropez_ok) r = ropez_apply(pool, tombstones, &d, out);
    ropez_delta_deinit(pool, &d);
    ropez__subset_free(allocator, &old_kept);
    ropez__subset_free(allocator, &new_kept);
    return r;
}

// the text and tombstones for new deletions, from old's
static ropez_result ropez__shuffle(
    ropez_pool * const pool, const mems_allocator * const allocator, const ropez_rope text, const ropez_rope tombstones,
    const ropez__subset * const old_dels, const ropez__subset * const new_dels, ropez_rope * const new_text, ropez_rope * const new_tombstones
)
{
    ropez_delta d;
    new_text->root = NULL;
    new_tombstones->root = NULL;
    ropez_result r = ropez__delta_synthesize(pool, allocator, tombstones, old_dels, new_dels, &d);
    if (r == ropez_ok) r = ropez_apply(pool, text, &d, new_text);
    ropez_delta_deinit(pool, &d);
    if (r == ropez_ok) r = ropez__shuffle_tombstones(pool, allocator, text, tombstones, old_dels, new_dels, new_tombstones);
    if (r != ropez_ok)
    {
        ropez_release(pool, *new_text);
        new_text->root = NULL;
    }
    return r;
}

/* ---- undo groups ---- */

static void ropez__groups_free(const mems_allocator * const allocator, ropez__groups * const g)
{
    if (g->v != NULL) mems_allocator_free(allocator, g->v);
    *g = (ropez__groups){ 0 };
}

static ropez_bool ropez__groups_has(const ropez__groups * const g, const ropez_u32 x)
{
    ropez_size lo = 0, hi = g->n;
    while (lo < hi)
    {
        const ropez_size mid = lo + (hi - lo) / 2u;
        if (g->v[mid] < x) lo = mid + 1u;
        else hi = mid;
    }
    return lo < g->n && g->v[lo] == x;
}

static ropez_result ropez__groups_push(const mems_allocator * const allocator, ropez__groups * const g, const ropez_u32 x)
{
    if (g->n == g->cap)
    {
        const ropez_size cap = g->cap > 0 ? g->cap * 2u : 8u;
        ropez_u32 * const v = (ropez_u32 *)mems_allocator_realloc(allocator, g->v, MEMS_ALIGNOF(ropez_u32), cap * sizeof(ropez_u32));
        if (v == NULL) return ropez_alloc;
        g->v = v;
        g->cap = cap;
    }
    g->v[g->n++] = x;
    return ropez_ok;
}

// groups (n, any order) as a set
static ropez_result ropez__groups_from(const mems_allocator * const allocator, const ropez_u32 * const groups, const ropez_size n, ropez__groups * const out)
{
    *out = (ropez__groups){ 0 };
    for (ropez_size i = 0; i < n; i++)
    {
        // (insertion sort: undo sets are small)
        const ropez_u32 x = groups[i];
        if (ropez__groups_has(out, x)) continue;
        const ropez_result r = ropez__groups_push(allocator, out, x);
        if (r != ropez_ok)
        {
            ropez__groups_free(allocator, out);
            return r;
        }
        ropez_size k = out->n - 1u;
        while (k > 0 && out->v[k - 1u] > x)
        {
            out->v[k] = out->v[k - 1u];
            k--;
        }
        out->v[k] = x;
    }
    return ropez_ok;
}

// a ^ b (keep_b: in either but not both), or a - b
static ropez_result ropez__groups_op(const mems_allocator * const allocator, const ropez__groups * const a, const ropez__groups * const b, const ropez_bool keep_b, ropez__groups * const out)
{
    *out = (ropez__groups){ 0 };
    ropez_size i = 0, k = 0;
    ropez_result r = ropez_ok;
    while (r == ropez_ok && (i < a->n || k < b->n))
    {
        if (k == b->n || (i < a->n && a->v[i] < b->v[k])) r = ropez__groups_push(allocator, out, a->v[i++]);
        else if (i == a->n || b->v[k] < a->v[i])
        {
            if (keep_b) r = ropez__groups_push(allocator, out, b->v[k]);
            k++;
        }
        else
        {
            i++;
            k++;
        }
    }
    if (r != ropez_ok) ropez__groups_free(allocator, out);
    return r;
}

/* ---- revisions ---- */

static void ropez__revision_free(const mems_allocator * const allocator, ropez__revision * const rev)
{
    ropez__subset_free(allocator, &rev->inserts);
    ropez__subset_free(allocator, &rev->deletes);
    ropez__groups_free(allocator, &rev->toggled);
}

static ropez_size ropez__engine_find(const ropez_engine * const e, const ropez_rev rev)
{
    ropez_size lo = 0, hi = e->revs_n;
    while (lo < hi)
    {
        const ropez_size mid = lo + (hi - lo) / 2u;
        if (e->revs[mid].id < rev) lo = mid + 1u;
        else hi = mid;
    }
    return lo < e->revs_n && e->revs[lo].id == rev ? lo : (ropez_size)-1;
}

static ropez_result ropez__engine_reserve_rev(ropez_engine * const e)
{
    if (e->revs_n < e->revs_cap) return ropez_ok;
    const ropez_size cap = e->revs_cap > 0 ? e->revs_cap * 2u : 16u;
    ropez__revision * const revs = (ropez__revision *)mems_allocator_realloc(
        e->allocator, e->revs, MEMS_ALIGNOF(ropez__revision), cap * sizeof(ropez__revision)
    );
    if (revs == NULL) return ropez_alloc;
    e->revs = revs;
    e->revs_cap = cap;
    return ropez_ok;
}

// the deletions of the union string before revision ix (its own union),
// undos after it undone too when invert
static ropez_result ropez__deletes_before(const ropez_engine * const e, const ropez_size ix, const ropez_bool invert, ropez__subset * const out)
{
    const mems_allocator * const a = e->allocator;
    ropez__groups undone = { 0 };
    ropez_result r = ropez__subset_copy(a, &e->deletes_from_union, out);
    if (r == ropez_ok && invert) r = ropez__groups_op(a, &e->undone, &(ropez__groups){ 0 }, true, &undone);
    const ropez__groups * const g = invert ? &undone : &e->undone;
    for (ropez_size k = e->revs_n; r == ropez_ok && k-- > ix;)
    {
        const ropez__revision * const rev = &e->revs[k];
        if (!rev->is_undo)
        {
            if (!ropez__groups_has(g, rev->undo_group)) r = ropez__subset_zip_op(a, out, &rev->deletes, ropez__op_subtract);
            if (r == ropez_ok) r = ropez__subset_zip_op(a, out, &rev->inserts, ropez__op_shrink);
        }
        else if (invert)
        {
            ropez__groups next;
            r = ropez__groups_op(a, &undone, &rev->toggled, true, &next);
            if (r == ropez_ok)
            {
                ropez__groups_free(a, &undone);
                undone = next;
                r = ropez__subset_zip_op(a, out, &rev->deletes, ropez__op_xor);
            }
        }
    }
    ropez__groups_free(a, &undone);
    if (r != ropez_ok) ropez__subset_free(a, out);
    return r;
}

// revision ix's deletions, of the current union string
static ropez_result ropez__deletes_of_rev(const ropez_engine * const e, const ropez_size ix, ropez__subset * const out)
{
    ropez_result r = ropez__deletes_before(e, ix + 1u, true, out);
    for (ropez_size k = ix + 1u; r == ropez_ok && k < e->revs_n; k++)
    {
        const ropez__revision * const rev = &e->revs[k];
        if (!rev->is_undo && !ropez__subset_is_empty(&rev->inserts)) r = ropez__subset_transform(e->allocator, out, &rev->inserts, true);
    }
    if (r != ropez_ok) ropez__subset_free(e->allocator, out);
    return r;
}

static ropez_result ropez__engine_push(ropez_engine * const e, ropez__revision rev)
{
    // (reserved before)
    ROPEZ_ASSERT(e->revs_n < e->revs_cap);
    rev.id = e->next_id++;
    e->revs[e->revs_n++] = rev;
    return ropez_ok;
}

ROPEZ_EXPORT ropez_result ropez_engine_init(ropez_engine * const e, ropez_pool * const pool, const mems_allocator * const allocator, const ropez_rope text)
{
    if (e == NULL || pool == NULL || allocator == NULL) return ropez_error;
    *e = (ropez_engine){ 0 };
    e->pool = pool;
    e->allocator = allocator;
    ropez_result r = ropez__engine_reserve_rev(e);
    if (r != ropez_ok) return r;
    // (the first revision: an undo of nothing, of an empty union)
    ropez__engine_push(e, (ropez__revision){ .is_undo = true });
    if (text.root != NULL)
    {
        ropez_delta d;
        ropez_delta_init(&d, 0, allocator);
        r = ropez_delta_insert(&d, text);
        if (r == ropez_ok) r = ropez_engine_edit(e, 0, &d, 0, 0);
        ropez_delta_deinit(pool, &d);
        if (r != ropez_ok) ropez_engine_deinit(e);
    }
    return r;
}

ROPEZ_EXPORT void ropez_engine_deinit(ropez_engine * const e)
{
    if (e == NULL || e->allocator == NULL) return;
    ropez_release(e->pool, e->text);
    ropez_release(e->pool, e->tombstones);
    ropez__subset_free(e->allocator, &e->deletes_from_union);
    ropez__groups_free(e->allocator, &e->undone);
    for (ropez_size i = 0; i < e->revs_n; i++) ropez__revision_free(e->allocator, &e->revs[i]);
    if (e->revs != NULL) mems_allocator_free(e->allocator, e->revs);
    *e = (ropez_engine){ 0 };
}

ROPEZ_EXPORT ropez_rope ropez_engine_head(const ropez_engine * const e)
{
    return e->text;
}

ROPEZ_EXPORT ropez_rev ropez_engine_head_rev(const ropez_engine * const e)
{
    return e->revs[e->revs_n - 1u].id;
}

ROPEZ_EXPORT ropez_bool ropez_engine_has_rev(const ropez_engine * const e, const ropez_rev rev)
{
    return ropez__engine_find(e, rev) != (ropez_size)-1;
}

ROPEZ_EXPORT ropez_u32 ropez_engine_max_undo_group(const ropez_engine * const e)
{
    return e->revs[e->revs_n - 1u].max_undo;
}

ROPEZ_EXPORT ropez_size ropez_engine_tombstones_len(const ropez_engine * const e)
{
    return ropez_len(e->tombstones);
}

ROPEZ_EXPORT ropez_result ropez_engine_edit(
    ropez_engine * const e, const ropez_rev base, const ropez_delta * const delta, const ropez_u32 undo_group, const ropez_u32 priority
)
{
    if (e == NULL || delta == NULL) return ropez_error;
    const ropez_size ix = ropez__engine_find(e, base);
    if (ix == (ropez_size)-1) return ropez_error;
    ropez_result r = ropez__engine_reserve_rev(e);
    if (r != ropez_ok) return r;
    ropez_pool * const pool = e->pool;
    const mems_allocator * const a = e->allocator;
    ropez_delta ins, next, text_ins;
    ropez_delta_init(&ins, 0, a);
    ropez_delta_init(&next, 0, a);
    ropez_delta_init(&text_ins, 0, a);
    ropez__subset deletes = { 0 }, at_rev = { 0 }, inserts = { 0 }, rebased = { 0 }, new_dels = { 0 };
    ropez_rope with_inserts = { NULL }, new_text = { NULL }, new_tombstones = { NULL };

    r = ropez__delta_factor(a, delta, &ins, &deletes);
    if (r == ropez_ok) r = ropez__deletes_before(e, ix + 1u, true, &at_rev);
    if (r == ropez_ok && ins.base_len != ropez__subset_count(&at_rev, ropez__match_zero)) r = ropez_error;
    // into the union string at the base revision, inserts after what it had
    // deleted there
    if (r == ropez_ok) r = ropez__insert_delta_expand(a, &ins, &at_rev, true, &next);
    if (r == ropez_ok)
    {
        ropez_delta_deinit(pool, &ins);
        ins = next;
        ropez_delta_init(&next, 0, a);
        r = ropez__subset_expand(a, &deletes, &at_rev);
    }
    // then past every revision since
    for (ropez_size k = ix + 1u; r == ropez_ok && k < e->revs_n; k++)
    {
        const ropez__revision * const rev = &e->revs[k];
        if (rev->is_undo || ropez__subset_is_empty(&rev->inserts)) continue;
        r = ropez__insert_delta_expand(a, &ins, &rev->inserts, priority >= rev->priority, &next);
        if (r == ropez_ok)
        {
            ropez_delta_deinit(pool, &ins);
            ins = next;
            ropez_delta_init(&next, 0, a);
            r = ropez__subset_expand(a, &deletes, &rev->inserts);
        }
    }
    if (r == ropez_ok) r = ropez__insert_delta_inserted(a, &ins, &inserts);
    if (r == ropez_ok && !ropez__subset_is_empty(&inserts)) r = ropez__subset_expand(a, &deletes, &inserts);
    if (r == ropez_ok) r = ropez__insert_delta_shrink(a, &ins, &e->deletes_from_union, &text_ins);
    if (r == ropez_ok) r = ropez_apply(pool, e->text, &text_ins, &with_inserts);
    if (r == ropez_ok) r = ropez__subset_copy(a, &e->deletes_from_union, &rebased);
    if (r == ropez_ok) r = ropez__subset_expand(a, &rebased, &inserts);
    if (r == ropez_ok) r = ropez__subset_copy(a, &rebased, &new_dels);
    // (an undone group's inserts arrive deleted, its deletions not counted)
    if (r == ropez_ok)
    {
        const ropez_bool undone = ropez__groups_has(&e->undone, undo_group);
        r = ropez__subset_zip_op(a, &new_dels, undone ? &inserts : &deletes, ropez__op_union);
    }
    if (r == ropez_ok) r = ropez__shuffle(pool, a, with_inserts, e->tombstones, &rebased, &new_dels, &new_text, &new_tombstones);

    ropez_delta_deinit(pool, &ins);
    ropez_delta_deinit(pool, &next);
    ropez_delta_deinit(pool, &text_ins);
    ropez__subset_free(a, &at_rev);
    ropez__subset_free(a, &rebased);
    ropez_release(pool, with_inserts);
    if (r != ropez_ok)
    {
        ropez__subset_free(a, &deletes);
        ropez__subset_free(a, &inserts);
        ropez__subset_free(a, &new_dels);
        return r;
    }
    const ropez_u32 max_undo = e->revs[e->revs_n - 1u].max_undo;
    ropez_release(pool, e->text);
    ropez_release(pool, e->tombstones);
    ropez__subset_free(a, &e->deletes_from_union);
    e->text = new_text;
    e->tombstones = new_tombstones;
    e->deletes_from_union = new_dels;
    return ropez__engine_push(e, (ropez__revision){
        .max_undo = undo_group > max_undo ? undo_group : max_undo,
        .priority = priority,
        .undo_group = undo_group,
        .inserts = inserts,
        .deletes = deletes,
    });
}

ROPEZ_EXPORT ropez_result ropez_engine_undo(ropez_engine * const e, const ropez_u32 * const groups, const ropez_size n)
{
    if (e == NULL || (groups == NULL && n > 0)) return ropez_error;
    ropez_result r = ropez__engine_reserve_rev(e);
    if (r != ropez_ok) return r;
    ropez_pool * const pool = e->pool;
    const mems_allocator * const a = e->allocator;
    ropez__groups set = { 0 }, toggled = { 0 };
    ropez__subset dels = { 0 }, bitxor = { 0 };
    ropez_rope new_text = { NULL }, new_tombstones = { NULL };
    r = ropez__groups_from(a, groups, n, &set);
    if (r == ropez_ok) r = ropez__groups_op(a, &e->undone, &set, true, &toggled);
    // the first revision a toggled group could be in
    ropez_size first = e->revs_n;
    if (r == ropez_ok && toggled.n > 0)
    {
        first = 0;
        for (ropez_size k = e->revs_n; k-- > 0;)
        {
            if (e->revs[k].max_undo < toggled.v[0])
            {
                first = k + 1u;
                break;
            }
        }
    }
    if (r == ropez_ok) r = ropez__deletes_before(e, first, false, &dels);
    for (ropez_size k = first; r == ropez_ok && k < e->revs_n; k++)
    {
        const ropez__revision * const rev = &e->revs[k];
        if (rev->is_undo) continue;
        if (ropez__groups_has(&set, rev->undo_group))
        {
            if (!ropez__subset_is_empty(&rev->inserts)) r = ropez__subset_transform(a, &dels, &rev->inserts, true);
        }
        else
        {
            if (!ropez__subset_is_empty(&rev->inserts)) r = ropez__subset_expand(a, &dels, &rev->inserts);
            if (r == ropez_ok && !ropez__subset_is_empty(&rev->deletes)) r = ropez__subset_zip_op(a, &dels, &rev->deletes, ropez__op_union);
        }
    }
    if (r == ropez_ok) r = ropez__subset_copy(a, &e->deletes_from_union, &bitxor);
    if (r == ropez_ok) r = ropez__subset_zip_op(a, &bitxor, &dels, ropez__op_xor);
    if (r == ropez_ok) r = ropez__shuffle(pool, a, e->text, e->tombstones, &e->deletes_from_union, &dels, &new_text, &new_tombstones);
    if (r != ropez_ok)
    {
        ropez__groups_free(a, &set);
        ropez__groups_free(a, &toggled);
        ropez__subset_free(a, &dels);
        ropez__subset_free(a, &bitxor);
        return r;
    }
    ropez_release(pool, e->text);
    ropez_release(pool, e->tombstones);
    ropez__subset_free(a, &e->deletes_from_union);
    ropez__groups_free(a, &e->undone);
    e->text = new_text;
    e->tombstones = new_tombstones;
    e->deletes_from_union = dels;
    e->undone = set;
    return ropez__engine_push(e, (ropez__revision){
        .max_undo = e->revs[e->revs_n - 1u].max_undo,
        .is_undo = true,
        .deletes = bitxor,
        .toggled = toggled,
    });
}

ROPEZ_EXPORT ropez_result ropez_engine_get_rev(const ropez_engine * const e, const ropez_rev rev, ropez_rope * const out)
{
    if (e == NULL || out == NULL) return ropez_error;
    const ropez_size ix = ropez__engine_find(e, rev);
    if (ix == (ropez_size)-1) return ropez_error;
    ropez__subset old = { 0 };
    ropez_delta d;
    ropez_delta_init(&d, 0, e->allocator);
    ropez_result r = ropez__deletes_of_rev(e, ix, &old);
    if (r == ropez_ok) r = ropez__delta_synthesize(e->pool, e->allocator, e->tombstones, &e->deletes_from_union, &old, &d);
    if (r == ropez_ok) r = ropez_apply(e->pool, e->text, &d, out);
    ropez_delta_deinit(e->pool, &d);
    ropez__subset_free(e->allocator, &old);
    return r;
}

ROPEZ_EXPORT ropez_result ropez_engine_delta_since(const ropez_engine * const e, const ropez_rev rev, ropez_delta * const out)
{
    if (e == NULL || out == NULL) return ropez_error;
    ropez_delta_init(out, 0, e->allocator);
    const ropez_size ix = ropez__engine_find(e, rev);
    if (ix == (ropez_size)-1) return ropez_error;
    ropez__subset old = { 0 };
    ropez_rope old_tombstones = { NULL };
    ropez_result r = ropez__deletes_of_rev(e, ix, &old);
    if (r == ropez_ok) r = ropez__shuffle_tombstones(e->pool, e->allocator, e->text, e->tombstones, &e->deletes_from_union, &old, &old_tombstones);
    if (r == ropez_ok) r = ropez__delta_synthesize(e->pool, e->allocator, old_tombstones, &old, &e->deletes_from_union, out);
    ropez_release(e->pool, old_tombstones);
    ropez__subset_free(e->allocator, &old);
    return r;
}

ROPEZ_EXPORT ropez_result ropez_engine_gc(ropez_engine * const e, const ropez_u32 * const groups, const ropez_size n)
{
    if (e == NULL || (groups == NULL && n > 0)) return ropez_error;
    ropez_pool * const pool = e->pool;
    const mems_allocator * const a = e->allocator;
    ropez__groups set = { 0 };
    ropez__subset gc_dels = { 0 }, live = { 0 }, from_tombstones = { 0 }, dels = { 0 };
    ropez_rope tombstones = { NULL };
    ropez__revision * revs = NULL;
    ropez_size revs_n = 0;
    ropez_result r = ropez__groups_from(a, groups, n, &set);
    // what the groups deleted (or, undone, inserted), of the union string
    if (r == ropez_ok)
    {
        const ropez__revision * const first = &e->revs[0];
        ropez__sb b;
        ropez__sb_init(&b, a);
        ropez__sb_pad(&b, first->is_undo ? ropez__subset_count(&first->deletes, ropez__match_all) : ropez__subset_count(&first->inserts, ropez__match_zero));
        r = ropez__sb_into(&b, &gc_dels);
    }
    for (ropez_size k = 0; r == ropez_ok && k < e->revs_n; k++)
    {
        const ropez__revision * const rev = &e->revs[k];
        if (rev->is_undo) continue;
        const ropez_bool has_inserts = !ropez__subset_is_empty(&rev->inserts);
        if (k + 1u < e->revs_n && ropez__groups_has(&set, rev->undo_group))
        {
            if (ropez__groups_has(&e->undone, rev->undo_group))
            {
                if (has_inserts) r = ropez__subset_transform(a, &gc_dels, &rev->inserts, true);
            }
            else
            {
                if (has_inserts) r = ropez__subset_expand(a, &gc_dels, &rev->inserts);
                if (r == ropez_ok && !ropez__subset_is_empty(&rev->deletes)) r = ropez__subset_zip_op(a, &gc_dels, &rev->deletes, ropez__op_union);
            }
        }
        else if (has_inserts) r = ropez__subset_expand(a, &gc_dels, &rev->inserts);
    }
    const ropez_bool collect = r == ropez_ok && !ropez__subset_is_empty(&gc_dels);
    if (collect)
    {
        r = ropez__subset_copy(a, &e->deletes_from_union, &live);
        if (r == ropez_ok) r = ropez__subset_complement(a, &live);
        if (r == ropez_ok) r = ropez__subset_copy(a, &gc_dels, &from_tombstones);
        if (r == ropez_ok) r = ropez__subset_zip_op(a, &from_tombstones, &live, ropez__op_shrink);
        if (r == ropez_ok) r = ropez__delete_from(pool, a, &from_tombstones, e->tombstones, &tombstones);
        if (r == ropez_ok) r = ropez__subset_copy(a, &e->deletes_from_union, &dels);
        if (r == ropez_ok) r = ropez__subset_zip_op(a, &dels, &gc_dels, ropez__op_shrink);
    }
    // the revisions kept, from the head back, with gc_dels moved back past
    // each. (A group's revision after a kept edit, whose inserts outlive the
    // collection, is kept too: the kept revisions' strings are each the one
    // before's with its inserts, so only those before every kept edit, or
    // whose inserts all go, can go.)
    ropez_size first_kept = e->revs_n;
    for (ropez_size k = 0; k < e->revs_n; k++)
    {
        const ropez__revision * const rev = &e->revs[k];
        if (!rev->is_undo && (k + 1u == e->revs_n || !ropez__groups_has(&set, rev->undo_group)))
        {
            first_kept = k;
            break;
        }
    }
    if (r == ropez_ok)
    {
        revs = (ropez__revision *)mems_allocator_alloc(a, MEMS_ALIGNOF(ropez__revision), e->revs_n * sizeof(ropez__revision));
        if (revs == NULL) r = ropez_alloc;
    }
    for (ropez_size k = e->revs_n; r == ropez_ok && k-- > 0;)
    {
        const ropez__revision * const rev = &e->revs[k];
        const ropez_bool head = k + 1u == e->revs_n;
        const ropez_bool gc_dels_empty = ropez__subset_is_empty(&gc_dels);
        if (rev->is_undo)
        {
            if (!head) continue;
            ropez__revision kept = *rev;
            kept.inserts = (ropez__subset){ 0 };
            kept.deletes = (ropez__subset){ 0 };
            kept.toggled = (ropez__groups){ 0 };
            r = ropez__subset_copy(a, &rev->deletes, &kept.deletes);
            if (r == ropez_ok && !gc_dels_empty) r = ropez__subset_zip_op(a, &kept.deletes, &gc_dels, ropez__op_shrink);
            if (r == ropez_ok) r = ropez__groups_op(a, &rev->toggled, &set, false, &kept.toggled);
            revs[revs_n++] = kept;
            continue;
        }
        ropez_bool keep = head || !ropez__groups_has(&set, rev->undo_group);
        if (!keep && k > first_kept && !ropez__subset_is_empty(&rev->inserts))
        {
            ropez__zip z = ropez__zip_init(&rev->inserts, &gc_dels);
            ropez_size len, ci, cg;
            ropez_bool mismatch = false;
            while (!keep && ropez__zip_next(&z, &len, &ci, &cg, &mismatch)) keep = ci > 0 && cg == 0;
        }
        if (keep)
        {
            ropez__revision kept = *rev;
            kept.inserts = (ropez__subset){ 0 };
            kept.deletes = (ropez__subset){ 0 };
            kept.toggled = (ropez__groups){ 0 };
            r = ropez__subset_copy(a, &rev->inserts, &kept.inserts);
            if (r == ropez_ok) r = ropez__subset_copy(a, &rev->deletes, &kept.deletes);
            if (r == ropez_ok && !gc_dels_empty) r = ropez__subset_zip_op(a, &kept.inserts, &gc_dels, ropez__op_shrink);
            if (r == ropez_ok && !gc_dels_empty) r = ropez__subset_zip_op(a, &kept.deletes, &gc_dels, ropez__op_shrink);
            revs[revs_n++] = kept;
        }
        if (r == ropez_ok && !ropez__subset_is_empty(&rev->inserts)) r = ropez__subset_zip_op(a, &gc_dels, &rev->inserts, ropez__op_shrink);
    }
    ropez__groups_free(a, &set);
    ropez__subset_free(a, &gc_dels);
    ropez__subset_free(a, &live);
    ropez__subset_free(a, &from_tombstones);
    if (r != ropez_ok)
    {
        for (ropez_size i = 0; i < revs_n; i++) ropez__revision_free(a, &revs[i]);
        if (revs != NULL) mems_allocator_free(a, revs);
        ropez__subset_free(a, &dels);
        ropez_release(pool, tombstones);
        return r;
    }
    for (ropez_size i = 0; i < revs_n / 2u; i++)
    {
        const ropez__revision t = revs[i];
        revs[i] = revs[revs_n - 1u - i];
        revs[revs_n - 1u - i] = t;
    }
    for (ropez_size i = 0; i < e->revs_n; i++) ropez__revision_free(a, &e->revs[i]);
    mems_allocator_free(a, e->revs);
    e->revs = revs;
    e->revs_cap = e->revs_n;
    e->revs_n = revs_n;
    if (collect)
    {
        ropez_release(pool, e->tombstones);
        e->tombstones = tombstones;
        ropez__subset_free(a, &e->deletes_from_union);
        e->deletes_from_union = dels;
    }
    return ropez_ok;
}

#endif // ROPEZ_ENGINE

#endif // ROPEZ_IMPLEMENTATION_DONE
#endif // ROPEZ_IMPLEMENTATION
