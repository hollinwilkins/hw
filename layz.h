// Copyright (C) 2026 Hollin Wilkins
// SPDX-License-Identifier: Zlib

#ifndef LAYZ_H
#define LAYZ_H

/*

layz.h v0.1.0 - layout library for C
by Hollin Wilkins

SECURITY
    This library provides NO SECURITY GUARANTEES whatsoever.

WHAT DOES THIS LIBRARY DO?
    Lays out a tree of UI nodes, in the manner of clay.h and CSS's flexbox
    and grid: each node sized (fit to its content, grow into its parent's
    room (weighted), fixed, or a percent of its parent), padded, its
    children in a row or a column with a gap, aligned or spread out
    (wrapping into lines if it says), or in a grid's cells (fixed, percent,
    fr and auto tracks, spans, auto-placed), text wrapped by the caller's
    measure functions, clipped and scrolled, or floating above the rest,
    anchored to another node. Out come
    each node's bounds, what of it is visible, its content's size, a paint
    order and hit testing. What's drawn, and how, is the caller's.

    The tree is the caller's: a layz_node sits in each of its own UI structs,
    the children an intrusive list (layz_append_child and the rest). layz
    keeps no memory: build the tree once and change it, or build it again
    each frame; each layz_layout works it all out again.

COMPILING & LINKING
    In one C/C++ file that includes this file, do this:
        #define LAYZ_IMPLEMENTATION
    before the include. LAYZ_STATIC makes every function static.
    LAYZ_NO_CRT leaves the C library out (LAYZ_MEMSET can be given).

USING IT
    typedef struct label { layz_node node; scripz_text * text; } label;

    // a label's text: its longest word, unwrapped and wrapped widths
    static void label_width(const layz_node * n, void * userdata, float * min, float * width)
    {
        const label * l = (const label *)n;   // (node first in label)
        ...
    }
    static float label_height(const layz_node * n, void * userdata, float width) { ... }
    static const layz_node_vtable label_kind = { 1, label_width, label_height };

    layz_node root, row;
    label title;
    layz_node_init(&root, NULL);
    root.width = (layz_sizing){ .kind = layz_sizing_grow };
    root.height = (layz_sizing){ .kind = layz_sizing_grow };
    root.padding = (layz_padding){ 8, 8, 8, 8 };
    root.direction = layz_direction_column;
    layz_node_init(&row, NULL);
    row.gap = 4;
    layz_node_init(&title.node, &label_kind);
    layz_append_child(&root, &row);
    layz_append_child(&row, &title.node);

    layz_layout(&root, window_width, window_height, fonts);   // fonts: userdata

    layz_iter it;
    layz_iter_init(&it, &root);
    for (layz_node * n; (n = layz_iter_next(&it)) != NULL;)
    {
        // n->bounds: where it is; n->visible: what of it to draw (empty: skip)
    }
    layz_node * under = layz_hit(&root, mouse);   // its parents: what handles it

    Scroll views: clip and scroll on a node; layz_clamp_scroll keeps scroll
    in its range (layz_scroll_min) after a layout. clip_fits: a clip that
    only cuts off (its children sized to fit it). Floating nodes: their
    floating part (layz_float: attach_to, anchor, target_anchor, offset);
    they're painted after the flow, by order.

    Optional parts: a node's grid cell, anchored rect, transform, floating
    and scrollbar are structs its user keeps (layz never allocates) and
    points it at (NULL: none), so a node is as big as what every node needs.

    Modes: a node lays out its children as a flex row or column (mode flex,
    the default), in a grid (mode grid, its grid's tracks), or each by its
    own anchored rect (mode anchor, Unity UGUI's RectTransform): a child's
    rect (its rect part, layz_rect): anchor_min and anchor_max (fractions of its parent's
    content box), its pivot (a fraction of its own size) and offset_min and
    offset_max (pixels from its anchors). Along an axis its anchors apart, it's
    stretched: as big as the room between them plus offset_max minus
    offset_min (in its sizing's min and max), offset_min from its min
    anchor; else its own sizing's size (fit: its content's), its pivot at
    its anchor moved by offset_min. An anchor node's fit is its padding's
    (it doesn't size from its children); they clip, scroll, paint and hit as
    other children do.

    Transforms (drawing and input, not layout: a node's laid out as if it
    had none, as CSS's): its transform part (layz_transform), when
    transformed its matrix (a 4x4, column by column as CSS's matrix3d)
    about its origin (a fraction of its size;
    by default its center, or its rect's pivot in an anchor parent), seen
    through its parent's perspective (pixels from its plane to the camera,
    at its perspective_origin). 3D is flattened: each node onto its parent's
    plane. After a layout, layz_world is a node's place on the screen (a
    homography from its layout space); visible is its bounds' there;
    layz_hit finds the node under a point through them, and events reach
    each node with their positions in its layout space (layz_to_local).

    Input: give a node an id and an events mask (layz_events_click, _tap,
    _scroll, _hover, _drag, _pinch, and their _stop bits), and its kind a
    handle_event. Events bubble from the node under the pointer up through
    its parents. Each frame, after layz_layout:
        layz_input in = { mouse, buttons, wheel, touches, touches_n };
        layz_update(&input_state, &root, &in, dt, userdata);
    (layz_api input_state: kept from frame to frame, layz_api_init'd once;
    its settings after that.) Scroll is reported, not done: a handler adds
    its event's delta to its node's scroll. The mouse scrolls by its wheel
    and scrollbars (nodes with a scrollbar part: layz_scrollbar_thumb is where
    to draw their thumbs), fingers by dragging; both carry on as momentum.
*/

#ifndef LAYZ_NO_CRT
#   include <stddef.h>
#   include <stdbool.h>
#   include <stdint.h>
#   include <string.h>
#   include <math.h>
#   include <assert.h>
#endif

#ifndef LAYZ_NO_CRT
#   ifndef layz_size
#       define layz_size size_t
#   endif
#   ifndef layz_ptr
#       define layz_ptr uintptr_t
#   endif
#   ifndef layz_u8
#       define layz_u8 uint8_t
#   endif
#   ifndef layz_u32
#       define layz_u32 uint32_t
#   endif
#   ifndef layz_u64
#       define layz_u64 uint64_t
#   endif
#   ifndef layz_bool
#       define layz_bool bool
#   endif
#   ifndef layz_true
#       define layz_true true
#   endif
#   ifndef layz_false
#       define layz_false false
#   endif
#   ifndef LAYZ_NULL
#       define LAYZ_NULL NULL
#   endif
#else
#ifndef layz_size
#   if defined(__SIZE_TYPE__)
#       define layz_size __SIZE_TYPE__
#   elif defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || \
    defined(__LP64__) || defined(_LP64) || (defined(__WORDSIZE) && __WORDSIZE == 64)
#       define layz_size unsigned long long
#   elif defined(__i386__) || defined(_M_IX86) || defined(__arm__) || \
    defined(__ILP32__) || (defined(__WORDSIZE) && __WORDSIZE == 32)
#       define layz_size unsigned int
#   else
#       define layz_size unsigned long
#   endif
#endif
#   ifndef layz_ptr
#       if defined(__UINTPTR_TYPE__)
#           define layz_ptr __UINTPTR_TYPE__
#       elif defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || \
        defined(__LP64__) || defined(_LP64) || defined(_WIND64)
#           define layz_ptr unsigned long long
#       elif defined(__i386__) || defined(_M_IX86) || defined(__arm__) || \
        defined(__ILP32__) || defined(_WIN32)
#           define layz_ptr unsigned int
#       else
#           define layz_ptr unsigned long
#       endif
#   endif
#   ifndef layz_u8
#      define layz_u8 unsigned char
#   endif
#   ifndef layz_u32
#      define layz_u32 unsigned
#   endif
#   ifndef layz_u64
#      define layz_u64 unsigned long long
#   endif
#   ifndef layz_bool
#       define layz_bool int
#   endif
#   ifndef layz_true
#       define layz_true 1
#   endif
#   ifndef layz_false
#       define layz_false 0
#   endif
#   ifndef LAYZ_NULL
#      define LAYZ_NULL 0
#   endif
#endif

#ifndef LAYZ_EXPORT
#   ifdef LAYZ_STATIC
#       define LAYZ_EXPORT static
#   else
#       ifdef __cplusplus
#           define LAYZ_EXPORT extern "C"
#       else
#           define LAYZ_EXPORT extern
#       endif
#   endif
#endif

#ifdef _MSC_VER
#   define LAYZ_INLINE static __forceinline
#   define LAYZ_NOINLINE static __declspec(noinline)
#   define LAYZ_ALIGNOF __alignof
#else
#   ifdef __has_attribute
#       if __has_attribute(always_inline)
#           define LAYZ_INLINE static inline __attribute__((always_inline))
#       endif
#       if __has_attribute(noinline)
#           define LAYZ_NOINLINE static __attribute__((noinline))
#       endif
#   endif
#   define LAYZ_ALIGNOF __alignof__
#endif
#ifndef LAYZ_INLINE
#   define LAYZ_INLINE static inline
#endif
#ifndef LAYZ_NOINLINE
#   define LAYZ_NOINLINE static
#endif

#ifndef LAYZ_SQRT
#   ifndef LAYZ_NO_CRT
#       define LAYZ_SQRT(x) sqrtf(x)
#   else
#       define LAYZ_SQRT(x) __builtin_sqrtf(x)
#   endif
#endif

// round to nearest (halves away from 0)
#ifndef LAYZ_ROUND
#   ifndef LAYZ_NO_CRT
#       define LAYZ_ROUND(x) roundf(x)
#   else
#       define LAYZ_ROUND(x) ((x) >= 0.0f ? (float)(long long)((x) + 0.5f) : -(float)(long long)(0.5f - (x)))
#   endif
#endif

#ifndef LAYZ_MEMCPY
#   ifndef LAYZ_NO_CRT
#       define LAYZ_MEMCPY(dst, src, n) memcpy(dst, src, n)
#   else
LAYZ_INLINE void * layz__memcpy(void * const dst, const void * const src, const layz_size n)
{
    for (layz_size i = 0; i < n; i++) ((layz_u8 *)dst)[i] = ((const layz_u8 *)src)[i];
    return dst;
}
#       define LAYZ_MEMCPY(dst, src, n) layz__memcpy(dst, src, n)
#   endif
#endif

#ifndef LAYZ_MEMSET
#   ifndef LAYZ_NO_CRT
#       define LAYZ_MEMSET(dst, value, n) memset(dst, value, n)
#   else
LAYZ_INLINE void * layz__memset(void * const dst, const int value, const layz_size n)
{
    layz_u8 * const bytes = (layz_u8 *)dst;
    for (layz_size i = 0; i < n; i++) bytes[i] = (layz_u8)value;
    return dst;
}
#       define LAYZ_MEMSET(dst, value, n) layz__memset(dst, value, n)
#   endif
#endif

typedef enum layz_result_enum
{
    layz_ok = 0,
    layz_error = 1,
    layz_alloc = 2,
} layz_result_enum;
typedef layz_u32 layz_result;

typedef struct layz_point
{
    float x, y;
} layz_point;

typedef struct layz_bounds
{
    layz_point min;
    layz_point max;
} layz_bounds;

typedef struct layz_node layz_node;

// A node's own content (text, an image): the narrowest it can be laid out
// (text: its longest word) and its natural width (text: unwrapped).
// userdata: layz_layout's (the caller's context: fonts, a text builder).
typedef void layz_measure_width(const layz_node * node, void * userdata, float * min_width, float * width);
// its height laid out at width (text: wrapped there)
typedef float layz_measure_height(const layz_node * node, void * userdata, float width);
// its content's first baseline from its content's top, at width (after its
// height's measured at it)
typedef float layz_measure_baseline(const layz_node * node, void * userdata, float width);

// Input events (layz_update). A node takes them by its events mask: each
// kind's handles bit (handle_event is called with it) and stop bit (it goes
// no further up), independent: handles alone lets it bubble on, stop alone
// blocks it unhandled (a modal's backdrop).
typedef enum layz_events_enum
{
    layz_events_none = 0,
    // the mouse's press, release, click and cancel
    layz_events_click = 1u << 0,
    layz_events_click_stop = 1u << 1,
    // scrolling: the wheel, a finger's drag, two fingers, a scrollbar
    layz_events_scroll = 1u << 2,
    layz_events_scroll_stop = 1u << 3,
    // the mouse's enter and leave
    layz_events_hover = 1u << 4,
    layz_events_hover_stop = 1u << 5,
    // a finger's press, release, tap, long press and cancel
    layz_events_tap = 1u << 6,
    layz_events_tap_stop = 1u << 7,
    // draggable: the mouse's (left button) or a finger's drag
    layz_events_drag = 1u << 8,
    layz_events_drag_stop = 1u << 9,
    // two fingers' pinch
    layz_events_pinch = 1u << 10,
    layz_events_pinch_stop = 1u << 11,
    // focusable (by a press on it, Tab, layz_focus): focus and blur
    layz_events_focus = 1u << 12,
    // keys, from the focused node up
    layz_events_key = 1u << 13,
    layz_events_key_stop = 1u << 14,
    // draggable by the mouse, and by a finger held first (a long press; a
    // finger's drag otherwise scrolls), a draggable nearer the press first:
    // text selection's (drag_stop stops it too)
    layz_events_drag_held = 1u << 15,
} layz_events_enum;
typedef layz_u32 layz_events;

typedef enum layz_button_enum
{
    layz_button_left = 1u << 0,
    layz_button_right = 1u << 1,
    layz_button_middle = 1u << 2,
} layz_button_enum;
typedef layz_u32 layz_button;

typedef enum layz_event_kind_enum
{
    layz_event_press = 0,
    layz_event_release = 1,
    layz_event_click = 2,
    layz_event_scroll = 3,
    layz_event_enter = 4,
    layz_event_leave = 5,
    layz_event_tap = 6,
    layz_event_long_press = 7,
    // a press that won't be a click or tap (it became a drag, a scroll or
    // a pinch): its release comes no more
    layz_event_cancel = 8,
    layz_event_drag = 9,
    layz_event_pinch = 10,
    layz_event_focus = 11,
    layz_event_blur = 12,
    layz_event_key = 13,
} layz_event_kind_enum;
typedef layz_u32 layz_event_kind;

// a drag's or pinch's
typedef enum layz_phase_enum
{
    layz_phase_begin = 0,
    layz_phase_move = 1,
    layz_phase_end = 2,
} layz_phase_enum;
typedef layz_u32 layz_phase;

// the finger of the mouse's events
#define LAYZ_MOUSE 0xffffffffu

// An event, to each node that handles it in turn (deepest first):
// - finger: the touch's (layz_touch.finger), LAYZ_MOUSE the mouse's
// - button: the mouse's (press, release, click, cancel)
// - position: the pointer's (a pinch: between its fingers)
// - origin: where its press was (drag, tap, long press)
// - delta: scroll: this node's part (a clipping one's what its scroll range
//   has room for, the rest bubbling on: scroll += delta scrolls it); drag:
//   the move since the last (begin: since the press); pinch: its center's
// - scale: a pinch's, from its begin (1 at it)
// - clicks: a click's or tap's count (2 a double click, 3 a triple)
// - key, action, codepoint: a key event's (its layz_key); mods: a key
//   event's, the pointer's the modifiers held (layz_input's)
// - target: the deepest node under the pointer (LAYZ_NULL: none); focus,
//   blur, key: the focused node
typedef struct layz_event
{
    layz_event_kind kind;
    layz_phase phase;
    layz_u32 finger;
    layz_button button;
    layz_point position;
    layz_point origin;
    layz_point delta;
    float scale;
    layz_u32 clicks;
    layz_u32 key;
    layz_u32 mods;
    layz_u32 action;
    layz_u32 codepoint;
    layz_node * target;
} layz_event;

typedef void layz_handle_event(layz_node * node, void * userdata, const layz_event * event);

// A kind of node. A measure function NULL: no content of its own (0 by 0),
// its size its sizing's, padding's and children's. handle_event: the events
// its events mask takes (NULL: they're taken, nothing told).
typedef struct layz_node_vtable
{
    layz_u32 kind;
    layz_measure_width * measure_width;
    layz_measure_height * measure_height;
    layz_handle_event * handle_event;
    // (NULL: its bottom is its baseline)
    layz_measure_baseline * measure_baseline;
} layz_node_vtable;

typedef enum layz_sizing_kind_enum
{
    // its content's (its children's or its measure's), padding included
    layz_sizing_fit = 0,
    // its parent's room left, shared with its siblings that grow
    layz_sizing_grow = 1,
    // value pixels
    layz_sizing_fixed = 2,
    // value (0 to 1) of its parent's content size
    layz_sizing_percent = 3,
} layz_sizing_kind_enum;
typedef layz_u32 layz_sizing_kind;

// along an axis: by kind, then kept in [min, max] (max 0: no limit)
typedef struct layz_sizing
{
    layz_sizing_kind kind;
    float value;
    float min, max;
} layz_sizing;

typedef struct layz_padding
{
    float left, top, right, bottom;
} layz_padding;

typedef enum layz_direction_enum
{
    // children left to right
    layz_direction_row = 0,
    // children top to bottom
    layz_direction_column = 1,
} layz_direction_enum;
typedef layz_u32 layz_direction;

// children's alignment along an axis: at its start, center or end; along
// its flow also with its room left spread out: between them, around each
// (half at the ends), or evenly (the ends too). Across the flow those are
// start.
typedef enum layz_align_enum
{
    layz_align_start = 0,
    layz_align_center = 1,
    layz_align_end = 2,
    layz_align_space_between = 3,
    layz_align_space_around = 4,
    layz_align_space_evenly = 5,
    // children that fit (fit sizing, no align_self) as big as there's room
    // for: across a flow (its line), or a grid's cells; else start
    layz_align_stretch = 6,
    // across a row: its children's first baselines lined up (in each line);
    // else start. A node's baseline: its measure's, else its first child's
    // (a row lined up by baseline: its first line's), else its bottom.
    layz_align_baseline = 7,
} layz_align_enum;
typedef layz_u32 layz_align;

// A grid's track (a column or a row): fixed (value pixels), percent (value
// 0 to 1 of the grid's content), fr (value: its weight in the room left,
// shared out as grow's is, never less than its content's narrowest) or
// auto (its content's size, shrunk toward its narrowest if there's too
// little room); kept in [min, max] (max 0: no limit)
typedef enum layz_track_kind_enum
{
    layz_track_fixed = 0,
    layz_track_percent = 1,
    layz_track_fr = 2,
    layz_track_auto = 3,
} layz_track_kind_enum;
typedef layz_u32 layz_track_kind;

typedef struct layz_track
{
    layz_track_kind kind;
    float value;
    float min, max;
} layz_track;

// a track's size as laid out, and layout's own (its content's)
typedef struct layz_track_size
{
    float size;
    float layz__min, layz__fit;
    // (an auto-fit repeat's empty track: 0 wide, no gaps; a row's children
    // lined up by baseline: their ascent and descent)
    layz_bool layz__collapsed;
    float layz__ascent, layz__descent;
} layz_track_size;

// A grid (a node's, the caller's): its children in cells of columns and
// rows (theirs, or auto-placed: those with both a column and a row first,
// then those with a row, then the rest in order, a row at a time, each in
// the first free cells after the last's), gap between columns and
// line_gap between rows (the node's), each child sized in its cells as in
// its parent's room (grow and stretch fill them), aligned in them by the
// node's align_x and align_y (a spread: start) and its own align_self
// (vertically). Rows past rows_n are auto_row's. sizes: room for its
// columns (at least 1) then its rows (layout fails without enough); after
// a layout, their sizes. Columns past columns_n (a child's, placed there
// or spanning more) are auto_column's. dense: each auto-placed child in the
// first free cells from the grid's start (else after the last's).
// align_columns, align_rows: its tracks in its content, as a flow's
// children (layz_align): stretch grows its auto tracks into the room left
// (with no fr to take it).
typedef struct layz_grid
{
    const layz_track * columns;
    layz_u32 columns_n;
    const layz_track * rows;
    layz_u32 rows_n;
    layz_track auto_row;
    layz_track auto_column;
    layz_bool dense;
    layz_align align_columns, align_rows;
    // columns[repeat_at, + repeat_n): repeated as many times as fit its
    // content once its width's known (by its tracks' definite sizes: a
    // fixed's, a percent's, else its min), at least once, at most
    // repeat_max (0: no limit); repeat_fit (auto-fit): the repeats' columns
    // nothing's placed in collapse (0 wide, no gaps)
    layz_u32 repeat_at, repeat_n, repeat_max;
    layz_bool repeat_fit;
    // rows[row_repeat_at, + row_repeat_n): the same, by its content's
    // height (once it's known: its rows' repeats found as it's sized, its
    // children placed again)
    layz_u32 row_repeat_at, row_repeat_n, row_repeat_max;
    layz_bool row_repeat_fit;
    layz_track_size * sizes;
    layz_u32 sizes_cap;
    // layout's: its columns and rows, and their repeats
    layz_u32 columns_used, rows_used;
    layz_u32 repeats, row_repeats;
} layz_grid;

