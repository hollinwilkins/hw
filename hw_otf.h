// Copyright (C) 2026 Hollin Wilkins
// SPDX-License-Identifier: Zlib

#ifndef HWOTF_H
#define HWOTF_H

/*

hw_otf.h v0.1.0 - TrueType and OpenType font tables, with variable fonts
by Hollin Wilkins

SECURITY
    This library provides no security guarantees whatsoever. Reads are bounds checked against
    the font's bytes, but malformed fonts are not otherwise defended against.

WHAT DOES THIS LIBRARY DO?
    Reads the parts of a font a renderer needs: glyph outlines, boxes and advances, the
    character map and names. Variable fonts are supported: axes and named instances (fvar),
    coordinate normalization (avar), outline deltas (gvar and CFF2 blends) and advance
    deltas (HVAR).

    Shaping is left to a shaper (kb_text_shape.h, HarfBuzz, ...); hinting is not supported.

FEATURES
    -   no C runtime requirements and no allocations: the font reads the caller's bytes
    -   font collections (.ttc)
    -   TrueType outlines (glyf), simple and composite, with gvar variations and IUP
    -   variation coordinates normalized through fvar and avar (version 1 segment maps)
    -   advances from hmtx, varied by HVAR, or by gvar's phantom points without HVAR
    -   CFF (including CID-keyed) and CFF2 outlines, CFF2 varied with blend
    -   cmap formats 0, 4, 6 and 12

VARIATIONS
    Functions taking `coords` take normalized coordinates, one per axis, in [-1, 1] with
    0 at the default (see hwotf_normalize). NULL means the default instance. hwotf_normalize
    gives the same coordinates as kb_text_shape.h's kbts_NormalizeVariationVector (its F2DOT14
    output divided by 16384), so outlines vary exactly like the shaping.

MEMORY
    Glyph points are evaluated into a buffer the caller provides. Functions that need one take
    `buffer_len, buffer, required_size`; call with a NULL buffer to get the required size
    (hwotf_alloc), or size one buffer for every glyph of a font with hwotf_font_buffer_size.

ERRORS
    Every function that can fail returns an hwotf_result.
        -   hwotf_ok            -   success
        -   hwotf_error         -   malformed font, glyph out of range, ...
        -   hwotf_alloc         -   retry with a buffer of at least `required_size`
        -   hwotf_unsupported   -   valid, but not supported (glyph points of a CFF font, ...)

API DOCUMENTATION

    FONTS

        hwotf_u32 hwotf_font_count(const void * data, hwotf_size size)
            Fonts in a collection, 1 for a single font, 0 when it isn't a font.

        hwotf_result hwotf_font_init(hwotf_font * font, const void * data, hwotf_size size, hwotf_u32 index)
            Reads font `index` of `data`. `data` must outlive the font.

        hwotf_metrics hwotf_font_metrics(const hwotf_font * font)
            Units per em, hhea's ascender, descender and line gap, and the font's box.

        hwotf_result hwotf_font_name(const hwotf_font * font, hwotf_u16 name_id, hwotf_u16 platform_id,
            hwotf_u16 encoding_id, hwotf_u16 language_id, const hwotf_u8 ** string, hwotf_u32 * length)
            The raw string of a name record (UTF-16BE for the Windows and Unicode platforms).

        hwotf_u32 hwotf_glyph_index(const hwotf_font * font, hwotf_u32 codepoint)
            The glyph for `codepoint`, 0 (.notdef) if the font has none.

    VARIATIONS

        hwotf_u32 hwotf_axis_count(const hwotf_font * font)
        hwotf_result hwotf_get_axis(const hwotf_font * font, hwotf_u32 index, hwotf_axis * axis)
        hwotf_u32 hwotf_instance_count(const hwotf_font * font)
        hwotf_result hwotf_get_instance(const hwotf_font * font, hwotf_u32 index, hwotf_instance * instance,
            float * user_coords)
            Axes and named instances. `user_coords` (axis count floats, may be NULL) gets the
            instance's coordinates in user units, ready for hwotf_normalize.

        void hwotf_normalize(const hwotf_font * font, const float * user_coords, float * coords)
            User-unit coordinates (e.g. wght 650) to normalized ones: clamped to the axis,
            mapped through avar, and rounded to F2DOT14.

    GLYPHS

        hwotf_size hwotf_font_buffer_size(const hwotf_font * font)
            A buffer size for any glyph of the font, from maxp (fonts with wrong maxp
            values still get hwotf_alloc and the size they need).

        hwotf_result hwotf_glyph_points(const hwotf_font * font, const float * coords, hwotf_u32 glyph,
            hwotf_size buffer_len, void * buffer, hwotf_size * required_size, hwotf_points * points)
            The glyph's points, composites resolved, variations applied, in font units. The
            points live in `buffer`. On-curve flags follow TrueType: two off-curve points in a
            row have an implied on-curve point between them. TrueType outlines only: CFF and
            CFF2 fonts return hwotf_unsupported (use hwotf_glyph_outline).

        hwotf_result hwotf_glyph_outline(const hwotf_font * font, const float * coords, hwotf_u32 glyph,
            const hwotf_sink * sink, hwotf_size buffer_len, void * buffer, hwotf_size * required_size)
            The glyph's outline as path commands: move_to, line_to, quad_to (TrueType) or
            cubic_to (CFF, CFF2), close. CFF and CFF2 outlines need no buffer.

        hwotf_result hwotf_glyph_box(const hwotf_font * font, const float * coords, hwotf_u32 glyph,
            hwotf_size buffer_len, void * buffer, hwotf_size * required_size, hwotf_box * box)
            The box of the glyph's points (control points included). TrueType's default instance
            reads glyf's box; neither it nor CFF needs a buffer.

        hwotf_result hwotf_glyph_advance(const hwotf_font * font, const float * coords, hwotf_u32 glyph,
            hwotf_size buffer_len, void * buffer, hwotf_size * required_size, float * advance)
            The horizontal advance. Needs a buffer only for a varied font without HVAR.

COMPILING & LINKING
    This library requires C99 or later.

    In one C/C++ file that includes this file, do this:
        #define HWOTF_IMPLEMENTATION
    before the include, that will create the implementation in that file.

    #define HWOTF_STATIC to declare all of the functions static.
    #define HWOTF_NO_CRT to not include the C standard library headers.
    #define HWOTF_MAX_COMPONENT_DEPTH (default 16) to limit composite glyph nesting.

EXAMPLES
    hwotf_font font;
    if (hwotf_font_init(&font, data, size, 0) != hwotf_ok) return;

    float user[HWOTF_MAX_AXES] = {0}, coords[HWOTF_MAX_AXES];
    for (hwotf_u32 i = 0; i < hwotf_axis_count(&font); i++)
    {
        hwotf_axis axis;
        hwotf_get_axis(&font, i, &axis);
        user[i] = axis.tag == HWOTF_TAG('w', 'g', 'h', 't') ? 650.0f : axis.def;
    }
    hwotf_normalize(&font, user, coords);

    hwotf_size size = hwotf_font_buffer_size(&font);
    void * buffer = malloc(size);
    hwotf_sink sink = { .user = path, .move_to = move_to, .line_to = line_to, .quad_to = quad_to,
        .cubic_to = cubic_to, .close = close };
    hwotf_result result = hwotf_glyph_outline(&font, coords, hwotf_glyph_index(&font, 'g'), &sink, size, buffer, &size);
    if (result == hwotf_alloc) { buffer = realloc(buffer, size); ... retry ... }
*/

#ifndef HWOTF_NO_CRT
#   include <stddef.h>
#   include <stdint.h>
#   include <stdbool.h>
#   ifndef hwotf_size
#       define hwotf_size size_t
#   endif
#   ifndef hwotf_u8
#       define hwotf_u8 uint8_t
#   endif
#   ifndef hwotf_u16
#       define hwotf_u16 uint16_t
#   endif
#   ifndef hwotf_i16
#       define hwotf_i16 int16_t
#   endif
#   ifndef hwotf_u32
#       define hwotf_u32 uint32_t
#   endif
#   ifndef hwotf_i32
#       define hwotf_i32 int32_t
#   endif
#   ifndef hwotf_bool
#       define hwotf_bool bool
#   endif
#   ifndef hwotf_true
#       define hwotf_true true
#   endif
#   ifndef hwotf_false
#       define hwotf_false false
#   endif
#   ifndef HWOTF_NULL
#       define HWOTF_NULL NULL
#   endif
#else
#   ifndef hwotf_size
#      if defined(__SIZE_TYPE__)
#          define hwotf_size __SIZE_TYPE__
#      elif defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || defined(_M_ARM64)
#          define hwotf_size unsigned long long
#      else
#          define hwotf_size unsigned int
#      endif
#   endif
#   ifndef hwotf_u8
#       define hwotf_u8 unsigned char
#   endif
#   ifndef hwotf_u16
#       define hwotf_u16 unsigned short
#   endif
#   ifndef hwotf_i16
#       define hwotf_i16 short
#   endif
#   ifndef hwotf_u32
#       define hwotf_u32 unsigned
#   endif
#   ifndef hwotf_i32
#       define hwotf_i32 int
#   endif
#   ifndef hwotf_bool
#       define hwotf_bool int
#   endif
#   ifndef hwotf_true
#       define hwotf_true 1
#   endif
#   ifndef hwotf_false
#       define hwotf_false 0
#   endif
#   ifndef HWOTF_NULL
#       define HWOTF_NULL 0
#   endif
#endif

#ifndef HWOTF_EXPORT
#   ifdef HWOTF_STATIC
#       define HWOTF_EXPORT static
#   else
#       ifdef __cplusplus
#           define HWOTF_EXPORT extern "C"
#       else
#           define HWOTF_EXPORT extern
#       endif
#   endif
#endif

#ifndef HWOTF_MAX_COMPONENT_DEPTH
#   define HWOTF_MAX_COMPONENT_DEPTH 16
#endif

// fvar allows more, but no font in practice has more axes
#define HWOTF_MAX_AXES 64

#define HWOTF_TAG(a, b, c, d) (((hwotf_u32)(a) << 24) | ((hwotf_u32)(b) << 16) | ((hwotf_u32)(c) << 8) | (hwotf_u32)(d))

typedef enum hwotf_result
{
    hwotf_ok = 0,
    hwotf_error,
    hwotf_alloc,
    hwotf_unsupported,
} hwotf_result;

typedef enum hwotf_outlines
{
    hwotf_outlines_none = 0,
    hwotf_outlines_glyf,
    hwotf_outlines_cff,
    hwotf_outlines_cff2,
} hwotf_outlines;

typedef struct hwotf_table
{
    hwotf_u32 offset;
    hwotf_u32 length;
} hwotf_table;

typedef struct hwotf_font
{
    const hwotf_u8 * data;
    hwotf_size size;
    hwotf_outlines outlines;
    hwotf_u16 units_per_em;
    hwotf_u16 glyph_count;
    hwotf_u16 hmetric_count;
    hwotf_u16 axis_count;
    hwotf_bool loca_long;
    hwotf_u32 cmap_subtable;
    hwotf_table head, maxp, hhea, hmtx, loca, glyf, cmap, name, fvar, avar, gvar, hvar, cff, cff2;
    // CFF and CFF2: absolute offsets, 0 when absent
    hwotf_u32 cff_charstrings;
    hwotf_u32 cff_gsubrs;
    hwotf_u32 cff_private;
    hwotf_u32 cff_private_end;
    hwotf_u32 cff_fdarray;
    hwotf_u32 cff_fdselect;
    hwotf_u32 cff_vstore;
} hwotf_font;

typedef struct hwotf_box
{
    float x0, y0, x1, y1;
} hwotf_box;

typedef struct hwotf_metrics
{
    hwotf_u16 units_per_em;
    float ascender;
    float descender;
    float line_gap;
    hwotf_box box;
} hwotf_metrics;

typedef struct hwotf_axis
{
    hwotf_u32 tag;
    float min;
    float def;
    float max;
    hwotf_u16 flags;    // 0x1: hidden
    hwotf_u16 name_id;
} hwotf_axis;