// a node's own alignment across its parent's flow (auto: its parent's)
typedef enum layz_self_enum
{
    layz_self_auto = 0,
    layz_self_start = 1,
    layz_self_center = 2,
    layz_self_end = 3,
    // its baseline with its line's others' (across a row; else start)
    layz_self_baseline = 4,
} layz_self_enum;
typedef layz_u32 layz_self;

typedef enum layz_clip_enum
{
    layz_clip_none = 0,
    layz_clip_x = 1u << 0,
    layz_clip_y = 1u << 1,
} layz_clip_enum;
typedef layz_u32 layz_clip;

typedef enum layz_floating_enum
{
    // in its parent's flow
    layz_floating_none = 0,
    // out of the flow, placed against its parent
    layz_floating_parent = 1,
    // against the root
    layz_floating_root = 2,
    // against attach_to
    layz_floating_node = 3,
} layz_floating_enum;
typedef layz_u32 layz_floating;

// how a node lays out its children: a row or a column (flex), its grid's
// cells (grid: its grid set), or each by its anchored rect (anchor)
typedef enum layz_layout_mode_enum
{
    layz_layout_flex = 0,
    layz_layout_grid = 1,
    layz_layout_anchor = 2,
} layz_layout_mode_enum;
typedef layz_u32 layz_layout_mode;

// A child's rect in its parent's anchor mode (UGUI's RectTransform): its
// anchors (fractions of its parent's content box: 0 its left or top, 1 its
// right or bottom), its pivot (a fraction of its own size), and its edges'
// offsets from its anchors (pixels). An axis whose anchors differ is
// stretched
typedef struct layz_rect
{
    layz_point anchor_min, anchor_max, pivot;
    layz_point offset_min, offset_max;
} layz_rect;

// a point of a box: x of left, center, right (0-2) + 3 times y of top,
// center, bottom
typedef enum layz_anchor_enum
{
    layz_anchor_top_left = 0,
    layz_anchor_top = 1,
    layz_anchor_top_right = 2,
    layz_anchor_left = 3,
    layz_anchor_center = 4,
    layz_anchor_right = 5,
    layz_anchor_bottom_left = 6,
    layz_anchor_bottom = 7,
    layz_anchor_bottom_right = 8,
} layz_anchor_enum;
typedef layz_u32 layz_anchor;

// A node's optional parts: kept by its user (who points it at them, and
// keeps them while it's laid out), each read only when it's there (NULL:
// none). In its parent's grid: its cell (layz_cell); in its parent's anchor
// mode: its rect (layz_rect); its transform and perspective
// (layz_transform); out of the flow (layz_float); a scrollbar
// (layz_scrollbar).

// A child's place in a grid parent: its lines (from 1; negative from the
// end of the grid's explicit tracks: -1 its last line; 0 none): a start and
// end, or a start or end and a span (0: 1), or neither (auto-placed); and
// its own alignment horizontally in its cells
typedef struct layz_cell
{
    int column, column_end, row, row_end;
    layz_u32 column_span, row_span;
    layz_self justify_self;
} layz_cell;

// A node's transform (drawing and input, not layout): when transformed,
// matrix (4x4, column by column, as CSS's matrix3d) about its origin, when
// origin_set (a fraction of its size; else its center, or its rect's pivot
// in an anchor parent). Its children seen through a camera perspective
// pixels from its plane (0: none), at its perspective_origin when
// perspective_origin_set (a fraction of its size; else its center). Layout
// writes world: its place on the screen, a homography by rows from its
// layout space (layz_world)
typedef struct layz_transform
{
    float matrix[16];
    layz_point origin;
    float perspective;
    layz_point perspective_origin;
    layz_bool transformed, origin_set, perspective_origin_set;
    float world[9];
} layz_transform;

// A node out of the flow: its anchor at attach_to's (its parent, the root or
// a node, by kind) target anchor, moved by offset; painted by order (higher
// later, above; the same in the order they're placed, a floating node after
// its target's); clipped: kept inside the clips around its parent (else it
// escapes them, into the area)
typedef struct layz_float
{
    layz_floating kind;
    layz_node * attach_to;
    layz_anchor anchor, target_anchor;
    layz_point offset;
    int order;
    layz_bool clipped;
} layz_float;

// A scrollbar (its node needs an id): of of (which takes scroll events),
// along axis (row: x, column: y); its thumb no shorter than thumb_min
// (layz_scrollbar_thumb)
typedef struct layz_scrollbar
{
    layz_node * of;
    layz_direction axis;
    float thumb_min;
} layz_scrollbar;

// A node, kept in the user's own (UI) struct: its kind, its place in the
// tree (children an intrusive list), how it's laid out, its optional parts,
// and what layz_layout works out. Its enums are kept as bytes.
struct layz_node
{
    const layz_node_vtable * vtable;

    layz_node * parent;
    layz_node * next;
    layz_node * prev;
    layz_node * first_child;
    layz_node * last_child;

    // its optional parts (above; NULL: none), and a grid's tracks (set
    // when its mode's grid, else NULL)
    layz_cell * cell;
    layz_rect * rect;
    layz_transform * transform;
    layz_float * floating;
    layz_scrollbar * scrollbar;
    layz_grid * grid;

    // its size; with aspect (width / height, 0: none) its height its
    // width's over aspect (whatever height's kind; in its limits)
    layz_sizing width;
    layz_sizing height;
    float aspect;
    // inside it, around its children (or content)
    layz_padding padding;
    // between children
    float gap;
    // along its parent's flow: grow > 0 grows it (a fit sizing as a grow),
    // its share weighted: growing children grow to the same size per unit
    // of grow (a grow sizing's is 1, unless grow says); no_shrink keeps it
    // from shrinking below what its content asks for, either way
    float grow;
    // its children's lines line_gap apart (wrap, below)
    float line_gap;
    // along its parent's flow, the size it starts from before it grows or
    // shrinks (and wraps by): fixed or percent (fit: its sizing's)
    layz_sizing basis;
    // its children moved by scroll (a scroll view's offset: negative to see
    // further right or down; clip, below)
    layz_point scroll;

    // who it is from frame to frame (0: no one; every event but scroll needs
    // one), and the input events it takes (layz_events)
    layz_u32 id;
    layz_events events;

    // how it lays out its children (layz_layout_mode); its children's flow
    // (layz_direction); their alignment in it, along each axis, and its
    // lines' (layz_align); its own, across its parent's flow (layz_self)
    layz_u8 mode;
    layz_u8 direction;
    layz_u8 align_x;
    layz_u8 align_y;
    layz_u8 align_lines;
    layz_u8 align_self;
    // children cut off at its bounds (layz_clip) and moved by scroll. Along
    // a clipped axis its children keep the size they ask for (their content
    // scrolls), unless clip_fits: then they fit it as if it didn't clip, the
    // rest just cut off (CSS's overflow: hidden)
    layz_u8 clip;
    layz_bool clip_fits;
    layz_bool no_shrink;
    // its children in lines (wrap): a new one when the next child (at the
    // size it asks for) wouldn't fit along its flow, each line's room
    // shared out as a line of its own (grow, shrink, align); lines line_gap
    // apart, as tall (in a row) as their tallest, a grow across them as
    // tall as its line, the lines aligned across it by align_lines. A row's
    // lines are found as it's sized; a column's as it's placed: with a
    // height known before heights are (fixed, a percent of one known,
    // across a row of one known, the area's; or a max) its width fits
    // them, by its children's heights guessed (their fixed heights, else
    // measured at the widths they ask for)
    layz_bool wrap;
    // hits pass through it (CSS's pointer-events: none): layz_hit finds
    // what's under it, as if it weren't there (its children for themselves)
    layz_bool pass_through;

    // layout's: its box; its children's extent (for scroll limits); and
    // what's visible of it, inside the clips around it (empty: none)
    layz_bounds bounds;
    layz_point content_size;
    layz_bounds visible;

    // layout's own, between passes: the narrowest it can be and the size
    // its content asks for (x, y), its size, the clip its children are in,
    // flags (placed: a floating node's place found), its world (its own
    // transform's, or the nearest transformed node's above it; NULL: none),
    // and the paint order's layers (floating nodes in order, the root's
    // links their ends)
    struct
    {
        float min[2];
        float fit[2];
        float size[2];
        // its line in its parent's (wrap), and its own lines; its cell in
        // its parent's grid (column, row, spans); its first baseline, from
        // its top
        layz_u32 line, lines;
        float baseline;
        // its height if it's known before heights are (-1: not)
        float definite;
        layz_u32 cell[4];
        layz_bounds clip;
        layz_u32 flags;
        const float * world;
        layz_node * next_layer;
        layz_node * prev_layer;
    } layz__;
};

// A node of kind vtable, alone, with no size of its own: fit, in a row, at
// the start of its parent (any other fields set after)
LAYZ_EXPORT void layz_node_init(layz_node * node, const layz_node_vtable * vtable);

// node (out of any tree) as parent's last or first child, or next to sibling
// (in a tree): layz_error, nothing changed, when node is in a tree (has a
// parent) or would be in itself (parent or sibling inside it, or it)
LAYZ_EXPORT layz_result layz_append_child(layz_node * parent, layz_node * node);
LAYZ_EXPORT layz_result layz_prepend_child(layz_node * parent, layz_node * node);
LAYZ_EXPORT layz_result layz_insert_before(layz_node * sibling, layz_node * node);
LAYZ_EXPORT layz_result layz_insert_after(layz_node * sibling, layz_node * node);
// node (and its children) out of its parent
LAYZ_EXPORT void layz_remove(layz_node * node);

// Lays out root's tree in a width by height area at (0, 0) (root's grow and
// percent are of it): each node's bounds, content_size and visible.
// Floating nodes escape the clips around them (visible inside the area).
// userdata goes to the measure functions as it is.
// layz_error: a NULL root; an area, a sizing's value or limits, padding, a
// gap, a line_gap, an aspect, a grow or a grid's track negative or not a
// number; a grid without its sizes, or too few of them for its rows; a floating node attached to
// nothing (node with no attach_to); or floating nodes attached to each other
// in a cycle.
LAYZ_EXPORT layz_result layz_layout(layz_node * root, float width, float height, void * userdata);

// Paint order (after a layout of root): back to front, as layers. First the
// root's tree, parents before children, then each floating node's tree in
// order (floating nodes inside a tree are layers of their own). Painted in
// this order, later nodes are drawn above earlier ones.
//     layz_iter it;
//     layz_iter_init(&it, root);
//     for (layz_node * n; (n = layz_iter_next(&it)) != NULL;) draw(n);
typedef struct layz_iter
{
    layz_node * root;
    // the layer being walked (its floating node, or the root), and the next
    // node in it
    layz_node * layer;
    layz_node * node;
} layz_iter;

LAYZ_EXPORT void layz_iter_init(layz_iter * it, layz_node * root);
LAYZ_EXPORT layz_node * layz_iter_next(layz_iter * it);

// The frontmost node (last in paint order) whose visible area holds point:
// the deepest there, whatever handles it found by its parents. LAYZ_NULL:
// none (after a layout of root).
LAYZ_EXPORT layz_node * layz_hit(layz_node * root, layz_point point);

// A node's place on the screen after a layout (its transforms' and those
// above it): h, a homography by rows from its layout space ((x, y) at
// (h0 x + h1 y + h2, h3 x + h4 y + h5) over h6 x + h7 y + h8); layz_false
// when it's the identity (h set to it all the same)
LAYZ_EXPORT layz_bool layz_world(const layz_node * node, float h[9]);
// a point on the screen in node's layout space, and back (layz_false: it
// doesn't land on its plane, or behind its camera)
LAYZ_EXPORT layz_bool layz_to_local(const layz_node * node, layz_point screen, layz_point * local);
LAYZ_EXPORT layz_bool layz_to_screen(const layz_node * node, layz_point local, layz_point * screen);
// whether node's seen from behind (its plane's front turned away from the
// viewer, by its 3D transforms; a mirror isn't)
LAYZ_EXPORT layz_bool layz_backface(const layz_node * node);
// transforms changed since a layout of root in a width by height area
// (layout unchanged): each node's world and visible again (layz_layout
// does this itself)
LAYZ_EXPORT layz_result layz_place_transforms(layz_node * root, float width, float height);

// A scroll container's (clipping) scroll range from its last layout: scroll
// goes from the returned (0 or negative, its content past its size) to 0.
// layz_clamp_scroll keeps node->scroll in it (in effect at the next layout).
LAYZ_EXPORT layz_point layz_scroll_min(const layz_node * node);
LAYZ_EXPORT void layz_clamp_scroll(layz_node * node);

// Each node's bounds and visible (after a layout of root) with their edges
// on whole device pixels (scale: device pixels a unit, 1 when they're the
// same): nodes that meet still meet, with no gaps or overlaps between them.
LAYZ_EXPORT void layz_snap(layz_node * root, float scale);

// A scrollbar's thumb (after a layout): its bounds in the bar, from its
// container's view, content and scroll (the whole bar: nothing to scroll)
LAYZ_EXPORT layz_bounds layz_scrollbar_thumb(const layz_node * bar);

// a finger, down (or lifted: down false, or left out)
typedef struct layz_touch
{
    layz_u32 finger;
    layz_point position;
    layz_bool down;
} layz_touch;

// A key: the app's code for it (LAYZ_KEY_TAB: Tab, which moves focus),
// modifiers (LAYZ_MOD_SHIFT: Shift+Tab moves back; the rest the app's),
// press, repeat or release, and the text it types (0: none)
#define LAYZ_KEY_TAB 9u
#define LAYZ_MOD_SHIFT 1u

typedef enum layz_key_action_enum
{
    layz_key_press = 0,
    layz_key_repeat = 1,
    layz_key_release = 2,
} layz_key_action_enum;
typedef layz_u32 layz_key_action;

typedef struct layz_key
{
    layz_u32 key;
    layz_u32 mods;
    layz_key_action action;
    layz_u32 codepoint;
} layz_key;

// A frame's input: the mouse (where, its buttons down, its wheel's delta
// since the last frame), the fingers down and the keys since the last frame
typedef struct layz_input
{
    layz_point mouse;
    layz_button buttons;
    layz_point wheel;
    const layz_touch * touches;
    layz_u32 touches_n;
    const layz_key * keys;
    layz_u32 keys_n;
    // the modifiers held now (LAYZ_MOD_*, as keys'): the pointer's events
    // carry them (a Shift+click)
    layz_u32 mods;
} layz_input;

// Input's settings (layz_options_init's defaults for those left 0)
typedef struct layz_options
{
    // how far a press moves to be a drag, not a click or tap (8)
    float slop;
    // how long a finger's press held still is a long press (0.5 s)
    float long_press;
    // momentum: the part of its speed lost a second (4), and the speed it
    // stops below (20 a second)
    float friction;
    float min_speed;
    // clicks (or taps) on the same node this soon and close a double (0.4 s)
    float double_click;
    // the wheel's steps as momentum (false: trackpads have their own)
    layz_bool wheel_momentum;
    // capacities: the most nodes a press or hover reaches up through (16;
    // the rest go untold), and the most fingers followed at once (10)
    layz_u32 max_chain;
    layz_u32 max_touches;
    // true once layz_options_init has filled it in
    layz_bool is_initialized;
} layz_options;

// Input state from frame to frame (one a window): opaque, in the caller's
// memory.
typedef struct layz_api layz_api;

LAYZ_EXPORT void layz_options_init(layz_options * options);

// An api in buffer (buffer_len bytes, aligned as malloc's): required_size is
// what it takes, and layz_alloc when buffer_len is less (0 and LAYZ_NULL:
// the size alone). options: LAYZ_NULL for the defaults.
LAYZ_EXPORT layz_result layz_api_init(layz_api ** api, const layz_options * options, layz_size buffer_len, void * buffer, layz_size * required_size);
LAYZ_EXPORT const layz_options * layz_api_options(const layz_api * api);
// its settings changed (its capacities, max_chain and max_touches, kept)
LAYZ_EXPORT void layz_api_set_options(layz_api * api, const layz_options * options);

// A frame's input (after a layout of root; dt: seconds since the last):
// handle_event called, with userdata, for
// - the mouse: leave and enter, each button's press (on the nodes under
//   it), release (on those it pressed) and click (those still under it);
//   the left button's drag (on a draggable node; a cancel for its click), or
//   on a scrollbar its thumb's drag or a page
// - the wheel: scroll (as momentum with wheel_momentum)
// - each finger: press, release, tap and long press, cancel; its drag (on a
//   draggable node) or scroll (content following it, momentum after)
// - two fingers: a pinch (on a pinch node), or else scroll
// - momentum: scroll, slowing
// Every event but scroll reaches nodes with ids only.
LAYZ_EXPORT layz_result layz_update(layz_api * api, layz_node * root, const layz_input * input, float dt, void * userdata);

// The focused node's id (0: none). layz_focus moves focus to id (0: none):
// blur to the node that had it, focus to the one that has it. Keys go to the
// focused node and up from it; a Tab none stopped moves focus to the next
// focusable node in the tree (Shift: the one before), scrolled into view.
// A press focuses the focusable node under it (none: focus goes).
LAYZ_EXPORT layz_u32 layz_focused(const layz_api * api);
LAYZ_EXPORT void layz_focus(layz_api * api, layz_node * root, layz_u32 id, void * userdata);

// node's clipping ancestors scrolled (scroll events: report only, innermost
// first, each in its range) to show it, as much of it as fits
LAYZ_EXPORT void layz_scroll_into_view(layz_node * node, void * userdata);

#endif // LAYZ_H

#ifdef LAYZ_IMPLEMENTATION
#ifndef LAYZ_IMPLEMENTED
#define LAYZ_IMPLEMENTED

// The layout, as clay's: widths (what content asks for bottom up, then each
// node's from its parent's, top down), then heights (text measured at its
// width), then places (in flow, then floating nodes against their targets),
// then what's visible. No memory: walks follow the tree's links, and
// between passes each node keeps its own (layz__).

#define LAYZ__PLACED 1u
#define LAYZ__PLACING 2u
// (its world isn't the identity: it or a node above it transformed)
#define LAYZ__WORLD 4u
// (its plane's front away from the viewer)
#define LAYZ__BACK 8u
#define LAYZ__CELLED 4u
#define LAYZ__HUGE 3.0e38f

LAYZ_INLINE float layz__min(const float a, const float b) { return a < b ? a : b; }
LAYZ_INLINE int layz__max_i(const int a, const int b) { return a > b ? a : b; }
LAYZ_INLINE float layz__max(const float a, const float b) { return a > b ? a : b; }

LAYZ_INLINE const layz_sizing * layz__sizing(const layz_node * const n, const int axis)
{
    return axis == 0 ? &n->width : &n->height;
}

LAYZ_INLINE float layz__pad_start(const layz_node * const n, const int axis)
{
    return axis == 0 ? n->padding.left : n->padding.top;
}

LAYZ_INLINE float layz__pad(const layz_node * const n, const int axis)
{
    return axis == 0 ? n->padding.left + n->padding.right : n->padding.top + n->padding.bottom;
}

LAYZ_INLINE float layz__at(const layz_point p, const int axis) { return axis == 0 ? p.x : p.y; }
LAYZ_INLINE layz_point layz__point(const float x, const float y)
{
    layz_point p;
    p.x = x;
    p.y = y;
    return p;
}
LAYZ_INLINE layz_point layz__sub(const layz_point a, const layz_point b) { return layz__point(a.x - b.x, a.y - b.y); }

LAYZ_INLINE float layz__clamp(const layz_sizing * const s, const float v)
{
    float r = layz__max(v, s->min);
    if (s->max > 0.0f) r = layz__min(r, layz__max(s->max, s->min));
    return r;
}