typedef struct hwotf_instance
{
    hwotf_u16 subfamily_name_id;
    hwotf_u16 postscript_name_id;   // 0xFFFF: none
    hwotf_u16 flags;
} hwotf_instance;

typedef struct hwotf_points
{
    hwotf_u32 point_count;
    hwotf_u32 contour_count;
    float * x;
    float * y;
    hwotf_u8 * on_curve;
    hwotf_u32 * contour_ends;  // the last point of each contour
    // phantom points: [0].x is the left side bearing point, [1].x - [0].x the advance
    float phantom_x[4];
    float phantom_y[4];
} hwotf_points;

typedef struct hwotf_sink
{
    void * user;
    void (*move_to)(void * user, float x, float y);
    void (*line_to)(void * user, float x, float y);
    void (*quad_to)(void * user, float cx, float cy, float x, float y);
    // CFF and CFF2 outlines only
    void (*cubic_to)(void * user, float c1x, float c1y, float c2x, float c2y, float x, float y);
    void (*close)(void * user);
} hwotf_sink;

HWOTF_EXPORT hwotf_u32 hwotf_font_count(const void * data, hwotf_size size);
HWOTF_EXPORT hwotf_result hwotf_font_init(hwotf_font * font, const void * data, hwotf_size size, hwotf_u32 index);
HWOTF_EXPORT hwotf_metrics hwotf_font_metrics(const hwotf_font * font);
HWOTF_EXPORT hwotf_result hwotf_font_name(const hwotf_font * font, hwotf_u16 name_id, hwotf_u16 platform_id,
    hwotf_u16 encoding_id, hwotf_u16 language_id, const hwotf_u8 ** string, hwotf_u32 * length);
HWOTF_EXPORT hwotf_u32 hwotf_glyph_index(const hwotf_font * font, hwotf_u32 codepoint);

HWOTF_EXPORT hwotf_u32 hwotf_axis_count(const hwotf_font * font);
HWOTF_EXPORT hwotf_result hwotf_get_axis(const hwotf_font * font, hwotf_u32 index, hwotf_axis * axis);
HWOTF_EXPORT hwotf_u32 hwotf_instance_count(const hwotf_font * font);
HWOTF_EXPORT hwotf_result hwotf_get_instance(const hwotf_font * font, hwotf_u32 index, hwotf_instance * instance, float * user_coords);
HWOTF_EXPORT void hwotf_normalize(const hwotf_font * font, const float * user_coords, float * coords);

HWOTF_EXPORT hwotf_size hwotf_font_buffer_size(const hwotf_font * font);
HWOTF_EXPORT hwotf_result hwotf_glyph_points(const hwotf_font * font, const float * coords, hwotf_u32 glyph,
    hwotf_size buffer_len, void * buffer, hwotf_size * required_size, hwotf_points * points);
HWOTF_EXPORT hwotf_result hwotf_glyph_outline(const hwotf_font * font, const float * coords, hwotf_u32 glyph,
    const hwotf_sink * sink, hwotf_size buffer_len, void * buffer, hwotf_size * required_size);
HWOTF_EXPORT hwotf_result hwotf_glyph_box(const hwotf_font * font, const float * coords, hwotf_u32 glyph,
    hwotf_size buffer_len, void * buffer, hwotf_size * required_size, hwotf_box * box);
HWOTF_EXPORT hwotf_result hwotf_glyph_advance(const hwotf_font * font, const float * coords, hwotf_u32 glyph,
    hwotf_size buffer_len, void * buffer, hwotf_size * required_size, float * advance);

#endif // HWOTF_H

#ifdef HWOTF_IMPLEMENTATION
#ifndef HWOTF_IMPLEMENTATION_DONE
#define HWOTF_IMPLEMENTATION_DONE

/************************************* reading *************************************/

static hwotf_u32 hwotf__u8(const hwotf_font * f, hwotf_size o)
{
    return o < f->size ? f->data[o] : 0u;
}

static hwotf_u32 hwotf__u16(const hwotf_font * f, hwotf_size o)
{
    return o + 2u <= f->size ? ((hwotf_u32)f->data[o] << 8) | f->data[o + 1u] : 0u;
}

static hwotf_i32 hwotf__i16(const hwotf_font * f, hwotf_size o)
{
    return (hwotf_i16)(hwotf_u16)hwotf__u16(f, o);
}

static hwotf_u32 hwotf__u32(const hwotf_font * f, hwotf_size o)
{
    return o + 4u <= f->size
        ? ((hwotf_u32)f->data[o] << 24) | ((hwotf_u32)f->data[o + 1u] << 16) | ((hwotf_u32)f->data[o + 2u] << 8) | f->data[o + 3u]
        : 0u;
}

static hwotf_i32 hwotf__i32(const hwotf_font * f, hwotf_size o)
{
    return (hwotf_i32)hwotf__u32(f, o);
}

static float hwotf__f2dot14(const hwotf_font * f, hwotf_size o)
{
    return (float)hwotf__i16(f, o) / 16384.0f;
}

static float hwotf__fixed(const hwotf_font * f, hwotf_size o)
{
    return (float)hwotf__i32(f, o) / 65536.0f;
}

static hwotf_bool hwotf__in(const hwotf_font * f, hwotf_size o, hwotf_size n)
{
    return o <= f->size && n <= f->size - o;
}

/************************************* fonts *************************************/

#define HWOTF__COLLECTION HWOTF_TAG('t', 't', 'c', 'f')

static hwotf_bool hwotf__cff_init(hwotf_font * f);

HWOTF_EXPORT hwotf_u32 hwotf_font_count(const void * data, hwotf_size size)
{
    const hwotf_font f = { .data = (const hwotf_u8 *)data, .size = size };
    if (size < 12u) return 0u;
    const hwotf_u32 version = hwotf__u32(&f, 0);
    if (version == HWOTF__COLLECTION) return hwotf__u32(&f, 8);
    if (version == 0x00010000u || version == HWOTF_TAG('O', 'T', 'T', 'O') || version == HWOTF_TAG('t', 'r', 'u', 'e')) return 1u;
    return 0u;
}

static hwotf_table hwotf__find_table(const hwotf_font * f, hwotf_u32 directory, hwotf_u32 tag)
{
    const hwotf_u32 count = hwotf__u16(f, directory + 4u);
    for (hwotf_u32 i = 0; i < count; i++)
    {
        const hwotf_size record = directory + 12u + 16u * i;
        if (hwotf__u32(f, record) != tag) continue;
        hwotf_table table = { .offset = hwotf__u32(f, record + 8u), .length = hwotf__u32(f, record + 12u) };
        if (!hwotf__in(f, table.offset, table.length)) table = (hwotf_table){ 0 };
        return table;
    }
    return (hwotf_table){ 0 };
}

static hwotf_u32 hwotf__cmap_subtable(const hwotf_font * f)
{
    if (f->cmap.length == 0u) return 0u;
    const hwotf_u32 count = hwotf__u16(f, f->cmap.offset + 2u);
    hwotf_u32 best = 0u, best_rank = 0u;
    for (hwotf_u32 i = 0; i < count; i++)
    {
        const hwotf_size record = f->cmap.offset + 4u + 8u * i;
        const hwotf_u32 platform = hwotf__u16(f, record), encoding = hwotf__u16(f, record + 2u);
        const hwotf_u32 offset = f->cmap.offset + hwotf__u32(f, record + 4u);
        const hwotf_u32 format = hwotf__u16(f, offset);
        if (format != 0u && format != 4u && format != 6u && format != 12u) continue;
        hwotf_u32 rank = 1u;
        if ((platform == 3u && encoding == 1u) || platform == 0u) rank = 2u;
        if ((platform == 3u && encoding == 10u) || (platform == 0u && (encoding == 4u || encoding == 6u))) rank = 3u;
        if (format == 12u && rank >= 2u) rank += 1u;
        if (rank > best_rank) { best = offset; best_rank = rank; }
    }
    return best;
}

HWOTF_EXPORT hwotf_result hwotf_font_init(hwotf_font * font, const void * data, hwotf_size size, hwotf_u32 index)
{
    if (font == HWOTF_NULL || data == HWOTF_NULL) return hwotf_error;
    *font = (hwotf_font){ .data = (const hwotf_u8 *)data, .size = size };
    const hwotf_u32 count = hwotf_font_count(data, size);
    if (index >= count) return hwotf_error;
    const hwotf_u32 directory = hwotf__u32(font, 0) == HWOTF__COLLECTION ? hwotf__u32(font, 12u + 4u * index) : 0u;
    if (!hwotf__in(font, directory, 12u + 16u * hwotf__u16(font, directory + 4u))) return hwotf_error;

    font->head = hwotf__find_table(font, directory, HWOTF_TAG('h', 'e', 'a', 'd'));
    font->maxp = hwotf__find_table(font, directory, HWOTF_TAG('m', 'a', 'x', 'p'));
    font->hhea = hwotf__find_table(font, directory, HWOTF_TAG('h', 'h', 'e', 'a'));
    font->hmtx = hwotf__find_table(font, directory, HWOTF_TAG('h', 'm', 't', 'x'));
    font->loca = hwotf__find_table(font, directory, HWOTF_TAG('l', 'o', 'c', 'a'));
    font->glyf = hwotf__find_table(font, directory, HWOTF_TAG('g', 'l', 'y', 'f'));
    font->cmap = hwotf__find_table(font, directory, HWOTF_TAG('c', 'm', 'a', 'p'));
    font->name = hwotf__find_table(font, directory, HWOTF_TAG('n', 'a', 'm', 'e'));
    font->fvar = hwotf__find_table(font, directory, HWOTF_TAG('f', 'v', 'a', 'r'));
    font->avar = hwotf__find_table(font, directory, HWOTF_TAG('a', 'v', 'a', 'r'));
    font->gvar = hwotf__find_table(font, directory, HWOTF_TAG('g', 'v', 'a', 'r'));
    font->hvar = hwotf__find_table(font, directory, HWOTF_TAG('H', 'V', 'A', 'R'));
    font->cff = hwotf__find_table(font, directory, HWOTF_TAG('C', 'F', 'F', ' '));
    font->cff2 = hwotf__find_table(font, directory, HWOTF_TAG('C', 'F', 'F', '2'));

    if (font->head.length < 54u || font->maxp.length < 6u) return hwotf_error;
    font->units_per_em = (hwotf_u16)hwotf__u16(font, font->head.offset + 18u);
    font->loca_long = hwotf__i16(font, font->head.offset + 50u) != 0;
    font->glyph_count = (hwotf_u16)hwotf__u16(font, font->maxp.offset + 4u);
    if (font->hhea.length >= 36u) font->hmetric_count = (hwotf_u16)hwotf__u16(font, font->hhea.offset + 34u);
    if (font->hmtx.length < 4u * (hwotf_u32)font->hmetric_count) font->hmetric_count = (hwotf_u16)(font->hmtx.length / 4u);

    if (font->fvar.length >= 16u)
    {
        font->axis_count = (hwotf_u16)hwotf__u16(font, font->fvar.offset + 8u);
        if (font->axis_count > HWOTF_MAX_AXES) font->axis_count = 0;
    }

    if (font->glyf.length > 0u && font->loca.length > 0u)
    {
        font->outlines = hwotf_outlines_glyf;
        const hwotf_u32 entry = font->loca_long ? 4u : 2u;
        if (font->loca.length / entry < (hwotf_u32)font->glyph_count + 1u) return hwotf_error;
    }
    else if (font->cff2.length > 0u) font->outlines = hwotf_outlines_cff2;
    else if (font->cff.length > 0u) font->outlines = hwotf_outlines_cff;
    if ((font->outlines == hwotf_outlines_cff || font->outlines == hwotf_outlines_cff2) && !hwotf__cff_init(font))
    {
        font->outlines = hwotf_outlines_none;
    }

    font->cmap_subtable = hwotf__cmap_subtable(font);
    return hwotf_ok;
}

HWOTF_EXPORT hwotf_metrics hwotf_font_metrics(const hwotf_font * font)
{
    hwotf_metrics metrics = { .units_per_em = font->units_per_em };
    const hwotf_u32 head = font->head.offset;
    metrics.box = (hwotf_box){
        (float)hwotf__i16(font, head + 36u), (float)hwotf__i16(font, head + 38u),
        (float)hwotf__i16(font, head + 40u), (float)hwotf__i16(font, head + 42u),
    };
    if (font->hhea.length >= 36u)
    {
        metrics.ascender = (float)hwotf__i16(font, font->hhea.offset + 4u);
        metrics.descender = (float)hwotf__i16(font, font->hhea.offset + 6u);
        metrics.line_gap = (float)hwotf__i16(font, font->hhea.offset + 8u);
    }
    return metrics;
}

HWOTF_EXPORT hwotf_result hwotf_font_name(const hwotf_font * font, hwotf_u16 name_id, hwotf_u16 platform_id,
    hwotf_u16 encoding_id, hwotf_u16 language_id, const hwotf_u8 ** string, hwotf_u32 * length)
{
    if (font->name.length < 6u) return hwotf_error;
    const hwotf_u32 base = font->name.offset;
    const hwotf_u32 count = hwotf__u16(font, base + 2u);
    const hwotf_u32 storage = base + hwotf__u16(font, base + 4u);
    for (hwotf_u32 i = 0; i < count; i++)
    {
        const hwotf_size record = base + 6u + 12u * i;
        if (hwotf__u16(font, record) != platform_id || hwotf__u16(font, record + 2u) != encoding_id) continue;
        if (hwotf__u16(font, record + 4u) != language_id || hwotf__u16(font, record + 6u) != name_id) continue;
        const hwotf_u32 len = hwotf__u16(font, record + 8u);
        const hwotf_u32 offset = storage + hwotf__u16(font, record + 10u);
        if (!hwotf__in(font, offset, len)) return hwotf_error;
        *string = font->data + offset;
        *length = len;
        return hwotf_ok;
    }
    return hwotf_error;
}

HWOTF_EXPORT hwotf_u32 hwotf_glyph_index(const hwotf_font * font, hwotf_u32 codepoint)
{
    const hwotf_u32 t = font->cmap_subtable;
    if (t == 0u) return 0u;
    const hwotf_u32 format = hwotf__u16(font, t);
    hwotf_u32 glyph = 0u;
    if (format == 0u)
    {
        if (codepoint < 256u) glyph = hwotf__u8(font, t + 6u + codepoint);
    }
    else if (format == 6u)
    {
        const hwotf_u32 first = hwotf__u16(font, t + 6u), count = hwotf__u16(font, t + 8u);
        if (codepoint >= first && codepoint - first < count) glyph = hwotf__u16(font, t + 10u + 2u * (codepoint - first));
    }
    else if (format == 4u)
    {
        if (codepoint > 0xFFFFu) return 0u;
        const hwotf_u32 segments = hwotf__u16(font, t + 6u) / 2u;
        const hwotf_u32 ends = t + 14u, starts = ends + 2u * segments + 2u;
        const hwotf_u32 deltas = starts + 2u * segments, ranges = deltas + 2u * segments;
        hwotf_u32 lo = 0u, hi = segments;
        while (lo < hi)
        {
            const hwotf_u32 mid = (lo + hi) / 2u;
            if (hwotf__u16(font, ends + 2u * mid) < codepoint) lo = mid + 1u;
            else hi = mid;
        }
        if (lo >= segments) return 0u;
        const hwotf_u32 start = hwotf__u16(font, starts + 2u * lo);
        if (codepoint < start) return 0u;
        const hwotf_u32 delta = hwotf__u16(font, deltas + 2u * lo);
        const hwotf_u32 range = hwotf__u16(font, ranges + 2u * lo);
        if (range == 0u) glyph = (codepoint + delta) & 0xFFFFu;
        else
        {
            glyph = hwotf__u16(font, ranges + 2u * lo + range + 2u * (codepoint - start));
            if (glyph != 0u) glyph = (glyph + delta) & 0xFFFFu;
        }
    }
    else if (format == 12u)
    {
        const hwotf_u32 groups = hwotf__u32(font, t + 12u);
        hwotf_u32 lo = 0u, hi = groups;
        while (lo < hi)
        {
            const hwotf_u32 mid = lo + (hi - lo) / 2u;
            const hwotf_size group = t + 16u + 12u * (hwotf_size)mid;
            const hwotf_u32 start = hwotf__u32(font, group), end = hwotf__u32(font, group + 4u);
            if (codepoint < start) hi = mid;
            else if (codepoint > end) lo = mid + 1u;
            else { glyph = hwotf__u32(font, group + 8u) + (codepoint - start); break; }
        }
    }
    return glyph < font->glyph_count ? glyph : 0u;
}

/************************************* variations *************************************/

HWOTF_EXPORT hwotf_u32 hwotf_axis_count(const hwotf_font * font)
{
    return font->axis_count;
}

HWOTF_EXPORT hwotf_result hwotf_get_axis(const hwotf_font * font, hwotf_u32 index, hwotf_axis * axis)
{
    if (index >= font->axis_count) return hwotf_error;
    const hwotf_u32 fvar = font->fvar.offset;
    const hwotf_size a = fvar + hwotf__u16(font, fvar + 4u) + (hwotf_size)hwotf__u16(font, fvar + 10u) * index;
    *axis = (hwotf_axis){
        .tag = hwotf__u32(font, a),
        .min = hwotf__fixed(font, a + 4u),
        .def = hwotf__fixed(font, a + 8u),
        .max = hwotf__fixed(font, a + 12u),
        .flags = (hwotf_u16)hwotf__u16(font, a + 16u),
        .name_id = (hwotf_u16)hwotf__u16(font, a + 18u),
    };
    return hwotf_ok;
}

HWOTF_EXPORT hwotf_u32 hwotf_instance_count(const hwotf_font * font)
{
    return font->axis_count > 0u ? hwotf__u16(font, font->fvar.offset + 12u) : 0u;
}

HWOTF_EXPORT hwotf_result hwotf_get_instance(const hwotf_font * font, hwotf_u32 index, hwotf_instance * instance, float * user_coords)
{
    if (index >= hwotf_instance_count(font)) return hwotf_error;
    const hwotf_u32 fvar = font->fvar.offset;
    const hwotf_u32 axes = font->axis_count;
    const hwotf_u32 size = hwotf__u16(font, fvar + 14u);
    const hwotf_size first = fvar + hwotf__u16(font, fvar + 4u) + (hwotf_size)hwotf__u16(font, fvar + 10u) * axes;
    const hwotf_size i = first + (hwotf_size)size * index;
    instance->subfamily_name_id = (hwotf_u16)hwotf__u16(font, i);
    instance->flags = (hwotf_u16)hwotf__u16(font, i + 2u);
    instance->postscript_name_id = size >= 4u * axes + 6u ? (hwotf_u16)hwotf__u16(font, i + 4u + 4u * axes) : 0xFFFFu;
    if (user_coords != HWOTF_NULL)
    {
        for (hwotf_u32 a = 0; a < axes; a++) user_coords[a] = hwotf__fixed(font, i + 4u + 4u * a);
    }
    return hwotf_ok;
}

static hwotf_i32 hwotf__floor(float v)
{
    hwotf_i32 i = (hwotf_i32)v;
    if ((float)i > v) i--;
    return i;
}

// 16.16 to 2.14, rounding like HarfBuzz
static hwotf_i32 hwotf__fixed_to_f2dot14(hwotf_i32 v)
{
    return (v + 2) >> 2;
}

// Matches kb_text_shape.h's kbts_NormalizeVariationVector (and HarfBuzz), so outlines vary
// with the same coordinates as the shaping: normalized in 16.16, avar interpolated in 16.16.
HWOTF_EXPORT void hwotf_normalize(const hwotf_font * font, const float * user_coords, float * coords)
{
    const hwotf_u32 axes = font->axis_count;
    const hwotf_bool avar = font->avar.length >= 8u && hwotf__u16(font, font->avar.offset + 6u) == axes;
    hwotf_size map = font->avar.offset + 8u;
    for (hwotf_u32 a = 0; a < axes; a++)
    {
        hwotf_axis axis;
        hwotf_get_axis(font, a, &axis);
        float v = user_coords[a];
        if (v < axis.min) v = axis.min;
        if (v > axis.max) v = axis.max;
        float n = 0.0f;
        if (v < axis.def) n = -(axis.def - v) / (axis.def - axis.min);
        else if (v > axis.def) n = (v - axis.def) / (axis.max - axis.def);
        n = (float)hwotf__floor(n * 65536.0f + 0.5f) / 65536.0f;
        hwotf_i32 fixed = hwotf__fixed_to_f2dot14((hwotf_i32)(n * 65536.0f));

        const hwotf_u32 count = avar ? hwotf__u16(font, map) : 0u;
        if (count > 0u)
        {
            float from0 = (float)hwotf__i16(font, map + 2u) / 16384.0f;
            float to0 = (float)hwotf__i16(font, map + 4u) / 16384.0f;
            for (hwotf_u32 i = 1; i < count; i++)
            {
                const float from1 = (float)hwotf__i16(font, map + 2u + 4u * i) / 16384.0f;
                const float to1 = (float)hwotf__i16(font, map + 4u + 4u * i) / 16384.0f;
                if (from1 >= n)
                {
                    const float mapped = to0 + (to1 - to0) * ((n - from0) / (from1 - from0));
                    fixed = hwotf__fixed_to_f2dot14(hwotf__floor(mapped * 65536.0f + 0.5f));
                    break;
                }
                from0 = from1;
                to0 = to1;
            }
        }
        if (avar) map += 2u + 4u * (hwotf_size)count;
        coords[a] = (float)fixed / 16384.0f;
    }
}

static hwotf_bool hwotf__varied(const hwotf_font * f, const float * coords)
{
    if (coords == HWOTF_NULL) return hwotf_false;
    for (hwotf_u32 a = 0; a < f->axis_count; a++)
    {
        if (coords[a] != 0.0f) return hwotf_true;
    }
    return hwotf_false;
}

// one axis of a tuple or region; `explicit_region` is an intermediate region or an IVS region
static float hwotf__axis_scalar(float v, float start, float peak, float end, hwotf_bool explicit_region)
{
    if (peak == 0.0f || v == peak) return 1.0f;
    if (!explicit_region)
    {
        start = peak < 0.0f ? peak : 0.0f;
        end = peak > 0.0f ? peak : 0.0f;
    }
    else if (start > peak || peak > end || (start < 0.0f && end > 0.0f)) return 1.0f;
    if (v <= start || v >= end) return 0.0f;
    return v < peak ? (v - start) / (peak - start) : (end - v) / (end - peak);
}

// a VariationRegionList region's scalar at coords
static float hwotf__region_scalar(const hwotf_font * f, hwotf_size regions, hwotf_u32 region, const float * coords)
{
    const hwotf_u32 axes = hwotf__u16(f, regions);
    const hwotf_size axis_record = regions + 4u + 6u * (hwotf_size)axes * region;
    float scalar = 1.0f;
    for (hwotf_u32 a = 0; a < axes && scalar != 0.0f; a++)
    {
        const float v = a < f->axis_count ? coords[a] : 0.0f;
        scalar *= hwotf__axis_scalar(v,
            hwotf__f2dot14(f, axis_record + 6u * a),
            hwotf__f2dot14(f, axis_record + 6u * a + 2u),
            hwotf__f2dot14(f, axis_record + 6u * a + 4u), hwotf_true);
    }
    return scalar;
}