LAYZ_INLINE layz_bool layz__in_flow(const layz_node * const n) { return n->floating == LAYZ_NULL || n->floating->kind == layz_floating_none; }
// (its floating kind: none without one)
LAYZ_INLINE layz_floating layz__floating(const layz_node * const n) { return n->floating != LAYZ_NULL ? n->floating->kind : (layz_floating)layz_floating_none; }
// (its cell's (none: auto-placed, spans of 1, its own alignment auto))
static const layz_cell layz__no_cell = { 0, 0, 0, 0, 0, 0, 0 };
LAYZ_INLINE const layz_cell * layz__cell(const layz_node * const n) { return n->cell != LAYZ_NULL ? n->cell : &layz__no_cell; }
// (its transform's: transformed, and its perspective (0: none))
LAYZ_INLINE layz_bool layz__transformed(const layz_node * const n) { return n->transform != LAYZ_NULL && n->transform->transformed; }
LAYZ_INLINE float layz__perspective(const layz_node * const n) { return n->transform != LAYZ_NULL ? n->transform->perspective : 0.0f; }

// where a box of size starts along an axis: its pivot (a fraction of it) at
// a fraction (anchor) of a reference (from ref_min, ref_size long), moved
// by offset. Anchored children's and floating nodes' place
LAYZ_INLINE float layz__place_at(const float ref_min, const float ref_size, const float anchor, const float offset, const float size,
    const float pivot)
{
    return ref_min + ref_size * anchor + offset - size * pivot;
}

// whether n is anchored by its parent (in flow, its parent's mode anchor)
LAYZ_INLINE layz_bool layz__anchored(const layz_node * const n)
{
    return n->parent != LAYZ_NULL && n->parent->mode == layz_layout_anchor && layz__in_flow(n);
}

// whether an anchored node is stretched along axis (its anchors apart)
LAYZ_INLINE layz_bool layz__stretched(const layz_node * const n, const int axis)
{
    return n->rect != LAYZ_NULL && layz__at(n->rect->anchor_min, axis) != layz__at(n->rect->anchor_max, axis);
}

// a stretched node's size along axis in its parent's content (room): the
// room between its anchors, and its offsets', in its sizing's limits
LAYZ_INLINE float layz__stretch_size(const layz_node * const n, const int axis, const float room)
{
    const layz_rect * const r = n->rect;
    const layz_sizing * const s = axis == 0 ? &n->width : &n->height;
    const float v = room * (layz__at(r->anchor_max, axis) - layz__at(r->anchor_min, axis)) + layz__at(r->offset_max, axis) -
        layz__at(r->offset_min, axis);
    return layz__clamp(s, v > 0.0f ? v : 0.0f);
}

// its sizing's kind along axis: a height by aspect is fixed (by its width);
// a fit with grow grows along its parent's flow
LAYZ_INLINE layz_sizing_kind layz__kind(const layz_node * const n, const int axis)
{
    if (axis == 1 && n->aspect > 0.0f) return (layz_sizing_kind)layz_sizing_fixed;
    const layz_sizing_kind k = layz__sizing(n, axis)->kind;
    const layz_node * const p = n->parent;
    if (k != layz_sizing_fit || p == LAYZ_NULL || !layz__in_flow(n) || p->mode == layz_layout_anchor) return k;
    // (grow along its parent's flow; stretched across it, or in its grid's
    // cells; an anchor parent's children their own)
    if (n->grow > 0.0f && p->grid == LAYZ_NULL && (int)p->direction == axis) return (layz_sizing_kind)layz_sizing_grow;
    const layz_self self = p->grid != LAYZ_NULL && axis == 0 ? layz__cell(n)->justify_self : n->align_self;
    if ((axis == 0 ? p->align_x : p->align_y) == layz_align_stretch && (p->grid != LAYZ_NULL || (int)p->direction != axis) &&
        self == layz_self_auto) return (layz_sizing_kind)layz_sizing_grow;
    return k;
}

// a growing node's weight
LAYZ_INLINE float layz__weight(const layz_node * const n) { return n->grow > 0.0f ? n->grow : 1.0f; }

// an align's share of the room left (the spreads: start)
LAYZ_INLINE float layz__align_share(const layz_align a) { return a <= layz_align_end ? 0.5f * (float)a : 0.0f; }
LAYZ_INLINE float layz__self_share(const layz_self a) { return a >= layz_self_start && a <= layz_self_end ? 0.5f * (float)(a - 1u) : 0.0f; }

// whether c lines up its baseline in n (a row aligned by baseline)
LAYZ_INLINE layz_bool layz__on_baseline(const layz_node * const n, const layz_node * const c)
{
    return n->mode == layz_layout_flex && n->direction == layz_direction_row &&
        (c->align_self == layz_self_baseline || (c->align_self == layz_self_auto && n->align_y == layz_align_baseline));
}

// whether c (in one row of n's grid) lines up its baseline in it
LAYZ_INLINE layz_bool layz__grid_on_baseline(const layz_node * const n, const layz_node * const c)
{
    return n->grid != LAYZ_NULL && c->layz__.cell[3] == 1u &&
        (c->align_self == layz_self_baseline || (c->align_self == layz_self_auto && n->align_y == layz_align_baseline));
}

// a line of n's children across a row, from first (to end: its next
// line's first): its tallest (ascent and descent of those lined up by
// baseline, the rest's sizes), and its ascent. size: their sizes (else
// what they ask for)
static void layz__line_across(const layz_node * const n, const layz_node * const first, const layz_bool size, float * const tall,
    float * const ascent, const layz_node ** const end)
{
    float asc = 0.0f, desc = 0.0f, rest = 0.0f;
    const layz_node * c = first;
    for (; c != LAYZ_NULL && (!layz__in_flow(c) || !n->wrap || c->layz__.line == first->layz__.line); c = c->next)
    {
        if (!layz__in_flow(c)) continue;
        const float h = size ? c->layz__.size[1] : c->layz__.fit[1];
        if (layz__on_baseline(n, c))
        {
            asc = layz__max(asc, c->layz__.baseline);
            desc = layz__max(desc, h - c->layz__.baseline);
        }
        else rest = layz__max(rest, h);
    }
    *tall = layz__max(asc + desc, rest);
    *ascent = asc;
    if (end != LAYZ_NULL) *end = c;
}

LAYZ_INLINE layz_bool layz__clips(const layz_node * const n, const int axis)
{
    return (n->clip & (axis == 0 ? layz_clip_x : layz_clip_y)) != 0u;
}

LAYZ_INLINE layz_bool layz__measured(const layz_node * const n)
{
    return n->vtable != LAYZ_NULL && (n->vtable->measure_width != LAYZ_NULL || n->vtable->measure_height != LAYZ_NULL);
}

// the next node of root's tree, parents before children (skip: past node's
// children); LAYZ_NULL past the last
static layz_node * layz__next_pre(layz_node * node, const layz_node * const root, const layz_bool skip)
{
    if (!skip && node->first_child != LAYZ_NULL) return node->first_child;
    while (node != root)
    {
        if (node->next != LAYZ_NULL) return node->next;
        node = node->parent;
    }
    return LAYZ_NULL;
}

static layz_node * layz__deepest_first(layz_node * node)
{
    while (node->first_child != LAYZ_NULL) node = node->first_child;
    return node;
}

// children before parents
static layz_node * layz__next_post(layz_node * const node, const layz_node * const root)
{
    if (node == root) return LAYZ_NULL;
    if (node->next != LAYZ_NULL) return layz__deepest_first(node->next);
    return node->parent;
}

/* ---- grids ---- */

// its columns (at least 1), and a track of axis's (0 columns, 1 rows)
// a grid's repeat along axis (0 columns, 1 rows): its tracks, how many,
// the repeated ones (at, n), and how many times
typedef struct layz__repeat
{
    const layz_track * tracks;
    layz_u32 n, at, count, times, max;
    layz_bool fit;
} layz__repeat;

LAYZ_INLINE layz__repeat layz__grid_repeat(const layz_grid * const g, const int axis)
{
    layz__repeat r;
    if (axis == 0)
    {
        r.tracks = g->columns, r.n = g->columns_n, r.at = g->repeat_at, r.count = g->repeat_n;
        r.times = g->repeats, r.max = g->repeat_max, r.fit = g->repeat_fit;
    }
    else
    {
        r.tracks = g->rows, r.n = g->rows_n, r.at = g->row_repeat_at, r.count = g->row_repeat_n;
        r.times = g->row_repeats, r.max = g->row_repeat_max, r.fit = g->row_repeat_fit;
    }
    if (r.times < 1u) r.times = 1u;
    return r;
}

// its explicit tracks along axis (its repeats' too)
LAYZ_INLINE layz_u32 layz__grid_explicit_on(const layz_grid * const g, const int axis)
{
    const layz__repeat r = layz__grid_repeat(g, axis);
    return r.n + (r.count > 0u ? r.count * (r.times - 1u) : 0u);
}
LAYZ_INLINE layz_u32 layz__grid_explicit(const layz_grid * const g) { return layz__grid_explicit_on(g, 0); }
LAYZ_INLINE layz_u32 layz__grid_columns(const layz_grid * const g) { return layz__grid_explicit(g) > 0u ? layz__grid_explicit(g) : 1u; }

// a track's index in its axis's tracks (its repeats' mapped back)
LAYZ_INLINE layz_u32 layz__grid_index(const layz_grid * const g, const int axis, const layz_u32 t)
{
    const layz__repeat r = layz__grid_repeat(g, axis);
    if (r.count == 0u || t < r.at) return t;
    if (t < r.at + r.count * r.times) return r.at + (t - r.at) % r.count;
    return t - r.count * (r.times - 1u);
}

static layz_track layz__grid_track(const layz_grid * const g, const int axis, const layz_u32 t)
{
    if (t < layz__grid_explicit_on(g, axis)) return (axis == 0 ? g->columns : g->rows)[layz__grid_index(g, axis, t)];
    if (axis == 1) return g->auto_row;
    if (layz__grid_explicit(g) > 0u || t > 0u) return g->auto_column;
    layz_track a;
    LAYZ_MEMSET(&a, 0, sizeof(a));
    a.kind = layz_track_auto;
    return a;
}

// a child's place along an axis of a grid of tracks explicit tracks: its
// first track (-1: auto-placed) and how many it spans
static void layz__grid_lines(const int start, const int end, const layz_u32 span_asked, const layz_u32 tracks, int * const first, layz_u32 * const span)
{
    #define LAYZ__LINE(l) ((l) > 0 ? (l) : (l) < 0 ? layz__max_i((int)tracks + 2 + (l), 1) : 0)
    const int s = LAYZ__LINE(start), e = LAYZ__LINE(end);
    #undef LAYZ__LINE
    *span = span_asked > 1u ? span_asked : 1u;
    if (s > 0 && e > 0)
    {
        const int a = s < e ? s : e, b = s < e ? e : s;
        *first = a - 1;
        *span = b > a ? (layz_u32)(b - a) : 1u;
    }
    else if (s > 0) *first = s - 1;
    else if (e > 0) *first = layz__max_i(e - 1 - (int)*span, 0);
    else *first = -1;
}