static float hwotf__item_delta(const hwotf_font * f, hwotf_size store, hwotf_u32 outer, hwotf_u32 inner, const float * coords)
{
    if (hwotf__u16(f, store) != 1u) return 0.0f;
    const hwotf_size regions = store + hwotf__u32(f, store + 2u);
    const hwotf_u32 data_count = hwotf__u16(f, store + 6u);
    if (outer >= data_count) return 0.0f;
    const hwotf_size data = store + hwotf__u32(f, store + 8u + 4u * outer);
    const hwotf_u32 item_count = hwotf__u16(f, data);
    if (inner >= item_count) return 0.0f;
    const hwotf_u32 word_bits = hwotf__u16(f, data + 2u);
    const hwotf_u32 region_count = hwotf__u16(f, data + 4u);
    const hwotf_bool long_words = (word_bits & 0x8000u) != 0u;
    hwotf_u32 words = word_bits & 0x7FFFu;
    if (words > region_count) words = region_count;
    const hwotf_size row_size = long_words ? 4u * words + 2u * (region_count - words) : 2u * words + (region_count - words);
    hwotf_size row = data + 6u + 2u * (hwotf_size)region_count + row_size * inner;

    const hwotf_u32 total_regions = hwotf__u16(f, regions + 2u);
    float sum = 0.0f;
    for (hwotf_u32 r = 0; r < region_count; r++)
    {
        float delta;
        if (r < words)
        {
            delta = long_words ? (float)hwotf__i32(f, row) : (float)hwotf__i16(f, row);
            row += long_words ? 4u : 2u;
        }
        else
        {
            delta = long_words ? (float)hwotf__i16(f, row) : (float)(signed char)hwotf__u8(f, row);
            row += long_words ? 2u : 1u;
        }
        if (delta == 0.0f) continue;
        const hwotf_u32 region = hwotf__u16(f, data + 6u + 2u * r);
        if (region >= total_regions) continue;
        sum += hwotf__region_scalar(f, regions, region, coords) * delta;
    }
    return sum;
}

static void hwotf__delta_map(const hwotf_font * f, hwotf_size map, hwotf_u32 glyph, hwotf_u32 * outer, hwotf_u32 * inner)
{
    const hwotf_u32 format = hwotf__u8(f, map);
    const hwotf_u32 entry_format = hwotf__u8(f, map + 1u);
    const hwotf_u32 count = format == 0u ? hwotf__u16(f, map + 2u) : hwotf__u32(f, map + 2u);
    const hwotf_size entries = map + (format == 0u ? 4u : 6u);
    if (count == 0u) { *outer = 0u; *inner = glyph; return; }
    if (glyph >= count) glyph = count - 1u;
    const hwotf_u32 entry_size = ((entry_format >> 4) & 3u) + 1u;
    const hwotf_u32 inner_bits = (entry_format & 0xFu) + 1u;
    hwotf_u32 v = 0u;
    for (hwotf_u32 b = 0; b < entry_size; b++) v = (v << 8) | hwotf__u8(f, entries + (hwotf_size)entry_size * glyph + b);
    *outer = v >> inner_bits;
    *inner = v & ((1u << inner_bits) - 1u);
}

/************************************* CFF *************************************/

#define HWOTF__CFF_MAX_STACK 513
#define HWOTF__CFF_MAX_DEPTH 10
#define HWOTF__CFF_MAX_REGIONS 256

// operands are floats; out-of-range ones (malformed fonts) become values the reads reject
static hwotf_u32 hwotf__uint(float v)
{
    return v >= 0.0f && v < 4294967040.0f ? (hwotf_u32)v : 0xFFFFFFFFu;
}

static hwotf_i32 hwotf__int(float v)
{
    return v > -1073741824.0f && v < 1073741824.0f ? (hwotf_i32)v : -1073741824;
}

typedef struct hwotf__index
{
    hwotf_u32 count;
    hwotf_u32 off_size;
    hwotf_size offsets;
    hwotf_size data;    // offsets are 1-based from here
    hwotf_size end;
} hwotf__index;

static hwotf_u32 hwotf__index_offset(const hwotf_font * f, const hwotf__index * index, hwotf_u32 i)
{
    hwotf_u32 v = 0u;
    const hwotf_size at = index->offsets + (hwotf_size)index->off_size * i;
    for (hwotf_u32 b = 0; b < index->off_size; b++) v = (v << 8) | hwotf__u8(f, at + b);
    return v;
}

static hwotf__index hwotf__cff_index(const hwotf_font * f, hwotf_size at, hwotf_bool cff2)
{
    hwotf__index index = {0};
    const hwotf_size header = cff2 ? 4u : 2u;
    index.count = cff2 ? hwotf__u32(f, at) : hwotf__u16(f, at);
    if (index.count == 0u) { index.end = at + header; return index; }
    index.off_size = hwotf__u8(f, at + header);
    if (index.off_size < 1u || index.off_size > 4u || index.count > f->size) { index.count = 0u; index.end = at + header; return index; }
    index.offsets = at + header + 1u;
    index.data = index.offsets + (hwotf_size)(index.count + 1u) * index.off_size - 1u;
    index.end = index.data + hwotf__index_offset(f, &index, index.count);
    return index;
}

static hwotf_bool hwotf__index_item(const hwotf_font * f, const hwotf__index * index, hwotf_u32 i, hwotf_size * start, hwotf_size * end)
{
    if (i >= index->count) return hwotf_false;
    *start = index->data + hwotf__index_offset(f, index, i);
    *end = index->data + hwotf__index_offset(f, index, i + 1u);
    return *start <= *end && *end <= f->size;
}

// a DICT operator's operands (two-byte operators as 1200 + the second byte), up to max;
// returns how many it has, 0 when it's absent
static hwotf_u32 hwotf__dict_get(const hwotf_font * f, hwotf_size p, hwotf_size end, hwotf_u32 op, float * out, hwotf_u32 max)
{
    float stack[48];
    hwotf_u32 n = 0u;
    while (p < end)
    {
        const hwotf_u32 b0 = hwotf__u8(f, p);
        float v;
        if (b0 < 28u || b0 == 31u)
        {
            hwotf_u32 o = b0;
            p++;
            if (b0 == 12u) o = 1200u + hwotf__u8(f, p++);
            if (o == op)
            {
                for (hwotf_u32 i = 0; i < n && i < max; i++) out[i] = stack[i];
                return n;
            }
            n = 0u;
            continue;
        }
        if (b0 == 28u) { v = (float)hwotf__i16(f, p + 1u); p += 3u; }
        else if (b0 == 29u) { v = (float)hwotf__i32(f, p + 1u); p += 5u; }
        else if (b0 == 30u)
        {
            // a real: only skipped, the operators read here are integers
            p++;
            for (;;)
            {
                const hwotf_u32 nibbles = hwotf__u8(f, p++);
                if ((nibbles & 0xFu) == 0xFu || (nibbles >> 4) == 0xFu || p >= end) break;
            }
            v = 0.0f;
        }
        else if (b0 <= 246u) { v = (float)((hwotf_i32)b0 - 139); p++; }
        else if (b0 <= 250u) { v = (float)(((hwotf_i32)b0 - 247) * 256 + (hwotf_i32)hwotf__u8(f, p + 1u) + 108); p += 2u; }
        else if (b0 <= 254u) { v = (float)(-((hwotf_i32)b0 - 251) * 256 - (hwotf_i32)hwotf__u8(f, p + 1u) - 108); p += 2u; }
        else return 0u;
        if (n < 48u) stack[n++] = v;
    }
    return 0u;
}

static hwotf_bool hwotf__cff_init(hwotf_font * f)
{
    const hwotf_bool cff2 = f->outlines == hwotf_outlines_cff2;
    const hwotf_size base = cff2 ? f->cff2.offset : f->cff.offset;
    hwotf_size top, top_end, gsubrs;
    if (cff2)
    {
        top = base + hwotf__u8(f, base + 2u);
        top_end = top + hwotf__u16(f, base + 3u);
        gsubrs = top_end;
    }
    else
    {
        const hwotf__index names = hwotf__cff_index(f, base + hwotf__u8(f, base + 2u), hwotf_false);
        const hwotf__index tops = hwotf__cff_index(f, names.end, hwotf_false);
        const hwotf__index strings = hwotf__cff_index(f, tops.end, hwotf_false);
        if (!hwotf__index_item(f, &tops, 0u, &top, &top_end)) return hwotf_false;
        gsubrs = strings.end;
    }
    if (top_end > f->size) return hwotf_false;

    float v[2];
    if (hwotf__dict_get(f, top, top_end, 1206u, v, 1u) > 0u && v[0] != 2.0f) return hwotf_false;
    if (hwotf__dict_get(f, top, top_end, 17u, v, 1u) == 0u) return hwotf_false;
    f->cff_charstrings = (hwotf_u32)(base + (hwotf_size)hwotf__uint(v[0]));
    f->cff_gsubrs = (hwotf_u32)gsubrs;
    if (hwotf__dict_get(f, top, top_end, 1236u, v, 1u) > 0u) f->cff_fdarray = (hwotf_u32)(base + (hwotf_size)hwotf__uint(v[0]));
    if (hwotf__dict_get(f, top, top_end, 1237u, v, 1u) > 0u) f->cff_fdselect = (hwotf_u32)(base + (hwotf_size)hwotf__uint(v[0]));
    if (hwotf__dict_get(f, top, top_end, 18u, v, 2u) >= 2u)
    {
        f->cff_private = (hwotf_u32)(base + (hwotf_size)hwotf__uint(v[1]));
        f->cff_private_end = (hwotf_u32)(f->cff_private + (hwotf_size)hwotf__uint(v[0]));
    }
    // CFF2's vstore: a u16 length, then an ItemVariationStore
    if (cff2 && hwotf__dict_get(f, top, top_end, 24u, v, 1u) > 0u) f->cff_vstore = (hwotf_u32)(base + (hwotf_size)hwotf__uint(v[0]) + 2u);

    const hwotf__index charstrings = hwotf__cff_index(f, f->cff_charstrings, cff2);
    return charstrings.count >= f->glyph_count && charstrings.end <= f->size;
}

static hwotf_u32 hwotf__fd_select(const hwotf_font * f, hwotf_u32 glyph)
{
    const hwotf_size s = f->cff_fdselect;
    const hwotf_u32 format = hwotf__u8(f, s);
    if (format == 0u) return hwotf__u8(f, s + 1u + glyph);
    if (format == 3u || format == 4u)
    {
        const hwotf_bool wide = format == 4u;
        const hwotf_u32 ranges = wide ? hwotf__u32(f, s + 1u) : hwotf__u16(f, s + 1u);
        const hwotf_size first = s + (wide ? 5u : 3u);
        const hwotf_size stride = wide ? 6u : 3u;
        for (hwotf_u32 r = 0; r < ranges; r++)
        {
            const hwotf_size at = first + stride * r;
            const hwotf_u32 next = wide ? hwotf__u32(f, at + stride) : hwotf__u16(f, at + stride);
            if (glyph < next) return wide ? hwotf__u16(f, at + 4u) : hwotf__u8(f, at + 2u);
        }
    }
    return 0u;
}

typedef struct hwotf__cs
{
    const hwotf_font * f;
    const float * coords;
    hwotf_bool cff2;
    const hwotf_sink * sink;    // NULL: the box only
    hwotf_box box;
    hwotf_bool any;
    hwotf__index gsubrs;
    hwotf__index subrs;
    float stack[HWOTF__CFF_MAX_STACK];
    hwotf_u32 sp;
    hwotf_u32 stems;
    float x, y;
    hwotf_bool open;
    hwotf_u32 vsindex;
    hwotf_i32 scalars_for;
    hwotf_u32 regions;
    float scalars[HWOTF__CFF_MAX_REGIONS];
} hwotf__cs;

static void hwotf__cs_point(hwotf__cs * cs, float x, float y)
{
    if (!cs->any || x < cs->box.x0) cs->box.x0 = x;
    if (!cs->any || y < cs->box.y0) cs->box.y0 = y;
    if (!cs->any || x > cs->box.x1) cs->box.x1 = x;
    if (!cs->any || y > cs->box.y1) cs->box.y1 = y;
    cs->any = hwotf_true;
}

static void hwotf__cs_close(hwotf__cs * cs)
{
    if (cs->open && cs->sink != HWOTF_NULL) cs->sink->close(cs->sink->user);
    cs->open = hwotf_false;
}

static void hwotf__cs_move(hwotf__cs * cs, float dx, float dy)
{
    hwotf__cs_close(cs);
    cs->x += dx;
    cs->y += dy;
    if (cs->sink != HWOTF_NULL) cs->sink->move_to(cs->sink->user, cs->x, cs->y);
    cs->open = hwotf_true;
}

static void hwotf__cs_begin(hwotf__cs * cs)
{
    if (!cs->open) hwotf__cs_move(cs, 0.0f, 0.0f);
}

static void hwotf__cs_line(hwotf__cs * cs, float dx, float dy)
{
    hwotf__cs_begin(cs);
    hwotf__cs_point(cs, cs->x, cs->y);
    cs->x += dx;
    cs->y += dy;
    hwotf__cs_point(cs, cs->x, cs->y);
    if (cs->sink != HWOTF_NULL) cs->sink->line_to(cs->sink->user, cs->x, cs->y);
}

static void hwotf__cs_curve(hwotf__cs * cs, float dx1, float dy1, float dx2, float dy2, float dx3, float dy3)
{
    hwotf__cs_begin(cs);
    hwotf__cs_point(cs, cs->x, cs->y);
    const float x1 = cs->x + dx1, y1 = cs->y + dy1;
    const float x2 = x1 + dx2, y2 = y1 + dy2;
    cs->x = x2 + dx3;
    cs->y = y2 + dy3;
    hwotf__cs_point(cs, x1, y1);
    hwotf__cs_point(cs, x2, y2);
    hwotf__cs_point(cs, cs->x, cs->y);
    if (cs->sink != HWOTF_NULL) cs->sink->cubic_to(cs->sink->user, x1, y1, x2, y2, cs->x, cs->y);
}

static hwotf_bool hwotf__cs_scalars(hwotf__cs * cs)
{
    if (cs->scalars_for == (hwotf_i32)cs->vsindex) return hwotf_true;
    const hwotf_font * f = cs->f;
    const hwotf_size store = f->cff_vstore;
    if (store == 0u || hwotf__u16(f, store) != 1u) return hwotf_false;
    const hwotf_size regions = store + hwotf__u32(f, store + 2u);
    if (cs->vsindex >= hwotf__u16(f, store + 6u)) return hwotf_false;
    const hwotf_size data = store + hwotf__u32(f, store + 8u + 4u * cs->vsindex);
    const hwotf_u32 count = hwotf__u16(f, data + 4u);
    if (count > HWOTF__CFF_MAX_REGIONS) return hwotf_false;
    const hwotf_u32 total = hwotf__u16(f, regions + 2u);
    const hwotf_bool varied = cs->coords != HWOTF_NULL;
    for (hwotf_u32 r = 0; r < count; r++)
    {
        const hwotf_u32 region = hwotf__u16(f, data + 6u + 2u * r);
        cs->scalars[r] = varied && region < total ? hwotf__region_scalar(f, regions, region, cs->coords) : 0.0f;
    }
    cs->regions = count;
    cs->scalars_for = (hwotf_i32)cs->vsindex;
    return hwotf_true;
}

static hwotf_u32 hwotf__subr_bias(hwotf_u32 count)
{
    return count < 1240u ? 107u : count < 33900u ? 1131u : 32768u;
}

// runs a charstring (or subroutine); *done once endchar ends the glyph
static hwotf_result hwotf__cs_run(hwotf__cs * cs, hwotf_size p, hwotf_size end, hwotf_u32 depth, hwotf_bool * done)
{
    const hwotf_font * f = cs->f;
    float * s = cs->stack;
    while (p < end)
    {
        const hwotf_u32 b0 = hwotf__u8(f, p);
        if (b0 >= 32u || b0 == 28u)
        {
            float v;
            if (b0 == 28u) { v = (float)hwotf__i16(f, p + 1u); p += 3u; }
            else if (b0 <= 246u) { v = (float)((hwotf_i32)b0 - 139); p++; }
            else if (b0 <= 250u) { v = (float)(((hwotf_i32)b0 - 247) * 256 + (hwotf_i32)hwotf__u8(f, p + 1u) + 108); p += 2u; }
            else if (b0 <= 254u) { v = (float)(-((hwotf_i32)b0 - 251) * 256 - (hwotf_i32)hwotf__u8(f, p + 1u) - 108); p += 2u; }
            else { v = (float)hwotf__i32(f, p + 1u) / 65536.0f; p += 5u; }
            if (cs->sp >= HWOTF__CFF_MAX_STACK) return hwotf_error;
            s[cs->sp++] = v;
            continue;
        }
        p++;
        const hwotf_u32 sp = cs->sp;
        hwotf_bool clear = hwotf_true;
        switch (b0)
        {
            case 1u: case 3u: case 18u: case 23u:
                cs->stems += sp / 2u;
                break;
            case 19u: case 20u:
                cs->stems += sp / 2u;
                p += (cs->stems + 7u) / 8u;
                break;
            case 21u:
                if (sp < 2u) return hwotf_error;
                hwotf__cs_move(cs, s[sp - 2u], s[sp - 1u]);
                break;
            case 22u:
                if (sp < 1u) return hwotf_error;
                hwotf__cs_move(cs, s[sp - 1u], 0.0f);
                break;
            case 4u:
                if (sp < 1u) return hwotf_error;
                hwotf__cs_move(cs, 0.0f, s[sp - 1u]);
                break;
            case 5u:
                for (hwotf_u32 i = 0; i + 1u < sp; i += 2u) hwotf__cs_line(cs, s[i], s[i + 1u]);
                break;
            case 6u: case 7u:
            {
                hwotf_bool horizontal = b0 == 6u;
                for (hwotf_u32 i = 0; i < sp; i++)
                {
                    if (horizontal) hwotf__cs_line(cs, s[i], 0.0f);
                    else hwotf__cs_line(cs, 0.0f, s[i]);
                    horizontal = !horizontal;
                }
            } break;
            case 8u:
                for (hwotf_u32 i = 0; i + 5u < sp; i += 6u) hwotf__cs_curve(cs, s[i], s[i + 1u], s[i + 2u], s[i + 3u], s[i + 4u], s[i + 5u]);
                break;
            case 24u:
            {
                if (sp < 8u) return hwotf_error;
                hwotf_u32 i = 0;
                for (; i + 6u <= sp - 2u; i += 6u) hwotf__cs_curve(cs, s[i], s[i + 1u], s[i + 2u], s[i + 3u], s[i + 4u], s[i + 5u]);
                hwotf__cs_line(cs, s[i], s[i + 1u]);
            } break;
            case 25u:
            {
                if (sp < 8u) return hwotf_error;
                hwotf_u32 i = 0;
                for (; i + 2u <= sp - 6u; i += 2u) hwotf__cs_line(cs, s[i], s[i + 1u]);
                hwotf__cs_curve(cs, s[i], s[i + 1u], s[i + 2u], s[i + 3u], s[i + 4u], s[i + 5u]);
            } break;
            case 26u:
            {
                hwotf_u32 i = 0;
                float dx1 = 0.0f;
                if (sp % 2u) dx1 = s[i++];
                for (; i + 3u < sp; i += 4u)
                {
                    hwotf__cs_curve(cs, dx1, s[i], s[i + 1u], s[i + 2u], 0.0f, s[i + 3u]);
                    dx1 = 0.0f;
                }
            } break;
            case 27u:
            {
                hwotf_u32 i = 0;
                float dy1 = 0.0f;
                if (sp % 2u) dy1 = s[i++];
                for (; i + 3u < sp; i += 4u)
                {
                    hwotf__cs_curve(cs, s[i], dy1, s[i + 1u], s[i + 2u], s[i + 3u], 0.0f);
                    dy1 = 0.0f;
                }
            } break;
            case 30u: case 31u:
            {
                hwotf_bool horizontal = b0 == 31u;
                hwotf_u32 i = 0;
                while (sp - i >= 4u)
                {
                    const hwotf_bool last = sp - i == 5u;
                    const float extra = last ? s[i + 4u] : 0.0f;
                    if (horizontal) hwotf__cs_curve(cs, s[i], 0.0f, s[i + 1u], s[i + 2u], extra, s[i + 3u]);
                    else hwotf__cs_curve(cs, 0.0f, s[i], s[i + 1u], s[i + 2u], s[i + 3u], extra);
                    i += last ? 5u : 4u;
                    horizontal = !horizontal;
                }
            } break;
            case 10u: case 29u:
            {
                if (sp < 1u || depth >= HWOTF__CFF_MAX_DEPTH) return hwotf_error;
                const hwotf__index * subrs = b0 == 10u ? &cs->subrs : &cs->gsubrs;
                const hwotf_i32 index = hwotf__int(s[--cs->sp]) + (hwotf_i32)hwotf__subr_bias(subrs->count);
                hwotf_size start, stop;
                if (index < 0 || !hwotf__index_item(f, subrs, (hwotf_u32)index, &start, &stop)) return hwotf_error;
                const hwotf_result result = hwotf__cs_run(cs, start, stop, depth + 1u, done);
                if (result != hwotf_ok || *done) return result;
                clear = hwotf_false;
            } break;
            case 11u:
                return hwotf_ok;
            case 14u:
                if (cs->cff2) break;
                *done = hwotf_true;
                return hwotf_ok;
            case 15u:
                if (sp < 1u) return hwotf_error;
                cs->vsindex = hwotf__uint(s[sp - 1u]);
                break;
            case 16u:
            {
                if (sp < 1u || !hwotf__cs_scalars(cs)) return hwotf_error;
                const hwotf_u32 n = hwotf__uint(s[sp - 1u]);
                const hwotf_u32 k = cs->regions;
                if ((hwotf_size)n * (k + 1u) > sp - 1u) return hwotf_error;
                const hwotf_u32 first = sp - 1u - n * (k + 1u);
                for (hwotf_u32 i = 0; i < n; i++)
                {
                    float v = s[first + i];
                    const float * deltas = s + first + n + i * k;
                    for (hwotf_u32 j = 0; j < k; j++) v += deltas[j] * cs->scalars[j];
                    s[first + i] = v;
                }
                cs->sp = first + n;
                clear = hwotf_false;
            } break;
            case 12u:
            {
                const hwotf_u32 b1 = hwotf__u8(f, p++);
                if (b1 == 35u && sp >= 13u)
                {
                    hwotf__cs_curve(cs, s[0], s[1], s[2], s[3], s[4], s[5]);
                    hwotf__cs_curve(cs, s[6], s[7], s[8], s[9], s[10], s[11]);
                }
                else if (b1 == 34u && sp >= 7u)
                {
                    hwotf__cs_curve(cs, s[0], 0.0f, s[1], s[2], s[3], 0.0f);
                    hwotf__cs_curve(cs, s[4], 0.0f, s[5], -s[2], s[6], 0.0f);
                }
                else if (b1 == 36u && sp >= 9u)
                {
                    hwotf__cs_curve(cs, s[0], s[1], s[2], s[3], s[4], 0.0f);
                    hwotf__cs_curve(cs, s[5], 0.0f, s[6], s[7], s[8], -(s[1] + s[3] + s[7]));
                }
                else if (b1 == 37u && sp >= 11u)
                {
                    const float dx = s[0] + s[2] + s[4] + s[6] + s[8];
                    const float dy = s[1] + s[3] + s[5] + s[7] + s[9];
                    const hwotf_bool horizontal = (dx < 0.0f ? -dx : dx) > (dy < 0.0f ? -dy : dy);
                    hwotf__cs_curve(cs, s[0], s[1], s[2], s[3], s[4], s[5]);
                    hwotf__cs_curve(cs, s[6], s[7], s[8], s[9], horizontal ? s[10] : -dx, horizontal ? -dy : s[10]);
                }
            } break;
            default:
                break;
        }
        if (clear) cs->sp = 0u;
    }
    return hwotf_ok;
}