// whether cells (col, row, spans) are free of the children placed so far
static layz_bool layz__grid_free(const layz_node * const n, const layz_u32 col, const layz_u32 row, const layz_u32 cs, const layz_u32 rs)
{
    for (const layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
    {
        if (!layz__in_flow(c) || (c->layz__.flags & LAYZ__CELLED) == 0u) continue;
        const layz_u32 * const k = c->layz__.cell;
        if (col < k[0] + k[2] && k[0] < col + cs && row < k[1] + k[3] && k[1] < row + rs) return layz_false;
    }
    return layz_true;
}

static void layz__grid_set(layz_node * const c, const layz_u32 col, const layz_u32 row, const layz_u32 cs, const layz_u32 rs, layz_u32 * const rows)
{
    c->layz__.cell[0] = col, c->layz__.cell[1] = row, c->layz__.cell[2] = cs, c->layz__.cell[3] = rs;
    c->layz__.flags |= LAYZ__CELLED;
    if (row + rs > *rows) *rows = row + rs;
}

// n's children into its grid's cells (before it's sized): layz_error if
// its sizes can't hold its tracks
static layz_result layz__grid_place(layz_node * const n)
{
    layz_grid * const g = n->grid;
    const layz_u32 explicit_cols = layz__grid_columns(g);
    // (its columns: explicit, and to the last a child is placed in or spans)
    layz_u32 cols = explicit_cols;
    for (layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
    {
        if (!layz__in_flow(c)) continue;
        int first;
        layz_u32 span;
        layz__grid_lines(layz__cell(c)->column, layz__cell(c)->column_end, layz__cell(c)->column_span, layz__grid_explicit(g), &first, &span);
        const layz_u32 end = (first >= 0 ? (layz_u32)first : 0u) + span;
        if (end > cols) cols = end;
    }
    // (no row past what sizes can hold: auto-placing stops there)
    const layz_u32 cap = g->sizes_cap > cols ? g->sizes_cap - cols : 0u;
    layz_u32 rows = layz__grid_explicit_on(g, 1);
    #define LAYZ__PLACE(c) int col, row; layz_u32 cs, rs; \
        layz__grid_lines(layz__cell(c)->column, layz__cell(c)->column_end, layz__cell(c)->column_span, layz__grid_explicit(g), &col, &cs); \
        layz__grid_lines(layz__cell(c)->row, layz__cell(c)->row_end, layz__cell(c)->row_span, layz__grid_explicit_on(g, 1), &row, &rs)
    // a column and a row: where they say
    for (layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
    {
        if (!layz__in_flow(c)) continue;
        LAYZ__PLACE(c);
        if (col < 0 || row < 0) continue;
        if ((layz_u32)row + rs > cap) return layz_error;
        layz__grid_set(c, (layz_u32)col, (layz_u32)row, cs, rs, &rows);
    }
    // a row: its first free columns (else its first)
    for (layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
    {
        if (!layz__in_flow(c) || (c->layz__.flags & LAYZ__CELLED) != 0u) continue;
        LAYZ__PLACE(c);
        if (row < 0) continue;
        (void)col;
        if ((layz_u32)row + rs > cap) return layz_error;
        layz_u32 at = 0;
        while (at + cs < cols && !layz__grid_free(n, at, (layz_u32)row, cs, rs)) at++;
        if (!layz__grid_free(n, at, (layz_u32)row, cs, rs)) at = 0;
        layz__grid_set(c, at, (layz_u32)row, cs, rs, &rows);
    }
    // the rest in order: the first free cells after the last's (dense: from
    // the start; a column: in it, its first free row from there)
    layz_u32 at_col = 0, at_row = 0;
    for (layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
    {
        if (!layz__in_flow(c) || (c->layz__.flags & LAYZ__CELLED) != 0u) continue;
        LAYZ__PLACE(c);
        (void)row;
        if (g->dense) at_col = at_row = 0;
        if (col >= 0)
        {
            if ((layz_u32)col < at_col) at_row++;
            while (at_row + rs <= cap && !layz__grid_free(n, (layz_u32)col, at_row, cs, rs)) at_row++;
            if (at_row + rs > cap) return layz_error;
            layz__grid_set(c, (layz_u32)col, at_row, cs, rs, &rows);
            at_col = (layz_u32)col + cs;
            continue;
        }
        for (;;)
        {
            if (at_col + cs > cols) at_col = 0, at_row++;
            if (at_row + rs > cap) return layz_error;
            if (layz__grid_free(n, at_col, at_row, cs, rs)) break;
            at_col++;
        }
        layz__grid_set(c, at_col, at_row, cs, rs, &rows);
        at_col += cs;
    }
    #undef LAYZ__PLACE
    if (cols + rows > g->sizes_cap) return layz_error;
    g->columns_used = cols;
    g->rows_used = rows;
    // (auto-fit: the repeats' tracks nothing's in collapse)
    for (layz_u32 i = 0; i < cols + rows; i++)
    {
        const int axis = i < cols ? 0 : 1;
        const layz_u32 t = axis == 0 ? i : i - cols;
        const layz__repeat r = layz__grid_repeat(g, axis);
        layz_bool empty = r.fit && t >= r.at && t < r.at + r.count * r.times;
        for (const layz_node * c = n->first_child; c != LAYZ_NULL && empty; c = c->next)
        {
            if (layz__in_flow(c) && c->layz__.cell[axis] <= t && t < c->layz__.cell[axis] + c->layz__.cell[2 + axis]) empty = layz_false;
        }
        g->sizes[i].layz__collapsed = empty;
    }
    return layz_ok;
}

// how many gaps between a grid's tracks (count of them from s): its
// tracks that aren't collapsed, less one
LAYZ_INLINE float layz__grid_gaps(const layz_track_size * const s, const layz_u32 count)
{
    layz_u32 open = 0;
    for (layz_u32 t = 0; t < count; t++) open += !s[t].layz__collapsed;
    return open > 1u ? (float)(open - 1u) : 0.0f;
}

// a grid's repeats along axis: as many as fit its content (room) by its
// tracks' definite sizes
static layz_u32 layz__grid_repeats(const layz_node * const n, const int axis, const float room)
{
    const layz__repeat r = layz__grid_repeat(n->grid, axis);
    const float gap = axis == 0 ? n->gap : n->line_gap;
    float pattern = 0.0f, rest = 0.0f;
    for (layz_u32 t = 0; t < r.n; t++)
    {
        const layz_track k = r.tracks[t];
        const float d = k.kind == layz_track_fixed ? layz__max(k.value, k.min) : k.kind == layz_track_percent ? k.value * room : k.min;
        if (t >= r.at && t < r.at + r.count) pattern += d;
        else rest += d;
    }
    const float each = pattern + gap * (float)r.count;
    if (!(each > 0.0f)) return 1u;
    const float other = (float)(r.n - r.count);
    const float k = (room - rest - gap * (other - 1.0f)) / each;
    layz_u32 reps = k >= 1.0f ? (layz_u32)k : 1u;
    if (r.max > 0u && reps > r.max) reps = r.max;
    return reps;
}

// a grid placed again, with axis's repeats (else as it was)
static void layz__grid_replace(layz_node * const n, const int axis, const layz_u32 repeats)
{
    layz_grid * const g = n->grid;
    layz_u32 * const times = axis == 0 ? &g->repeats : &g->row_repeats;
    const layz_u32 was = *times;
    for (int attempt = 0; attempt < 2; attempt++)
    {
        *times = attempt == 0 ? repeats : was;
        for (layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next) c->layz__.flags &= ~LAYZ__CELLED;
        if (layz__grid_place(n) == layz_ok) return;
    }
}

// what a grid's tracks along axis ask for (their content's narrowest and
// natural sizes, into its sizes): a fixed its value; an auto or fr its
// children's (in that track alone; a child over more spreads what doesn't
// fit over their auto and fr tracks); a percent 0
static void layz__grid_content(layz_node * const n, const int axis)
{
    layz_grid * const g = n->grid;
    const layz_u32 count = axis == 0 ? g->columns_used : g->rows_used;
    layz_track_size * const s = g->sizes + (axis == 0 ? 0u : g->columns_used);
    const float gap = axis == 0 ? n->gap : n->line_gap;
    for (layz_u32 t = 0; t < count; t++)
    {
        const layz_track k = layz__grid_track(g, axis, t);
        s[t].layz__min = s[t].layz__fit = k.kind == layz_track_fixed ? k.value : 0.0f;
        s[t].layz__ascent = s[t].layz__descent = 0.0f;
    }
    // (rows: their children lined up by baseline, as tall as their ascent
    // and descent)
    if (axis == 1)
    {
        for (const layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
        {
            if (!layz__in_flow(c) || !layz__grid_on_baseline(n, c)) continue;
            layz_track_size * const r = &s[c->layz__.cell[1]];
            r->layz__ascent = layz__max(r->layz__ascent, c->layz__.baseline);
            r->layz__descent = layz__max(r->layz__descent, c->layz__.fit[1] - c->layz__.baseline);
        }
        for (layz_u32 t = 0; t < count; t++)
        {
            const layz_track_kind kind = layz__grid_track(g, axis, t).kind;
            if (kind == layz_track_auto || kind == layz_track_fr) s[t].layz__fit = layz__max(s[t].layz__fit, s[t].layz__ascent + s[t].layz__descent);
        }
    }
    for (int spanning = 0; spanning < 2; spanning++)
    {
        for (const layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
        {
            if (!layz__in_flow(c)) continue;
            const layz_u32 first = c->layz__.cell[axis], span = c->layz__.cell[2 + axis];
            if ((span > 1u) != (spanning != 0)) continue;
            // (its tracks' so far, and how many grow with content)
            float fit = gap * (float)(span - 1u), min = fit;
            layz_u32 content = 0;
            for (layz_u32 t = first; t < first + span; t++)
            {
                const layz_track_kind kind = layz__grid_track(g, axis, t).kind;
                fit += s[t].layz__fit, min += s[t].layz__min;
                if (kind == layz_track_auto || kind == layz_track_fr) content++;
            }
            if (content == 0u) continue;
            const float more_fit = layz__max(c->layz__.fit[axis] - fit, 0.0f) / (float)content;
            const float more_min = layz__max(c->layz__.min[axis] - min, 0.0f) / (float)content;
            for (layz_u32 t = first; t < first + span; t++)
            {
                const layz_track_kind kind = layz__grid_track(g, axis, t).kind;
                if (kind != layz_track_auto && kind != layz_track_fr) continue;
                s[t].layz__fit += more_fit;
                s[t].layz__min += more_min;
            }
        }
    }
    for (layz_u32 t = 0; t < count; t++)
    {
        const layz_track k = layz__grid_track(g, axis, t);
        if (s[t].layz__collapsed) { s[t].layz__min = s[t].layz__fit = 0.0f; continue; }
        if (k.kind == layz_track_percent) continue;
        s[t].layz__min = layz__max(s[t].layz__min, k.min);
        s[t].layz__fit = layz__max(s[t].layz__fit, s[t].layz__min);
        if (k.max > 0.0f) s[t].layz__fit = layz__min(s[t].layz__fit, layz__max(k.max, s[t].layz__min));
    }
}

// a grid's tracks' sizes along axis in its content (room): fixed, percent
// and auto first (auto at its content's), then fr sharing what's left by
// weight (none below its content's narrowest); too little: fr at their
// narrowest, auto shrunk toward theirs
static void layz__grid_size_tracks(layz_node * const n, const int axis, const float room)
{
    layz_grid * const g = n->grid;
    const layz_u32 count = axis == 0 ? g->columns_used : g->rows_used;
    layz_track_size * const s = g->sizes + (axis == 0 ? 0u : g->columns_used);
    const float gap = axis == 0 ? n->gap : n->line_gap;
    layz__grid_content(n, axis);
    float used = gap * layz__grid_gaps(s, count);
    for (layz_u32 t = 0; t < count; t++)
    {
        const layz_track k = layz__grid_track(g, axis, t);
        if (s[t].layz__collapsed) { s[t].size = 0.0f; continue; }
        switch (k.kind)
        {
            case layz_track_fixed: s[t].size = layz__max(k.value, k.min); break;
            case layz_track_percent:
                s[t].size = layz__max(k.value * room, k.min);
                if (k.max > 0.0f) s[t].size = layz__min(s[t].size, k.max);
                break;
            case layz_track_fr: s[t].size = 0.0f; break;
            default: s[t].size = s[t].layz__fit; break;
        }
        used += s[t].size;
    }
    float left = room - used;
    // (fr: as grow's, each at least its narrowest; a step freezes those
    // under theirs)
    for (layz_u32 t = 0; t < count; t++)
    {
        if (layz__grid_track(g, axis, t).kind == layz_track_fr && !s[t].layz__collapsed) s[t].size = -1.0f;
    }
    for (layz_u32 steps = 0; steps <= count; steps++)
    {
        float w = 0.0f, rest = left;
        for (layz_u32 t = 0; t < count; t++)
        {
            const layz_track k = layz__grid_track(g, axis, t);
            if (k.kind != layz_track_fr || s[t].layz__collapsed) continue;
            if (s[t].size < 0.0f) w += k.value;
            else rest -= s[t].size;
        }
        if (!(w > 0.0f)) break;
        const float unit = layz__max(rest, 0.0f) / w;
        layz_bool froze = layz_false;
        for (layz_u32 t = 0; t < count; t++)
        {
            const layz_track k = layz__grid_track(g, axis, t);
            if (k.kind != layz_track_fr || s[t].size >= 0.0f) continue;
            if (k.value * unit < s[t].layz__min) s[t].size = s[t].layz__min, froze = layz_true;
        }
        if (froze) continue;
        for (layz_u32 t = 0; t < count; t++)
        {
            const layz_track k = layz__grid_track(g, axis, t);
            if (k.kind == layz_track_fr && s[t].size < 0.0f) s[t].size = k.value * unit;
        }
        break;
    }
    for (layz_u32 t = 0; t < count; t++)
    {
        const layz_track k = layz__grid_track(g, axis, t);
        if (k.kind != layz_track_fr || s[t].layz__collapsed) continue;
        if (s[t].size < 0.0f) s[t].size = s[t].layz__min;
        if (k.max > 0.0f) s[t].size = layz__min(s[t].size, layz__max(k.max, s[t].layz__min));
        left -= s[t].size;
    }
    // room left, no fr: auto tracks grown into it (stretch)
    const layz_align along = axis == 0 ? g->align_columns : g->align_rows;
    if (left > 1e-4f && along == layz_align_stretch)
    {
        layz_u32 autos = 0;
        layz_bool fr = layz_false;
        for (layz_u32 t = 0; t < count; t++)
        {
            const layz_track_kind kind = layz__grid_track(g, axis, t).kind;
            if (s[t].layz__collapsed) continue;
            autos += kind == layz_track_auto;
            fr = fr || kind == layz_track_fr;
        }
        for (layz_u32 t = 0; t < count && autos > 0u && !fr; t++)
        {
            const layz_track k = layz__grid_track(g, axis, t);
            if (k.kind != layz_track_auto || s[t].layz__collapsed) continue;
            s[t].size += left / (float)autos;
            if (k.max > 0.0f) s[t].size = layz__min(s[t].size, layz__max(k.max, s[t].layz__min));
        }
    }
    // too little: auto toward its narrowest, by how far it can go
    if (left < -1e-4f)
    {
        float slack = 0.0f;
        for (layz_u32 t = 0; t < count; t++)
        {
            if (layz__grid_track(g, axis, t).kind == layz_track_auto && !s[t].layz__collapsed) slack += s[t].size - s[t].layz__min;
        }
        if (slack > 0.0f)
        {
            const float f = layz__min(-left / slack, 1.0f);
            for (layz_u32 t = 0; t < count; t++)
            {
                if (layz__grid_track(g, axis, t).kind == layz_track_auto && !s[t].layz__collapsed) s[t].size -= (s[t].size - s[t].layz__min) * f;
            }
        }
    }
}

// a child's cells' extent along axis (its tracks and the gaps between)
static void layz__spread(layz_align a, float free, layz_u32 count, float * before, float * between);

// a child's cells' extent along axis (its tracks and the gaps between),
// and where they start (at: the tracks aligned in the grid's content)
static float layz__grid_span(const layz_node * const n, const layz_node * const c, const int axis, float * const at)
{
    const layz_grid * const g = n->grid;
    const layz_u32 count = axis == 0 ? g->columns_used : g->rows_used;
    const layz_track_size * const s = g->sizes + (axis == 0 ? 0u : g->columns_used);
    float gap = axis == 0 ? n->gap : n->line_gap;
    const layz_u32 first = c->layz__.cell[axis], span = c->layz__.cell[2 + axis];
    float before = 0.0f;
    if (at != LAYZ_NULL)
    {
        float extent = gap * layz__grid_gaps(s, count), between;
        for (layz_u32 t = 0; t < count; t++) extent += s[t].size;
        const float room = n->layz__.size[axis] - layz__pad(n, axis);
        layz__spread(axis == 0 ? g->align_columns : g->align_rows, layz__max(room - extent, 0.0f), count, &before, &between);
        gap += between;
    }
    float x = before, size = 0.0f;
    for (layz_u32 t = 0; t < first; t++) x += s[t].size + (s[t].layz__collapsed ? 0.0f : gap);
    for (layz_u32 t = first; t < first + span; t++) size += s[t].size;
    size += gap * (float)(span - 1u);
    if (at != LAYZ_NULL) *at = x;
    return size;
}

// a node's height, guessed before heights are known (for a wrapping
// column's width): its fixed, its aspect's, its measure's at the width it
// asks for, else its children's (in a column, stacked)
static float layz__guess_height(const layz_node * const n, void * const userdata)
{
    const layz_sizing * const s = &n->height;
    if (n->aspect > 0.0f) return layz__clamp(s, n->layz__.fit[0] / n->aspect);
    if (n->layz__.definite >= 0.0f) return n->layz__.definite;
    float h = 0.0f;
    if (layz__measured(n))
    {
        if (n->vtable->measure_height != LAYZ_NULL) h = n->vtable->measure_height(n, userdata, layz__max(n->layz__.fit[0] - layz__pad(n, 0), 0.0f));
    }
    else
    {
        const layz_bool along = n->direction == layz_direction_column && n->grid == LAYZ_NULL;
        layz_u32 count = 0;
        // (an anchor node's: its padding's)
        for (const layz_node * c = n->mode == layz_layout_anchor ? LAYZ_NULL : n->first_child; c != LAYZ_NULL; c = c->next)
        {
            if (!layz__in_flow(c)) continue;
            const float ch = layz__guess_height(c, userdata);
            h = along ? h + ch : layz__max(h, ch);
            count++;
        }
        if (along && count > 1u) h += n->gap * (float)(count - 1u);
    }
    return layz__clamp(s, h + layz__pad(n, 1));
}

// What node's content asks for along axis, padding in: fit (its natural
// size) and min (the narrowest), its children's (in flow) or its measure's,
// then its sizing's (fixed exactly; percent its own later).
static void layz__fit(layz_node * const n, const int axis, void * const userdata)
{
    const layz_sizing * const s = layz__sizing(n, axis);
    float fit = 0.0f, min = 0.0f;
    if (layz__measured(n))
    {
        if (axis == 0 && n->vtable->measure_width != LAYZ_NULL)
        {
            n->vtable->measure_width(n, userdata, &min, &fit);
        }
        else if (axis == 1 && n->vtable->measure_height != LAYZ_NULL)
        {
            fit = min = n->vtable->measure_height(n, userdata, layz__max(n->layz__.size[0] - layz__pad(n, 0), 0.0f));
        }
    }
    else if (n->mode == layz_layout_anchor)
    {
        // (its padding's alone: its children don't size it)
    }
    else if (n->grid != LAYZ_NULL)
    {
        // its tracks', and the gaps between
        const layz_grid * const g = n->grid;
        layz__grid_content(n, axis);
        const layz_u32 count = axis == 0 ? g->columns_used : g->rows_used;
        const layz_track_size * const ts = g->sizes + (axis == 0 ? 0u : g->columns_used);
        for (layz_u32 t = 0; t < count; t++)
        {
            fit += ts[t].layz__fit;
            min += ts[t].layz__min;
        }
        const float gaps = (axis == 0 ? n->gap : n->line_gap) * layz__grid_gaps(ts, count);
        fit += gaps;
        min += gaps;
    }
    else if (n->wrap && n->direction == layz_direction_row && axis == 1)
    {
        // a row's lines (found as it was sized), each as tall as its
        // tallest (lined up by baseline: its ascent and descent), stacked
        float line_min = 0.0f;
        layz_u32 line = 0, lines = 0;
        for (const layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
        {
            if (!layz__in_flow(c)) continue;
            if (lines == 0u || c->layz__.line != line)
            {
                float tall, asc;
                layz__line_across(n, c, layz_false, &tall, &asc, LAYZ_NULL);
                fit += tall;
                min += line_min;
                line_min = 0.0f;
                line = c->layz__.line;
                lines++;
            }
            line_min = layz__max(line_min, c->layz__.min[axis]);
        }
        min += line_min;
        if (lines > 1u)
        {
            fit += n->line_gap * (float)(lines - 1u);
            min += n->line_gap * (float)(lines - 1u);
        }
    }
    else
    {
        const layz_bool along = (int)n->direction == axis;
        layz_u32 count = 0;
        for (const layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
        {
            if (!layz__in_flow(c)) continue;
            if (along)
            {
                fit += c->layz__.fit[axis];
                // (wrapping: as narrow as its widest child, one a line)
                min = n->wrap ? layz__max(min, c->layz__.min[axis]) : min + c->layz__.min[axis];
            }
            else
            {
                fit = layz__max(fit, c->layz__.fit[axis]);
                min = layz__max(min, c->layz__.min[axis]);
            }
            count++;
        }
        // (a wrapping column with a height (fixed or a max): its lines, by
        // its children's guessed heights, side by side)
        const float height = n->layz__.definite >= 0.0f ? n->layz__.definite : n->height.max;
        if (!along && axis == 0 && n->wrap && n->direction == layz_direction_column && height > 0.0f)
        {
            const float room = layz__max(height - layz__pad(n, 1), 0.0f);
            float used = 0.0f, wide = 0.0f;
            layz_u32 in_line = 0, lines = 0;
            fit = 0.0f;
            for (const layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
            {
                if (!layz__in_flow(c)) continue;
                const float h = layz__guess_height(c, userdata), need = h + (in_line > 0u ? n->gap : 0.0f);
                if (in_line > 0u && used + need > room + 1e-4f)
                {
                    fit += wide;
                    lines++;
                    used = h, wide = 0.0f, in_line = 0;
                }
                else used += need;
                wide = layz__max(wide, c->layz__.fit[0]);
                in_line++;
            }
            if (in_line > 0u) fit += wide, lines++;
            if (lines > 1u) fit += n->line_gap * (float)(lines - 1u);
            min = fit;
        }
        // (across a row lined up by baseline: its line's ascent and descent)
        if (!along && axis == 1 && n->first_child != LAYZ_NULL)
        {
            float tall, asc;
            layz__line_across(n, n->first_child, layz_false, &tall, &asc, LAYZ_NULL);
            fit = layz__max(fit, tall);
        }
        if (along && count > 1u)
        {
            fit += n->gap * (float)(count - 1u);
            if (!n->wrap) min += n->gap * (float)(count - 1u);
        }
    }
    // a clipped axis scrolls: its content doesn't hold it open
    if (layz__clips(n, axis)) min = 0.0f;
    // (no_shrink: not narrower than it asks for)
    if (n->no_shrink) min = fit;
    const float pad = layz__pad(n, axis);
    switch (layz__kind(n, axis))
    {
        case layz_sizing_fixed:
            fit = min = layz__clamp(s, axis == 1 && n->aspect > 0.0f ? n->layz__.size[0] / n->aspect : s->value);
            break;
        case layz_sizing_percent:
            fit = min = layz__clamp(s, 0.0f);
            break;
        default:
            fit = layz__clamp(s, fit + pad);
            min = layz__min(layz__clamp(s, min + pad), fit);
            break;
    }
    n->layz__.fit[axis] = fit;
    n->layz__.min[axis] = min;
    if (axis == 1)
    {
        // its baseline: its measure's, its first child's (a row's lined
        // up: its first line's), else its bottom
        float b = fit;
        const layz_node * first = n->first_child;
        while (first != LAYZ_NULL && !layz__in_flow(first)) first = first->next;
        if (layz__measured(n) && n->vtable->measure_baseline != LAYZ_NULL)
        {
            b = n->padding.top + n->vtable->measure_baseline(n, userdata, layz__max(n->layz__.size[0] - layz__pad(n, 0), 0.0f));
        }
        else if (!layz__measured(n) && n->mode == layz_layout_flex && first != LAYZ_NULL)
        {
            float tall, asc = 0.0f;
            if (n->direction == layz_direction_row) layz__line_across(n, first, layz_false, &tall, &asc, LAYZ_NULL);
            b = n->padding.top + (n->direction == layz_direction_row && layz__on_baseline(n, first) ? asc : first->layz__.baseline);
        }
        n->layz__.baseline = b;
    }
}

// a node's size across its parent's content (room), or as a floating or
// root node in room: grow fills it, percent is of it, fit and fixed keep
// theirs (fit shrinks to it, not past its min, unless shrink is false)
static float layz__size_in(const layz_node * const n, const int axis, const float room, const layz_bool shrink)
{
    const layz_sizing * const s = layz__sizing(n, axis);
    switch (layz__kind(n, axis))
    {
        case layz_sizing_grow: return layz__max(n->layz__.min[axis], layz__clamp(s, room));
        case layz_sizing_percent: return layz__clamp(s, s->value * room);
        case layz_sizing_fixed: return n->layz__.fit[axis];
        default: return shrink ? layz__max(n->layz__.min[axis], layz__min(n->layz__.fit[axis], room)) : n->layz__.fit[axis];
    }
}

// what a child asks for along its parent's flow, in content: its basis
// (in its limits, at least its narrowest), a percent's, else its fit
static float layz__ask(const layz_node * const c, const int axis, const float content)
{
    const layz_sizing * const s = layz__sizing(c, axis);
    const layz_sizing_kind k = layz__kind(c, axis);
    const layz_sizing * const basis = &c->basis;
    if (k != layz_sizing_fixed && k != layz_sizing_percent && (basis->kind == layz_sizing_fixed || basis->kind == layz_sizing_percent))
    {
        const float b = basis->kind == layz_sizing_fixed ? basis->value : basis->value * content;
        return layz__max(layz__clamp(s, b), c->layz__.min[axis]);
    }
    return k == layz_sizing_percent ? layz__clamp(s, s->value * content) : c->layz__.fit[axis];
}

// a line of n's children's sizes along its flow (axis), in content: percent
// of the content, the rest at what they ask for; then room left grows the
// growing, or too little shrinks the fit and growing (the largest first,
// not past their mins)
static void layz__size_line(layz_node * const n, const int axis, const float content, const layz_u32 line, const layz_bool clips)
{
    #define LAYZ__IN(c) (layz__in_flow(c) && (c)->layz__.line == line)
    float total = 0.0f;
    layz_u32 count = 0;
    for (layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
    {
        if (!LAYZ__IN(c)) continue;
        c->layz__.size[axis] = layz__ask(c, axis, content);
        total += c->layz__.size[axis];
        count++;
    }
    if (count > 1u) total += n->gap * (float)(count - 1u);

    // (each step takes a child to its next size or limit: a few a child)
    float left = content - total;
    for (layz_u32 steps = 0; left > 1e-4f && steps < 4u * count + 8u; steps++)
    {
        // the smallest growing children (by size over weight) up to the
        // next (or their max)
        float smallest = LAYZ__HUGE, next = LAYZ__HUGE, weights = 0.0f;
        for (const layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
        {
            const layz_sizing * const s = layz__sizing(c, axis);
            if (!LAYZ__IN(c) || layz__kind(c, axis) != layz_sizing_grow) continue;
            const float v = c->layz__.size[axis];
            if (s->max > 0.0f && v >= s->max) continue;
            const float level = v / layz__weight(c);
            if (level < smallest) { next = smallest; smallest = level; weights = layz__weight(c); }
            else if (level == smallest) weights += layz__weight(c);
            else if (level < next) next = level;
        }
        if (!(weights > 0.0f)) break;
        const float add = layz__min(next - smallest, left / weights);
        for (layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
        {
            const layz_sizing * const s = layz__sizing(c, axis);
            if (!LAYZ__IN(c) || layz__kind(c, axis) != layz_sizing_grow) continue;
            const float v = c->layz__.size[axis], w = layz__weight(c);
            if (v / w != smallest || (s->max > 0.0f && v >= s->max)) continue;
            const float grown = s->max > 0.0f ? layz__min(v + add * w, s->max) : v + add * w;
            left -= grown - v;
            c->layz__.size[axis] = grown;
        }
    }
    for (layz_u32 steps = 0; !clips && left < -1e-4f && steps < 4u * count + 8u; steps++)
    {
        // the largest shrinking children down to the next size (or their min)
        float largest = -1.0f, next = -1.0f;
        layz_u32 m = 0;
        for (const layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
        {
            const layz_sizing_kind k = layz__kind(c, axis);
            if (!LAYZ__IN(c) || (k != layz_sizing_fit && k != layz_sizing_grow)) continue;
            const float v = c->layz__.size[axis];
            if (v <= c->layz__.min[axis]) continue;
            if (v > largest) { next = largest; largest = v; m = 1; }
            else if (v == largest) m++;
            else if (v > next) next = v;
        }
        if (m == 0u) break;
        const float take = layz__min(largest - layz__max(next, 0.0f), -left / (float)m);
        for (layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
        {
            const layz_sizing_kind k = layz__kind(c, axis);
            if (!LAYZ__IN(c) || (k != layz_sizing_fit && k != layz_sizing_grow) || c->layz__.size[axis] != largest) continue;
            const float shrunk = layz__max(largest - take, c->layz__.min[axis]);
            left += largest - shrunk;
            c->layz__.size[axis] = shrunk;
        }
    }
    #undef LAYZ__IN
}

// n's children's sizes along axis, n's own size known
static void layz__size_children(layz_node * const n, const int axis)
{
    const float content = layz__max(n->layz__.size[axis] - layz__pad(n, axis), 0.0f);
    // (a scroll view's children at the size they ask for; clip_fits' fit it)
    const layz_bool clips = layz__clips(n, axis) && !n->clip_fits;
    if (n->mode == layz_layout_anchor)
    {
        // each child stretched between its anchors, else its own size
        // (fit: what it asks for, not shrunk)
        for (layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
        {
            c->layz__.size[axis] = layz__in_flow(c) && layz__stretched(c, axis) ? layz__stretch_size(c, axis, content) :
                layz__size_in(c, axis, content, layz_false);
        }
        return;
    }
    if (n->grid != LAYZ_NULL)
    {
        // (its repeats, its width known: placed again if they changed)
        const layz__repeat r = layz__grid_repeat(n->grid, axis);
        if (r.count > 0u)
        {
            const layz_u32 reps = layz__grid_repeats(n, axis, content);
            if (reps != r.times) layz__grid_replace(n, axis, reps);
        }
        // its tracks, then each child in its cells
        layz__grid_size_tracks(n, axis, content);
        for (layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
        {
            c->layz__.size[axis] = layz__in_flow(c) ? layz__size_in(c, axis, layz__grid_span(n, c, axis, LAYZ_NULL), layz_true) :
                layz__size_in(c, axis, content, layz_false);
        }
        return;
    }
    if ((int)n->direction != axis)
    {
        if (n->wrap && n->direction == layz_direction_row)
        {
            // across a row's lines: each as tall as its tallest, a grow as
            // tall as its line (percent of the content)
            for (layz_node * first = n->first_child; first != LAYZ_NULL;)
            {
                if (!layz__in_flow(first))
                {
                    first->layz__.size[axis] = layz__size_in(first, axis, content, layz_false);
                    first = first->next;
                    continue;
                }
                const layz_u32 line = first->layz__.line;
                float tall = 0.0f, asc;
                layz__line_across(n, first, layz_false, &tall, &asc, LAYZ_NULL);
                layz_node * end = first;
                for (; end != LAYZ_NULL && (!layz__in_flow(end) || end->layz__.line == line); end = end->next)
                {
                    if (!layz__in_flow(end)) continue;
                    if (layz__kind(end, axis) == layz_sizing_percent) tall = layz__max(tall, layz__size_in(end, axis, content, layz_true));
                }
                for (layz_node * c = first; c != end; c = c->next)
                {
                    const layz_sizing_kind k = layz__kind(c, axis);
                    c->layz__.size[axis] = !layz__in_flow(c) ? layz__size_in(c, axis, content, layz_false) :
                        k == layz_sizing_percent ? layz__size_in(c, axis, content, layz_true) : layz__size_in(c, axis, tall, layz_false);
                }
                first = end;
            }
            return;
        }
        for (layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
        {
            c->layz__.size[axis] = layz__size_in(c, axis, content, layz__in_flow(c) && !clips);
        }
        return;
    }

    // along the flow: its children into lines (one, unless it wraps), each
    // sized as a line of its own
    layz_u32 lines = 1;
    float used = 0.0f;
    layz_u32 in_line = 0;
    for (layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
    {
        if (!layz__in_flow(c))
        {
            c->layz__.size[axis] = layz__size_in(c, axis, content, layz_false);
            continue;
        }
        if (n->wrap)
        {
            const float ask = layz__ask(c, axis, content);
            const float need = ask + (in_line > 0u ? n->gap : 0.0f);
            if (in_line > 0u && used + need > content + 1e-4f)
            {
                lines++;
                used = ask;
                in_line = 1;
            }
            else
            {
                used += need;
                in_line++;
            }
        }
        c->layz__.line = lines - 1u;
    }
    n->layz__.lines = lines;
    for (layz_u32 line = 0; line < lines; line++) layz__size_line(n, axis, content, line, clips);
}

// sizes along axis: what content asks for (bottom up), then each node's
// (top down), the root's in room
static void layz__size_axis(layz_node * const root, const int axis, const float room, void * const userdata)
{
    for (layz_node * n = layz__deepest_first(root); n != LAYZ_NULL; n = layz__next_post(n, root)) layz__fit(n, axis, userdata);
    root->layz__.size[axis] = layz__size_in(root, axis, room, layz_true);
    for (layz_node * n = root; n != LAYZ_NULL; n = layz__next_pre(n, root, layz_false)) layz__size_children(n, axis);
}

static void layz__set_box(layz_node * const n, const float x, const float y)
{
    n->bounds.min.x = x;
    n->bounds.min.y = y;
    n->bounds.max.x = x + n->layz__.size[0];
    n->bounds.max.y = y + n->layz__.size[1];
}

// a spread's room before the first and between each (count of them, free
// left over)
static void layz__spread(const layz_align a, const float free, const layz_u32 count, float * const before, float * const between)
{
    *before = free * layz__align_share(a);
    *between = 0.0f;
    if (a == layz_align_space_between && count > 1u) *between = free / (float)(count - 1u);
    else if (a == layz_align_space_around && count > 0u) *between = free / (float)count, *before = 0.5f * *between;
    else if (a == layz_align_space_evenly) *between = *before = free / (float)(count + 1u);
}

// n's children in flow placed in it (n placed), line by line, and its
// content size
static void layz__place_children(layz_node * const n)
{
    if (n->mode == layz_layout_anchor)
    {
        // each child at its anchors in the content box (a stretched axis
        // from its min anchor; else its pivot at it), moved by offset_min;
        // its content size the children's extent
        float start[2], room[2], extent[2] = { 0.0f, 0.0f };
        for (int a = 0; a < 2; a++)
        {
            start[a] = layz__at(n->bounds.min, a) + layz__pad_start(n, a) + layz__at(n->scroll, a);
            room[a] = layz__max(n->layz__.size[a] - layz__pad(n, a), 0.0f);
        }
        for (layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
        {
            if (!layz__in_flow(c)) continue;
            float at[2];
            static const layz_rect none = { { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } };
            const layz_rect * const r = c->rect != LAYZ_NULL ? c->rect : &none;
            for (int a = 0; a < 2; a++)
            {
                const layz_bool stretched = layz__stretched(c, a);
                at[a] = layz__place_at(start[a], room[a], layz__at(r->anchor_min, a), layz__at(r->offset_min, a), c->layz__.size[a],
                    stretched ? 0.0f : layz__at(r->pivot, a));
                extent[a] = layz__max(extent[a], at[a] + c->layz__.size[a] - start[a]);
            }
            layz__set_box(c, at[0], at[1]);
        }
        n->content_size.x = extent[0] + layz__pad(n, 0);
        n->content_size.y = extent[1] + layz__pad(n, 1);
        return;
    }
    if (n->grid != LAYZ_NULL)
    {
        // each child in its cells, aligned in them (vertically: its own, else
        // the grid's)
        const layz_grid * const g = n->grid;
        float extent[2] = { 0.0f, 0.0f };
        for (int a = 0; a < 2; a++)
        {
            const layz_u32 count = a == 0 ? g->columns_used : g->rows_used;
            const layz_track_size * const s = g->sizes + (a == 0 ? 0u : g->columns_used);
            for (layz_u32 t = 0; t < count; t++) extent[a] += s[t].size;
            extent[a] += (a == 0 ? n->gap : n->line_gap) * layz__grid_gaps(s, count);
        }
        n->content_size.x = extent[0] + layz__pad(n, 0);
        n->content_size.y = extent[1] + layz__pad(n, 1);
        for (layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
        {
            if (!layz__in_flow(c)) continue;
            float at[2];
            for (int a = 0; a < 2; a++)
            {
                float off;
                const float cell = layz__grid_span(n, c, a, &off);
                const layz_self self = a == 0 ? layz__cell(c)->justify_self : c->align_self;
                const float share = self != layz_self_auto ? layz__self_share(self) : layz__align_share(a == 0 ? n->align_x : n->align_y);
                const float in_cell = a == 1 && layz__grid_on_baseline(n, c) ?
                    g->sizes[g->columns_used + c->layz__.cell[1]].layz__ascent - c->layz__.baseline :
                    layz__max(cell - c->layz__.size[a], 0.0f) * share;
                at[a] = layz__at(n->bounds.min, a) + layz__pad_start(n, a) + layz__at(n->scroll, a) + off + in_cell;
            }
            layz__set_box(c, at[0], at[1]);
        }
        return;
    }
    const int main = n->direction == layz_direction_column ? 1 : 0, cross = 1 - main;
    const layz_bool wrap = n->wrap;
    const layz_align align[2] = { n->align_x, n->align_y };
    float start[2], room[2];
    for (int a = 0; a < 2; a++)
    {
        start[a] = layz__at(n->bounds.min, a) + layz__pad_start(n, a) + layz__at(n->scroll, a);
        room[a] = n->layz__.size[a] - layz__pad(n, a);
    }
    // its lines' extents: along (the longest), across (stacked, line_gap
    // apart)
    float longest = 0.0f, across = 0.0f;
    layz_u32 lines = 0;
    for (const layz_node * first = n->first_child; first != LAYZ_NULL;)
    {
        if (!layz__in_flow(first)) { first = first->next; continue; }
        float along = 0.0f, tall = 0.0f, asc;
        layz_u32 count = 0;
        const layz_node * c = first;
        for (; c != LAYZ_NULL && (!layz__in_flow(c) || !wrap || c->layz__.line == first->layz__.line); c = c->next)
        {
            if (!layz__in_flow(c)) continue;
            along += c->layz__.size[main];
            tall = layz__max(tall, c->layz__.size[cross]);
            count++;
        }
        if (main == 0)
        {
            float lined;
            layz__line_across(n, first, layz_true, &lined, &asc, LAYZ_NULL);
            tall = layz__max(tall, lined);
        }
        if (count > 1u) along += n->gap * (float)(count - 1u);
        longest = layz__max(longest, along);
        across += tall;
        lines++;
        first = c;
    }
    if (lines > 1u) across += n->line_gap * (float)(lines - 1u);
    float total[2];
    total[main] = longest, total[cross] = across;
    n->content_size.x = total[0] + layz__pad(n, 0);
    n->content_size.y = total[1] + layz__pad(n, 1);

    // the lines across (one: the whole room's), then each line's children
    // along it (a spread's), each across its line (its own, or n's)
    float line_at, line_between;
    if (wrap) layz__spread(n->align_lines, layz__max(room[cross] - across, 0.0f), lines, &line_at, &line_between);
    else line_at = line_between = 0.0f;
    line_at += start[cross];
    for (layz_node * first = n->first_child; first != LAYZ_NULL;)
    {
        if (!layz__in_flow(first)) { first = first->next; continue; }
        float along = 0.0f, tall = 0.0f, asc = 0.0f;
        layz_u32 count = 0;
        layz_node * end = first;
        for (; end != LAYZ_NULL && (!layz__in_flow(end) || !wrap || end->layz__.line == first->layz__.line); end = end->next)
        {
            if (!layz__in_flow(end)) continue;
            along += end->layz__.size[main];
            tall = layz__max(tall, end->layz__.size[cross]);
            count++;
        }
        if (main == 0)
        {
            float lined;
            layz__line_across(n, first, layz_true, &lined, &asc, LAYZ_NULL);
            tall = layz__max(tall, lined);
        }
        if (count > 1u) along += n->gap * (float)(count - 1u);
        const float line_room = wrap ? tall : room[cross];
        float before, between;
        layz__spread(align[main], layz__max(room[main] - along, 0.0f), count, &before, &between);
        float at = start[main] + before;
        for (layz_node * c = first; c != end; c = c->next)
        {
            if (!layz__in_flow(c)) continue;
            const float share = c->align_self != layz_self_auto ? layz__self_share(c->align_self) : layz__align_share(align[cross]);
            const float off = main == 0 && layz__on_baseline(n, c) ? line_at + asc - c->layz__.baseline :
                line_at + layz__max(line_room - c->layz__.size[cross], 0.0f) * share;
            if (main == 0) layz__set_box(c, at, off);
            else layz__set_box(c, off, at);
            at += c->layz__.size[main] + n->gap + between;
        }
        line_at += line_room + n->line_gap + line_between;
        first = end;
    }
}

// the places of the nodes in flow below top (placed), to its floating ones
static void layz__place_tree(layz_node * const top)
{
    for (layz_node * n = top; n != LAYZ_NULL;)
    {
        const layz_bool floating_below = n != top && !layz__in_flow(n);
        if (!floating_below) layz__place_children(n);
        n = layz__next_pre(n, top, floating_below);
    }
}

// whether n's place is known: no floating node above it (or it) unplaced;
// else that node
static layz_node * layz__unplaced_above(layz_node * n)
{
    for (; n != LAYZ_NULL; n = n->parent)
    {
        if (!layz__in_flow(n) && (n->layz__.flags & LAYZ__PLACED) == 0u) return n;
    }
    return LAYZ_NULL;
}

// a floating node placed against its target (placed first), then its tree
static layz_result layz__place_floating(layz_node * const n, layz_node * const root)
{
    if ((n->layz__.flags & LAYZ__PLACED) != 0u) return layz_ok;
    if ((n->layz__.flags & LAYZ__PLACING) != 0u) return layz_error;
    const layz_float * const f = n->floating;
    const layz_node * target = f->kind == layz_floating_parent ? n->parent : f->kind == layz_floating_root ? root : f->attach_to;
    if (target == LAYZ_NULL || f->anchor > layz_anchor_bottom_right || f->target_anchor > layz_anchor_bottom_right) return layz_error;
    n->layz__.flags |= LAYZ__PLACING;
    for (layz_node * above = layz__unplaced_above((layz_node *)target); above != LAYZ_NULL; above = layz__unplaced_above((layz_node *)target))
    {
        const layz_result r = layz__place_floating(above, root);
        if (r != layz_ok) return r;
    }
    // (its anchor point at its target's, as an anchored child's pivot at
    // its anchor)
    const layz_bounds b = target->bounds;
    layz__set_box(n,
        layz__place_at(b.min.x, b.max.x - b.min.x, 0.5f * (float)(f->target_anchor % 3u), f->offset.x, n->layz__.size[0], 0.5f * (float)(f->anchor % 3u)),
        layz__place_at(b.min.y, b.max.y - b.min.y, 0.5f * (float)(f->target_anchor / 3u), f->offset.y, n->layz__.size[1], 0.5f * (float)(f->anchor / 3u)));
    n->layz__.flags = (n->layz__.flags & ~LAYZ__PLACING) | LAYZ__PLACED;
    // into the layers: after the last whose order isn't above its own
    layz_node * after = root->layz__.prev_layer;
    while (after != root && after->floating->order > f->order) after = after->layz__.prev_layer;
    n->layz__.prev_layer = after;
    n->layz__.next_layer = after->layz__.next_layer;
    if (after->layz__.next_layer != LAYZ_NULL) after->layz__.next_layer->layz__.prev_layer = n;
    else root->layz__.prev_layer = n;
    after->layz__.next_layer = n;
    layz__place_tree(n);
    return layz_ok;
}

LAYZ_INLINE layz_bounds layz__intersect(const layz_bounds a, const layz_bounds b)
{
    layz_bounds r;
    r.min.x = layz__max(a.min.x, b.min.x);
    r.min.y = layz__max(a.min.y, b.min.y);
    r.max.x = layz__min(a.max.x, b.max.x);
    r.max.y = layz__min(a.max.y, b.max.y);
    if (r.max.x < r.min.x) r.max.x = r.min.x;
    if (r.max.y < r.min.y) r.max.y = r.min.y;
    return r;
}

LAYZ_EXPORT void layz_node_init(layz_node * const node, const layz_node_vtable * const vtable)
{
    LAYZ_MEMSET(node, 0, sizeof(*node));
    node->vtable = vtable;
}

// whether node can go under parent: out of any tree, and parent not in it
static layz_bool layz__can_adopt(const layz_node * const parent, const layz_node * const node)
{
    if (node == LAYZ_NULL || node->parent != LAYZ_NULL) return layz_false;
    for (const layz_node * p = parent; p != LAYZ_NULL; p = p->parent)
    {
        if (p == node) return layz_false;
    }
    return layz_true;
}

LAYZ_EXPORT layz_result layz_append_child(layz_node * const parent, layz_node * const node)
{
    if (parent == LAYZ_NULL || !layz__can_adopt(parent, node)) return layz_error;
    node->parent = parent;
    node->prev = parent->last_child;
    node->next = LAYZ_NULL;
    if (parent->last_child != LAYZ_NULL) parent->last_child->next = node;
    else parent->first_child = node;
    parent->last_child = node;
    return layz_ok;
}

LAYZ_EXPORT layz_result layz_prepend_child(layz_node * const parent, layz_node * const node)
{
    if (parent == LAYZ_NULL || !layz__can_adopt(parent, node)) return layz_error;
    node->parent = parent;
    node->prev = LAYZ_NULL;
    node->next = parent->first_child;
    if (parent->first_child != LAYZ_NULL) parent->first_child->prev = node;
    else parent->last_child = node;
    parent->first_child = node;
    return layz_ok;
}

LAYZ_EXPORT layz_result layz_insert_before(layz_node * const sibling, layz_node * const node)
{
    if (sibling == LAYZ_NULL || sibling->parent == LAYZ_NULL || !layz__can_adopt(sibling->parent, node)) return layz_error;
    layz_node * const parent = sibling->parent;
    node->parent = parent;
    node->next = sibling;
    node->prev = sibling->prev;
    if (sibling->prev != LAYZ_NULL) sibling->prev->next = node;
    else parent->first_child = node;
    sibling->prev = node;
    return layz_ok;
}

LAYZ_EXPORT layz_result layz_insert_after(layz_node * const sibling, layz_node * const node)
{
    if (sibling == LAYZ_NULL || sibling->parent == LAYZ_NULL || !layz__can_adopt(sibling->parent, node)) return layz_error;
    layz_node * const parent = sibling->parent;
    node->parent = parent;
    node->prev = sibling;
    node->next = sibling->next;
    if (sibling->next != LAYZ_NULL) sibling->next->prev = node;
    else parent->last_child = node;
    sibling->next = node;
    return layz_ok;
}

LAYZ_EXPORT void layz_remove(layz_node * const node)
{
    layz_node * const parent = node->parent;
    if (node->prev != LAYZ_NULL) node->prev->next = node->next;
    else if (parent != LAYZ_NULL) parent->first_child = node->next;
    if (node->next != LAYZ_NULL) node->next->prev = node->prev;
    else if (parent != LAYZ_NULL) parent->last_child = node->prev;
    node->parent = node->next = node->prev = LAYZ_NULL;
}

// in a layer (its top): whether n starts a layer of its own (a floating
// node below the top), so the walk passes it by
LAYZ_INLINE layz_bool layz__own_layer(const layz_node * const n, const layz_node * const top, const layz_node * const root)
{
    return n != top && n != root && !layz__in_flow(n);
}

// the next node of top's layer, parents before children
static layz_node * layz__next_in_layer(layz_node * n, const layz_node * const top, const layz_node * const root)
{
    for (layz_node * c = n->first_child; c != LAYZ_NULL; c = c->next)
    {
        if (!layz__own_layer(c, top, root)) return c;
    }
    while (n != top)
    {
        for (layz_node * s = n->next; s != LAYZ_NULL; s = s->next)
        {
            if (!layz__own_layer(s, top, root)) return s;
        }
        n = n->parent;
    }
    return LAYZ_NULL;
}

// the last node of n's part of a layer (its last child's last, ...)
static layz_node * layz__last_in_layer(layz_node * n, const layz_node * const top, const layz_node * const root)
{
    for (;;)
    {
        layz_node * c = n->last_child;
        while (c != LAYZ_NULL && layz__own_layer(c, top, root)) c = c->prev;
        if (c == LAYZ_NULL) return n;
        n = c;
    }
}

// the node before n in top's layer
static layz_node * layz__prev_in_layer(layz_node * const n, const layz_node * const top, const layz_node * const root)
{
    if (n == top) return LAYZ_NULL;
    for (layz_node * s = n->prev; s != LAYZ_NULL; s = s->prev)
    {
        if (!layz__own_layer(s, top, root)) return layz__last_in_layer(s, top, root);
    }
    return n->parent;
}

LAYZ_EXPORT void layz_iter_init(layz_iter * const it, layz_node * const root)
{
    it->root = root;
    it->layer = root;
    it->node = root;
}

LAYZ_EXPORT layz_node * layz_iter_next(layz_iter * const it)
{
    while (it->layer != LAYZ_NULL)
    {
        layz_node * const n = it->node;
        if (n != LAYZ_NULL)
        {
            it->node = layz__next_in_layer(n, it->layer, it->root);
            return n;
        }
        it->layer = it->layer->layz__.next_layer;
        it->node = it->layer;
    }
    return LAYZ_NULL;
}

LAYZ_INLINE layz_bool layz__holds(const layz_bounds b, const layz_point p)
{
    return p.x >= b.min.x && p.x < b.max.x && p.y >= b.min.y && p.y < b.max.y;
}

/* ---- transforms ---- */

// (a 3x3's product, by rows: a then b's... a times b)
static void layz__mul3(const float * const a, const float * const b, float * const out)
{
    float r[9];
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) r[i * 3 + j] = a[i * 3] * b[j] + a[i * 3 + 1] * b[3 + j] + a[i * 3 + 2] * b[6 + j];
    LAYZ_MEMCPY(out, r, sizeof(r));
}

// (a 3x3's inverse: layz_false when it has none)
static layz_bool layz__invert3(const float * const m, float * const out)
{
    const float c0 = m[4] * m[8] - m[5] * m[7], c1 = m[5] * m[6] - m[3] * m[8], c2 = m[3] * m[7] - m[4] * m[6];
    const float det = m[0] * c0 + m[1] * c1 + m[2] * c2;
    if (!(det > 1e-12f || det < -1e-12f)) return layz_false;
    const float k = 1.0f / det;
    out[0] = c0 * k, out[1] = (m[2] * m[7] - m[1] * m[8]) * k, out[2] = (m[1] * m[5] - m[2] * m[4]) * k;
    out[3] = c1 * k, out[4] = (m[0] * m[8] - m[2] * m[6]) * k, out[5] = (m[2] * m[3] - m[0] * m[5]) * k;
    out[6] = c2 * k, out[7] = (m[1] * m[6] - m[0] * m[7]) * k, out[8] = (m[0] * m[4] - m[1] * m[3]) * k;
    return layz_true;
}

// (a point through a homography: layz_false behind its camera)
static layz_bool layz__apply3(const float * const h, const layz_point p, layz_point * const out)
{
    const float w = h[6] * p.x + h[7] * p.y + h[8];
    if (!(w > 1e-6f)) return layz_false;
    out->x = (h[0] * p.x + h[1] * p.y + h[2]) / w;
    out->y = (h[3] * p.x + h[4] * p.y + h[5]) / w;
    return layz_true;
}

// a node's own 4x4 (row by row): its transform about its origin, seen
// through its parent's perspective about its perspective origin
static void layz__local4(const layz_node * const n, float * const c)
{
    const layz_node * const p = n->parent;
    for (int i = 0; i < 16; i++) c[i] = i % 5 == 0 ? 1.0f : 0.0f;
    if (layz__transformed(n))
    {
        const layz_transform * const t = n->transform;
        const float w = n->layz__.size[0], h = n->layz__.size[1];
        const layz_point o = t->origin_set ? t->origin : layz__anchored(n) && n->rect != LAYZ_NULL ? n->rect->pivot : layz__point(0.5f, 0.5f);
        const float ox = n->bounds.min.x + w * o.x, oy = n->bounds.min.y + h * o.y;
        for (int r = 0; r < 4; r++) for (int k = 0; k < 4; k++) c[r * 4 + k] = t->matrix[k * 4 + r];
        // about its origin: T(o) M T(-o)
        for (int r = 0; r < 4; r++) c[r * 4 + 3] -= c[r * 4 + 0] * ox + c[r * 4 + 1] * oy;
        for (int k = 0; k < 4; k++) c[0 * 4 + k] += ox * c[3 * 4 + k], c[1 * 4 + k] += oy * c[3 * 4 + k];
    }
    // its parent's perspective about its perspective origin: T(q) P T(-q),
    // P's w row (0, 0, -1/d, 1)
    if (p != LAYZ_NULL && layz__perspective(p) > 0.0f)
    {
        const layz_transform * const pt = p->transform;
        const layz_point po = pt->perspective_origin_set ? pt->perspective_origin : layz__point(0.5f, 0.5f);
        const float qx = p->bounds.min.x + p->layz__.size[0] * po.x, qy = p->bounds.min.y + p->layz__.size[1] * po.y;
        for (int k = 0; k < 4; k++) c[0 * 4 + k] -= qx * c[3 * 4 + k], c[1 * 4 + k] -= qy * c[3 * 4 + k];
        for (int k = 0; k < 4; k++) c[3 * 4 + k] -= c[2 * 4 + k] / pt->perspective;
        for (int k = 0; k < 4; k++) c[0 * 4 + k] += qx * c[3 * 4 + k], c[1 * 4 + k] += qy * c[3 * 4 + k];
    }
}

// a node's world (its parent's placed first): its own 4x4 flattened onto
// its parent's plane (z 0: the x, y and w rows and columns), after its
// parent's world; and whether it's seen from behind (its 4x4's normal
// turned away, or its parent's)
static void layz__place_world(layz_node * const n)
{
    const layz_node * const p = n->parent;
    n->layz__.flags &= ~(LAYZ__WORLD | LAYZ__BACK);
    n->layz__.world = LAYZ_NULL;
    if (!layz__transformed(n))
    {
        // (on its parent's plane, as its parent: its world)
        if (p != LAYZ_NULL && (p->layz__.flags & LAYZ__WORLD) != 0u)
        {
            n->layz__.world = p->layz__.world;
            n->layz__.flags |= p->layz__.flags & (LAYZ__WORLD | LAYZ__BACK);
        }
        return;
    }
    float acc[16];
    layz__local4(n, acc);
    const layz_node * const base = p;
    const float flat[9] = { acc[0], acc[1], acc[3], acc[4], acc[5], acc[7], acc[12], acc[13], acc[15] };
    float * const world = n->transform->world;
    if (base != LAYZ_NULL && (base->layz__.flags & LAYZ__WORLD) != 0u) layz__mul3(base->layz__.world, flat, world);
    else LAYZ_MEMCPY(world, flat, sizeof(flat));
    n->layz__.world = world;
    n->layz__.flags |= LAYZ__WORLD;
    // (its normal's z: the linear part's cofactor over its determinant)
    const float nz = acc[0] * acc[5] - acc[1] * acc[4];
    const float det = acc[0] * (acc[5] * acc[10] - acc[6] * acc[9]) - acc[1] * (acc[4] * acc[10] - acc[6] * acc[8]) +
        acc[2] * (acc[4] * acc[9] - acc[5] * acc[8]);
    const layz_bool away = nz * det < 0.0f;
    const layz_bool base_away = base != LAYZ_NULL && (base->layz__.flags & LAYZ__BACK) != 0u;
    if (away != base_away) n->layz__.flags |= LAYZ__BACK;
}

// (a box's bounds on the screen through a homography: in front of the
// camera, else the area's)
static layz_bounds layz__world_bounds(const float * const h, const layz_bounds b, const layz_bounds area)
{
    const layz_point corners[4] = { b.min, layz__point(b.max.x, b.min.y), b.max, layz__point(b.min.x, b.max.y) };
    layz_bounds r;
    for (int i = 0; i < 4; i++)
    {
        layz_point q;
        if (!layz__apply3(h, corners[i], &q)) return area;
        if (i == 0) r.min = r.max = q;
        r.min.x = layz__min(r.min.x, q.x), r.min.y = layz__min(r.min.y, q.y);
        r.max.x = layz__max(r.max.x, q.x), r.max.y = layz__max(r.max.y, q.y);
    }
    return r;
}

LAYZ_EXPORT layz_bool layz_backface(const layz_node * const node)
{
    return node != LAYZ_NULL && (node->layz__.flags & LAYZ__BACK) != 0u;
}

LAYZ_EXPORT layz_bool layz_world(const layz_node * const node, float h[9])
{
    const layz_bool on = node != LAYZ_NULL && (node->layz__.flags & LAYZ__WORLD) != 0u;
    if (h == LAYZ_NULL) return on;
    if (on) LAYZ_MEMCPY(h, node->layz__.world, 9u * sizeof(float));
    else
    {
        const float identity[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 };
        LAYZ_MEMCPY(h, identity, sizeof(identity));
    }
    return on;
}

LAYZ_EXPORT layz_bool layz_to_local(const layz_node * const node, const layz_point screen, layz_point * const local)
{
    if (node == LAYZ_NULL || local == LAYZ_NULL) return layz_false;
    if ((node->layz__.flags & LAYZ__WORLD) == 0u)
    {
        *local = screen;
        return layz_true;
    }
    float inverse[9];
    return layz__invert3(node->layz__.world, inverse) && layz__apply3(inverse, screen, local);
}

LAYZ_EXPORT layz_bool layz_to_screen(const layz_node * const node, const layz_point local, layz_point * const screen)
{
    if (node == LAYZ_NULL || screen == LAYZ_NULL) return layz_false;
    if ((node->layz__.flags & LAYZ__WORLD) == 0u)
    {
        *screen = local;
        return layz_true;
    }
    return layz__apply3(node->layz__.world, local, screen);
}

// whether point (on the screen) is on n: in its visible, and (transformed,
// or under a transform) in its bounds and in the clips above it, each in
// its own layout space
static layz_bool layz__hits(const layz_node * const n, const layz_point point)
{
    if (!layz__holds(n->visible, point)) return layz_false;
    if ((n->layz__.flags & LAYZ__WORLD) == 0u) return layz_true;
    layz_point at;
    if (!layz_to_local(n, point, &at) || !layz__holds(n->bounds, at)) return layz_false;
    for (const layz_node * a = n->parent; a != LAYZ_NULL; a = a->parent)
    {
        if (!layz__clips(a, 0) && !layz__clips(a, 1)) continue;
        if (!layz_to_local(a, point, &at)) return layz_false;
        if (layz__clips(a, 0) && (at.x < a->bounds.min.x || at.x >= a->bounds.max.x)) return layz_false;
        if (layz__clips(a, 1) && (at.y < a->bounds.min.y || at.y >= a->bounds.max.y)) return layz_false;
        if (!layz__in_flow(a) && !a->floating->clipped) break;
    }
    return layz_true;
}

LAYZ_EXPORT layz_node * layz_hit(layz_node * const root, const layz_point point)
{
    if (root == LAYZ_NULL) return LAYZ_NULL;
    // front to back: the last layer first, each from its last node
    for (layz_node * top = root->layz__.prev_layer != LAYZ_NULL ? root->layz__.prev_layer : root; top != LAYZ_NULL;)
    {
        for (layz_node * n = layz__last_in_layer(top, top, root); n != LAYZ_NULL; n = layz__prev_in_layer(n, top, root))
        {
            if (!n->pass_through && layz__hits(n, point)) return n;
        }
        top = top == root ? LAYZ_NULL : top->layz__.prev_layer;
    }
    return LAYZ_NULL;
}

LAYZ_EXPORT layz_point layz_scroll_min(const layz_node * const node)
{
    layz_point m;
    m.x = layz__clips(node, 0) ? layz__min(0.0f, (node->bounds.max.x - node->bounds.min.x) - node->content_size.x) : 0.0f;
    m.y = layz__clips(node, 1) ? layz__min(0.0f, (node->bounds.max.y - node->bounds.min.y) - node->content_size.y) : 0.0f;
    return m;
}

LAYZ_EXPORT void layz_clamp_scroll(layz_node * const node)
{
    const layz_point m = layz_scroll_min(node);
    node->scroll.x = layz__min(0.0f, layz__max(node->scroll.x, m.x));
    node->scroll.y = layz__min(0.0f, layz__max(node->scroll.y, m.y));
}

// a size layout takes: a number, not negative (x >= 0 is false for NaN)
LAYZ_INLINE layz_bool layz__good(const float x) { return x >= 0.0f && x <= LAYZ__HUGE; }

// (a point's coordinates numbers, not infinite: offsets may be negative)
LAYZ_INLINE layz_bool layz__finite(const layz_point p)
{
    return p.x >= -LAYZ__HUGE && p.x <= LAYZ__HUGE && p.y >= -LAYZ__HUGE && p.y <= LAYZ__HUGE;
}

// (a transform's numbers, and its origins')
static layz_bool layz__good_transform(const layz_node * const n)
{
    const layz_transform * const t = n->transform;
    for (int i = 0; i < 16; i++) if (!(t->matrix[i] >= -LAYZ__HUGE && t->matrix[i] <= LAYZ__HUGE)) return layz_false;
    return layz__finite(t->origin) && layz__finite(t->perspective_origin) && layz__good(t->perspective);
}

// (a rect's numbers: read only in an anchor parent)
LAYZ_INLINE layz_bool layz__good_rect(const layz_rect * const r)
{
    return layz__finite(r->anchor_min) && layz__finite(r->anchor_max) && layz__finite(r->pivot) && layz__finite(r->offset_min) &&
        layz__finite(r->offset_max);
}

LAYZ_INLINE layz_bool layz__good_sizing(const layz_sizing * const s)
{
    return s->kind <= layz_sizing_percent && layz__good(s->value) && layz__good(s->min) && layz__good(s->max);
}


static layz_bool layz__good_track(const layz_track * const t)
{
    return t->kind <= layz_track_auto && layz__good(t->value) && layz__good(t->min) && layz__good(t->max);
}

static layz_bool layz__good_grid(const layz_grid * const g)
{
    if (g->align_columns > layz_align_stretch || g->align_rows > layz_align_stretch || !layz__good_track(&g->auto_column)) return layz_false;
    if (g->repeat_n > 0u && (g->repeat_at > g->columns_n || g->repeat_n > g->columns_n - g->repeat_at)) return layz_false;
    if (g->row_repeat_n > 0u && (g->row_repeat_at > g->rows_n || g->row_repeat_n > g->rows_n - g->row_repeat_at)) return layz_false;
    if (g->sizes == LAYZ_NULL || (g->columns_n > 0u && g->columns == LAYZ_NULL) || (g->rows_n > 0u && g->rows == LAYZ_NULL)) return layz_false;
    for (layz_u32 t = 0; t < g->columns_n; t++) if (!layz__good_track(&g->columns[t])) return layz_false;
    for (layz_u32 t = 0; t < g->rows_n; t++) if (!layz__good_track(&g->rows[t])) return layz_false;
    return layz__good_track(&g->auto_row);
}

static layz_bool layz__good_node(const layz_node * const n)
{
    return layz__good_sizing(&n->width) && layz__good_sizing(&n->height) && layz__good(n->aspect) && layz__good(n->gap) &&
        layz__good(n->padding.left) && layz__good(n->padding.top) && layz__good(n->padding.right) && layz__good(n->padding.bottom) &&
        n->direction <= layz_direction_column && n->align_x <= layz_align_baseline && n->align_y <= layz_align_baseline &&
        n->align_self <= layz_self_baseline && layz__good(n->grow) && layz__good(n->line_gap) && n->align_lines <= layz_align_space_evenly &&
        layz__floating(n) <= layz_floating_node && n->mode <= layz_layout_anchor && (n->mode == layz_layout_grid) == (n->grid != LAYZ_NULL) &&
        (n->grid == LAYZ_NULL || layz__good_grid(n->grid)) && layz__cell(n)->justify_self <= layz_self_baseline &&
        layz__good_sizing(&n->basis) && n->clip <= (layz_clip_x | layz_clip_y) &&
        (n->rect == LAYZ_NULL || !layz__anchored(n) || layz__good_rect(n->rect)) && (n->transform == LAYZ_NULL || layz__good_transform(n));
}

LAYZ_INLINE float layz__snap1(const float v, const float scale)
{
    return LAYZ_ROUND(v * scale) / scale;
}

LAYZ_EXPORT void layz_snap(layz_node * const root, const float scale)
{
    if (root == LAYZ_NULL || !(scale > 0.0f)) return;
    for (layz_node * n = root; n != LAYZ_NULL; n = layz__next_pre(n, root, layz_false))
    {
        n->bounds.min.x = layz__snap1(n->bounds.min.x, scale);
        n->bounds.min.y = layz__snap1(n->bounds.min.y, scale);
        n->bounds.max.x = layz__snap1(n->bounds.max.x, scale);
        n->bounds.max.y = layz__snap1(n->bounds.max.y, scale);
        n->visible.min.x = layz__snap1(n->visible.min.x, scale);
        n->visible.min.y = layz__snap1(n->visible.min.y, scale);
        n->visible.max.x = layz__snap1(n->visible.max.x, scale);
        n->visible.max.y = layz__snap1(n->visible.max.y, scale);
    }
}

LAYZ_EXPORT layz_result layz_layout(layz_node * const root, const float width, const float height, void * const userdata)
{
    if (root == LAYZ_NULL || !layz__good(width) || !layz__good(height)) return layz_error;
    for (const layz_node * n = root; n != LAYZ_NULL; n = layz__next_pre((layz_node *)n, root, layz_false))
    {
        if (!layz__good_node(n)) return layz_error;
    }
    for (layz_node * n = root; n != LAYZ_NULL; n = layz__next_pre(n, root, layz_false))
    {
        n->layz__.flags = 0u;
        n->layz__.next_layer = n->layz__.prev_layer = LAYZ_NULL;
    }
    // the layers: the root alone (its prev_layer the last)
    root->layz__.prev_layer = root;
    // heights known before they're worked out: fixed, a percent of one
    // known, a grow of the area (the root's) or across a row of one known,
    // else not (-1)
    for (layz_node * n = root; n != LAYZ_NULL; n = layz__next_pre(n, root, layz_false))
    {
        const layz_node * const p = n == root ? LAYZ_NULL : layz__in_flow(n) ? n->parent : layz__floating(n) == layz_floating_parent ? n->parent : LAYZ_NULL;
        const float room = p == LAYZ_NULL ? (n == root || layz__floating(n) == layz_floating_root ? height : -1.0f) :
            p->layz__.definite >= 0.0f ? layz__max(p->layz__.definite - layz__pad(p, 1), 0.0f) : -1.0f;
        const layz_sizing * const s = &n->height;
        float d = -1.0f;
        if (n->aspect > 0.0f) {}
        else if (s->kind == layz_sizing_fixed) d = layz__clamp(s, s->value);
        else if (room >= 0.0f && p != LAYZ_NULL && layz__anchored(n) && layz__stretched(n, 1)) d = layz__stretch_size(n, 1, room);
        else if (s->kind == layz_sizing_percent && room >= 0.0f) d = layz__clamp(s, s->value * room);
        else if (room >= 0.0f && p != LAYZ_NULL && layz__anchored(n) && s->kind == layz_sizing_grow) d = layz__clamp(s, room);
        else if (room >= 0.0f && p != LAYZ_NULL && p->mode == layz_layout_flex && layz__in_flow(n) && p->direction == layz_direction_row &&
            layz__kind(n, 1) == layz_sizing_grow) d = layz__clamp(s, room);
        else if (room >= 0.0f && p == LAYZ_NULL && s->kind == layz_sizing_grow) d = layz__clamp(s, room);
        n->layz__.definite = d;
    }
    // grids' children into their cells
    for (layz_node * n = root; n != LAYZ_NULL; n = layz__next_pre(n, root, layz_false))
    {
        if (n->grid == LAYZ_NULL) continue;
        n->grid->repeats = n->grid->row_repeats = 1u;
        if (layz__grid_place(n) != layz_ok) return layz_error;
    }

    // widths, then heights (measured at their widths)
    layz__size_axis(root, 0, width, userdata);
    layz__size_axis(root, 1, height, userdata);

    // places: the root at the origin, in flow, then floating nodes
    layz__set_box(root, 0.0f, 0.0f);
    root->layz__.flags |= LAYZ__PLACED;
    layz__place_tree(root);
    for (layz_node * n = root; n != LAYZ_NULL; n = layz__next_pre(n, root, layz_false))
    {
        if (n == root || layz__in_flow(n)) continue;
        const layz_result r = layz__place_floating(n, root);
        if (r != layz_ok) return r;
    }

    return layz_place_transforms(root, width, height);
}

LAYZ_EXPORT layz_result layz_place_transforms(layz_node * const root, const float width, const float height)
{
    if (root == LAYZ_NULL || !layz__good(width) || !layz__good(height)) return layz_error;
    // what's visible: inside the area and the clips around (a floating
    // node: the area's alone, unless it's floating_clipped)
    layz_bounds area;
    area.min.x = area.min.y = 0.0f;
    area.max.x = width;
    area.max.y = height;
    for (layz_node * n = root; n != LAYZ_NULL; n = layz__next_pre(n, root, layz_false))
    {
        const layz_bounds around = n == root || (!layz__in_flow(n) && !n->floating->clipped) ? area : n->parent->layz__.clip;
        // (transformed, or under a transform: its bounds' on the screen)
        layz__place_world(n);
        const layz_bounds seen = (n->layz__.flags & LAYZ__WORLD) != 0u ? layz__world_bounds(n->layz__.world, n->bounds, area) : n->bounds;
        n->visible = layz__intersect(seen, around);
        layz_bounds inside = around;
        if (layz__clips(n, 0))
        {
            inside.min.x = layz__max(inside.min.x, seen.min.x);
            inside.max.x = layz__min(inside.max.x, seen.max.x);
        }
        if (layz__clips(n, 1))
        {
            inside.min.y = layz__max(inside.min.y, seen.min.y);
            inside.max.y = layz__min(inside.max.y, seen.max.y);
        }
        n->layz__.clip = layz__intersect(inside, inside);
    }
    return layz_ok;
}

// Input events: each one bubbles up from the deepest node under the
// pointer through its parents (the tree's, a floating node's too), to the
// nodes whose events mask handles it, until one stops it.

static void layz__focus_at(layz_api * api, layz_node * root, layz_node * target, void * userdata);
static void layz__clicks(layz_api * api, layz_node * root, const layz_u32 * chain, layz_u32 chain_n,
    const layz_u32 * under, layz_u32 under_n, layz_event e, layz_u32 kind, void * userdata);

// what a pointer (the mouse's left button, a finger) is doing
#define LAYZ__POINTER_PRESS 0u
#define LAYZ__POINTER_DRAG 1u
#define LAYZ__POINTER_SCROLL 2u
#define LAYZ__POINTER_THUMB 3u
#define LAYZ__POINTER_PINCH 4u
// past its use (a page, a mouse drag on nothing draggable, a third finger)
#define LAYZ__POINTER_NONE 5u

// a pointer followed (the mouse's left button, or a finger)
typedef struct layz__pointer
{
    layz_bool active;
    layz_u32 finger;
    layz_u32 mode;
    layz_point start;
    layz_point last;
    float held;
    float idle;
    layz_bool long_pressed;
    layz_point velocity;
    layz_u32 * chain;
    layz_u32 chain_n;
    layz_u32 drag_id;
    layz_u32 scroll_id;
    // (a finger's drag_held node: dragged once it's long pressed)
    layz_u32 held_id;
    layz_u32 mods;
} layz__pointer;

struct layz_api
{
    layz_options options;
    layz_point mouse;
    layz_button buttons;
    // the nodes the right and middle buttons pressed, and those hovered
    // (each max_chain ids), and two chains' worth for the moment
    layz_u32 * pressed[2];
    layz_u32 pressed_n[2];
    layz_u32 * hovered;
    layz_u32 hovered_n;
    layz_u32 * scratch[2];
    // [0] the mouse's left button, then max_touches fingers
    layz__pointer * pointers;
    // momentum: its scroll container, and its velocity
    layz_u32 fling_id;
    layz_point fling;
    // a pinch: its fingers' pointers, its handler, where it began
    layz_bool pinching;
    layz_u32 pinch_a, pinch_b;
    layz_u32 pinch_id;
    float pinch_distance;
    layz_point pinch_center;
    // the clock (dt's), the last click (its node, time, place, kind) and its
    // count, and the focused node
    float time;
    layz_u32 click_id;
    float click_time;
    layz_point click_at;
    layz_u32 click_kind;
    layz_u32 clicks;
    layz_u32 focused;
};

LAYZ_EXPORT void layz_options_init(layz_options * const options)
{
    if (options->is_initialized) return;
    if (options->slop == 0.0f) options->slop = 8.0f;
    if (options->long_press == 0.0f) options->long_press = 0.5f;
    if (options->friction == 0.0f) options->friction = 4.0f;
    if (options->min_speed == 0.0f) options->min_speed = 20.0f;
    if (options->double_click == 0.0f) options->double_click = 0.4f;
    if (options->max_chain == 0u) options->max_chain = 16u;
    if (options->max_touches == 0u) options->max_touches = 10u;
    options->is_initialized = layz_true;
}

LAYZ_INLINE layz_size layz__align(const layz_size n) { return (n + 15u) & ~(layz_size)15u; }

LAYZ_EXPORT layz_result layz_api_init(
    layz_api ** const api,
    const layz_options * const options,
    const layz_size buffer_len,
    void * const buffer,
    layz_size * const required_size
)
{
    layz_options o;
    if (options != LAYZ_NULL) o = *options;
    else LAYZ_MEMSET(&o, 0, sizeof(o));
    layz_options_init(&o);
    // the api, its pointers, then their chains, the pressed, hovered and
    // scratch ones
    const layz_size pointers_n = 1u + o.max_touches;
    const layz_size chains_n = pointers_n + 5u;
    const layz_size at_pointers = layz__align(sizeof(struct layz_api));
    const layz_size at_chains = at_pointers + layz__align(pointers_n * sizeof(layz__pointer));
    const layz_size size = at_chains + chains_n * o.max_chain * sizeof(layz_u32);
    if (required_size != LAYZ_NULL) *required_size = size;
    if (buffer == LAYZ_NULL || buffer_len < size) return layz_alloc;
    if (api == LAYZ_NULL) return layz_error;
    LAYZ_MEMSET(buffer, 0, size);
    layz_u8 * const bytes = (layz_u8 *)buffer;
    layz_api * const a = (layz_api *)buffer;
    layz_u32 * chain = (layz_u32 *)(void *)(bytes + at_chains);
    a->options = o;
    a->pointers = (layz__pointer *)(void *)(bytes + at_pointers);
    for (layz_size i = 0; i < pointers_n; i++, chain += o.max_chain) a->pointers[i].chain = chain;
    a->pressed[0] = chain, chain += o.max_chain;
    a->pressed[1] = chain, chain += o.max_chain;
    a->hovered = chain, chain += o.max_chain;
    a->scratch[0] = chain, chain += o.max_chain;
    a->scratch[1] = chain;
    *api = a;
    return layz_ok;
}

LAYZ_EXPORT const layz_options * layz_api_options(const layz_api * const api)
{
    return &api->options;
}

LAYZ_EXPORT void layz_api_set_options(layz_api * const api, const layz_options * const options)
{
    layz_options o = *options;
    o.is_initialized = layz_false;
    layz_options_init(&o);
    o.max_chain = api->options.max_chain;
    o.max_touches = api->options.max_touches;
    api->options = o;
}

static layz_node * layz__find(layz_node * const root, const layz_u32 id)
{
    if (id == 0u) return LAYZ_NULL;
    for (layz_node * n = root; n != LAYZ_NULL; n = layz__next_pre(n, root, layz_false))
    {
        if (n->id == id) return n;
    }
    return LAYZ_NULL;
}

static void layz__tell(layz_node * const n, void * const userdata, const layz_event * const event)
{
    if (n->vtable == LAYZ_NULL || n->vtable->handle_event == LAYZ_NULL) return;
    if ((n->layz__.flags & LAYZ__WORLD) == 0u)
    {
        n->vtable->handle_event(n, userdata, event);
        return;
    }
    // (transformed: its position, its press's and a drag's or pinch's move
    // in its layout space)
    layz_event e = *event;
    layz_point at, before;
    if (layz_to_local(n, event->position, &at)) e.position = at;
    if (layz_to_local(n, event->origin, &at)) e.origin = at;
    if ((event->kind == layz_event_drag || event->kind == layz_event_pinch) &&
        layz_to_local(n, layz__sub(event->position, event->delta), &before)) e.delta = layz__sub(e.position, before);
    n->vtable->handle_event(n, userdata, &e);
}

// the ids of the nodes from n up that handle (handles bit) up to the first
// that stops (stop bit), into out (at most max_chain; those without ids
// left out)
static layz_u32 layz__chain(const layz_api * const api, const layz_node * n, const layz_events handles, const layz_events stop, layz_u32 * const out)
{
    layz_u32 count = 0;
    for (; n != LAYZ_NULL; n = n->parent)
    {
        if ((n->events & handles) != 0u && n->id != 0u && count < api->options.max_chain) out[count++] = n->id;
        if ((n->events & stop) != 0u) break;
    }
    return count;
}

// the first node from n up (with an id) that handles, unless stopped first
static layz_node * layz__nearest(layz_node * n, const layz_events handles, const layz_events stop)
{
    for (; n != LAYZ_NULL; n = n->parent)
    {
        if ((n->events & handles) != 0u && n->id != 0u) return n;
        if ((n->events & stop) != 0u) break;
    }
    return LAYZ_NULL;
}

static layz_bool layz__has(const layz_u32 * const ids, const layz_u32 n, const layz_u32 id)
{
    for (layz_u32 i = 0; i < n; i++)
    {
        if (ids[i] == id) return layz_true;
    }
    return layz_false;
}

// each node of ids (found in root's tree) told event
static void layz__tell_ids(layz_node * const root, const layz_u32 * const ids, const layz_u32 n, void * const userdata, const layz_event * const event)
{
    for (layz_u32 i = 0; i < n; i++)
    {
        layz_node * const node = layz__find(root, ids[i]);
        if (node != LAYZ_NULL) layz__tell(node, userdata, event);
    }
}

// Scroll by delta, up from n: each handler its part (a clipping one what its
// range has room for), until it's used up or stopped. The first handler
// with an id that took some (for momentum) into taker; whether any was taken.
static layz_bool layz__scroll(layz_node * n, layz_event event, const layz_point delta, void * const userdata, layz_u32 * const taker)
{
    layz_point left = delta;
    layz_bool took = layz_false;
    event.kind = layz_event_scroll;
    for (; n != LAYZ_NULL && (left.x != 0.0f || left.y != 0.0f); n = n->parent)
    {
        if ((n->events & layz_events_scroll) != 0u)
        {
            layz_point take = left;
            if (n->clip != layz_clip_none)
            {
                const layz_point m = layz_scroll_min(n);
                take.x = layz__clips(n, 0) ? layz__min(0.0f, layz__max(n->scroll.x + left.x, m.x)) - n->scroll.x : 0.0f;
                take.y = layz__clips(n, 1) ? layz__min(0.0f, layz__max(n->scroll.y + left.y, m.y)) - n->scroll.y : 0.0f;
            }
            if (take.x != 0.0f || take.y != 0.0f)
            {
                event.delta = take;
                layz__tell(n, userdata, &event);
                if (!took && taker != LAYZ_NULL && n->id != 0u) *taker = n->id;
                took = layz_true;
            }
            left.x -= take.x;
            left.y -= take.y;
        }
        if ((n->events & layz_events_scroll_stop) != 0u) break;
    }
    return took;
}

// the nearest scrollbar from n up (with an id and a container)
static layz_node * layz__scrollbar_at(layz_node * n)
{
    for (; n != LAYZ_NULL; n = n->parent)
    {
        if (n->scrollbar != LAYZ_NULL && n->scrollbar->of != LAYZ_NULL && n->id != 0u) return n;
    }
    return LAYZ_NULL;
}

// a scrollbar's thumb along its axis: its length, its track's room for it
// to move, and how far its container scrolls (as a positive range)
static void layz__thumb(const layz_node * const bar, float * const length, float * const room, float * const range)
{
    const layz_node * const c = bar->scrollbar->of;
    const int a = bar->scrollbar->axis == layz_direction_column ? 1 : 0;
    const float track = layz__at(bar->bounds.max, a) - layz__at(bar->bounds.min, a);
    const float view = layz__at(c->bounds.max, a) - layz__at(c->bounds.min, a);
    const float content = layz__at(c->content_size, a);
    *range = layz__max(content - view, 0.0f);
    *length = *range > 0.0f ? layz__min(track, layz__max(bar->scrollbar->thumb_min, track * view / content)) : track;
    *room = layz__max(track - *length, 0.0f);
}

LAYZ_EXPORT layz_bounds layz_scrollbar_thumb(const layz_node * const bar)
{
    layz_bounds b = bar->bounds;
    if (bar->scrollbar == LAYZ_NULL || bar->scrollbar->of == LAYZ_NULL) return b;
    float length, room, range;
    layz__thumb(bar, &length, &room, &range);
    const int a = bar->scrollbar->axis == layz_direction_column ? 1 : 0;
    const float at = range > 0.0f ? room * layz__min(1.0f, layz__max(0.0f, -layz__at(bar->scrollbar->of->scroll, a) / range)) : 0.0f;
    if (a == 0)
    {
        b.min.x += at;
        b.max.x = b.min.x + length;
    }
    else
    {
        b.min.y += at;
        b.max.y = b.min.y + length;
    }
    return b;
}


LAYZ_INLINE float layz__length(const layz_point p) { return LAYZ_SQRT(p.x * p.x + p.y * p.y); }

static layz_event layz__event_for(const layz__pointer * const p, const layz_point position, layz_node * const target)
{
    layz_event e;
    LAYZ_MEMSET(&e, 0, sizeof(e));
    e.finger = p->finger;
    e.mods = p->mods;
    e.button = p->finger == LAYZ_MOUSE ? (layz_button)layz_button_left : 0u;
    e.position = position;
    e.origin = p->start;
    e.scale = 1.0f;
    e.target = target;
    return e;
}

// a press (the mouse's left button, or a finger) at position
static void layz__pointer_down(layz_api * const api, layz_node * const root, layz__pointer * const p, const layz_point position, void * const userdata)
{
    const layz_bool mouse = p->finger == LAYZ_MOUSE;
    api->fling_id = 0u;
    p->active = layz_true;
    p->mode = LAYZ__POINTER_PRESS;
    p->start = p->last = position;
    p->held = p->idle = 0.0f;
    p->long_pressed = layz_false;
    p->velocity = layz__point(0.0f, 0.0f);
    p->chain_n = 0u;
    p->drag_id = p->scroll_id = p->held_id = 0u;
    layz_node * const target = layz_hit(root, position);
    layz_event e = layz__event_for(p, position, target);

    // on a scrollbar: its thumb held, or a page toward the press
    layz_node * const bar = layz__scrollbar_at(target);
    if (bar != LAYZ_NULL)
    {
        const layz_bounds thumb = layz_scrollbar_thumb(bar);
        p->drag_id = bar->id;
        if (layz__holds(thumb, position))
        {
            p->mode = LAYZ__POINTER_THUMB;
            return;
        }
        p->mode = LAYZ__POINTER_NONE;
        layz_node * const c = bar->scrollbar->of;
        const int a = bar->scrollbar->axis == layz_direction_column ? 1 : 0;
        const float view = layz__at(c->bounds.max, a) - layz__at(c->bounds.min, a) - layz__pad(c, a);
        const float page = layz__at(position, a) < layz__at(thumb.min, a) ? view : -view;
        layz__scroll(c, e, a == 0 ? layz__point(page, 0.0f) : layz__point(0.0f, page), userdata, LAYZ_NULL);
        return;
    }

    layz__focus_at(api, root, target, userdata);
    p->chain_n = layz__chain(api, target, mouse ? layz_events_click : layz_events_tap, mouse ? layz_events_click_stop : layz_events_tap_stop, p->chain);
    e.kind = layz_event_press;
    layz__tell_ids(root, p->chain, p->chain_n, userdata, &e);
    const layz_node * const draggable = layz__nearest(target, layz_events_drag, layz_events_drag_stop);
    const layz_node * const held = draggable == LAYZ_NULL ? layz__nearest(target, layz_events_drag_held, layz_events_drag_stop) : LAYZ_NULL;
    p->drag_id = draggable != LAYZ_NULL ? draggable->id : mouse && held != LAYZ_NULL ? held->id : 0u;
    p->held_id = !mouse && held != LAYZ_NULL ? held->id : 0u;
}

// a pointer moved to position (dt since its last)
static void layz__pointer_move(layz_api * const api, layz_node * const root, layz__pointer * const p, const layz_point position, const float dt, void * const userdata)
{
    const layz_point delta = layz__sub(position, p->last);
    if (delta.x == 0.0f && delta.y == 0.0f) return;
    p->last = position;
    p->idle = 0.0f;
    if (dt > 0.0f)
    {
        p->velocity.x = 0.5f * p->velocity.x + 0.5f * delta.x / dt;
        p->velocity.y = 0.5f * p->velocity.y + 0.5f * delta.y / dt;
    }
    layz_event e = layz__event_for(p, position, LAYZ_NULL);
    switch (p->mode)
    {
        case LAYZ__POINTER_PRESS:
        {
            if (layz__length(layz__sub(position, p->start)) <= api->options.slop) return;
            // a drag now, no click or tap
            e.target = layz_hit(root, position);
            e.kind = layz_event_cancel;
            layz__tell_ids(root, p->chain, p->chain_n, userdata, &e);
            p->chain_n = 0u;
            // (a finger long pressed: its drag_held node's drag)
            if (p->long_pressed && p->held_id != 0u) p->drag_id = p->held_id;
            layz_node * const draggable = layz__find(root, p->drag_id);
            if (draggable != LAYZ_NULL)
            {
                p->mode = LAYZ__POINTER_DRAG;
                e.kind = layz_event_drag;
                e.phase = layz_phase_begin;
                e.delta = layz__sub(position, p->start);
                layz__tell(draggable, userdata, &e);
            }
            else if (p->finger != LAYZ_MOUSE)
            {
                // a finger's content follows it
                p->mode = LAYZ__POINTER_SCROLL;
                layz__scroll(layz_hit(root, p->start), e, layz__sub(position, p->start), userdata, &p->scroll_id);
            }
            else p->mode = LAYZ__POINTER_NONE;
        } break;
        case LAYZ__POINTER_DRAG:
        {
            layz_node * const draggable = layz__find(root, p->drag_id);
            if (draggable == LAYZ_NULL) return;
            e.target = layz_hit(root, position);
            e.kind = layz_event_drag;
            e.phase = layz_phase_move;
            e.delta = delta;
            layz__tell(draggable, userdata, &e);
        } break;
        case LAYZ__POINTER_SCROLL:
            layz__scroll(layz_hit(root, p->start), e, delta, userdata, &p->scroll_id);
            break;
        case LAYZ__POINTER_THUMB:
        {
            // the content by as much as the thumb follows the pointer
            const layz_node * const bar = layz__find(root, p->drag_id);
            if (bar == LAYZ_NULL || bar->scrollbar == LAYZ_NULL || bar->scrollbar->of == LAYZ_NULL) return;
            float length, room, range;
            layz__thumb(bar, &length, &room, &range);
            if (!(room > 0.0f)) return;
            const int a = bar->scrollbar->axis == layz_direction_column ? 1 : 0;
            const float d = -layz__at(delta, a) * range / room;
            layz__scroll(bar->scrollbar->of, e, a == 0 ? layz__point(d, 0.0f) : layz__point(0.0f, d), userdata, &p->scroll_id);
        } break;
        default: break;
    }
}

// momentum from a pointer let go while scrolling (its velocity in scroll)
static void layz__fling(layz_api * const api, const layz_u32 id, const layz_point velocity)
{
    if (id == 0u || layz__length(velocity) < api->options.min_speed) return;
    api->fling_id = id;
    api->fling = velocity;
}

// a pointer let go at position
static void layz__pointer_up(layz_api * const api, layz_node * const root, layz__pointer * const p, const layz_point position, void * const userdata)
{
    const layz_bool mouse = p->finger == LAYZ_MOUSE;
    layz_node * const target = layz_hit(root, position);
    layz_event e = layz__event_for(p, position, target);
    // a finger still a while has no speed left
    if (p->idle > 0.1f) p->velocity = layz__point(0.0f, 0.0f);
    switch (p->mode)
    {
        case LAYZ__POINTER_PRESS:
        {
            e.kind = layz_event_release;
            layz__tell_ids(root, p->chain, p->chain_n, userdata, &e);
            if (p->long_pressed) break;
            layz_u32 * const under = api->scratch[1];
            const layz_u32 under_n = layz__chain(api, target, mouse ? layz_events_click : layz_events_tap, mouse ? layz_events_click_stop : layz_events_tap_stop, under);
            e.kind = mouse ? layz_event_click : layz_event_tap;
            layz__clicks(api, root, p->chain, p->chain_n, under, under_n, e, mouse ? (layz_u32)layz_button_left : 0u, userdata);
        } break;
        case LAYZ__POINTER_DRAG:
        {
            layz_node * const draggable = layz__find(root, p->drag_id);
            if (draggable == LAYZ_NULL) break;
            e.kind = layz_event_drag;
            e.phase = layz_phase_end;
            layz__tell(draggable, userdata, &e);
        } break;
        case LAYZ__POINTER_SCROLL:
            layz__fling(api, p->scroll_id, p->velocity);
            break;
        case LAYZ__POINTER_THUMB:
        {
            const layz_node * const bar = layz__find(root, p->drag_id);
            if (bar == LAYZ_NULL || bar->scrollbar == LAYZ_NULL || bar->scrollbar->of == LAYZ_NULL) break;
            float length, room, range;
            layz__thumb(bar, &length, &room, &range);
            if (!(room > 0.0f)) break;
            const int a = bar->scrollbar->axis == layz_direction_column ? 1 : 0;
            const float v = -layz__at(p->velocity, a) * range / room;
            layz__fling(api, p->scroll_id, a == 0 ? layz__point(v, 0.0f) : layz__point(0.0f, v));
        } break;
        default: break;
    }
    p->active = layz_false;
    p->chain_n = 0u;
}

// two fingers: their pinch's center and spread
static void layz__pinch_measure(const layz_api * const api, layz_point * const center, float * const distance)
{
    const layz__pointer * const a = &api->pointers[api->pinch_a];
    const layz__pointer * const b = &api->pointers[api->pinch_b];
    *center = layz__point(0.5f * (a->last.x + b->last.x), 0.5f * (a->last.y + b->last.y));
    *distance = layz__length(layz__sub(a->last, b->last));
}

// a second finger down: the two a pinch (their presses, drags and scrolls
// ended), its handler the nearest pinch node between them
static void layz__pinch_begin(layz_api * const api, layz_node * const root, const layz_u32 a, const layz_u32 b, void * const userdata)
{
    const layz_u32 both[2] = { a, b };
    for (int k = 0; k < 2; k++)
    {
        layz__pointer * const p = &api->pointers[both[k]];
        layz_event e = layz__event_for(p, p->last, LAYZ_NULL);
        if (p->mode == LAYZ__POINTER_PRESS && p->chain_n > 0u)
        {
            e.kind = layz_event_cancel;
            layz__tell_ids(root, p->chain, p->chain_n, userdata, &e);
        }
        if (p->mode == LAYZ__POINTER_DRAG)
        {
            layz_node * const draggable = layz__find(root, p->drag_id);
            e.kind = layz_event_drag;
            e.phase = layz_phase_end;
            if (draggable != LAYZ_NULL) layz__tell(draggable, userdata, &e);
        }
        p->chain_n = 0u;
        p->mode = LAYZ__POINTER_PINCH;
    }
    api->pinching = layz_true;
    api->pinch_a = a;
    api->pinch_b = b;
    layz__pinch_measure(api, &api->pinch_center, &api->pinch_distance);
    layz_node * const target = layz_hit(root, api->pinch_center);
    layz_node * const pinch = layz__nearest(target, layz_events_pinch, layz_events_pinch_stop);
    api->pinch_id = pinch != LAYZ_NULL ? pinch->id : 0u;
    if (pinch == LAYZ_NULL) return;
    layz_event e = layz__event_for(&api->pointers[a], api->pinch_center, target);
    e.kind = layz_event_pinch;
    e.phase = layz_phase_begin;
    layz__tell(pinch, userdata, &e);
}

// the pinch's fingers moved: its handler told, or else their center's move
// scrolls
static void layz__pinch_move(layz_api * const api, layz_node * const root, void * const userdata)
{
    layz_point center;
    float distance;
    layz__pinch_measure(api, &center, &distance);
    const layz_point delta = layz__sub(center, api->pinch_center);
    const float scale = api->pinch_distance > 0.0f ? distance / api->pinch_distance : 1.0f;
    layz__pointer * const a = &api->pointers[api->pinch_a];
    layz_node * const target = layz_hit(root, center);
    layz_event e = layz__event_for(a, center, target);
    api->pinch_center = center;
    layz_node * const pinch = layz__find(root, api->pinch_id);
    if (pinch != LAYZ_NULL)
    {
        e.kind = layz_event_pinch;
        e.phase = layz_phase_move;
        e.delta = delta;
        e.scale = scale;
        layz__tell(pinch, userdata, &e);
    }
    else if (delta.x != 0.0f || delta.y != 0.0f)
    {
        layz__scroll(target, e, delta, userdata, LAYZ_NULL);
    }
}

static void layz__pinch_end(layz_api * const api, layz_node * const root, void * const userdata)
{
    layz_point center;
    float distance;
    layz__pinch_measure(api, &center, &distance);
    layz_node * const pinch = layz__find(root, api->pinch_id);
    if (pinch != LAYZ_NULL)
    {
        layz_event e = layz__event_for(&api->pointers[api->pinch_a], center, layz_hit(root, center));
        e.kind = layz_event_pinch;
        e.phase = layz_phase_end;
        e.scale = api->pinch_distance > 0.0f ? distance / api->pinch_distance : 1.0f;
        layz__tell(pinch, userdata, &e);
    }
    // the finger left behind does nothing more
    api->pointers[api->pinch_a].mode = LAYZ__POINTER_NONE;
    api->pointers[api->pinch_b].mode = LAYZ__POINTER_NONE;
    api->pinching = layz_false;
    api->pinch_id = 0u;
}

static const layz_touch * layz__touch_of(const layz_input * const input, const layz_u32 finger)
{
    for (layz_u32 i = 0; i < input->touches_n; i++)
    {
        if (input->touches[i].finger == finger && input->touches[i].down) return &input->touches[i];
    }
    return LAYZ_NULL;
}

// the fingers: those lifted, moved, then put down (a second one a pinch)
static void layz__touches(layz_api * const api, layz_node * const root, const layz_input * const input, const float dt, void * const userdata)
{
    layz__pointer * const ps = api->pointers;
    for (layz_u32 i = 1; i <= api->options.max_touches; i++)
    {
        if (!ps[i].active) continue;
        const layz_touch * const t = layz__touch_of(input, ps[i].finger);
        if (t != LAYZ_NULL)
        {
            if (ps[i].mode == LAYZ__POINTER_PINCH) ps[i].last = t->position;
            else layz__pointer_move(api, root, &ps[i], t->position, dt, userdata);
            continue;
        }
        if (api->pinching && (i == api->pinch_a || i == api->pinch_b)) layz__pinch_end(api, root, userdata);
        layz__pointer_up(api, root, &ps[i], ps[i].last, userdata);
    }
    if (api->pinching) layz__pinch_move(api, root, userdata);

    for (layz_u32 k = 0; k < input->touches_n; k++)
    {
        const layz_touch * const t = &input->touches[k];
        if (!t->down) continue;
        layz_bool known = layz_false;
        layz_u32 free_slot = 0u, others = 0u, other = 0u;
        for (layz_u32 i = 1; i <= api->options.max_touches; i++)
        {
            if (!ps[i].active)
            {
                if (free_slot == 0u) free_slot = i;
                continue;
            }
            if (ps[i].finger == t->finger) known = layz_true;
            others++;
            other = i;
        }
        if (known || free_slot == 0u) continue;
        ps[free_slot].finger = t->finger;
        if (others == 0u)
        {
            layz__pointer_down(api, root, &ps[free_slot], t->position, userdata);
            continue;
        }
        // a second finger pinches with the first (if it's free to); more
        // do nothing
        ps[free_slot].active = layz_true;
        ps[free_slot].start = ps[free_slot].last = t->position;
        ps[free_slot].mode = LAYZ__POINTER_NONE;
        ps[free_slot].chain_n = 0u;
        const layz_u32 mode = ps[other].mode;
        if (others == 1u && !api->pinching && mode != LAYZ__POINTER_THUMB && mode != LAYZ__POINTER_NONE)
        {
            layz__pinch_begin(api, root, other, free_slot, userdata);
        }
    }

    // long presses: a finger held still
    for (layz_u32 i = 1; i <= api->options.max_touches; i++)
    {
        layz__pointer * const p = &ps[i];
        if (!p->active) continue;
        p->idle += dt;
        if (p->mode != LAYZ__POINTER_PRESS || p->long_pressed) continue;
        p->held += dt;
        if (p->held < api->options.long_press) continue;
        p->long_pressed = layz_true;
        layz_event e = layz__event_for(p, p->last, layz_hit(root, p->last));
        e.kind = layz_event_long_press;
        layz__tell_ids(root, p->chain, p->chain_n, userdata, &e);
    }
}

// the mouse: hover, its left button (presses, drags, scrollbars), its other
// buttons (press, release, click), its wheel
static void layz__mouse(layz_api * const api, layz_node * const root, const layz_input * const input, const float dt, void * const userdata)
{
    const layz_point position = input->mouse;
    layz_node * const target = layz_hit(root, position);
    layz_event event;
    LAYZ_MEMSET(&event, 0, sizeof(event));
    event.finger = LAYZ_MOUSE;
    event.position = event.origin = position;
    event.scale = 1.0f;
    event.target = target;

    // hover: who left (innermost first), then who entered (outermost first)
    layz_u32 * const hovered = api->scratch[0];
    const layz_u32 hovered_n = layz__chain(api, target, layz_events_hover, layz_events_hover_stop, hovered);
    event.kind = layz_event_leave;
    for (layz_u32 i = 0; i < api->hovered_n; i++)
    {
        if (!layz__has(hovered, hovered_n, api->hovered[i])) layz__tell_ids(root, &api->hovered[i], 1u, userdata, &event);
    }
    event.kind = layz_event_enter;
    for (layz_u32 i = hovered_n; i-- > 0u;)
    {
        if (!layz__has(api->hovered, api->hovered_n, hovered[i])) layz__tell_ids(root, &hovered[i], 1u, userdata, &event);
    }
    // (the new ones kept: the arrays swapped)
    api->scratch[0] = api->hovered;
    api->hovered = hovered;
    api->hovered_n = hovered_n;

    // the left button: followed as a pointer
    layz__pointer * const left = &api->pointers[0];
    left->finger = LAYZ_MOUSE;
    const layz_bool down = (input->buttons & layz_button_left) != 0u;
    if (left->active)
    {
        left->idle += dt;
        layz__pointer_move(api, root, left, position, dt, userdata);
        if (!down) layz__pointer_up(api, root, left, position, userdata);
    }
    else if (down)
    {
        layz__pointer_down(api, root, left, position, userdata);
    }

    // the right and middle buttons: press, release, click
    for (layz_u32 b = 0; b < 2u; b++)
    {
        const layz_button button = (layz_button)(layz_button_right << b);
        const layz_bool was = (api->buttons & button) != 0u;
        const layz_bool is = (input->buttons & button) != 0u;
        if (was == is) continue;
        event.button = button;
        if (is)
        {
            layz__focus_at(api, root, target, userdata);
            api->pressed_n[b] = layz__chain(api, target, layz_events_click, layz_events_click_stop, api->pressed[b]);
            event.kind = layz_event_press;
            layz__tell_ids(root, api->pressed[b], api->pressed_n[b], userdata, &event);
            continue;
        }
        layz_u32 * const under = api->scratch[1];
        const layz_u32 under_n = layz__chain(api, target, layz_events_click, layz_events_click_stop, under);
        event.kind = layz_event_release;
        layz__tell_ids(root, api->pressed[b], api->pressed_n[b], userdata, &event);
        event.kind = layz_event_click;
        layz__clicks(api, root, api->pressed[b], api->pressed_n[b], under, under_n, event, button, userdata);
        api->pressed_n[b] = 0u;
    }
    api->buttons = input->buttons;
    api->mouse = position;

    // the wheel: scroll now, or momentum (toward the scroll handler under it)
    if (target == LAYZ_NULL || (input->wheel.x == 0.0f && input->wheel.y == 0.0f)) return;
    event.button = 0u;
    if (!api->options.wheel_momentum)
    {
        layz__scroll(target, event, input->wheel, userdata, LAYZ_NULL);
        return;
    }
    const layz_node * const into = layz__nearest(target, layz_events_scroll, layz_events_scroll_stop);
    if (into == LAYZ_NULL) return;
    if (api->fling_id != into->id) api->fling = layz__point(0.0f, 0.0f);
    api->fling_id = into->id;
    // (its distance, slowing at friction, about the wheel's)
    api->fling.x += input->wheel.x * api->options.friction;
    api->fling.y += input->wheel.y * api->options.friction;
}

// momentum: its container scrolled by its velocity, slowing; stopped at its
// limit or below min_speed
static void layz__momentum(layz_api * const api, layz_node * const root, const float dt, void * const userdata)
{
    if (api->fling_id == 0u || !(dt > 0.0f)) return;
    layz_node * const into = layz__find(root, api->fling_id);
    const layz_point v = api->fling;
    if (into == LAYZ_NULL || layz__length(v) < api->options.min_speed)
    {
        api->fling_id = 0u;
        return;
    }
    layz_event e;
    LAYZ_MEMSET(&e, 0, sizeof(e));
    e.finger = LAYZ_MOUSE;
    e.scale = 1.0f;
    e.position = e.origin = layz__point(0.5f * (into->bounds.min.x + into->bounds.max.x), 0.5f * (into->bounds.min.y + into->bounds.max.y));
    e.target = into;
    if (!layz__scroll(into, e, layz__point(v.x * dt, v.y * dt), userdata, LAYZ_NULL))
    {
        api->fling_id = 0u;
        return;
    }
    const float keep = 1.0f - layz__min(1.0f, api->options.friction * dt);
    api->fling = layz__point(v.x * keep, v.y * keep);
}


// a click's count: the last one's + 1 when it's on the same node (first),
// of the same kind (button or tap), soon and close, else 1
static layz_u32 layz__count_click(layz_api * const api, const layz_u32 id, const layz_point at, const layz_u32 kind)
{
    const layz_bool again = id == api->click_id && kind == api->click_kind &&
        api->time - api->click_time <= api->options.double_click &&
        layz__length(layz__sub(at, api->click_at)) <= api->options.slop;
    api->clicks = again ? api->clicks + 1u : 1u;
    api->click_id = id;
    api->click_time = api->time;
    api->click_at = at;
    api->click_kind = kind;
    return api->clicks;
}

// a press's clicks (those of its chain still under it at release), counted
static void layz__clicks(layz_api * const api, layz_node * const root, const layz_u32 * const chain, const layz_u32 chain_n,
    const layz_u32 * const under, const layz_u32 under_n, layz_event e, const layz_u32 kind, void * const userdata)
{
    layz_bool counted = layz_false;
    for (layz_u32 i = 0; i < chain_n; i++)
    {
        if (!layz__has(under, under_n, chain[i])) continue;
        if (!counted)
        {
            e.clicks = layz__count_click(api, chain[i], e.position, kind);
            counted = layz_true;
        }
        layz__tell_ids(root, &chain[i], 1u, userdata, &e);
    }
}

LAYZ_EXPORT layz_u32 layz_focused(const layz_api * const api)
{
    return api != LAYZ_NULL ? api->focused : 0u;
}

LAYZ_EXPORT void layz_focus(layz_api * const api, layz_node * const root, const layz_u32 id, void * const userdata)
{
    if (api == LAYZ_NULL || root == LAYZ_NULL || api->focused == id) return;
    layz_event e;
    LAYZ_MEMSET(&e, 0, sizeof(e));
    e.finger = LAYZ_MOUSE;
    e.scale = 1.0f;
    layz_node * const old = layz__find(root, api->focused);
    api->focused = id;
    if (old != LAYZ_NULL)
    {
        e.kind = layz_event_blur;
        e.target = old;
        layz__tell(old, userdata, &e);
    }
    layz_node * const now = layz__find(root, id);
    if (now != LAYZ_NULL)
    {
        e.kind = layz_event_focus;
        e.target = now;
        layz__tell(now, userdata, &e);
    }
}

// the focusable node a press on target focuses (none: 0)
static void layz__focus_at(layz_api * const api, layz_node * const root, layz_node * const target, void * const userdata)
{
    const layz_node * const n = layz__nearest(target, layz_events_focus, layz_events_none);
    layz_focus(api, root, n != LAYZ_NULL ? n->id : 0u, userdata);
}

LAYZ_INLINE layz_bool layz__focusable(const layz_node * const n)
{
    return (n->events & layz_events_focus) != 0u && n->id != 0u;
}

// the focusable node after (or before) the focused one in the tree,
// wrapping (none focused: the first, or the last)
static layz_node * layz__tab(layz_api * const api, layz_node * const root, const layz_bool back)
{
    layz_node * first = LAYZ_NULL, * last = LAYZ_NULL, * before = LAYZ_NULL, * after = LAYZ_NULL;
    layz_bool seen = layz_false;
    for (layz_node * n = root; n != LAYZ_NULL; n = layz__next_pre(n, root, layz_false))
    {
        if (n->id != 0u && n->id == api->focused)
        {
            seen = layz_true;
            continue;
        }
        if (!layz__focusable(n)) continue;
        if (first == LAYZ_NULL) first = n;
        last = n;
        if (!seen) before = n;
        else if (after == LAYZ_NULL) after = n;
    }
    if (!seen) return back ? last : first;
    if (back) return before != LAYZ_NULL ? before : last;
    return after != LAYZ_NULL ? after : first;
}

// the keys: each up from the focused node; Tab, unstopped, moves focus
static void layz__keys(layz_api * const api, layz_node * const root, const layz_input * const input, void * const userdata)
{
    for (layz_u32 k = 0; k < input->keys_n; k++)
    {
        const layz_key * const key = &input->keys[k];
        layz_node * const focused = layz__find(root, api->focused);
        layz_bool stopped = layz_false;
        if (focused != LAYZ_NULL)
        {
            layz_event e;
            LAYZ_MEMSET(&e, 0, sizeof(e));
            e.kind = layz_event_key;
            e.finger = LAYZ_MOUSE;
            e.scale = 1.0f;
            e.key = key->key;
            e.mods = key->mods;
            e.action = key->action;
            e.codepoint = key->codepoint;
            e.target = focused;
            for (layz_node * n = focused; n != LAYZ_NULL; n = n->parent)
            {
                if ((n->events & layz_events_key) != 0u) layz__tell(n, userdata, &e);
                if ((n->events & layz_events_key_stop) != 0u)
                {
                    stopped = layz_true;
                    break;
                }
            }
        }
        if (stopped || key->key != LAYZ_KEY_TAB || key->action == layz_key_release) continue;
        layz_node * const next = layz__tab(api, root, (key->mods & LAYZ_MOD_SHIFT) != 0u);
        if (next == LAYZ_NULL) continue;
        layz_focus(api, root, next->id, userdata);
        layz_scroll_into_view(next, userdata);
    }
}

LAYZ_EXPORT void layz_scroll_into_view(layz_node * const node, void * const userdata)
{
    if (node == LAYZ_NULL) return;
    layz_bounds r = node->bounds;
    layz_event e;
    LAYZ_MEMSET(&e, 0, sizeof(e));
    e.kind = layz_event_scroll;
    e.finger = LAYZ_MOUSE;
    e.scale = 1.0f;
    e.target = node;
    for (layz_node * a = node->parent; a != LAYZ_NULL; a = a->parent)
    {
        if (a->clip == layz_clip_none) continue;
        const layz_point m = layz_scroll_min(a);
        float d[2] = { 0.0f, 0.0f };
        for (int axis = 0; axis < 2; axis++)
        {
            if (!layz__clips(a, axis)) continue;
            const float lo = layz__at(a->bounds.min, axis) + layz__pad_start(a, axis);
            const float hi = layz__at(a->bounds.max, axis) - (layz__pad(a, axis) - layz__pad_start(a, axis));
            const float r0 = layz__at(r.min, axis), r1 = layz__at(r.max, axis);
            float want = 0.0f;
            // its start in view first (it's bigger than the view: its start)
            if (r1 > hi) want = hi - r1;
            if (r0 + want < lo) want = lo - r0;
            const float s = layz__at(a->scroll, axis);
            d[axis] = layz__min(0.0f, layz__max(s + want, layz__at(m, axis))) - s;
        }
        if (d[0] == 0.0f && d[1] == 0.0f) continue;
        r.min.x += d[0], r.max.x += d[0];
        r.min.y += d[1], r.max.y += d[1];
        if ((a->events & layz_events_scroll) != 0u)
        {
            e.delta = layz__point(d[0], d[1]);
            layz__tell(a, userdata, &e);
        }
    }
}

LAYZ_EXPORT layz_result layz_update(layz_api * const api, layz_node * const root, const layz_input * const input, const float dt, void * const userdata)
{
    if (api == LAYZ_NULL || root == LAYZ_NULL || input == LAYZ_NULL || (input->touches_n > 0u && input->touches == LAYZ_NULL) ||
        (input->keys_n > 0u && input->keys == LAYZ_NULL)) return layz_error;
    const float step = dt > 0.0f ? dt : 0.0f;
    api->time += step;
    for (layz_u32 i = 0; i <= api->options.max_touches; i++) api->pointers[i].mods = input->mods;
    // the focused node gone from the tree: no focus
    if (api->focused != 0u && layz__find(root, api->focused) == LAYZ_NULL) api->focused = 0u;
    layz__mouse(api, root, input, step, userdata);
    layz__touches(api, root, input, step, userdata);
    layz__momentum(api, root, step, userdata);
    layz__keys(api, root, input, userdata);
    return layz_ok;
}

#endif // LAYZ_IMPLEMENTED
#endif // LAYZ_IMPLEMENTATION

#ifndef LAYZ_LICENSE
#define LAYZ_LICENSE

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

#endif // LAYZ_LICENSE