// a CFF or CFF2 glyph's outline into sink (NULL: only its box)
static hwotf_result hwotf__cff_glyph(const hwotf_font * f, const float * coords, hwotf_u32 glyph, const hwotf_sink * sink, hwotf_box * box)
{
    const hwotf_bool cff2 = f->outlines == hwotf_outlines_cff2;
    if (glyph >= f->glyph_count || f->cff_charstrings == 0u) return hwotf_error;
    const hwotf__index charstrings = hwotf__cff_index(f, f->cff_charstrings, cff2);
    hwotf_size start, end;
    if (!hwotf__index_item(f, &charstrings, glyph, &start, &end)) return hwotf_error;

    hwotf_size priv = f->cff_private, priv_end = f->cff_private_end;
    if (f->cff_fdarray != 0u)
    {
        const hwotf__index fdarray = hwotf__cff_index(f, f->cff_fdarray, cff2);
        const hwotf_u32 fd = f->cff_fdselect != 0u ? hwotf__fd_select(f, glyph) : 0u;
        hwotf_size dict, dict_end;
        float v[2];
        priv = priv_end = 0u;
        if (hwotf__index_item(f, &fdarray, fd, &dict, &dict_end) && hwotf__dict_get(f, dict, dict_end, 18u, v, 2u) >= 2u)
        {
            const hwotf_size base = cff2 ? f->cff2.offset : f->cff.offset;
            priv = base + (hwotf_size)hwotf__uint(v[1]);
            priv_end = priv + (hwotf_size)hwotf__uint(v[0]);
        }
    }

    hwotf__cs cs = {
        .f = f,
        .coords = hwotf__varied(f, coords) ? coords : HWOTF_NULL,
        .cff2 = cff2,
        .sink = sink,
        .scalars_for = -1,
    };
    cs.gsubrs = hwotf__cff_index(f, f->cff_gsubrs, cff2);
    if (priv != 0u && priv_end <= f->size)
    {
        float v[1];
        if (hwotf__dict_get(f, priv, priv_end, 19u, v, 1u) > 0u) cs.subrs = hwotf__cff_index(f, priv + (hwotf_size)hwotf__uint(v[0]), cff2);
        if (cff2 && hwotf__dict_get(f, priv, priv_end, 22u, v, 1u) > 0u) cs.vsindex = hwotf__uint(v[0]);
    }

    hwotf_bool done = hwotf_false;
    const hwotf_result result = hwotf__cs_run(&cs, start, end, 0u, &done);
    hwotf__cs_close(&cs);
    if (box != HWOTF_NULL) *box = cs.box;
    return result;
}

/************************************* glyphs *************************************/

#define HWOTF__ON_CURVE 0x01u
#define HWOTF__X_SHORT 0x02u
#define HWOTF__Y_SHORT 0x04u
#define HWOTF__REPEAT 0x08u
#define HWOTF__X_SAME 0x10u
#define HWOTF__Y_SAME 0x20u

#define HWOTF__ARG_WORDS 0x0001u
#define HWOTF__ARGS_XY 0x0002u
#define HWOTF__SCALE 0x0008u
#define HWOTF__MORE 0x0020u
#define HWOTF__XY_SCALE 0x0040u
#define HWOTF__TWO_BY_TWO 0x0080u
#define HWOTF__SCALED_OFFSET 0x0800u

static hwotf_size hwotf__align(hwotf_size n)
{
    return (n + 7u) & ~(hwotf_size)7u;
}

static hwotf_bool hwotf__glyph_data(const hwotf_font * f, hwotf_u32 glyph, hwotf_size * offset, hwotf_size * length)
{
    if (glyph >= f->glyph_count) return hwotf_false;
    hwotf_u32 a, b;
    if (f->loca_long)
    {
        a = hwotf__u32(f, f->loca.offset + 4u * glyph);
        b = hwotf__u32(f, f->loca.offset + 4u * glyph + 4u);
    }
    else
    {
        a = 2u * hwotf__u16(f, f->loca.offset + 2u * glyph);
        b = 2u * hwotf__u16(f, f->loca.offset + 2u * glyph + 2u);
    }
    if (b < a || b > f->glyf.length) return hwotf_false;
    *offset = f->glyf.offset + a;
    *length = b - a;
    return hwotf_true;
}

static void hwotf__hmetrics(const hwotf_font * f, hwotf_u32 glyph, hwotf_u32 * advance, hwotf_i32 * lsb)
{
    const hwotf_u32 n = f->hmetric_count;
    if (n == 0u) { *advance = 0u; *lsb = 0; return; }
    if (glyph < n)
    {
        *advance = hwotf__u16(f, f->hmtx.offset + 4u * glyph);
        *lsb = hwotf__i16(f, f->hmtx.offset + 4u * glyph + 2u);
    }
    else
    {
        *advance = hwotf__u16(f, f->hmtx.offset + 4u * (n - 1u));
        *lsb = hwotf__i16(f, f->hmtx.offset + 4u * n + 2u * (glyph - n));
    }
}

// variation scratch for m points: a frame holds deltas (and a simple glyph's original
// positions, a second frame), the tuple part is per-tuple and freed after each glyph
static hwotf_size hwotf__frame_size(hwotf_size m)
{
    return 2u * hwotf__align(4u * m);
}

static hwotf_size hwotf__tuple_size(hwotf_size m)
{
    return 4u * hwotf__align(4u * m) + hwotf__align(m) + 2u * hwotf__align(2u * m);
}

typedef struct hwotf__need
{
    hwotf_size points;
    hwotf_size contours;
    hwotf_size temp;
} hwotf__need;

static hwotf_result hwotf__measure(const hwotf_font * f, hwotf_u32 glyph, hwotf_u32 depth, hwotf__need * need)
{
    if (depth > HWOTF_MAX_COMPONENT_DEPTH) return hwotf_error;
    hwotf_size g, len;
    if (!hwotf__glyph_data(f, glyph, &g, &len)) return hwotf_error;
    *need = (hwotf__need){ .temp = 2u * hwotf__frame_size(4u) + hwotf__tuple_size(4u) };
    if (len == 0u) return hwotf_ok;
    if (len < 10u) return hwotf_error;
    const hwotf_i32 contours = hwotf__i16(f, g);
    if (contours >= 0)
    {
        const hwotf_size points = contours > 0 ? hwotf__u16(f, g + 10u + 2u * ((hwotf_size)contours - 1u)) + 1u : 0u;
        need->points = points;
        need->contours = (hwotf_size)contours;
        need->temp = 2u * hwotf__frame_size(points + 4u) + hwotf__tuple_size(points + 4u);
        return hwotf_ok;
    }

    hwotf_size p = g + 10u, components = 0u, child_temp = 0u;
    hwotf_u32 flags;
    do
    {
        if (!hwotf__in(f, p, 4u) || p + 4u > g + len) return hwotf_error;
        flags = hwotf__u16(f, p);
        hwotf__need child;
        const hwotf_result result = hwotf__measure(f, hwotf__u16(f, p + 2u), depth + 1u, &child);
        if (result != hwotf_ok) return result;
        need->points += child.points;
        need->contours += child.contours;
        if (child.temp > child_temp) child_temp = child.temp;
        components++;
        p += 4u + ((flags & HWOTF__ARG_WORDS) ? 4u : 2u);
        if (flags & HWOTF__SCALE) p += 2u;
        else if (flags & HWOTF__XY_SCALE) p += 4u;
        else if (flags & HWOTF__TWO_BY_TWO) p += 8u;
    } while (flags & HWOTF__MORE);

    const hwotf_size m = components + 4u;
    const hwotf_size tuple = hwotf__tuple_size(m);
    need->temp = hwotf__frame_size(m) + (tuple > child_temp ? tuple : child_temp);
    return hwotf_ok;
}

typedef struct hwotf__ctx
{
    const hwotf_font * font;
    const float * coords;
    hwotf_bool varied;
    hwotf_points * out;
    hwotf_u8 * temp;
    hwotf_size temp_used;
    hwotf_size temp_len;
} hwotf__ctx;

static void * hwotf__push(hwotf__ctx * ctx, hwotf_size n)
{
    n = hwotf__align(n);
    if (n > ctx->temp_len - ctx->temp_used) return HWOTF_NULL;
    void * p = ctx->temp + ctx->temp_used;
    ctx->temp_used += n;
    return p;
}

// packed point numbers; returns the position after them, or 0 on error. *count is 0 for "all points"
static hwotf_size hwotf__packed_points(const hwotf_font * f, hwotf_size p, hwotf_size end, hwotf_u16 * list, hwotf_size m, hwotf_size * count)
{
    if (p >= end) return 0u;
    hwotf_size n = hwotf__u8(f, p++);
    if (n & 0x80u)
    {
        n = ((n & 0x7Fu) << 8) | hwotf__u8(f, p++);
    }
    *count = n;
    if (n > m) return 0u;
    hwotf_size i = 0u;
    hwotf_u32 last = 0u;
    while (i < n)
    {
        if (p >= end) return 0u;
        const hwotf_u32 control = hwotf__u8(f, p++);
        const hwotf_u32 run = (control & 0x7Fu) + 1u;
        for (hwotf_u32 r = 0; r < run && i < n; r++)
        {
            if (control & 0x80u) { last += hwotf__u16(f, p); p += 2u; }
            else last += hwotf__u8(f, p++);
            list[i++] = (hwotf_u16)last;
        }
    }
    return p <= end ? p : 0u;
}

static hwotf_size hwotf__packed_deltas(const hwotf_font * f, hwotf_size p, hwotf_size end, float * deltas, hwotf_size n)
{
    hwotf_size i = 0u;
    while (i < n)
    {
        if (p >= end) return 0u;
        const hwotf_u32 control = hwotf__u8(f, p++);
        const hwotf_u32 run = (control & 0x3Fu) + 1u;
        const hwotf_u32 kind = control & 0xC0u;
        for (hwotf_u32 r = 0; r < run && i < n; r++)
        {
            if (kind == 0x80u) deltas[i++] = 0.0f;
            else if (kind == 0xC0u) { deltas[i++] = (float)hwotf__i32(f, p); p += 4u; }
            else if (kind == 0x40u) { deltas[i++] = (float)hwotf__i16(f, p); p += 2u; }
            else deltas[i++] = (float)(signed char)hwotf__u8(f, p++);
        }
    }
    return p <= end ? p : 0u;
}

static float hwotf__iup_one(float v, float v1, float v2, float d1, float d2)
{
    if (v1 == v2) return d1 == d2 ? d1 : 0.0f;
    if (v1 > v2)
    {
        float t = v1; v1 = v2; v2 = t;
        t = d1; d1 = d2; d2 = t;
    }
    if (v <= v1) return d1;
    if (v >= v2) return d2;
    return d1 + (v - v1) * (d2 - d1) / (v2 - v1);
}

static void hwotf__iup(const float * ox, const float * oy, float * dx, float * dy, const hwotf_u8 * touched,
    const hwotf_u32 * ends, hwotf_size contours, hwotf_u32 base)
{
    hwotf_u32 start = 0u;
    for (hwotf_size c = 0; c < contours; c++)
    {
        const hwotf_u32 end = ends[c] - base;
        hwotf_u32 first = start;
        while (first <= end && !touched[first]) first++;
        if (first > end) { start = end + 1u; continue; }
        hwotf_u32 t1 = first;
        for (;;)
        {
            hwotf_u32 t2 = t1 == end ? start : t1 + 1u;
            while (!touched[t2]) t2 = t2 == end ? start : t2 + 1u;
            for (hwotf_u32 i = t1 == end ? start : t1 + 1u; i != t2; i = i == end ? start : i + 1u)
            {
                dx[i] = hwotf__iup_one(ox[i], ox[t1], ox[t2], dx[t1], dx[t2]);
                dy[i] = hwotf__iup_one(oy[i], oy[t1], oy[t2], dy[t1], dy[t2]);
            }
            if (t2 == first) break;
            t1 = t2;
        }
        start = end + 1u;
    }
}

// Accumulates the glyph's gvar deltas for its m points (ox/oy, the last 4 phantom) into dx/dy.
// `ends` (contours, relative after subtracting `base`) enables IUP: simple glyphs only.
static hwotf_result hwotf__gvar(hwotf__ctx * ctx, hwotf_u32 glyph, const float * ox, const float * oy, hwotf_size m,
    const hwotf_u32 * ends, hwotf_size contours, hwotf_u32 base, float * dx, float * dy)
{
    const hwotf_font * f = ctx->font;
    const hwotf_size gvar = f->gvar.offset;
    const hwotf_u32 axes = hwotf__u16(f, gvar + 4u);
    if (axes != f->axis_count || glyph >= hwotf__u16(f, gvar + 12u)) return hwotf_ok;
    const hwotf_bool long_offsets = (hwotf__u16(f, gvar + 14u) & 1u) != 0u;
    const hwotf_size array = gvar + hwotf__u32(f, gvar + 16u);
    hwotf_size a, b;
    if (long_offsets) { a = hwotf__u32(f, gvar + 20u + 4u * glyph); b = hwotf__u32(f, gvar + 24u + 4u * glyph); }
    else { a = 2u * hwotf__u16(f, gvar + 20u + 2u * glyph); b = 2u * hwotf__u16(f, gvar + 22u + 2u * glyph); }
    if (b <= a) return hwotf_ok;
    const hwotf_size data = array + a, data_end = array + b;
    if (!hwotf__in(f, data, b - a)) return hwotf_error;
    const hwotf_size shared_tuples = gvar + hwotf__u32(f, gvar + 8u);

    const hwotf_size mark = ctx->temp_used;
    float * tx = (float *)hwotf__push(ctx, 4u * m);
    float * ty = (float *)hwotf__push(ctx, 4u * m);
    hwotf_u8 * touched = (hwotf_u8 *)hwotf__push(ctx, m);
    hwotf_u16 * shared = (hwotf_u16 *)hwotf__push(ctx, 2u * m);
    hwotf_u16 * private_points = (hwotf_u16 *)hwotf__push(ctx, 2u * m);
    if (private_points == HWOTF_NULL) return hwotf_error;

    const hwotf_u32 header = hwotf__u16(f, data);
    const hwotf_u32 tuple_count = header & 0x0FFFu;
    hwotf_size serialized = data + hwotf__u16(f, data + 2u);
    hwotf_size shared_count = 0u;
    if (header & 0x8000u)
    {
        serialized = hwotf__packed_points(f, serialized, data_end, shared, m, &shared_count);
        if (serialized == 0u) { ctx->temp_used = mark; return hwotf_error; }
    }

    hwotf_size h = data + 4u;
    for (hwotf_u32 t = 0; t < tuple_count; t++)
    {
        const hwotf_u32 size = hwotf__u16(f, h);
        const hwotf_u32 index = hwotf__u16(f, h + 2u);
        h += 4u;
        hwotf_size peak;
        if (index & 0x8000u) { peak = h; h += 2u * axes; }
        else peak = shared_tuples + 2u * (hwotf_size)axes * (index & 0x0FFFu);
        hwotf_size start = 0u, end = 0u;
        const hwotf_bool intermediate = (index & 0x4000u) != 0u;
        if (intermediate) { start = h; end = h + 2u * axes; h += 4u * axes; }

        const hwotf_size tuple_data = serialized, tuple_end = serialized + size;
        serialized = tuple_end;
        if (tuple_end > data_end) break;

        float scalar = 1.0f;
        for (hwotf_u32 i = 0; i < axes && scalar != 0.0f; i++)
        {
            const float p = hwotf__f2dot14(f, peak + 2u * i);
            scalar *= intermediate
                ? hwotf__axis_scalar(ctx->coords[i], hwotf__f2dot14(f, start + 2u * i), p, hwotf__f2dot14(f, end + 2u * i), hwotf_true)
                : hwotf__axis_scalar(ctx->coords[i], 0.0f, p, 0.0f, hwotf_false);
        }
        if (scalar == 0.0f) continue;

        hwotf_size q = tuple_data;
        const hwotf_u16 * list = shared;
        hwotf_size count = shared_count;
        if (index & 0x2000u)
        {
            q = hwotf__packed_points(f, q, tuple_end, private_points, m, &count);
            if (q == 0u) continue;
            list = private_points;
        }
        const hwotf_bool all = count == 0u;
        const hwotf_size n = all ? m : count;
        // read x deltas into tx[0..n), y into ty[0..n), then scatter
        q = hwotf__packed_deltas(f, q, tuple_end, tx, n);
        if (q == 0u) continue;
        q = hwotf__packed_deltas(f, q, tuple_end, ty, n);
        if (q == 0u) continue;

        if (all)
        {
            for (hwotf_size i = 0; i < m; i++) { dx[i] += scalar * tx[i]; dy[i] += scalar * ty[i]; }
            continue;
        }

        for (hwotf_size i = 0; i < m; i++) touched[i] = 0u;
        float * px = (float *)hwotf__push(ctx, 4u * n);
        float * py = (float *)hwotf__push(ctx, 4u * n);
        if (py == HWOTF_NULL)
        {
            ctx->temp_used = mark;
            return hwotf_error;
        }
        for (hwotf_size i = 0; i < n; i++) { px[i] = tx[i]; py[i] = ty[i]; }
        for (hwotf_size i = 0; i < m; i++) { tx[i] = 0.0f; ty[i] = 0.0f; }
        for (hwotf_size i = 0; i < n; i++)
        {
            const hwotf_u32 point = list[i];
            if (point >= m) continue;
            tx[point] = px[i];
            ty[point] = py[i];
            touched[point] = 1u;
        }
        ctx->temp_used -= hwotf__align(4u * n) * 2u;
        if (ends != HWOTF_NULL) hwotf__iup(ox, oy, tx, ty, touched, ends, contours, base);
        for (hwotf_size i = 0; i < m; i++) { dx[i] += scalar * tx[i]; dy[i] += scalar * ty[i]; }
    }

    ctx->temp_used = mark;
    return hwotf_ok;
}

static void hwotf__phantom(const hwotf_font * f, hwotf_u32 glyph, float x_min, float * px, float * py)
{
    hwotf_u32 advance;
    hwotf_i32 lsb;
    hwotf__hmetrics(f, glyph, &advance, &lsb);
    px[0] = x_min - (float)lsb;
    px[1] = px[0] + (float)advance;
    px[2] = 0.0f;
    px[3] = 0.0f;
    py[0] = py[1] = py[2] = py[3] = 0.0f;
}

static hwotf_result hwotf__load(hwotf__ctx * ctx, hwotf_u32 glyph, hwotf_u32 depth, float * phantom_x, float * phantom_y)
{
    const hwotf_font * f = ctx->font;
    hwotf_points * out = ctx->out;
    if (depth > HWOTF_MAX_COMPONENT_DEPTH) return hwotf_error;
    hwotf_size g, len;
    if (!hwotf__glyph_data(f, glyph, &g, &len)) return hwotf_error;
    const hwotf_i32 contours = len == 0u ? 0 : hwotf__i16(f, g);
    const float x_min = len == 0u ? 0.0f : (float)hwotf__i16(f, g + 2u);
    hwotf__phantom(f, glyph, x_min, phantom_x, phantom_y);
    const hwotf_u32 base = out->point_count;

    if (contours >= 0)
    {
        hwotf_size n = 0u;
        const hwotf_u32 first_contour = out->contour_count;
        if (contours > 0)
        {
            hwotf_size p = g + 10u;
            for (hwotf_i32 c = 0; c < contours; c++)
            {
                out->contour_ends[out->contour_count++] = base + hwotf__u16(f, p);
                p += 2u;
            }
            n = (hwotf_size)hwotf__u16(f, p - 2u) + 1u;
            for (hwotf_u32 c = first_contour + 1u; c < out->contour_count; c++)
            {
                if (out->contour_ends[c] <= out->contour_ends[c - 1u]) return hwotf_error;
            }
            p += 2u + hwotf__u16(f, p);
            hwotf_u8 * on = out->on_curve + base;
            for (hwotf_size i = 0; i < n;)
            {
                const hwotf_u32 flag = hwotf__u8(f, p++);
                hwotf_u32 repeat = 1u;
                if (flag & HWOTF__REPEAT) repeat += hwotf__u8(f, p++);
                while (repeat-- > 0u && i < n) on[i++] = (hwotf_u8)flag;
            }
            hwotf_i32 v = 0;
            for (hwotf_size i = 0; i < n; i++)
            {
                const hwotf_u32 flag = on[i];
                if (flag & HWOTF__X_SHORT) { const hwotf_i32 d = (hwotf_i32)hwotf__u8(f, p++); v += (flag & HWOTF__X_SAME) ? d : -d; }
                else if (!(flag & HWOTF__X_SAME)) { v += hwotf__i16(f, p); p += 2u; }
                out->x[base + i] = (float)v;
            }
            v = 0;
            for (hwotf_size i = 0; i < n; i++)
            {
                const hwotf_u32 flag = on[i];
                if (flag & HWOTF__Y_SHORT) { const hwotf_i32 d = (hwotf_i32)hwotf__u8(f, p++); v += (flag & HWOTF__Y_SAME) ? d : -d; }
                else if (!(flag & HWOTF__Y_SAME)) { v += hwotf__i16(f, p); p += 2u; }
                out->y[base + i] = (float)v;
                on[i] = (hwotf_u8)(flag & HWOTF__ON_CURVE);
            }
            if (p > g + len) return hwotf_error;
        }
        out->point_count = base + (hwotf_u32)n;

        if (ctx->varied)
        {
            const hwotf_size m = n + 4u;
            const hwotf_size mark = ctx->temp_used;
            float * ox = (float *)hwotf__push(ctx, 4u * m);
            float * oy = (float *)hwotf__push(ctx, 4u * m);
            float * dx = (float *)hwotf__push(ctx, 4u * m);
            float * dy = (float *)hwotf__push(ctx, 4u * m);
            if (dy == HWOTF_NULL) return hwotf_error;
            for (hwotf_size i = 0; i < n; i++) { ox[i] = out->x[base + i]; oy[i] = out->y[base + i]; }
            for (hwotf_size i = 0; i < 4u; i++) { ox[n + i] = phantom_x[i]; oy[n + i] = phantom_y[i]; }
            for (hwotf_size i = 0; i < m; i++) { dx[i] = 0.0f; dy[i] = 0.0f; }
            const hwotf_result result = hwotf__gvar(ctx, glyph, ox, oy, m, out->contour_ends + first_contour,
                out->contour_count - first_contour, base, dx, dy);
            if (result != hwotf_ok) return result;
            for (hwotf_size i = 0; i < n; i++) { out->x[base + i] += dx[i]; out->y[base + i] += dy[i]; }
            for (hwotf_size i = 0; i < 4u; i++) { phantom_x[i] += dx[n + i]; phantom_y[i] += dy[n + i]; }
            ctx->temp_used = mark;
        }
        return hwotf_ok;
    }

    // composite: count components, then vary their offsets (and the phantom points)
    hwotf_size components = 0u;
    {
        hwotf_size p = g + 10u;
        hwotf_u32 flags;
        do
        {
            flags = hwotf__u16(f, p);
            components++;
            p += 4u + ((flags & HWOTF__ARG_WORDS) ? 4u : 2u);
            if (flags & HWOTF__SCALE) p += 2u;
            else if (flags & HWOTF__XY_SCALE) p += 4u;
            else if (flags & HWOTF__TWO_BY_TWO) p += 8u;
        } while ((flags & HWOTF__MORE) && p < g + len);
    }

    const hwotf_size m = components + 4u;
    const hwotf_size mark = ctx->temp_used;
    float * dx = (float *)hwotf__push(ctx, 4u * m);
    float * dy = (float *)hwotf__push(ctx, 4u * m);
    if (dy == HWOTF_NULL) return hwotf_error;
    for (hwotf_size i = 0; i < m; i++) { dx[i] = 0.0f; dy[i] = 0.0f; }
    if (ctx->varied)
    {
        // composites skip IUP, which is all the original positions are for
        const hwotf_result result = hwotf__gvar(ctx, glyph, HWOTF_NULL, HWOTF_NULL, m, HWOTF_NULL, 0u, 0u, dx, dy);
        if (result != hwotf_ok) return result;
        for (hwotf_size i = 0; i < 4u; i++) { phantom_x[i] += dx[components + i]; phantom_y[i] += dy[components + i]; }
    }

    hwotf_size p = g + 10u;
    for (hwotf_size c = 0; c < components; c++)
    {
        const hwotf_u32 flags = hwotf__u16(f, p);
        const hwotf_u32 child = hwotf__u16(f, p + 2u);
        p += 4u;
        hwotf_i32 arg1, arg2;
        if (flags & HWOTF__ARG_WORDS)
        {
            arg1 = (flags & HWOTF__ARGS_XY) ? hwotf__i16(f, p) : (hwotf_i32)hwotf__u16(f, p);
            arg2 = (flags & HWOTF__ARGS_XY) ? hwotf__i16(f, p + 2u) : (hwotf_i32)hwotf__u16(f, p + 2u);
            p += 4u;
        }
        else
        {
            arg1 = (flags & HWOTF__ARGS_XY) ? (signed char)hwotf__u8(f, p) : (hwotf_i32)hwotf__u8(f, p);
            arg2 = (flags & HWOTF__ARGS_XY) ? (signed char)hwotf__u8(f, p + 1u) : (hwotf_i32)hwotf__u8(f, p + 1u);
            p += 2u;
        }
        float a = 1.0f, b = 0.0f, c2 = 0.0f, d = 1.0f;
        if (flags & HWOTF__SCALE) { a = d = hwotf__f2dot14(f, p); p += 2u; }
        else if (flags & HWOTF__XY_SCALE) { a = hwotf__f2dot14(f, p); d = hwotf__f2dot14(f, p + 2u); p += 4u; }
        else if (flags & HWOTF__TWO_BY_TWO)
        {
            a = hwotf__f2dot14(f, p); b = hwotf__f2dot14(f, p + 2u);
            c2 = hwotf__f2dot14(f, p + 4u); d = hwotf__f2dot14(f, p + 6u);
            p += 8u;
        }

        const hwotf_u32 child_base = out->point_count;
        float child_px[4], child_py[4];
        const hwotf_result result = hwotf__load(ctx, child, depth + 1u, child_px, child_py);
        if (result != hwotf_ok) return result;
        const hwotf_u32 child_end = out->point_count;
        const hwotf_bool transformed = a != 1.0f || b != 0.0f || c2 != 0.0f || d != 1.0f;
        if (transformed)
        {
            for (hwotf_u32 i = child_base; i < child_end; i++)
            {
                const float x = out->x[i], y = out->y[i];
                out->x[i] = a * x + c2 * y;
                out->y[i] = b * x + d * y;
            }
        }

        float ox, oy;
        if (flags & HWOTF__ARGS_XY)
        {
            ox = (float)arg1 + dx[c];
            oy = (float)arg2 + dy[c];
            if ((flags & HWOTF__SCALED_OFFSET) && transformed)
            {
                const float x = ox, y = oy;
                ox = a * x + c2 * y;
                oy = b * x + d * y;
            }
        }
        else
        {
            const hwotf_u32 parent_point = base + (hwotf_u32)arg1, child_point = child_base + (hwotf_u32)arg2;
            if (parent_point >= child_base || child_point >= child_end) return hwotf_error;
            ox = out->x[parent_point] - out->x[child_point];
            oy = out->y[parent_point] - out->y[child_point];
        }
        // USE_MY_METRICS is ignored: hmtx already holds the component's advance, and a varied
        // composite's own phantom points agree with HVAR where the component's may not
        for (hwotf_u32 i = child_base; i < child_end; i++) { out->x[i] += ox; out->y[i] += oy; }
    }

    ctx->temp_used = mark;
    return hwotf_ok;
}

HWOTF_EXPORT hwotf_size hwotf_font_buffer_size(const hwotf_font * font)
{
    if (font->outlines != hwotf_outlines_glyf) return 0u;
    const hwotf_size maxp = font->maxp.offset;
    hwotf_size points = 0u, contours = 0u, elements = 0u, depth = 1u;
    if (font->maxp.length >= 32u)
    {
        const hwotf_size simple_points = hwotf__u16(font, maxp + 6u), simple_contours = hwotf__u16(font, maxp + 8u);
        const hwotf_size composite_points = hwotf__u16(font, maxp + 10u), composite_contours = hwotf__u16(font, maxp + 12u);
        points = simple_points > composite_points ? simple_points : composite_points;
        contours = simple_contours > composite_contours ? simple_contours : composite_contours;
        elements = hwotf__u16(font, maxp + 28u);
        depth = hwotf__u16(font, maxp + 30u) + 1u;
    }
    const hwotf_size largest = (points > elements ? points : elements) + 4u;
    const hwotf_size temp = depth * hwotf__frame_size(elements + 4u) + 2u * hwotf__frame_size(largest) + hwotf__tuple_size(largest);
    return 2u * hwotf__align(4u * points) + hwotf__align(points) + hwotf__align(4u * contours) + temp;
}

HWOTF_EXPORT hwotf_result hwotf_glyph_points(const hwotf_font * font, const float * coords, hwotf_u32 glyph,
    hwotf_size buffer_len, void * buffer, hwotf_size * required_size, hwotf_points * points)
{
    if (font->outlines == hwotf_outlines_cff || font->outlines == hwotf_outlines_cff2) return hwotf_unsupported;
    if (font->outlines != hwotf_outlines_glyf) return hwotf_error;
    hwotf__need need;
    const hwotf_result measured = hwotf__measure(font, glyph, 0u, &need);
    if (measured != hwotf_ok) return measured;
    const hwotf_size outputs = 2u * hwotf__align(4u * need.points) + hwotf__align(need.points) + hwotf__align(4u * need.contours);
    const hwotf_size required = outputs + need.temp;
    if (required_size != HWOTF_NULL) *required_size = required;
    if (buffer == HWOTF_NULL || buffer_len < required) return hwotf_alloc;

    hwotf_u8 * bytes = (hwotf_u8 *)buffer;
    *points = (hwotf_points){ 0 };
    points->x = (float *)bytes;
    bytes += hwotf__align(4u * need.points);
    points->y = (float *)bytes;
    bytes += hwotf__align(4u * need.points);
    points->contour_ends = (hwotf_u32 *)bytes;
    bytes += hwotf__align(4u * need.contours);
    points->on_curve = bytes;
    bytes += hwotf__align(need.points);

    hwotf__ctx ctx = {
        .font = font,
        .coords = coords,
        .varied = font->gvar.length > 0u && hwotf__varied(font, coords),
        .out = points,
        .temp = bytes,
        .temp_len = need.temp,
    };
    return hwotf__load(&ctx, glyph, 0u, points->phantom_x, points->phantom_y);
}

HWOTF_EXPORT hwotf_result hwotf_glyph_outline(const hwotf_font * font, const float * coords, hwotf_u32 glyph,
    const hwotf_sink * sink, hwotf_size buffer_len, void * buffer, hwotf_size * required_size)
{
    if (font->outlines == hwotf_outlines_cff || font->outlines == hwotf_outlines_cff2)
    {
        if (required_size != HWOTF_NULL) *required_size = 0u;
        return hwotf__cff_glyph(font, coords, glyph, sink, HWOTF_NULL);
    }
    hwotf_points points;
    const hwotf_result result = hwotf_glyph_points(font, coords, glyph, buffer_len, buffer, required_size, &points);
    if (result != hwotf_ok) return result;

    hwotf_u32 start = 0u;
    for (hwotf_u32 c = 0; c < points.contour_count; c++)
    {
        const hwotf_u32 end = points.contour_ends[c];
        if (end < start || end >= points.point_count) return hwotf_error;
        const hwotf_u32 count = end - start + 1u;
        const float * x = points.x;
        const float * y = points.y;
        const hwotf_u8 * on = points.on_curve;

        float sx, sy;
        hwotf_u32 first, todo;
        if (on[start]) { sx = x[start]; sy = y[start]; first = start + 1u; todo = count - 1u; }
        else if (on[end]) { sx = x[end]; sy = y[end]; first = start; todo = count - 1u; }
        else { sx = 0.5f * (x[start] + x[end]); sy = 0.5f * (y[start] + y[end]); first = start; todo = count; }

        sink->move_to(sink->user, sx, sy);
        hwotf_bool control = hwotf_false;
        float cx = 0.0f, cy = 0.0f;
        hwotf_u32 i = first;
        for (hwotf_u32 k = 0; k < todo; k++)
        {
            if (i > end) i = start;
            if (on[i])
            {
                if (control) sink->quad_to(sink->user, cx, cy, x[i], y[i]);
                else sink->line_to(sink->user, x[i], y[i]);
                control = hwotf_false;
            }
            else
            {
                if (control) sink->quad_to(sink->user, cx, cy, 0.5f * (cx + x[i]), 0.5f * (cy + y[i]));
                cx = x[i];
                cy = y[i];
                control = hwotf_true;
            }
            i++;
        }
        if (control) sink->quad_to(sink->user, cx, cy, sx, sy);
        sink->close(sink->user);
        start = end + 1u;
    }
    return hwotf_ok;
}

HWOTF_EXPORT hwotf_result hwotf_glyph_box(const hwotf_font * font, const float * coords, hwotf_u32 glyph,
    hwotf_size buffer_len, void * buffer, hwotf_size * required_size, hwotf_box * box)
{
    if (font->outlines == hwotf_outlines_cff || font->outlines == hwotf_outlines_cff2)
    {
        if (required_size != HWOTF_NULL) *required_size = 0u;
        return hwotf__cff_glyph(font, coords, glyph, HWOTF_NULL, box);
    }
    if (font->outlines != hwotf_outlines_glyf) return hwotf_error;
    if (font->gvar.length == 0u || !hwotf__varied(font, coords))
    {
        hwotf_size g, len;
        if (!hwotf__glyph_data(font, glyph, &g, &len)) return hwotf_error;
        if (required_size != HWOTF_NULL) *required_size = 0u;
        *box = len == 0u ? (hwotf_box){ 0 } : (hwotf_box){
            (float)hwotf__i16(font, g + 2u), (float)hwotf__i16(font, g + 4u),
            (float)hwotf__i16(font, g + 6u), (float)hwotf__i16(font, g + 8u),
        };
        return hwotf_ok;
    }
    hwotf_points points;
    const hwotf_result result = hwotf_glyph_points(font, coords, glyph, buffer_len, buffer, required_size, &points);
    if (result != hwotf_ok) return result;
    *box = (hwotf_box){ 0 };
    for (hwotf_u32 i = 0; i < points.point_count; i++)
    {
        if (i == 0u || points.x[i] < box->x0) box->x0 = points.x[i];
        if (i == 0u || points.y[i] < box->y0) box->y0 = points.y[i];
        if (i == 0u || points.x[i] > box->x1) box->x1 = points.x[i];
        if (i == 0u || points.y[i] > box->y1) box->y1 = points.y[i];
    }
    return hwotf_ok;
}

HWOTF_EXPORT hwotf_result hwotf_glyph_advance(const hwotf_font * font, const float * coords, hwotf_u32 glyph,
    hwotf_size buffer_len, void * buffer, hwotf_size * required_size, float * advance)
{
    if (glyph >= font->glyph_count) return hwotf_error;
    hwotf_u32 base;
    hwotf_i32 lsb;
    hwotf__hmetrics(font, glyph, &base, &lsb);
    if (required_size != HWOTF_NULL) *required_size = 0u;
    *advance = (float)base;
    if (!hwotf__varied(font, coords)) return hwotf_ok;

    if (font->hvar.length >= 20u)
    {
        const hwotf_size hvar = font->hvar.offset;
        const hwotf_u32 map = hwotf__u32(font, hvar + 8u);
        hwotf_u32 outer = 0u, inner = glyph;
        if (map != 0u) hwotf__delta_map(font, hvar + map, glyph, &outer, &inner);
        *advance += hwotf__item_delta(font, hvar + hwotf__u32(font, hvar + 4u), outer, inner, coords);
        return hwotf_ok;
    }
    if (font->gvar.length == 0u || font->outlines != hwotf_outlines_glyf) return hwotf_ok;

    hwotf_points points;
    const hwotf_result result = hwotf_glyph_points(font, coords, glyph, buffer_len, buffer, required_size, &points);
    if (result != hwotf_ok) return result;
    *advance = points.phantom_x[1] - points.phantom_x[0];
    return hwotf_ok;
}

#endif // HWOTF_IMPLEMENTATION_DONE
#endif // HWOTF_IMPLEMENTATION
