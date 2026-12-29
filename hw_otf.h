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
    -   embedded bitmaps (EBDT, CBDT, sbix), and outline pixel fonts drawn on their grid
    -   bitmap fonts (BMFont, grid sheets) built as OpenType, with HWOTF_WRITER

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

    BITMAPS

        hwotf_u32 hwotf_strike_count(const hwotf_font * font)
        hwotf_result hwotf_get_strike(const hwotf_font * font, hwotf_u32 strike, hwotf_strike * out)
        hwotf_i32 hwotf_find_strike(const hwotf_font * font, hwotf_u32 ppem, hwotf_u32 * scale)
            Embedded bitmap strikes (CBLC/CBDT, EBLC/EBDT, bloc/bdat, or sbix: the first a
            font has), and the strike for a size: its own, or one it's a whole multiple of.

        hwotf_result hwotf_get_glyph_bitmap(const hwotf_font * font, hwotf_u32 strike, hwotf_u32 glyph,
            hwotf_glyph_bitmap * out)
        hwotf_result hwotf_unpack_glyph_bitmap(const hwotf_font * font, hwotf_u32 strike, hwotf_u32 glyph,
            hwotf_u8 * out, hwotf_size cap, hwotf_size * required_size)
            A glyph's image (its bits, a PNG, or a composite) and its metrics in pixels; and
            its bits or composite unpacked to 8-bit coverage. Not in the strike: unsupported.

        hwotf_result hwotf_decode_png(const void * png, hwotf_size len, void * buffer, hwotf_size cap,
            hwotf_size * required_size, hwotf_u8 ** rgba, hwotf_u32 * width, hwotf_u32 * height)
            A colour glyph's PNG as straight RGBA8 (no interlacing).

    PIXEL FONTS

        hwotf_u32 hwotf_pixel_unit(const hwotf_font * font)
        hwotf_result hwotf_rasterize_pixels(const hwotf_font * font, const float * coords, hwotf_u32 glyph,
            hwotf_u32 unit, hwotf_u32 scale, hwotf_size buffer_len, void * buffer, hwotf_size * required_size,
            hwotf_glyph_bitmap * bitmap, hwotf_u8 ** pixels)
            An outline font drawn on a grid (its pixels as outlines): the grid's unit, and a
            glyph sampled at each cell's centre, each pixel `scale` by `scale`.

    BUILDING FONTS (#define HWOTF_WRITER)

        hwotf_result hwotf_build_bitmap_font(const hwotf_bitmap_font_in * in, void * out, hwotf_size cap,
            hwotf_size * size)
            An OpenType font of a bitmap font's glyphs and pages: one strike (EBDT, or CBDT for
            RGBA pages), its kerning as GPOS. Every reader and shaper takes it as any font.

        hwotf_result hwotf_parse_bmfont(const void * fnt, hwotf_size len, hwotf_bitmap_font_in * out,
            void * buffer, hwotf_size cap, hwotf_size * required_size)
        hwotf_result hwotf_grid_sheet_glyphs(const hwotf_grid_sheet * sheet, hwotf_bitmap_glyph_in * out,
            hwotf_u32 cap, hwotf_u32 * count)
            A bitmap font from BMFont's .fnt (text, XML, binary), or from an image of glyphs
            on a grid.

        hwotf_result hwotf_add_gpos_kerning(const void * data, hwotf_size data_size, hwotf_u32 index,
            void * out, hwotf_size cap, hwotf_size * size)
            A font's copy with its legacy kern table as GPOS, for shapers that read only GPOS.

COMPILING & LINKING
    This library requires C99 or later.

    In one C/C++ file that includes this file, do this:
        #define HWOTF_IMPLEMENTATION
    before the include, that will create the implementation in that file.

    #define HWOTF_STATIC to declare all of the functions static.
    #define HWOTF_NO_CRT to not include the C standard library headers.
    #define HWOTF_WRITER to build fonts as well (bitmap fonts, kern to GPOS).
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
#   ifndef hwotf_i8
#       define hwotf_i8 int8_t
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
#   ifndef hwotf_i8
#       define hwotf_i8 signed char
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

#ifndef HWOTF_NO_CRT
#   include <math.h>
#   ifndef HWOTF_SINF
#       define HWOTF_SINF(v) sinf(v)
#   endif
#   ifndef HWOTF_COSF
#       define HWOTF_COSF(v) cosf(v)
#   endif
#   ifndef HWOTF_TANF
#       define HWOTF_TANF(v) tanf(v)
#   endif
#endif

#ifndef HWOTF_MAX_PAINT_DEPTH
#   define HWOTF_MAX_PAINT_DEPTH 64
#endif

#ifndef HWOTF_MAX_COLOR_STOPS
#   define HWOTF_MAX_COLOR_STOPS 64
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
    hwotf_table head, maxp, hhea, hmtx, loca, glyf, cmap, name, fvar, avar, gvar, hvar, cff, cff2, colr, cpal;
    // CFF and CFF2: absolute offsets, 0 when absent
    hwotf_u32 cff_charstrings;
    hwotf_u32 cff_gsubrs;
    hwotf_u32 cff_private;
    hwotf_u32 cff_private_end;
    hwotf_u32 cff_fdarray;
    hwotf_u32 cff_fdselect;
    hwotf_u32 cff_vstore;
    // embedded bitmaps: their tables (sbix's in bitmap_data), kind and
    // strikes
    hwotf_table bitmap_locations, bitmap_data;
    hwotf_u8 bitmaps;
    hwotf_u8 bitmaps_color;
    hwotf_u32 strike_count;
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

/************************************* color glyphs *************************************/

// a color: sRGB components, unpremultiplied
typedef struct hwotf_color
{
    float r, g, b, a;
} hwotf_color;

typedef enum hwotf_extend
{
    hwotf_extend_pad = 0,
    hwotf_extend_repeat = 1,
    hwotf_extend_reflect = 2,
} hwotf_extend;

// COLRv1's composite modes, in its order
typedef enum hwotf_composite
{
    hwotf_composite_clear = 0,
    hwotf_composite_src,
    hwotf_composite_dest,
    hwotf_composite_src_over,
    hwotf_composite_dest_over,
    hwotf_composite_src_in,
    hwotf_composite_dest_in,
    hwotf_composite_src_out,
    hwotf_composite_dest_out,
    hwotf_composite_src_atop,
    hwotf_composite_dest_atop,
    hwotf_composite_xor,
    hwotf_composite_plus,
    hwotf_composite_screen,
    hwotf_composite_overlay,
    hwotf_composite_darken,
    hwotf_composite_lighten,
    hwotf_composite_color_dodge,
    hwotf_composite_color_burn,
    hwotf_composite_hard_light,
    hwotf_composite_soft_light,
    hwotf_composite_difference,
    hwotf_composite_exclusion,
    hwotf_composite_multiply,
    hwotf_composite_hue,
    hwotf_composite_saturation,
    hwotf_composite_color,
    hwotf_composite_luminosity,
} hwotf_composite;

typedef struct hwotf_color_stop
{
    float offset;
    hwotf_color color;
} hwotf_color_stop;

typedef enum hwotf_fill_kind
{
    hwotf_fill_solid = 0,
    hwotf_fill_linear,
    hwotf_fill_radial,
    hwotf_fill_sweep,
} hwotf_fill_kind;

// A fill of the clip, in the current transform's space (font units, y up).
// Gradients come with their stops sorted, from 0 to 1 (the geometry adjusted
// so), and a linear gradient as the line from (x0, y0) to (x1, y1).
typedef struct hwotf_fill
{
    hwotf_fill_kind kind;
    hwotf_color color;
    hwotf_extend extend;
    hwotf_u32 stops_len;
    const hwotf_color_stop * stops;
    // linear: the line; radial: the circles' centers (and r0, r1); sweep: the center
    float x0, y0, x1, y1;
    float r0, r1;
    // sweep: radians, counter-clockwise from +x
    float start_angle, end_angle;
} hwotf_fill;

// A color glyph's paint, as calls. Transforms are {xx, yx, xy, yy, dx, dy}
// (x' = xx x + xy y + dx, y' = yx x + yy y + dy), applying to what's inside
// them. A group draws its content in isolation, then composites it onto what's
// below with its mode. A fill covers the clip.
typedef struct hwotf_paint_sink
{
    void * user;
    void (*push_transform)(void * user, const float transform[6]);
    void (*pop_transform)(void * user);
    // clip by a glyph's outline (outline it with hwotf_glyph_outline and the same coords)
    void (*push_clip_glyph)(void * user, hwotf_u32 glyph);
    void (*push_clip_box)(void * user, const hwotf_box * box);
    void (*pop_clip)(void * user);
    void (*push_group)(void * user, hwotf_composite mode);
    void (*pop_group)(void * user);
    void (*fill)(void * user, const hwotf_fill * fill);
    // optional: a glyph's outline filled, the fill under transform (NULL: identity) in
    // the glyph's space; without it, a clip, a transform and a fill
    void (*fill_glyph)(void * user, hwotf_u32 glyph, const float * transform, const hwotf_fill * fill);
} hwotf_paint_sink;

typedef struct hwotf_paint_options
{
    // a CPAL palette (out of range: 0)
    hwotf_u32 palette;
    // the text color, for palette index 0xFFFF
    hwotf_color foreground;
    // overrides for the palette's first colors_len entries (an override with a < 0 is none)
    const hwotf_color * colors;
    hwotf_u32 colors_len;
} hwotf_paint_options;

HWOTF_EXPORT hwotf_bool hwotf_glyph_has_color(const hwotf_font * font, hwotf_u32 glyph);
HWOTF_EXPORT hwotf_u32 hwotf_palette_count(const hwotf_font * font);
HWOTF_EXPORT hwotf_u32 hwotf_palette_size(const hwotf_font * font);
HWOTF_EXPORT hwotf_result hwotf_palette_color(const hwotf_font * font, hwotf_u32 palette, hwotf_u32 index, hwotf_color * color);
HWOTF_EXPORT hwotf_result hwotf_glyph_paint(const hwotf_font * font, const float * coords, hwotf_u32 glyph,
    const hwotf_paint_options * options, const hwotf_paint_sink * sink);
HWOTF_EXPORT hwotf_result hwotf_glyph_paint_box(const hwotf_font * font, const float * coords, hwotf_u32 glyph, hwotf_box * box);

/* ---- bitmap strikes ---- */

// A font's embedded bitmaps: sizes ("strikes") of glyph images, from EBLC
// and EBDT (or Apple's bloc and bdat), CBLC and CBDT (colour PNGs) or sbix.
// A font has one kind: CBLC first, then EBLC, then sbix.

typedef enum hwotf_strike_kind
{
    hwotf_strike_none = 0,
    // 1-bit
    hwotf_strike_mono,
    // 2, 4 or 8 bits of coverage
    hwotf_strike_gray,
    // PNG images (CBDT, sbix)
    hwotf_strike_color,
} hwotf_strike_kind;

typedef struct hwotf_strike
{
    hwotf_u16 ppem_x, ppem_y;
    hwotf_u8 bit_depth;
    hwotf_u8 kind;
    // the strike's line metrics, in pixels
    hwotf_i8 ascender, descender;
    hwotf_u16 first_glyph, last_glyph;
} hwotf_strike;

typedef enum hwotf_bitmap_format
{
    // bit_depth bits a pixel, rows byte-aligned or not (bit_aligned)
    hwotf_bitmap_bits = 0,
    // a PNG (the caller decodes it)
    hwotf_bitmap_png,
    // other glyphs of the strike placed in it (hwotf_unpack_glyph_bitmap
    // draws them)
    hwotf_bitmap_composite,
} hwotf_bitmap_format;

typedef struct hwotf_glyph_bitmap
{
    hwotf_u16 width, height;
    // its top left from the pen, y up, and the pen's advance: in pixels
    hwotf_i16 bearing_x, bearing_y;
    hwotf_u16 advance;
    hwotf_u8 format;
    hwotf_u8 bit_depth;
    hwotf_u8 bit_aligned;
    // its image (or a composite's components) in the font
    const hwotf_u8 * data;
    hwotf_u32 data_len;
    hwotf_u16 component_count;
} hwotf_glyph_bitmap;

HWOTF_EXPORT hwotf_u32 hwotf_strike_count(const hwotf_font * font);
HWOTF_EXPORT hwotf_result hwotf_get_strike(const hwotf_font * font, hwotf_u32 strike, hwotf_strike * out);
// the strike for a size: one of exactly ppem (scale 1), else the largest
// whose ppem a whole number of times is it (scale that number); -1: none
HWOTF_EXPORT hwotf_i32 hwotf_find_strike(const hwotf_font * font, hwotf_u32 ppem, hwotf_u32 * scale);
// a glyph's image in a strike (hwotf_unsupported: it has none there)
HWOTF_EXPORT hwotf_result hwotf_get_glyph_bitmap(const hwotf_font * font, hwotf_u32 strike, hwotf_u32 glyph, hwotf_glyph_bitmap * out);
// a mono, gray or composite glyph as 8-bit coverage, width by height (its
// hwotf_glyph_bitmap's), into out (cap bytes; NULL: required_size); a PNG's:
// hwotf_unsupported
HWOTF_EXPORT hwotf_result hwotf_unpack_glyph_bitmap(const hwotf_font * font, hwotf_u32 strike, hwotf_u32 glyph,
    hwotf_u8 * out, hwotf_size cap, hwotf_size * required_size);

// A PNG (a CBDT or sbix glyph's) decoded: straight RGBA8 (its own color
// encoding, sRGB for glyphs), every color type and bit depth (16-bit to
// their high bytes), PLTE and tRNS; not interlaced (unsupported). Into
// buffer (its pixels and its scanlines: too small or NULL, hwotf_alloc and
// *required_size, read from its header).
HWOTF_EXPORT hwotf_result hwotf_decode_png(const void * png, hwotf_size len, void * buffer, hwotf_size cap,
    hwotf_size * required_size, hwotf_u8 ** rgba, hwotf_u32 * width, hwotf_u32 * height);

/* ---- pixel fonts: outlines drawn on a grid ---- */

// The size in font units of one pixel of a font drawn on a grid: the
// largest unit its ascender and descender are whole multiples of, and 95% of
// its advances are (at most an em's quarter, at least its 128th), and 90% of
// its glyphs' boxes are whole cells of (to an eighth of it); 0: none found
// (the caller says).
HWOTF_EXPORT hwotf_u32 hwotf_pixel_unit(const hwotf_font * font);
// A glyph in pixel mode: one pixel per unit of the grid, on where its
// centre is inside the outline (non-zero), then each pixel scale by scale
// (so a size is always the smallest's whole multiple). Into bitmap (8-bit,
// 0 or 255, its box the pixels lit, its pixels in buffer: *pixels). The buffer: its outline's
// scratch, its edges and its pixels; too small (or NULL), hwotf_alloc and
// what it needs in *required_size (another call with that may need more
// once its outline's read: call again while it's hwotf_alloc).
HWOTF_EXPORT hwotf_result hwotf_rasterize_pixels(const hwotf_font * font, const float * coords, hwotf_u32 glyph, hwotf_u32 unit, hwotf_u32 scale,
    hwotf_size buffer_len, void * buffer, hwotf_size * required_size, hwotf_glyph_bitmap * bitmap, hwotf_u8 ** pixels);

#ifdef HWOTF_WRITER
/* ---- building fonts (HWOTF_WRITER) ---- */

// A glyph of a bitmap font: its rectangle in a page, where it's drawn from
// the pen (x right) and the line's top (y down), as BMFont has them
typedef struct hwotf_bitmap_glyph_in
{
    hwotf_u32 codepoint;
    hwotf_u16 x, y, width, height;
    hwotf_i16 offset_x, offset_y;
    hwotf_u16 advance;
    hwotf_u8 page;
} hwotf_bitmap_glyph_in;

typedef struct hwotf_kerning_pair
{
    hwotf_u32 first, second; // codepoints
    hwotf_i16 amount;        // in pixels
} hwotf_kerning_pair;

typedef struct hwotf_bitmap_font_in
{
    const char * family;             // UTF-8; NULL: "Bitmap"
    hwotf_u16 size;                  // its strike's ppem; 0: line_height
    hwotf_u16 line_height, base;     // in pixels: a line, and its baseline from its top
    const hwotf_bitmap_glyph_in * glyphs;
    hwotf_u32 glyph_count;
    const hwotf_kerning_pair * kerning;
    hwotf_u32 kerning_count;
    // its pages, page_width by page_height, page_channels a pixel: 1
    // (coverage: an EBDT strike) or 4 (straight RGBA: a CBDT strike of PNGs)
    const hwotf_u8 * const * pages;
    hwotf_u16 page_count, page_width, page_height;
    hwotf_u8 page_channels;
    const char * const * page_files; // hwotf_parse_bmfont's: the pages' files, for the caller to load
} hwotf_bitmap_font_in;

// An OpenType font of a bitmap font: one strike at its size, no outlines
// (an empty glyf), its glyphs in codepoint order from glyph 1, its kerning a
// GPOS pair table, its units its pixels' (100 a pixel, fewer above 163
// ppem: hwotf_pixel_unit finds them). Too small (or NULL): hwotf_alloc and
// what it needs in *size; done: the font's length. Refused (unsupported):
// a glyph over 255 pixels, a bearing over 127, no glyphs.
HWOTF_EXPORT hwotf_result hwotf_build_bitmap_font(const hwotf_bitmap_font_in * in, void * out, hwotf_size cap, hwotf_size * size);

// BMFont's .fnt (text, XML or binary) into a font's description, its
// arrays and strings in buffer (too small: hwotf_alloc and *required_size);
// its pages named (page_files), for the caller to load and set (pages,
// page_channels). Packed fonts (glyphs in a page's channels) are
// unsupported.
HWOTF_EXPORT hwotf_result hwotf_parse_bmfont(const void * fnt, hwotf_size len, hwotf_bitmap_font_in * out,
    void * buffer, hwotf_size cap, hwotf_size * required_size);

// An image of glyphs on a grid
typedef struct hwotf_grid_sheet
{
    const hwotf_u8 * pixels;         // width by height, channels a pixel, its alpha the last
    hwotf_u16 width, height;
    hwotf_u8 channels;
    hwotf_u16 x, y;                  // the first cell's top left
    hwotf_u16 cell_width, cell_height;
    hwotf_u16 columns;               // a row's cells; 0: as many as fit
    hwotf_u16 baseline;              // a cell's, from its top
    const hwotf_u32 * codepoints;    // the cells', in order (0: a cell skipped)
    hwotf_u32 codepoint_count;
    hwotf_u8 spacing;                // after each glyph, trimmed to its inked columns
    hwotf_bool monospace;            // each its cell's width, not trimmed
} hwotf_grid_sheet;

// A grid sheet's glyphs (for hwotf_build_bitmap_font, the sheet its page,
// line_height its cell_height, base its baseline): each cell's inked box, a
// blank cell none; a space always, its advance the glyphs' most common.
// More than cap: hwotf_alloc (*count all of them).
HWOTF_EXPORT hwotf_result hwotf_grid_sheet_glyphs(const hwotf_grid_sheet * sheet, hwotf_bitmap_glyph_in * out, hwotf_u32 cap, hwotf_u32 * count);

// A font's legacy kern table (Microsoft's or Apple's, format 0) as a GPOS
// pair table: a copy of font index of data with GPOS added (the kern
// kept), for shapers that read only GPOS. A font with GPOS, or with no kern
// pairs: hwotf_unsupported (use it as it is). Too small: hwotf_alloc and
// *size; done: the copy's length.
HWOTF_EXPORT hwotf_result hwotf_add_gpos_kerning(const void * data, hwotf_size data_size, hwotf_u32 index,
    void * out, hwotf_size cap, hwotf_size * size);
#endif // HWOTF_WRITER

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
static void hwotf__bitmaps_init(hwotf_font * font, hwotf_u32 directory);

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
    font->colr = hwotf__find_table(font, directory, HWOTF_TAG('C', 'O', 'L', 'R'));
    font->cpal = hwotf__find_table(font, directory, HWOTF_TAG('C', 'P', 'A', 'L'));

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
    hwotf__bitmaps_init(font, directory);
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

/************************************* color glyphs *************************************/

#define HWOTF__PI 3.14159265358979f
#define HWOTF__NO_VARIATION 0xFFFFFFFFu

static hwotf_u32 hwotf__u24(const hwotf_font * f, hwotf_size o)
{
    return (hwotf__u8(f, o) << 16) | (hwotf__u8(f, o + 1u) << 8) | hwotf__u8(f, o + 2u);
}

HWOTF_EXPORT hwotf_u32 hwotf_palette_count(const hwotf_font * font)
{
    return font->cpal.length >= 12u ? hwotf__u16(font, font->cpal.offset + 4u) : 0u;
}

HWOTF_EXPORT hwotf_u32 hwotf_palette_size(const hwotf_font * font)
{
    return font->cpal.length >= 12u ? hwotf__u16(font, font->cpal.offset + 2u) : 0u;
}

HWOTF_EXPORT hwotf_result hwotf_palette_color(const hwotf_font * font, hwotf_u32 palette, hwotf_u32 index, hwotf_color * color)
{
    const hwotf_u32 palettes = hwotf_palette_count(font);
    if (palettes == 0u || index >= hwotf_palette_size(font)) return hwotf_error;
    if (palette >= palettes) palette = 0u;
    const hwotf_size cpal = font->cpal.offset;
    const hwotf_u32 first = hwotf__u16(font, cpal + 12u + 2u * palette);
    const hwotf_size record = cpal + hwotf__u32(font, cpal + 8u) + 4u * ((hwotf_size)first + index);
    if (!hwotf__in(font, record, 4u)) return hwotf_error;
    // BGRA
    *color = (hwotf_color){
        (float)hwotf__u8(font, record + 2u) / 255.0f,
        (float)hwotf__u8(font, record + 1u) / 255.0f,
        (float)hwotf__u8(font, record) / 255.0f,
        (float)hwotf__u8(font, record + 3u) / 255.0f,
    };
    return hwotf_ok;
}

typedef struct hwotf__paint
{
    const hwotf_font * f;
    const float * coords;
    const hwotf_paint_options * options;
    const hwotf_paint_sink * sink;
    hwotf_size colr;
    hwotf_size base_glyphs;
    hwotf_size layers;
    hwotf_size clips;
    hwotf_size var_map;
    hwotf_size var_store;
    hwotf_size active[HWOTF_MAX_PAINT_DEPTH];
    hwotf_u32 depth;
    hwotf_color_stop stops[HWOTF_MAX_COLOR_STOPS];
} hwotf__paint;

static void hwotf__paint_init(hwotf__paint * p, const hwotf_font * f, const float * coords)
{
    *p = (hwotf__paint){ .f = f, .coords = hwotf__varied(f, coords) ? coords : HWOTF_NULL };
    if (f->colr.length < 14u) return;
    p->colr = f->colr.offset;
    if (hwotf__u16(f, p->colr) >= 1u && f->colr.length >= 34u)
    {
        const hwotf_u32 base = hwotf__u32(f, p->colr + 14u), layers = hwotf__u32(f, p->colr + 18u), clips = hwotf__u32(f, p->colr + 22u);
        const hwotf_u32 map = hwotf__u32(f, p->colr + 26u), store = hwotf__u32(f, p->colr + 30u);
        p->base_glyphs = base != 0u ? p->colr + base : 0u;
        p->layers = layers != 0u ? p->colr + layers : 0u;
        p->clips = clips != 0u ? p->colr + clips : 0u;
        p->var_map = map != 0u ? p->colr + map : 0u;
        p->var_store = store != 0u ? p->colr + store : 0u;
    }
}

// a COLRv1 base glyph's paint (0: none)
static hwotf_size hwotf__paint_root(const hwotf__paint * p, hwotf_u32 glyph)
{
    if (p->base_glyphs == 0u) return 0u;
    const hwotf_font * f = p->f;
    hwotf_u32 lo = 0u, hi = hwotf__u32(f, p->base_glyphs);
    if (hi > f->size / 6u) return 0u;
    while (lo < hi)
    {
        const hwotf_u32 mid = lo + (hi - lo) / 2u;
        const hwotf_size record = p->base_glyphs + 4u + 6u * (hwotf_size)mid;
        const hwotf_u32 id = hwotf__u16(f, record);
        if (id == glyph) return p->base_glyphs + hwotf__u32(f, record + 2u);
        if (id < glyph) lo = mid + 1u;
        else hi = mid;
    }
    return 0u;
}

// a COLRv0 base glyph's layers
static hwotf_bool hwotf__colr_v0(const hwotf__paint * p, hwotf_u32 glyph, hwotf_u32 * first, hwotf_u32 * count)
{
    if (p->colr == 0u) return hwotf_false;
    const hwotf_font * f = p->f;
    const hwotf_size records = p->colr + hwotf__u32(f, p->colr + 4u);
    hwotf_u32 lo = 0u, hi = hwotf__u16(f, p->colr + 2u);
    while (lo < hi)
    {
        const hwotf_u32 mid = lo + (hi - lo) / 2u;
        const hwotf_size record = records + 6u * (hwotf_size)mid;
        const hwotf_u32 id = hwotf__u16(f, record);
        if (id == glyph)
        {
            *first = hwotf__u16(f, record + 2u);
            *count = hwotf__u16(f, record + 4u);
            return *count > 0u;
        }
        if (id < glyph) lo = mid + 1u;
        else hi = mid;
    }
    return hwotf_false;
}

HWOTF_EXPORT hwotf_bool hwotf_glyph_has_color(const hwotf_font * font, hwotf_u32 glyph)
{
    hwotf__paint p;
    hwotf__paint_init(&p, font, HWOTF_NULL);
    hwotf_u32 first, count;
    return hwotf__paint_root(&p, glyph) != 0u || hwotf__colr_v0(&p, glyph, &first, &count);
}

// a variable paint's field delta (field i after var_base), in the field's raw units
static float hwotf__paint_delta(const hwotf__paint * p, hwotf_u32 var_base, hwotf_u32 i)
{
    if (p->coords == HWOTF_NULL || p->var_store == 0u || var_base == HWOTF__NO_VARIATION) return 0.0f;
    const hwotf_u32 index = var_base + i;
    hwotf_u32 outer = index >> 16, inner = index & 0xFFFFu;
    if (p->var_map != 0u) hwotf__delta_map(p->f, p->var_map, index, &outer, &inner);
    if (outer == 0xFFFFu && inner == 0xFFFFu) return 0.0f;
    return hwotf__item_delta(p->f, p->var_store, outer, inner, p->coords);
}

static hwotf_color hwotf__paint_color(const hwotf__paint * p, hwotf_u32 index, float alpha)
{
    hwotf_color c = { 0.0f, 0.0f, 0.0f, 1.0f };
    const hwotf_paint_options * o = p->options;
    if (index == 0xFFFFu) c = o->foreground;
    else if (index < o->colors_len && o->colors[index].a >= 0.0f) c = o->colors[index];
    else if (hwotf_palette_color(p->f, o->palette, index, &c) != hwotf_ok) c = (hwotf_color){ 0.0f, 0.0f, 0.0f, 1.0f };
    c.a *= alpha < 0.0f ? 0.0f : alpha > 1.0f ? 1.0f : alpha;
    return c;
}

static void hwotf__transform_mul(float * a, const float * b)
{
    const float r[6] = {
        a[0] * b[0] + a[2] * b[1], a[1] * b[0] + a[3] * b[1],
        a[0] * b[2] + a[2] * b[3], a[1] * b[2] + a[3] * b[3],
        a[0] * b[4] + a[2] * b[5] + a[4], a[1] * b[4] + a[3] * b[5] + a[5],
    };
    for (int i = 0; i < 6; i++) a[i] = r[i];
}

// a transform paint's matrix and child; false for other formats
static hwotf_bool hwotf__paint_transform(const hwotf__paint * p, hwotf_size at, float * m, hwotf_size * child)
{
    const hwotf_font * f = p->f;
    const hwotf_u32 format = hwotf__u8(f, at);
    if (format < 12u || format > 31u) return hwotf_false;
    const hwotf_bool var = (format & 1u) != 0u;
    *child = at + hwotf__u24(f, at + 1u);
    m[0] = 1.0f; m[1] = 0.0f; m[2] = 0.0f; m[3] = 1.0f; m[4] = 0.0f; m[5] = 0.0f;
    float cx = 0.0f, cy = 0.0f;
    hwotf_bool center = hwotf_false;
    switch (format)
    {
        case 12u: case 13u:
        {
            const hwotf_size t = at + hwotf__u24(f, at + 4u);
            const hwotf_u32 base = var ? hwotf__u32(f, t + 24u) : HWOTF__NO_VARIATION;
            for (hwotf_u32 i = 0; i < 6u; i++) m[i] = (hwotf__fixed(f, t + 4u * i) * 65536.0f + hwotf__paint_delta(p, base, i)) / 65536.0f;
        } break;
        case 14u: case 15u:
        {
            const hwotf_u32 base = var ? hwotf__u32(f, at + 8u) : HWOTF__NO_VARIATION;
            m[4] = (float)hwotf__i16(f, at + 4u) + hwotf__paint_delta(p, base, 0u);
            m[5] = (float)hwotf__i16(f, at + 6u) + hwotf__paint_delta(p, base, 1u);
        } break;
        case 16u: case 17u: case 18u: case 19u:
        {
            const hwotf_bool around = format >= 18u;
            const hwotf_u32 base = var ? hwotf__u32(f, at + (around ? 12u : 8u)) : HWOTF__NO_VARIATION;
            m[0] = ((float)hwotf__i16(f, at + 4u) + hwotf__paint_delta(p, base, 0u)) / 16384.0f;
            m[3] = ((float)hwotf__i16(f, at + 6u) + hwotf__paint_delta(p, base, 1u)) / 16384.0f;
            if (around)
            {
                cx = (float)hwotf__i16(f, at + 8u) + hwotf__paint_delta(p, base, 2u);
                cy = (float)hwotf__i16(f, at + 10u) + hwotf__paint_delta(p, base, 3u);
                center = hwotf_true;
            }
        } break;
        case 20u: case 21u: case 22u: case 23u:
        {
            const hwotf_bool around = format >= 22u;
            const hwotf_u32 base = var ? hwotf__u32(f, at + (around ? 10u : 6u)) : HWOTF__NO_VARIATION;
            m[0] = m[3] = ((float)hwotf__i16(f, at + 4u) + hwotf__paint_delta(p, base, 0u)) / 16384.0f;
            if (around)
            {
                cx = (float)hwotf__i16(f, at + 6u) + hwotf__paint_delta(p, base, 1u);
                cy = (float)hwotf__i16(f, at + 8u) + hwotf__paint_delta(p, base, 2u);
                center = hwotf_true;
            }
        } break;
        case 24u: case 25u: case 26u: case 27u:
        {
            const hwotf_bool around = format >= 26u;
            const hwotf_u32 base = var ? hwotf__u32(f, at + (around ? 10u : 6u)) : HWOTF__NO_VARIATION;
            const float a = ((float)hwotf__i16(f, at + 4u) + hwotf__paint_delta(p, base, 0u)) / 16384.0f * HWOTF__PI;
            const float c = HWOTF_COSF(a), s = HWOTF_SINF(a);
            m[0] = c; m[1] = s; m[2] = -s; m[3] = c;
            if (around)
            {
                cx = (float)hwotf__i16(f, at + 6u) + hwotf__paint_delta(p, base, 1u);
                cy = (float)hwotf__i16(f, at + 8u) + hwotf__paint_delta(p, base, 2u);
                center = hwotf_true;
            }
        } break;
        default:
        {
            const hwotf_bool around = format >= 30u;
            const hwotf_u32 base = var ? hwotf__u32(f, at + (around ? 12u : 8u)) : HWOTF__NO_VARIATION;
            const float x = ((float)hwotf__i16(f, at + 4u) + hwotf__paint_delta(p, base, 0u)) / 16384.0f * HWOTF__PI;
            const float y = ((float)hwotf__i16(f, at + 6u) + hwotf__paint_delta(p, base, 1u)) / 16384.0f * HWOTF__PI;
            m[1] = HWOTF_TANF(y);
            m[2] = -HWOTF_TANF(x);
            if (around)
            {
                cx = (float)hwotf__i16(f, at + 8u) + hwotf__paint_delta(p, base, 2u);
                cy = (float)hwotf__i16(f, at + 10u) + hwotf__paint_delta(p, base, 3u);
                center = hwotf_true;
            }
        } break;
    }
    if (center)
    {
        m[4] = cx - (m[0] * cx + m[2] * cy);
        m[5] = cy - (m[1] * cx + m[3] * cy);
    }
    return hwotf_true;
}

// a color line's stops into p->stops, sorted; false when it can't be read
static hwotf_bool hwotf__color_line(hwotf__paint * p, hwotf_size line, hwotf_bool var, hwotf_fill * fill)
{
    const hwotf_font * f = p->f;
    const hwotf_u32 extend = hwotf__u8(f, line);
    const hwotf_u32 n = hwotf__u16(f, line + 1u);
    if (n == 0u || n > HWOTF_MAX_COLOR_STOPS) return hwotf_false;
    const hwotf_size stride = var ? 10u : 6u;
    for (hwotf_u32 i = 0; i < n; i++)
    {
        const hwotf_size s = line + 3u + stride * i;
        const hwotf_u32 base = var ? hwotf__u32(f, s + 6u) : HWOTF__NO_VARIATION;
        hwotf_color_stop stop = {
            .offset = ((float)hwotf__i16(f, s) + hwotf__paint_delta(p, base, 0u)) / 16384.0f,
            .color = hwotf__paint_color(p, hwotf__u16(f, s + 2u), ((float)hwotf__i16(f, s + 4u) + hwotf__paint_delta(p, base, 1u)) / 16384.0f),
        };
        hwotf_u32 j = i;
        while (j > 0u && p->stops[j - 1u].offset > stop.offset) { p->stops[j] = p->stops[j - 1u]; j--; }
        p->stops[j] = stop;
    }
    fill->extend = extend <= 2u ? (hwotf_extend)extend : hwotf_extend_pad;
    fill->stops = p->stops;
    fill->stops_len = n;
    return hwotf_true;
}

static float hwotf__lerp(float a, float b, float t)
{
    return a + (b - a) * t;
}

// a fill paint: none (other formats), one, or one that draws nothing
typedef enum hwotf__fill_result
{
    hwotf__fill_none = 0,
    hwotf__fill_draw,
    hwotf__fill_empty,
} hwotf__fill_result;

static hwotf__fill_result hwotf__paint_fill(hwotf__paint * p, hwotf_size at, hwotf_fill * fill)
{
    const hwotf_font * f = p->f;
    const hwotf_u32 format = hwotf__u8(f, at);
    if (format < 2u || format > 9u) return hwotf__fill_none;
    const hwotf_bool var = (format & 1u) != 0u;
    *fill = (hwotf_fill){0};
    if (format <= 3u)
    {
        const hwotf_u32 base = var ? hwotf__u32(f, at + 5u) : HWOTF__NO_VARIATION;
        fill->kind = hwotf_fill_solid;
        fill->color = hwotf__paint_color(p, hwotf__u16(f, at + 1u), ((float)hwotf__i16(f, at + 3u) + hwotf__paint_delta(p, base, 0u)) / 16384.0f);
        return hwotf__fill_draw;
    }
    if (!hwotf__color_line(p, at + hwotf__u24(f, at + 1u), var, fill)) return hwotf__fill_empty;
    float o0 = p->stops[0].offset, o1 = p->stops[fill->stops_len - 1u].offset;
    // all stops at one offset: a hard stop there when padded (the range widened
    // around it), nothing when repeated or reflected
    const hwotf_bool coincident = o1 - o0 <= 1e-6f;
    if (coincident)
    {
        if (fill->extend != hwotf_extend_pad) return hwotf__fill_empty;
        const hwotf_color first = p->stops[0].color, last = p->stops[fill->stops_len - 1u].color;
        p->stops[0] = (hwotf_color_stop){ 0.0f, first };
        p->stops[1] = (hwotf_color_stop){ 0.5f, first };
        p->stops[2] = (hwotf_color_stop){ 0.5f, last };
        p->stops[3] = (hwotf_color_stop){ 1.0f, last };
        fill->stops_len = 4u;
        o0 -= 1.0f;
        o1 += 1.0f;
    }

    if (format <= 5u)
    {
        const hwotf_u32 base = var ? hwotf__u32(f, at + 16u) : HWOTF__NO_VARIATION;
        float v[6];
        for (hwotf_u32 i = 0; i < 6u; i++) v[i] = (float)hwotf__i16(f, at + 4u + 2u * i) + hwotf__paint_delta(p, base, i);
        // p1 projected onto the line through p0 perpendicular to p0p2
        float x1 = v[2], y1 = v[3];
        const float nx = -(v[5] - v[1]), ny = v[4] - v[0];
        const float nn = nx * nx + ny * ny;
        if (nn > 0.0f)
        {
            const float t = ((v[2] - v[0]) * nx + (v[3] - v[1]) * ny) / nn;
            x1 = v[0] + nx * t;
            y1 = v[1] + ny * t;
        }
        fill->kind = hwotf_fill_linear;
        fill->x0 = hwotf__lerp(v[0], x1, o0);
        fill->y0 = hwotf__lerp(v[1], y1, o0);
        fill->x1 = hwotf__lerp(v[0], x1, o1);
        fill->y1 = hwotf__lerp(v[1], y1, o1);
    }
    else if (format <= 7u)
    {
        const hwotf_u32 base = var ? hwotf__u32(f, at + 16u) : HWOTF__NO_VARIATION;
        float v[6];
        for (hwotf_u32 i = 0; i < 6u; i++)
        {
            const float raw = (i == 2u || i == 5u) ? (float)hwotf__u16(f, at + 4u + 2u * i) : (float)hwotf__i16(f, at + 4u + 2u * i);
            v[i] = raw + hwotf__paint_delta(p, base, i);
        }
        fill->kind = hwotf_fill_radial;
        fill->x0 = hwotf__lerp(v[0], v[3], o0);
        fill->y0 = hwotf__lerp(v[1], v[4], o0);
        fill->r0 = hwotf__lerp(v[2], v[5], o0);
        fill->x1 = hwotf__lerp(v[0], v[3], o1);
        fill->y1 = hwotf__lerp(v[1], v[4], o1);
        fill->r1 = hwotf__lerp(v[2], v[5], o1);
        if (fill->r0 < 0.0f) fill->r0 = 0.0f;
        if (fill->r1 < 0.0f) fill->r1 = 0.0f;
    }
    else
    {
        const hwotf_u32 base = var ? hwotf__u32(f, at + 12u) : HWOTF__NO_VARIATION;
        fill->kind = hwotf_fill_sweep;
        fill->x0 = (float)hwotf__i16(f, at + 4u) + hwotf__paint_delta(p, base, 0u);
        fill->y0 = (float)hwotf__i16(f, at + 6u) + hwotf__paint_delta(p, base, 1u);
        // biased angles: 1.0 more than the half turns
        const float a0 = (((float)hwotf__i16(f, at + 8u) + hwotf__paint_delta(p, base, 2u)) / 16384.0f + 1.0f) * HWOTF__PI;
        const float a1 = (((float)hwotf__i16(f, at + 10u) + hwotf__paint_delta(p, base, 3u)) / 16384.0f + 1.0f) * HWOTF__PI;
        fill->start_angle = hwotf__lerp(a0, a1, o0);
        fill->end_angle = hwotf__lerp(a0, a1, o1);
    }

    // a sweep over no angle: a hard split when padded, nothing otherwise
    if (fill->kind == hwotf_fill_sweep && fill->extend != hwotf_extend_pad)
    {
        const float span = fill->end_angle - fill->start_angle;
        if (span < 1e-6f && span > -1e-6f) return hwotf__fill_empty;
    }
    if (!coincident)
    {
        for (hwotf_u32 i = 0; i < fill->stops_len; i++) p->stops[i].offset = (p->stops[i].offset - o0) / (o1 - o0);
        // exactly 0 and 1 at the ends
        p->stops[0].offset = 0.0f;
        p->stops[fill->stops_len - 1u].offset = 1.0f;
    }
    return hwotf__fill_draw;
}

static void hwotf__clip_box(const hwotf__paint * p, hwotf_u32 glyph, hwotf_bool * found, hwotf_box * box)
{
    *found = hwotf_false;
    if (p->clips == 0u) return;
    const hwotf_font * f = p->f;
    const hwotf_u32 n = hwotf__u32(f, p->clips + 1u);
    if (n > f->size / 7u) return;
    for (hwotf_u32 i = 0; i < n; i++)
    {
        const hwotf_size clip = p->clips + 5u + 7u * (hwotf_size)i;
        if (glyph < hwotf__u16(f, clip) || glyph > hwotf__u16(f, clip + 2u)) continue;
        const hwotf_size b = p->clips + hwotf__u24(f, clip + 4u);
        const hwotf_u32 format = hwotf__u8(f, b);
        const hwotf_u32 base = format == 2u ? hwotf__u32(f, b + 9u) : HWOTF__NO_VARIATION;
        box->x0 = (float)hwotf__i16(f, b + 1u) + hwotf__paint_delta(p, base, 0u);
        box->y0 = (float)hwotf__i16(f, b + 3u) + hwotf__paint_delta(p, base, 1u);
        box->x1 = (float)hwotf__i16(f, b + 5u) + hwotf__paint_delta(p, base, 2u);
        box->y1 = (float)hwotf__i16(f, b + 7u) + hwotf__paint_delta(p, base, 3u);
        *found = format == 1u || format == 2u;
        return;
    }
}

static hwotf_result hwotf__paint_run(hwotf__paint * p, hwotf_size at);

static hwotf_result hwotf__paint_glyph_root(hwotf__paint * p, hwotf_u32 glyph)
{
    const hwotf_size root = hwotf__paint_root(p, glyph);
    if (root == 0u) return hwotf_error;
    hwotf_bool clipped;
    hwotf_box box;
    hwotf__clip_box(p, glyph, &clipped, &box);
    if (clipped) p->sink->push_clip_box(p->sink->user, &box);
    const hwotf_result result = hwotf__paint_run(p, root);
    if (clipped) p->sink->pop_clip(p->sink->user);
    return result;
}

static hwotf_result hwotf__paint_run(hwotf__paint * p, hwotf_size at)
{
    const hwotf_font * f = p->f;
    const hwotf_paint_sink * sink = p->sink;
    if (at == 0u || at >= f->size) return hwotf_error;
    // a cycle, or too deep: that branch draws nothing
    if (p->depth >= HWOTF_MAX_PAINT_DEPTH) return hwotf_ok;
    for (hwotf_u32 i = 0; i < p->depth; i++)
    {
        if (p->active[i] == at) return hwotf_ok;
    }
    p->active[p->depth++] = at;
    hwotf_result result = hwotf_ok;
    const hwotf_u32 format = hwotf__u8(f, at);
    float m[6];
    hwotf_size child;
    hwotf_fill fill;
    if (format == 1u)
    {
        const hwotf_u32 n = hwotf__u8(f, at + 1u), first = hwotf__u32(f, at + 2u);
        if (p->layers == 0u || (hwotf_size)first + n > hwotf__u32(f, p->layers)) result = hwotf_error;
        for (hwotf_u32 i = 0; i < n && result == hwotf_ok; i++)
        {
            result = hwotf__paint_run(p, p->layers + hwotf__u32(f, p->layers + 4u + 4u * ((hwotf_size)first + i)));
        }
    }
    else if (format >= 2u && format <= 9u)
    {
        if (hwotf__paint_fill(p, at, &fill) == hwotf__fill_draw) sink->fill(sink->user, &fill);
    }
    else if (format == 10u)
    {
        const hwotf_u32 glyph = hwotf__u16(f, at + 4u);
        child = at + hwotf__u24(f, at + 1u);
        // through transforms to a fill: the glyph filled
        float t[6] = { 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f };
        hwotf_size leaf = child, next;
        hwotf_u32 hops = 0u;
        while (hops++ < HWOTF_MAX_PAINT_DEPTH && hwotf__paint_transform(p, leaf, m, &next))
        {
            hwotf__transform_mul(t, m);
            leaf = next;
        }
        const hwotf_u32 leaf_format = hwotf__u8(f, leaf);
        if (sink->fill_glyph != HWOTF_NULL && leaf_format >= 2u && leaf_format <= 9u)
        {
            const hwotf_bool identity = t[0] == 1.0f && t[1] == 0.0f && t[2] == 0.0f && t[3] == 1.0f && t[4] == 0.0f && t[5] == 0.0f;
            if (hwotf__paint_fill(p, leaf, &fill) == hwotf__fill_draw) sink->fill_glyph(sink->user, glyph, identity ? HWOTF_NULL : t, &fill);
        }
        else
        {
            sink->push_clip_glyph(sink->user, glyph);
            result = hwotf__paint_run(p, child);
            sink->pop_clip(sink->user);
        }
    }
    else if (format == 11u) result = hwotf__paint_glyph_root(p, hwotf__u16(f, at + 1u));
    else if (hwotf__paint_transform(p, at, m, &child))
    {
        sink->push_transform(sink->user, m);
        result = hwotf__paint_run(p, child);
        sink->pop_transform(sink->user);
    }
    else if (format == 32u)
    {
        const hwotf_size source = at + hwotf__u24(f, at + 1u);
        const hwotf_u32 mode = hwotf__u8(f, at + 4u);
        const hwotf_size backdrop = at + hwotf__u24(f, at + 5u);
        sink->push_group(sink->user, hwotf_composite_src_over);
        result = hwotf__paint_run(p, backdrop);
        if (result == hwotf_ok)
        {
            sink->push_group(sink->user, mode <= hwotf_composite_luminosity ? (hwotf_composite)mode : hwotf_composite_src_over);
            result = hwotf__paint_run(p, source);
            sink->pop_group(sink->user);
        }
        sink->pop_group(sink->user);
    }
    // unknown formats (newer versions) draw nothing
    p->depth--;
    return result;
}

HWOTF_EXPORT hwotf_result hwotf_glyph_paint(const hwotf_font * font, const float * coords, hwotf_u32 glyph,
    const hwotf_paint_options * options, const hwotf_paint_sink * sink)
{
    static const hwotf_paint_options defaults = { .foreground = { 0.0f, 0.0f, 0.0f, 1.0f } };
    hwotf__paint p;
    hwotf__paint_init(&p, font, coords);
    p.options = options != HWOTF_NULL ? options : &defaults;
    p.sink = sink;
    if (hwotf__paint_root(&p, glyph) != 0u) return hwotf__paint_glyph_root(&p, glyph);

    hwotf_u32 first, count;
    if (!hwotf__colr_v0(&p, glyph, &first, &count)) return hwotf_unsupported;
    const hwotf_size layers = p.colr + hwotf__u32(font, p.colr + 8u);
    const hwotf_u32 layers_n = hwotf__u16(font, p.colr + 12u);
    if ((hwotf_size)first + count > layers_n) return hwotf_error;
    for (hwotf_u32 i = 0; i < count; i++)
    {
        const hwotf_size layer = layers + 4u * ((hwotf_size)first + i);
        const hwotf_fill fill = { .kind = hwotf_fill_solid, .color = hwotf__paint_color(&p, hwotf__u16(font, layer + 2u), 1.0f) };
        const hwotf_u32 layer_glyph = hwotf__u16(font, layer);
        if (sink->fill_glyph != HWOTF_NULL) sink->fill_glyph(sink->user, layer_glyph, HWOTF_NULL, &fill);
        else
        {
            sink->push_clip_glyph(sink->user, layer_glyph);
            sink->fill(sink->user, &fill);
            sink->pop_clip(sink->user);
        }
    }
    return hwotf_ok;
}

// the box of a paint's glyphs (their glyf/CFF boxes through the transforms)
typedef struct hwotf__bounds
{
    const hwotf_font * font;
    const float * coords;
    float stack[HWOTF_MAX_PAINT_DEPTH][6];
    hwotf_u32 depth;
    hwotf_box box;
    hwotf_bool any;
} hwotf__bounds;

static void hwotf__bounds_glyph(hwotf__bounds * b, hwotf_u32 glyph)
{
    hwotf_box g;
    double buffer[2048];
    if (hwotf_glyph_box(b->font, b->coords, glyph, sizeof(buffer), buffer, HWOTF_NULL, &g) != hwotf_ok &&
        hwotf_glyph_box(b->font, HWOTF_NULL, glyph, 0, HWOTF_NULL, HWOTF_NULL, &g) != hwotf_ok) return;
    if (g.x0 >= g.x1 && g.y0 >= g.y1) return;
    const float * m = b->stack[b->depth];
    const float xs[2] = { g.x0, g.x1 }, ys[2] = { g.y0, g.y1 };
    for (int i = 0; i < 4; i++)
    {
        const float x = xs[i & 1], y = ys[i >> 1];
        const float tx = m[0] * x + m[2] * y + m[4], ty = m[1] * x + m[3] * y + m[5];
        if (!b->any || tx < b->box.x0) b->box.x0 = tx;
        if (!b->any || ty < b->box.y0) b->box.y0 = ty;
        if (!b->any || tx > b->box.x1) b->box.x1 = tx;
        if (!b->any || ty > b->box.y1) b->box.y1 = ty;
        b->any = hwotf_true;
    }
}

static void hwotf__bounds_push(void * user, const float * m)
{
    hwotf__bounds * b = user;
    if (b->depth + 1u >= HWOTF_MAX_PAINT_DEPTH) return;
    for (int i = 0; i < 6; i++) b->stack[b->depth + 1u][i] = b->stack[b->depth][i];
    hwotf__transform_mul(b->stack[b->depth + 1u], m);
    b->depth++;
}
static void hwotf__bounds_pop(void * user) { hwotf__bounds * b = user; if (b->depth > 0u) b->depth--; }
static void hwotf__bounds_clip_glyph(void * user, hwotf_u32 glyph) { hwotf__bounds_glyph(user, glyph); }
static void hwotf__bounds_clip_box(void * user, const hwotf_box * box) { (void)user; (void)box; }
static void hwotf__bounds_nothing(void * user) { (void)user; }
static void hwotf__bounds_group(void * user, hwotf_composite mode) { (void)user; (void)mode; }
static void hwotf__bounds_fill(void * user, const hwotf_fill * fill) { (void)user; (void)fill; }
static void hwotf__bounds_fill_glyph(void * user, hwotf_u32 glyph, const float * t, const hwotf_fill * fill)
{
    (void)fill;
    (void)t;
    hwotf__bounds_glyph(user, glyph);
}

HWOTF_EXPORT hwotf_result hwotf_glyph_paint_box(const hwotf_font * font, const float * coords, hwotf_u32 glyph, hwotf_box * box)
{
    hwotf__paint p;
    hwotf__paint_init(&p, font, coords);
    hwotf_bool clipped;
    if (hwotf__paint_root(&p, glyph) != 0u)
    {
        hwotf__clip_box(&p, glyph, &clipped, box);
        if (clipped) return hwotf_ok;
    }
    else if (!hwotf_glyph_has_color(font, glyph)) return hwotf_unsupported;

    hwotf__bounds b = { .font = font, .coords = coords };
    b.stack[0][0] = 1.0f; b.stack[0][3] = 1.0f;
    const hwotf_paint_sink sink = {
        .user = &b, .push_transform = hwotf__bounds_push, .pop_transform = hwotf__bounds_pop,
        .push_clip_glyph = hwotf__bounds_clip_glyph, .push_clip_box = hwotf__bounds_clip_box, .pop_clip = hwotf__bounds_nothing,
        .push_group = hwotf__bounds_group, .pop_group = hwotf__bounds_nothing, .fill = hwotf__bounds_fill,
        .fill_glyph = hwotf__bounds_fill_glyph,
    };
    const hwotf_result result = hwotf_glyph_paint(font, coords, glyph, HWOTF_NULL, &sink);
    if (result != hwotf_ok) return result;
    *box = b.any ? b.box : (hwotf_box){0};
    return hwotf_ok;
}

/************************************* bitmap strikes *************************************/

enum
{
    hwotf__bitmaps_none = 0,
    // CBLC/CBDT or EBLC/EBDT (one layout)
    hwotf__bitmaps_eblc,
    hwotf__bitmaps_sbix,
};

static hwotf_i32 hwotf__i8(const hwotf_font * f, hwotf_size o)
{
    return (hwotf_i8)(hwotf_u8)hwotf__u8(f, o);
}

// (the font's bitmap tables: the first it has)
static void hwotf__bitmaps_init(hwotf_font * font, const hwotf_u32 directory)
{
    const hwotf_u32 pairs[3][2] = {
        { HWOTF_TAG('C', 'B', 'L', 'C'), HWOTF_TAG('C', 'B', 'D', 'T') },
        { HWOTF_TAG('E', 'B', 'L', 'C'), HWOTF_TAG('E', 'B', 'D', 'T') },
        { HWOTF_TAG('b', 'l', 'o', 'c'), HWOTF_TAG('b', 'd', 'a', 't') },
    };
    for (int i = 0; i < 3; i++)
    {
        const hwotf_table loc = hwotf__find_table(font, directory, pairs[i][0]);
        const hwotf_table dat = hwotf__find_table(font, directory, pairs[i][1]);
        if (loc.length >= 8u && dat.length > 0u)
        {
            const hwotf_u32 n = hwotf__u32(font, loc.offset + 4u);
            if ((hwotf_size)n * 48u + 8u > loc.length) continue;
            font->bitmap_locations = loc;
            font->bitmap_data = dat;
            font->bitmaps = hwotf__bitmaps_eblc;
            font->bitmaps_color = i == 0;
            font->strike_count = n;
            return;
        }
    }
    const hwotf_table sbix = hwotf__find_table(font, directory, HWOTF_TAG('s', 'b', 'i', 'x'));
    if (sbix.length >= 8u)
    {
        const hwotf_u32 n = hwotf__u32(font, sbix.offset + 4u);
        if ((hwotf_size)n * 4u + 8u > sbix.length) return;
        font->bitmap_data = sbix;
        font->bitmaps = hwotf__bitmaps_sbix;
        font->bitmaps_color = 1;
        font->strike_count = n;
    }
}

HWOTF_EXPORT hwotf_u32 hwotf_strike_count(const hwotf_font * font)
{
    return font->strike_count;
}

HWOTF_EXPORT hwotf_result hwotf_get_strike(const hwotf_font * font, const hwotf_u32 strike, hwotf_strike * out)
{
    if (strike >= font->strike_count || out == HWOTF_NULL) return hwotf_error;
    if (font->bitmaps == hwotf__bitmaps_sbix)
    {
        const hwotf_u32 s = font->bitmap_data.offset + hwotf__u32(font, font->bitmap_data.offset + 8u + 4u * strike);
        const hwotf_u32 ppem = hwotf__u16(font, s);
        const hwotf_metrics m = hwotf_font_metrics(font);
        const float k = font->units_per_em > 0u ? (float)ppem / (float)font->units_per_em : 0.0f;
        *out = (hwotf_strike){
            .ppem_x = (hwotf_u16)ppem, .ppem_y = (hwotf_u16)ppem, .bit_depth = 32, .kind = hwotf_strike_color,
            .ascender = (hwotf_i8)(m.ascender * k + 0.5f), .descender = (hwotf_i8)(m.descender * k - 0.5f),
            .first_glyph = 0, .last_glyph = (hwotf_u16)(font->glyph_count > 0u ? font->glyph_count - 1u : 0u),
        };
        return hwotf_ok;
    }
    const hwotf_u32 r = font->bitmap_locations.offset + 8u + 48u * strike;
    const hwotf_u32 depth = hwotf__u8(font, r + 46u);
    *out = (hwotf_strike){
        .ppem_x = (hwotf_u16)hwotf__u8(font, r + 44u),
        .ppem_y = (hwotf_u16)hwotf__u8(font, r + 45u),
        .bit_depth = (hwotf_u8)depth,
        .kind = font->bitmaps_color ? hwotf_strike_color : depth == 1u ? hwotf_strike_mono : hwotf_strike_gray,
        .ascender = (hwotf_i8)hwotf__i8(font, r + 16u),
        .descender = (hwotf_i8)hwotf__i8(font, r + 17u),
        .first_glyph = (hwotf_u16)hwotf__u16(font, r + 40u),
        .last_glyph = (hwotf_u16)hwotf__u16(font, r + 42u),
    };
    return hwotf_ok;
}

HWOTF_EXPORT hwotf_i32 hwotf_find_strike(const hwotf_font * font, const hwotf_u32 ppem, hwotf_u32 * const scale)
{
    hwotf_i32 best = -1;
    hwotf_u32 best_ppem = 0;
    for (hwotf_u32 i = 0; i < font->strike_count; i++)
    {
        hwotf_strike s;
        if (hwotf_get_strike(font, i, &s) != hwotf_ok || s.ppem_y == 0u) continue;
        if (s.ppem_y == ppem)
        {
            if (scale != HWOTF_NULL) *scale = 1u;
            return (hwotf_i32)i;
        }
        if (ppem % s.ppem_y == 0u && s.ppem_y > best_ppem) best = (hwotf_i32)i, best_ppem = s.ppem_y;
    }
    if (best >= 0 && scale != HWOTF_NULL) *scale = ppem / best_ppem;
    return best;
}

// (small and big glyph metrics into a bitmap)
static void hwotf__small_metrics(const hwotf_font * f, const hwotf_u32 o, hwotf_glyph_bitmap * b)
{
    b->height = (hwotf_u16)hwotf__u8(f, o);
    b->width = (hwotf_u16)hwotf__u8(f, o + 1u);
    b->bearing_x = (hwotf_i16)hwotf__i8(f, o + 2u);
    b->bearing_y = (hwotf_i16)hwotf__i8(f, o + 3u);
    b->advance = (hwotf_u16)hwotf__u8(f, o + 4u);
}

static hwotf_result hwotf__sbix_glyph(const hwotf_font * f, const hwotf_u32 strike, hwotf_u32 glyph, hwotf_glyph_bitmap * out)
{
    const hwotf_u32 s = f->bitmap_data.offset + hwotf__u32(f, f->bitmap_data.offset + 8u + 4u * strike);
    const hwotf_u32 ppem = hwotf__u16(f, s);
    // ('dupe's followed, a few deep)
    for (int depth = 0; depth < 4; depth++)
    {
        if (glyph >= f->glyph_count) return hwotf_error;
        const hwotf_u32 o0 = hwotf__u32(f, s + 4u + 4u * glyph), o1 = hwotf__u32(f, s + 8u + 4u * glyph);
        if (o1 <= o0 || o1 - o0 < 8u) return hwotf_unsupported;
        const hwotf_u32 at = s + o0;
        if (!hwotf__in(f, at, o1 - o0) || at + (o1 - o0) > f->bitmap_data.offset + f->bitmap_data.length) return hwotf_error;
        const hwotf_u32 type = hwotf__u32(f, at + 4u);
        if (type == HWOTF_TAG('d', 'u', 'p', 'e'))
        {
            glyph = hwotf__u16(f, at + 8u);
            continue;
        }
        if (type != HWOTF_TAG('p', 'n', 'g', ' ')) return hwotf_unsupported;
        const hwotf_u32 png = at + 8u, len = o1 - o0 - 8u;
        // (its size from the PNG's header)
        const hwotf_u32 w = hwotf__u32(f, png + 16u), h = hwotf__u32(f, png + 20u);
        if (len < 24u || w > 0xffffu || h > 0xffffu) return hwotf_error;
        const hwotf_u32 hm = f->hmetric_count > 0u ? (glyph < f->hmetric_count ? glyph : f->hmetric_count - 1u) : 0u;
        const hwotf_u32 advance = f->hmtx.length >= 4u * (hm + 1u) ? hwotf__u16(f, f->hmtx.offset + 4u * hm) : 0u;
        *out = (hwotf_glyph_bitmap){
            .width = (hwotf_u16)w, .height = (hwotf_u16)h,
            .bearing_x = (hwotf_i16)hwotf__i16(f, at), .bearing_y = (hwotf_i16)(hwotf__i16(f, at + 2u) + (hwotf_i32)h),
            .advance = (hwotf_u16)(f->units_per_em > 0u ? (advance * ppem + f->units_per_em / 2u) / f->units_per_em : 0u),
            .format = hwotf_bitmap_png, .bit_depth = 32, .data = f->data + png, .data_len = len,
        };
        return hwotf_ok;
    }
    return hwotf_error;
}

HWOTF_EXPORT hwotf_result hwotf_get_glyph_bitmap(const hwotf_font * font, const hwotf_u32 strike, const hwotf_u32 glyph, hwotf_glyph_bitmap * const out)
{
    if (strike >= font->strike_count || out == HWOTF_NULL) return hwotf_error;
    if (font->bitmaps == hwotf__bitmaps_sbix) return hwotf__sbix_glyph(font, strike, glyph, out);
    const hwotf_font * const f = font;
    const hwotf_u32 loc = f->bitmap_locations.offset;
    const hwotf_u32 r = loc + 8u + 48u * strike;
    const hwotf_u32 array = loc + hwotf__u32(f, r), subtables = hwotf__u32(f, r + 8u);
    const hwotf_u32 depth = hwotf__u8(f, r + 46u);
    // its index subtable, and where its image is
    for (hwotf_u32 k = 0; k < subtables; k++)
    {
        const hwotf_u32 e = array + 8u * k;
        if (!hwotf__in(f, e, 8u)) return hwotf_error;
        const hwotf_u32 first = hwotf__u16(f, e), last = hwotf__u16(f, e + 2u);
        if (glyph < first || glyph > last) continue;
        const hwotf_u32 sub = array + hwotf__u32(f, e + 4u);
        const hwotf_u32 index_format = hwotf__u16(f, sub), image_format = hwotf__u16(f, sub + 2u);
        const hwotf_u32 image = hwotf__u32(f, sub + 4u), body = sub + 8u;
        const hwotf_u32 i = glyph - first;
        hwotf_u32 offset = 0, length = 0, index_metrics = 0;
        switch (index_format)
        {
        case 1:
            offset = hwotf__u32(f, body + 4u * i), length = hwotf__u32(f, body + 4u * (i + 1u)) - offset;
            break;
        case 2:
            length = hwotf__u32(f, body), offset = length * i, index_metrics = body + 4u;
            break;
        case 3:
            offset = hwotf__u16(f, body + 2u * i), length = hwotf__u16(f, body + 2u * (i + 1u)) - offset;
            break;
        case 4:
        {
            const hwotf_u32 n = hwotf__u32(f, body);
            hwotf_u32 j = 0;
            while (j < n && hwotf__u16(f, body + 4u + 4u * j) != glyph) j++;
            if (j == n) return hwotf_unsupported;
            offset = hwotf__u16(f, body + 6u + 4u * j), length = hwotf__u16(f, body + 6u + 4u * (j + 1u)) - offset;
            break;
        }
        case 5:
        {
            const hwotf_u32 size = hwotf__u32(f, body), n = hwotf__u32(f, body + 12u);
            hwotf_u32 j = 0;
            while (j < n && hwotf__u16(f, body + 16u + 2u * j) != glyph) j++;
            if (j == n) return hwotf_unsupported;
            offset = size * j, length = size, index_metrics = body + 4u;
            break;
        }
        default: return hwotf_unsupported;
        }
        if (length == 0u || length > 0x7fffffffu) return hwotf_unsupported;
        const hwotf_u32 at = f->bitmap_data.offset + image + offset;
        if (!hwotf__in(f, at, length) || image + offset + length > f->bitmap_data.length) return hwotf_error;
        hwotf_glyph_bitmap b = { .bit_depth = (hwotf_u8)depth };
        hwotf_u32 data = at;
        switch (image_format)
        {
        case 1: case 2: case 8: case 17:
            hwotf__small_metrics(f, at, &b), data = at + 5u;
            break;
        case 6: case 7: case 9: case 18:
            hwotf__small_metrics(f, at, &b), data = at + 8u;
            break;
        case 5: case 19:
            if (index_metrics == 0u) return hwotf_error;
            hwotf__small_metrics(f, index_metrics, &b);
            break;
        default: return hwotf_unsupported;
        }
        switch (image_format)
        {
        case 1: case 6: b.format = hwotf_bitmap_bits, b.bit_aligned = 0; break;
        case 2: case 5: case 7: b.format = hwotf_bitmap_bits, b.bit_aligned = 1; break;
        case 8: case 9:
            // (format 8's byte of padding before its count)
            if (image_format == 8u) data++;
            b.format = hwotf_bitmap_composite, b.component_count = (hwotf_u16)hwotf__u16(f, data), data += 2u;
            break;
        default:
        {
            const hwotf_u32 len = hwotf__u32(f, data);
            data += 4u;
            b.format = hwotf_bitmap_png, b.bit_depth = 32;
            if (len > at + length - data) return hwotf_error;
            b.data = f->data + data, b.data_len = len;
            *out = b;
            return hwotf_ok;
        }
        }
        if (data > at + length) return hwotf_error;
        b.data = f->data + data, b.data_len = at + length - data;
        *out = b;
        return hwotf_ok;
    }
    return hwotf_unsupported;
}

// (a glyph's pixels into out at (x, y) of a w by h image, the most of what's
// there kept; composites' components too, a few deep)
static hwotf_result hwotf__draw_glyph_bitmap(const hwotf_font * font, const hwotf_u32 strike, const hwotf_u32 glyph,
    hwotf_u8 * const out, const hwotf_i32 w, const hwotf_i32 h, const hwotf_i32 x, const hwotf_i32 y, const int depth)
{
    hwotf_glyph_bitmap b;
    const hwotf_result r = hwotf_get_glyph_bitmap(font, strike, glyph, &b);
    if (r != hwotf_ok) return r;
    if (b.format == hwotf_bitmap_png) return hwotf_unsupported;
    if (b.format == hwotf_bitmap_composite)
    {
        if (depth > 4) return hwotf_error;
        if ((hwotf_size)b.component_count * 4u > b.data_len) return hwotf_error;
        for (hwotf_u32 c = 0; c < b.component_count; c++)
        {
            const hwotf_u8 * const p = b.data + 4u * c;
            const hwotf_u32 id = ((hwotf_u32)p[0] << 8) | p[1];
            const hwotf_i32 cx = (hwotf_i8)p[2], cy = (hwotf_i8)p[3];
            const hwotf_result cr = hwotf__draw_glyph_bitmap(font, strike, id, out, w, h, x + cx, y + cy, depth + 1);
            if (cr != hwotf_ok && cr != hwotf_unsupported) return cr;
        }
        return hwotf_ok;
    }
    const hwotf_u32 d = b.bit_depth;
    if (d != 1u && d != 2u && d != 4u && d != 8u) return hwotf_unsupported;
    const hwotf_u32 row_bits = b.bit_aligned ? b.width * d : ((b.width * d + 7u) / 8u) * 8u;
    if (((hwotf_size)row_bits * b.height + 7u) / 8u > b.data_len) return hwotf_error;
    const hwotf_u32 max = (1u << d) - 1u;
    for (hwotf_u32 row = 0; row < b.height; row++)
    {
        for (hwotf_u32 col = 0; col < b.width; col++)
        {
            const hwotf_size bit = (hwotf_size)row * row_bits + (hwotf_size)col * d;
            const hwotf_u32 v = ((hwotf_u32)b.data[bit / 8u] >> (8u - d - (hwotf_u32)(bit % 8u))) & max;
            const hwotf_i32 px = x + (hwotf_i32)col, py = y + (hwotf_i32)row;
            if (px < 0 || py < 0 || px >= w || py >= h) continue;
            hwotf_u8 * const o = &out[(hwotf_size)py * (hwotf_size)w + (hwotf_size)px];
            const hwotf_u8 a = (hwotf_u8)(v * 255u / max);
            if (a > *o) *o = a;
        }
    }
    return hwotf_ok;
}

HWOTF_EXPORT hwotf_result hwotf_unpack_glyph_bitmap(const hwotf_font * font, const hwotf_u32 strike, const hwotf_u32 glyph,
    hwotf_u8 * const out, const hwotf_size cap, hwotf_size * const required_size)
{
    hwotf_glyph_bitmap b;
    const hwotf_result r = hwotf_get_glyph_bitmap(font, strike, glyph, &b);
    if (r != hwotf_ok) return r;
    if (b.format == hwotf_bitmap_png) return hwotf_unsupported;
    const hwotf_size n = (hwotf_size)b.width * b.height;
    if (required_size != HWOTF_NULL) *required_size = n;
    if (out == HWOTF_NULL) return hwotf_ok;
    if (cap < n) return hwotf_alloc;
    for (hwotf_size i = 0; i < n; i++) out[i] = 0;
    return hwotf__draw_glyph_bitmap(font, strike, glyph, out, b.width, b.height, 0, 0, 0);
}

/************************************* pixel fonts *************************************/

// (a glyph's advance in units, from hmtx)
static hwotf_u32 hwotf__hmtx_advance(const hwotf_font * f, const hwotf_u32 glyph)
{
    if (f->hmetric_count == 0u) return 0u;
    const hwotf_u32 m = glyph < f->hmetric_count ? glyph : f->hmetric_count - 1u;
    return f->hmtx.length >= 4u * (m + 1u) ? hwotf__u16(f, f->hmtx.offset + 4u * m) : 0u;
}

HWOTF_EXPORT hwotf_u32 hwotf_pixel_unit(const hwotf_font * font)
{
    const hwotf_u32 em = font->units_per_em;
    if (em < 4u || font->hhea.length < 8u) return 0u;
    const hwotf_i32 asc = hwotf__i16(font, font->hhea.offset + 4u), desc = hwotf__i16(font, font->hhea.offset + 6u);
    const hwotf_u32 lo = em / 128u > 0u ? em / 128u : 1u;
    for (hwotf_u32 u = em / 4u; u >= lo; u--)
    {
        if ((asc < 0 ? -asc : asc) % (hwotf_i32)u != 0 || (desc < 0 ? -desc : desc) % (hwotf_i32)u != 0) continue;
        hwotf_u32 all = 0, whole = 0;
        for (hwotf_u32 g = 0; g < font->glyph_count; g++)
        {
            const hwotf_u32 a = hwotf__hmtx_advance(font, g);
            if (a == 0u) continue;
            all++;
            if (a % u == 0u) whole++;
        }
        if (all == 0u || whole * 100u < all * 95u) continue;
        // its glyphs' boxes whole cells too (within an eighth of a unit; the
        // grid may be offset from the pen: a monospaced font's metrics can
        // be multiples of a unit by chance, its glyphs' sizes aren't)
        hwotf_u32 boxed = 0, on = 0;
        const hwotf_u32 step = font->glyph_count / 64u > 0u ? font->glyph_count / 64u : 1u;
        for (hwotf_u32 g = 1; g < font->glyph_count; g += step)
        {
            hwotf_box box;
            if (hwotf_glyph_box(font, HWOTF_NULL, g, 0u, HWOTF_NULL, HWOTF_NULL, &box) != hwotf_ok || box.x1 <= box.x0) continue;
            const float sizes[2] = { box.x1 - box.x0, box.y1 - box.y0 };
            hwotf_bool near = hwotf_true;
            for (int k = 0; k < 2 && near; k++)
            {
                const float r = sizes[k] / (float)u;
                const float d = r - (float)hwotf__floor(r + 0.5f);
                near = d * 8.0f <= 1.0f && d * 8.0f >= -1.0f;
            }
            boxed++;
            on += near;
        }
        if (boxed == 0u || on * 10u >= boxed * 9u) return u;
    }
    return 0u;
}

// (an outline as edges: counted and bounded first, then kept)
typedef struct hwotf__edges
{
    float * e;
    hwotf_u32 n, cap;
    float sx, sy, x, y;
    float x0, y0, x1, y1;
} hwotf__edges;

static void hwotf__edge(hwotf__edges * const s, const float x, const float y)
{
    if (s->n == 0u && s->e == HWOTF_NULL && s->x0 > s->x1) s->x0 = s->x1 = x, s->y0 = s->y1 = y;
    if (x < s->x0) s->x0 = x;
    if (x > s->x1) s->x1 = x;
    if (y < s->y0) s->y0 = y;
    if (y > s->y1) s->y1 = y;
    if (s->y != y)
    {
        if (s->e != HWOTF_NULL && s->n < s->cap)
        {
            float * const o = s->e + 4u * s->n;
            o[0] = s->x, o[1] = s->y, o[2] = x, o[3] = y;
        }
        s->n++;
    }
    s->x = x, s->y = y;
}

static void hwotf__edges_move(void * user, const float x, const float y)
{
    hwotf__edges * const s = (hwotf__edges *)user;
    hwotf__edge(s, s->sx, s->sy);
    s->sx = s->x = x, s->sy = s->y = y;
    hwotf__edge(s, x, y);
}

static void hwotf__edges_line(void * user, const float x, const float y) { hwotf__edge((hwotf__edges *)user, x, y); }

static void hwotf__edges_quad(void * user, const float cx, const float cy, const float x, const float y)
{
    hwotf__edges * const s = (hwotf__edges *)user;
    const float x0 = s->x, y0 = s->y;
    for (int i = 1; i <= 16; i++)
    {
        const float t = (float)i / 16.0f, u = 1.0f - t;
        hwotf__edge(s, u * u * x0 + 2.0f * u * t * cx + t * t * x, u * u * y0 + 2.0f * u * t * cy + t * t * y);
    }
}

static void hwotf__edges_cubic(void * user, const float c1x, const float c1y, const float c2x, const float c2y, const float x, const float y)
{
    hwotf__edges * const s = (hwotf__edges *)user;
    const float x0 = s->x, y0 = s->y;
    for (int i = 1; i <= 24; i++)
    {
        const float t = (float)i / 24.0f, u = 1.0f - t;
        hwotf__edge(s, u * u * u * x0 + 3.0f * u * u * t * c1x + 3.0f * u * t * t * c2x + t * t * t * x,
            u * u * u * y0 + 3.0f * u * u * t * c1y + 3.0f * u * t * t * c2y + t * t * t * y);
    }
}

static void hwotf__edges_close(void * user)
{
    hwotf__edges * const s = (hwotf__edges *)user;
    hwotf__edge(s, s->sx, s->sy);
}

static hwotf_size hwotf__align8(const hwotf_size n) { return (n + 7u) & ~(hwotf_size)7u; }

// (a ceiling to an integer, without the C library)
static hwotf_i32 hwotf__ceil(const float v)
{
    const hwotf_i32 i = (hwotf_i32)v;
    return (float)i < v ? i + 1 : i;
}

HWOTF_EXPORT hwotf_result hwotf_rasterize_pixels(const hwotf_font * font, const float * coords, const hwotf_u32 glyph, const hwotf_u32 unit, const hwotf_u32 scale,
    const hwotf_size buffer_len, void * const buffer, hwotf_size * const required_size, hwotf_glyph_bitmap * const bitmap, hwotf_u8 ** const pixels)
{
    if (unit == 0u || scale == 0u || scale > 64u || glyph >= font->glyph_count) return hwotf_error;
    const hwotf_size scratch = hwotf__align8(hwotf_font_buffer_size(font));
    // (first: its outline's scratch and a little)
    if (buffer == HWOTF_NULL || buffer_len < scratch + 64u)
    {
        if (required_size != HWOTF_NULL) *required_size = scratch + 4096u;
        return hwotf_alloc;
    }
    // its edges counted and bounded
    hwotf__edges s = { .x0 = 1.0f, .x1 = 0.0f };
    const hwotf_sink sink = { &s, hwotf__edges_move, hwotf__edges_line, hwotf__edges_quad, hwotf__edges_cubic, hwotf__edges_close };
    hwotf_size need = 0;
    hwotf_result r = hwotf_glyph_outline(font, coords, glyph, &sink, scratch, buffer, &need);
    if (r != hwotf_ok) return r;
    hwotf__edge(&s, s.sx, s.sy);
    // its pixels: the cells whose centres its box holds, on the grid where
    // its box's corner is (a font's grid can be offset from the pen: 5by7's
    // is half a pixel right)
    const float u = (float)unit;
    hwotf_i32 c0 = 0, c1 = 0, r0 = 0, r1 = 0;
    float phase_x = 0.0f, phase_y = 0.0f;
    if (s.x0 <= s.x1)
    {
        phase_x = s.x0 - (float)hwotf__floor(s.x0 / u) * u, phase_y = s.y0 - (float)hwotf__floor(s.y0 / u) * u;
        if (phase_x > u * 0.999f) phase_x = 0.0f;
        if (phase_y > u * 0.999f) phase_y = 0.0f;
        c0 = hwotf__floor((s.x0 - phase_x) / u + 0.5f), c1 = hwotf__ceil((s.x1 - phase_x) / u - 0.001f);
        r0 = hwotf__floor((s.y0 - phase_y) / u + 0.5f), r1 = hwotf__ceil((s.y1 - phase_y) / u - 0.001f);
        if (c1 < c0) c1 = c0;
        if (r1 < r0) r1 = r0;
    }
    // (an offset grid's pixels where the pen's are: half a pixel to the left and down)
    const hwotf_i32 shift_x = phase_x > u * 0.51f ? 1 : 0, shift_y = phase_y > u * 0.51f ? 1 : 0;
    const hwotf_u32 w = (hwotf_u32)(c1 - c0), h = (hwotf_u32)(r1 - r0);
    if (w > 1024u || h > 1024u) return hwotf_error;
    const hwotf_size edges_bytes = hwotf__align8((hwotf_size)s.n * 4u * sizeof(float));
    const hwotf_size cells = (hwotf_size)w * h;
    const hwotf_size total = scratch + edges_bytes + cells + cells * scale * scale;
    if (required_size != HWOTF_NULL) *required_size = total;
    if (buffer_len < total) return hwotf_alloc;
    // kept
    hwotf_u8 * const base = (hwotf_u8 *)buffer;
    hwotf__edges e = { .e = (float *)(void *)(base + scratch), .cap = s.n, .x0 = 1.0f, .x1 = 0.0f };
    const hwotf_sink keep = { &e, hwotf__edges_move, hwotf__edges_line, hwotf__edges_quad, hwotf__edges_cubic, hwotf__edges_close };
    r = hwotf_glyph_outline(font, coords, glyph, &keep, scratch, buffer, &need);
    if (r != hwotf_ok) return r;
    hwotf__edge(&e, e.sx, e.sy);
    const hwotf_u32 n = e.n < e.cap ? e.n : e.cap;
    // each cell's centre: inside by non-zero winding (a ray to the right)
    hwotf_u8 * const cell = base + scratch + edges_bytes;
    for (hwotf_u32 j = 0; j < h; j++)
    {
        const float py = phase_y + ((float)(r1 - 1 - (hwotf_i32)j) + 0.5f) * u;
        for (hwotf_u32 i = 0; i < w; i++)
        {
            const float px = phase_x + ((float)(c0 + (hwotf_i32)i) + 0.5f) * u;
            hwotf_i32 winding = 0;
            for (hwotf_u32 k = 0; k < n; k++)
            {
                const float * const ed = e.e + 4u * k;
                const float ay = ed[1], by = ed[3];
                if ((ay <= py) == (by <= py)) continue;
                const float x = ed[0] + (py - ay) * (ed[2] - ed[0]) / (by - ay);
                if (x > px) winding += by > ay ? 1 : -1;
            }
            cell[(hwotf_size)j * w + i] = winding != 0 ? 255u : 0u;
        }
    }
    // its box: the cells lit (its outline's bounds can reach past them)
    hwotf_u32 i0 = w, i1 = 0, j0 = h, j1 = 0;
    for (hwotf_u32 j = 0; j < h; j++)
    {
        for (hwotf_u32 i = 0; i < w; i++)
        {
            if (cell[(hwotf_size)j * w + i] == 0u) continue;
            if (i < i0) i0 = i;
            if (i + 1u > i1) i1 = i + 1u;
            if (j < j0) j0 = j;
            if (j + 1u > j1) j1 = j + 1u;
        }
    }
    if (i0 >= i1) i0 = i1 = j0 = j1 = 0;
    // each cell scale by scale
    hwotf_u8 * const out = cell + cells;
    const hwotf_u32 ow = (i1 - i0) * scale, oh = (j1 - j0) * scale;
    for (hwotf_u32 y = 0; y < oh; y++)
    {
        for (hwotf_u32 x = 0; x < ow; x++) out[(hwotf_size)y * ow + x] = cell[(hwotf_size)(j0 + y / scale) * w + i0 + x / scale];
    }
    const hwotf_u32 advance = hwotf__hmtx_advance(font, glyph);
    *bitmap = (hwotf_glyph_bitmap){
        .width = (hwotf_u16)ow, .height = (hwotf_u16)oh,
        .bearing_x = (hwotf_i16)((c0 + (hwotf_i32)i0 + shift_x) * (hwotf_i32)scale), .bearing_y = (hwotf_i16)((r1 - (hwotf_i32)j0 + shift_y) * (hwotf_i32)scale),
        .advance = (hwotf_u16)(((advance + unit / 2u) / unit) * scale),
        .format = hwotf_bitmap_bits, .bit_depth = 8, .bit_aligned = 0,
        .data = out, .data_len = (hwotf_u32)((hwotf_size)ow * oh),
    };
    if (pixels != HWOTF_NULL) *pixels = out;
    return hwotf_ok;
}

/************************************* PNG *************************************/

// (inflate, as zlib's puff: bits from IDAT chunks in turn, Huffman codes
// decoded a bit at a time; its output the scanlines)
typedef struct hwotf__inflate
{
    const hwotf_u8 * png;
    hwotf_size png_len, at, left; // the chunk's next byte, and its bytes left
    hwotf_u32 bits, count;
    hwotf_u8 * out;
    hwotf_size cap, len;
    hwotf_bool bad;
} hwotf__inflate;

typedef struct hwotf__huffman
{
    hwotf_u16 counts[16];
    hwotf_u16 symbols[320];
} hwotf__huffman;

static hwotf_u32 hwotf__be32(const hwotf_u8 * p) { return (hwotf_u32)p[0] << 24 | (hwotf_u32)p[1] << 16 | (hwotf_u32)p[2] << 8 | p[3]; }

static hwotf_u32 hwotf__inflate_byte(hwotf__inflate * s)
{
    while (s->left == 0u)
    {
        // the next chunk: an IDAT's data, else the end
        s->at += 4u; // (the last one's CRC)
        if (s->at + 8u > s->png_len || hwotf__be32(s->png + s->at + 4u) != HWOTF_TAG('I', 'D', 'A', 'T')) { s->bad = hwotf_true; return 0u; }
        s->left = hwotf__be32(s->png + s->at);
        s->at += 8u;
        if (s->left > s->png_len - s->at) { s->bad = hwotf_true; return 0u; }
    }
    s->left--;
    return s->png[s->at++];
}

static hwotf_u32 hwotf__inflate_bits(hwotf__inflate * s, const hwotf_u32 n)
{
    while (s->count < n && !s->bad) s->bits |= hwotf__inflate_byte(s) << s->count, s->count += 8u;
    const hwotf_u32 v = s->bits & ((1u << n) - 1u);
    s->bits >>= n, s->count -= n;
    return s->bad ? 0u : v;
}

// a canonical code from its lengths: false when it's over-subscribed
static hwotf_bool hwotf__huffman_build(hwotf__huffman * h, const hwotf_u8 * lengths, const hwotf_u32 n)
{
    for (int i = 0; i < 16; i++) h->counts[i] = 0;
    for (hwotf_u32 i = 0; i < n; i++) h->counts[lengths[i]]++;
    hwotf_i32 left = 1;
    for (int len = 1; len < 16; len++)
    {
        left = left * 2 - h->counts[len];
        if (left < 0) return hwotf_false;
    }
    hwotf_u16 offsets[16];
    offsets[1] = 0;
    for (int len = 1; len < 15; len++) offsets[len + 1] = (hwotf_u16)(offsets[len] + h->counts[len]);
    for (hwotf_u32 i = 0; i < n; i++)
    {
        if (lengths[i] != 0u) h->symbols[offsets[lengths[i]]++] = (hwotf_u16)i;
    }
    return hwotf_true;
}

static hwotf_i32 hwotf__huffman_decode(hwotf__inflate * s, const hwotf__huffman * h)
{
    hwotf_i32 code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; len++)
    {
        code |= (hwotf_i32)hwotf__inflate_bits(s, 1u);
        const hwotf_i32 count = h->counts[len];
        if (code - count < first) return h->symbols[index + (code - first)];
        index += count, first += count, first <<= 1, code <<= 1;
    }
    s->bad = hwotf_true;
    return -1;
}

static void hwotf__inflate_put(hwotf__inflate * s, const hwotf_u32 v)
{
    if (s->len >= s->cap) { s->bad = hwotf_true; return; }
    s->out[s->len++] = (hwotf_u8)v;
}

static void hwotf__inflate_codes(hwotf__inflate * s, const hwotf__huffman * lit, const hwotf__huffman * dist)
{
    static const hwotf_u16 lbase[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
    static const hwotf_u8 lext[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
    static const hwotf_u16 dbase[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
    static const hwotf_u8 dext[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
    while (!s->bad)
    {
        const hwotf_i32 symbol = hwotf__huffman_decode(s, lit);
        if (symbol < 0 || symbol == 256) return;
        if (symbol < 256) { hwotf__inflate_put(s, (hwotf_u32)symbol); continue; }
        const hwotf_i32 l = symbol - 257;
        if (l >= 29) { s->bad = hwotf_true; return; }
        const hwotf_u32 length = lbase[l] + hwotf__inflate_bits(s, lext[l]);
        const hwotf_i32 d = hwotf__huffman_decode(s, dist);
        if (d < 0 || d >= 30) { s->bad = hwotf_true; return; }
        const hwotf_size distance = dbase[d] + hwotf__inflate_bits(s, dext[d]);
        if (distance > s->len) { s->bad = hwotf_true; return; }
        for (hwotf_u32 i = 0; i < length && !s->bad; i++) hwotf__inflate_put(s, s->out[s->len - distance]);
    }
}

static void hwotf__inflate_run(hwotf__inflate * s)
{
    // (zlib's header: deflate, a window, no dictionary)
    const hwotf_u32 cmf = hwotf__inflate_byte(s), flags = hwotf__inflate_byte(s);
    if ((cmf & 0x0Fu) != 8u || ((cmf << 8) | flags) % 31u != 0u || (flags & 0x20u) != 0u) { s->bad = hwotf_true; return; }
    hwotf__huffman lit, dist;
    hwotf_u32 last = 0;
    while (!last && !s->bad)
    {
        last = hwotf__inflate_bits(s, 1u);
        const hwotf_u32 type = hwotf__inflate_bits(s, 2u);
        if (type == 0u)
        {
            s->bits = 0u, s->count = 0u;
            const hwotf_u32 lo = hwotf__inflate_byte(s), hi = hwotf__inflate_byte(s);
            const hwotf_u32 nlo = hwotf__inflate_byte(s), nhi = hwotf__inflate_byte(s);
            const hwotf_u32 n = lo | hi << 8;
            if ((n ^ 0xFFFFu) != (nlo | nhi << 8)) { s->bad = hwotf_true; return; }
            for (hwotf_u32 i = 0; i < n && !s->bad; i++) hwotf__inflate_put(s, hwotf__inflate_byte(s));
        }
        else if (type == 1u)
        {
            hwotf_u8 lengths[288 + 30];
            for (int i = 0; i < 288; i++) lengths[i] = (hwotf_u8)(i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8);
            for (int i = 0; i < 30; i++) lengths[288 + i] = 5;
            hwotf__huffman_build(&lit, lengths, 288), hwotf__huffman_build(&dist, lengths + 288, 30);
            hwotf__inflate_codes(s, &lit, &dist);
        }
        else if (type == 2u)
        {
            static const hwotf_u8 order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
            const hwotf_u32 nlen = hwotf__inflate_bits(s, 5u) + 257u, ndist = hwotf__inflate_bits(s, 5u) + 1u, ncode = hwotf__inflate_bits(s, 4u) + 4u;
            if (nlen > 286u || ndist > 30u) { s->bad = hwotf_true; return; }
            hwotf_u8 lengths[320] = { 0 };
            for (hwotf_u32 i = 0; i < ncode; i++) lengths[order[i]] = (hwotf_u8)hwotf__inflate_bits(s, 3u);
            hwotf__huffman code;
            if (!hwotf__huffman_build(&code, lengths, 19)) { s->bad = hwotf_true; return; }
            hwotf_u8 all[320] = { 0 };
            for (hwotf_u32 i = 0; i < nlen + ndist && !s->bad;)
            {
                const hwotf_i32 symbol = hwotf__huffman_decode(s, &code);
                if (symbol < 0) return;
                if (symbol < 16) { all[i++] = (hwotf_u8)symbol; continue; }
                hwotf_u32 repeat, value = 0;
                if (symbol == 16)
                {
                    if (i == 0u) { s->bad = hwotf_true; return; }
                    value = all[i - 1u], repeat = 3u + hwotf__inflate_bits(s, 2u);
                }
                else if (symbol == 17) repeat = 3u + hwotf__inflate_bits(s, 3u);
                else repeat = 11u + hwotf__inflate_bits(s, 7u);
                if (i + repeat > nlen + ndist) { s->bad = hwotf_true; return; }
                while (repeat-- > 0u) all[i++] = (hwotf_u8)value;
            }
            if (s->bad || all[256] == 0u) { s->bad = hwotf_true; return; }
            if (!hwotf__huffman_build(&lit, all, nlen) || !hwotf__huffman_build(&dist, all + nlen, ndist)) { s->bad = hwotf_true; return; }
            hwotf__inflate_codes(s, &lit, &dist);
        }
        else s->bad = hwotf_true;
    }
}

static hwotf_u32 hwotf__paeth(const hwotf_i32 a, const hwotf_i32 b, const hwotf_i32 c)
{
    const hwotf_i32 p = a + b - c;
    const hwotf_i32 pa = p > a ? p - a : a - p, pb = p > b ? p - b : b - p, pc = p > c ? p - c : c - p;
    return (hwotf_u32)(pa <= pb && pa <= pc ? a : pb <= pc ? b : c);
}

HWOTF_EXPORT hwotf_result hwotf_decode_png(const void * const data, const hwotf_size len, void * const buffer, const hwotf_size cap,
    hwotf_size * const required_size, hwotf_u8 ** const rgba, hwotf_u32 * const width, hwotf_u32 * const height)
{
    static const hwotf_u8 signature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    const hwotf_u8 * const p = (const hwotf_u8 *)data;
    if (p == HWOTF_NULL || len < 33u) return hwotf_error;
    for (int i = 0; i < 8; i++)
    {
        if (p[i] != signature[i]) return hwotf_error;
    }
    if (hwotf__be32(p + 8u) != 13u || hwotf__be32(p + 12u) != HWOTF_TAG('I', 'H', 'D', 'R')) return hwotf_error;
    const hwotf_u32 w = hwotf__be32(p + 16u), h = hwotf__be32(p + 20u), depth = p[24], type = p[25];
    if (w == 0u || h == 0u || w > 16384u || h > 16384u || p[26] != 0u || p[27] != 0u) return hwotf_error;
    if (p[28] != 0u) return hwotf_unsupported; // (interlaced)
    const hwotf_u32 channels = type == 0u ? 1u : type == 2u ? 3u : type == 3u ? 1u : type == 4u ? 2u : type == 6u ? 4u : 0u;
    const hwotf_bool depth_ok = type == 0u ? (depth == 1u || depth == 2u || depth == 4u || depth == 8u || depth == 16u) :
        type == 3u ? (depth == 1u || depth == 2u || depth == 4u || depth == 8u) : (depth == 8u || depth == 16u);
    if (channels == 0u || !depth_ok) return hwotf_error;
    const hwotf_size row = ((hwotf_size)w * channels * depth + 7u) / 8u;
    const hwotf_size raw = (hwotf_size)h * (row + 1u);
    const hwotf_size pixels = (hwotf_size)w * h * 4u;
    const hwotf_size need = pixels + raw;
    if (required_size != HWOTF_NULL) *required_size = need;
    if (buffer == HWOTF_NULL || cap < need) return hwotf_alloc;
    hwotf_u8 * const out = (hwotf_u8 *)buffer;
    hwotf_u8 * const lines = out + pixels;
    // its palette and transparency, and its first IDAT
    hwotf_u8 palette[256 * 4];
    for (int i = 0; i < 256; i++) palette[4 * i] = palette[4 * i + 1] = palette[4 * i + 2] = 0, palette[4 * i + 3] = 255;
    hwotf_i32 key[3] = { -1, -1, -1 };
    hwotf_size at = 33u, idat = 0;
    while (at + 12u <= len)
    {
        const hwotf_u32 n = hwotf__be32(p + at), tag = hwotf__be32(p + at + 4u);
        if (n > len - at - 12u) return hwotf_error;
        const hwotf_u8 * const c = p + at + 8u;
        if (tag == HWOTF_TAG('P', 'L', 'T', 'E'))
        {
            for (hwotf_u32 i = 0; i < n / 3u && i < 256u; i++) palette[4 * i] = c[3 * i], palette[4 * i + 1] = c[3 * i + 1], palette[4 * i + 2] = c[3 * i + 2];
        }
        else if (tag == HWOTF_TAG('t', 'R', 'N', 'S'))
        {
            if (type == 3u) for (hwotf_u32 i = 0; i < n && i < 256u; i++) palette[4 * i + 3] = c[i];
            else if (type == 0u && n >= 2u) key[0] = (hwotf_i32)(c[0] << 8 | c[1]);
            else if (type == 2u && n >= 6u) key[0] = (hwotf_i32)(c[0] << 8 | c[1]), key[1] = (hwotf_i32)(c[2] << 8 | c[3]), key[2] = (hwotf_i32)(c[4] << 8 | c[5]);
        }
        else if (tag == HWOTF_TAG('I', 'D', 'A', 'T') && idat == 0u) idat = at;
        else if (tag == HWOTF_TAG('I', 'E', 'N', 'D')) break;
        at += 12u + n;
    }
    if (idat == 0u) return hwotf_error;
    hwotf__inflate s = { .png = p, .png_len = len, .at = idat + 8u, .left = hwotf__be32(p + idat), .out = lines, .cap = raw };
    hwotf__inflate_run(&s);
    if (s.len != raw) return hwotf_error;
    // unfiltered in place, a row from the one above
    const hwotf_size bpp = (channels * depth + 7u) / 8u;
    for (hwotf_u32 y = 0; y < h; y++)
    {
        hwotf_u8 * const line = lines + (hwotf_size)y * (row + 1u);
        const hwotf_u32 filter = line[0];
        hwotf_u8 * const cur = line + 1;
        const hwotf_u8 * const up = y > 0u ? line - row : HWOTF_NULL;
        if (filter > 4u) return hwotf_error;
        for (hwotf_size i = 0; i < row; i++)
        {
            const hwotf_i32 a = i >= bpp ? cur[i - bpp] : 0, b = up != HWOTF_NULL ? up[i] : 0, cc = i >= bpp && up != HWOTF_NULL ? up[i - bpp] : 0;
            const hwotf_u32 pred = filter == 1u ? (hwotf_u32)a : filter == 2u ? (hwotf_u32)b : filter == 3u ? (hwotf_u32)((a + b) / 2) : filter == 4u ? hwotf__paeth(a, b, cc) : 0u;
            cur[i] = (hwotf_u8)(cur[i] + pred);
        }
    }
    // RGBA (16 bits: their high bytes; gray scaled up)
    for (hwotf_u32 y = 0; y < h; y++)
    {
        const hwotf_u8 * const cur = lines + (hwotf_size)y * (row + 1u) + 1;
        for (hwotf_u32 x = 0; x < w; x++)
        {
            hwotf_u8 * const o = out + ((hwotf_size)y * w + x) * 4u;
            hwotf_u32 v[4] = { 0, 0, 0, 255 }, raw16[3] = { 0, 0, 0 };
            if (depth < 8u)
            {
                const hwotf_size bit = (hwotf_size)x * depth;
                const hwotf_u32 sample = (cur[bit / 8u] >> (8u - depth - (bit % 8u))) & ((1u << depth) - 1u);
                if (type == 3u)
                {
                    for (int k = 0; k < 4; k++) v[k] = palette[4u * sample + (hwotf_u32)k];
                }
                else
                {
                    v[0] = v[1] = v[2] = sample * 255u / ((1u << depth) - 1u), raw16[0] = sample;
                }
            }
            else
            {
                const hwotf_u32 step = depth / 8u;
                const hwotf_u8 * const s8 = cur + (hwotf_size)x * channels * step;
                hwotf_u32 c[4];
                for (hwotf_u32 k = 0; k < channels; k++) c[k] = s8[k * step], raw16[k < 3u ? k : 2u] = step == 2u ? (hwotf_u32)(s8[k * step] << 8 | s8[k * step + 1u]) : s8[k * step];
                if (type == 3u) for (int k = 0; k < 4; k++) v[k] = palette[4u * c[0] + (hwotf_u32)k];
                else if (type == 0u) v[0] = v[1] = v[2] = c[0];
                else if (type == 4u) v[0] = v[1] = v[2] = c[0], v[3] = c[1];
                else if (type == 2u) v[0] = c[0], v[1] = c[1], v[2] = c[2];
                else v[0] = c[0], v[1] = c[1], v[2] = c[2], v[3] = c[3];
            }
            if (type == 0u && key[0] >= 0 && raw16[0] == (hwotf_u32)key[0]) v[3] = 0u;
            if (type == 2u && key[0] >= 0 && raw16[0] == (hwotf_u32)key[0] && raw16[1] == (hwotf_u32)key[1] && raw16[2] == (hwotf_u32)key[2]) v[3] = 0u;
            o[0] = (hwotf_u8)v[0], o[1] = (hwotf_u8)v[1], o[2] = (hwotf_u8)v[2], o[3] = (hwotf_u8)v[3];
        }
    }
    *rgba = out, *width = w, *height = h;
    return hwotf_ok;
}

#ifdef HWOTF_WRITER
/************************************* writing *************************************/

// (bytes written while they fit, all counted: a dry run measures)
typedef struct hwotf__w
{
    hwotf_u8 * d;
    hwotf_size cap, n;
} hwotf__w;

static void hwotf__w8(hwotf__w * w, const hwotf_u32 v)
{
    if (w->n < w->cap) w->d[w->n] = (hwotf_u8)v;
    w->n++;
}

static void hwotf__w16(hwotf__w * w, const hwotf_u32 v) { hwotf__w8(w, v >> 8), hwotf__w8(w, v); }
static void hwotf__w32(hwotf__w * w, const hwotf_u32 v) { hwotf__w16(w, v >> 16), hwotf__w16(w, v); }

static void hwotf__wzero(hwotf__w * w, hwotf_size n)
{
    while (n-- > 0u) hwotf__w8(w, 0u);
}

static void hwotf__wset16(hwotf__w * w, const hwotf_size at, const hwotf_u32 v)
{
    if (at + 2u > w->cap) return;
    w->d[at] = (hwotf_u8)(v >> 8), w->d[at + 1u] = (hwotf_u8)v;
}

static void hwotf__wset32(hwotf__w * w, const hwotf_size at, const hwotf_u32 v)
{
    hwotf__wset16(w, at, v >> 16), hwotf__wset16(w, at + 2u, v);
}

// an sfnt's tables: begun in tag order, each padded to 4, its directory
// entry (with its checksum) set as it ends
typedef struct hwotf__sfnt
{
    hwotf__w * w;
    hwotf_u32 count, at;
    hwotf_size start, head;
} hwotf__sfnt;

static void hwotf__sfnt_begin(hwotf__sfnt * s, hwotf__w * w, const hwotf_u32 count)
{
    *s = (hwotf__sfnt){ .w = w, .count = count };
    hwotf_u32 range = 1u, selector = 0u;
    while (range * 2u <= count) range *= 2u, selector++;
    hwotf__w32(w, 0x00010000u);
    hwotf__w16(w, count), hwotf__w16(w, range * 16u), hwotf__w16(w, selector), hwotf__w16(w, count * 16u - range * 16u);
    hwotf__wzero(w, 16u * count);
}

static void hwotf__table_begin(hwotf__sfnt * s)
{
    while (s->w->n % 4u != 0u) hwotf__w8(s->w, 0u);
    s->start = s->w->n;
}

static hwotf_u32 hwotf__checksum(const hwotf__w * w, const hwotf_size from, const hwotf_size to)
{
    hwotf_u32 sum = 0u;
    for (hwotf_size i = from; i < to; i++) sum += (hwotf_u32)w->d[i] << (24u - 8u * (hwotf_u32)((i - from) % 4u));
    return sum;
}

static void hwotf__table_end(hwotf__sfnt * s, const hwotf_u32 tag)
{
    hwotf__w * const w = s->w;
    const hwotf_size length = w->n - s->start;
    const hwotf_size record = 12u + 16u * (hwotf_size)s->at++;
    if (tag == HWOTF_TAG('h', 'e', 'a', 'd')) s->head = s->start;
    hwotf__wset32(w, record, tag);
    if (w->n <= w->cap) hwotf__wset32(w, record + 4u, hwotf__checksum(w, s->start, w->n));
    hwotf__wset32(w, record + 8u, (hwotf_u32)s->start);
    hwotf__wset32(w, record + 12u, (hwotf_u32)length);
}

static void hwotf__sfnt_end(hwotf__sfnt * s)
{
    hwotf__w * const w = s->w;
    while (w->n % 4u != 0u) hwotf__w8(w, 0u);
    if (w->n > w->cap || s->head == 0u) return;
    hwotf__wset32(w, s->head + 8u, 0u);
    hwotf__wset32(w, s->head + 8u, 0xB1B0AFBAu - hwotf__checksum(w, 0u, w->n));
}

// (kerning pairs by glyph: (first << 16 | second), its value; sorted)
typedef struct hwotf__pair
{
    hwotf_u32 key;
    hwotf_i32 value;
} hwotf__pair;

static void hwotf__sort_pairs(hwotf__pair * p, const hwotf_u32 n)
{
    // (a heap sort: no recursion, no memory)
    for (hwotf_u32 k = n / 2u; k-- > 0u;)
    {
        for (hwotf_u32 i = k;;)
        {
            hwotf_u32 c = 2u * i + 1u;
            if (c >= n) break;
            if (c + 1u < n && p[c + 1u].key > p[c].key) c++;
            if (p[i].key >= p[c].key) break;
            const hwotf__pair t = p[i];
            p[i] = p[c], p[c] = t, i = c;
        }
    }
    for (hwotf_u32 end = n; end-- > 1u;)
    {
        const hwotf__pair t = p[0];
        p[0] = p[end], p[end] = t;
        for (hwotf_u32 i = 0;;)
        {
            hwotf_u32 c = 2u * i + 1u;
            if (c >= end) break;
            if (c + 1u < end && p[c + 1u].key > p[c].key) c++;
            if (p[i].key >= p[c].key) break;
            const hwotf__pair u = p[i];
            p[i] = p[c], p[c] = u, i = c;
        }
    }
}

// sorted pairs: those of one key added up, zeros dropped; the count left
static hwotf_u32 hwotf__merge_pairs(hwotf__pair * p, const hwotf_u32 n)
{
    hwotf_u32 m = 0;
    for (hwotf_u32 i = 0; i < n;)
    {
        hwotf__pair q = p[i++];
        while (i < n && p[i].key == q.key) q.value += p[i++].value;
        if (q.value != 0 && q.value >= -32768 && q.value <= 32767) p[m++] = q;
    }
    return m;
}

// GPOS: one kern lookup (a pair table, format 1, x advances) for DFLT
// and latn; refused (0) over 64 KiB of pairs
static hwotf_bool hwotf__write_gpos(hwotf__w * w, const hwotf__pair * p, const hwotf_u32 n)
{
    hwotf_u32 firsts = 0;
    for (hwotf_u32 i = 0; i < n; i++)
    {
        if (i == 0u || (p[i].key >> 16) != (p[i - 1u].key >> 16)) firsts++;
    }
    const hwotf_size coverage = 10u + 2u * (hwotf_size)firsts + 2u * firsts + 4u * (hwotf_size)n;
    if (coverage > 65535u) return hwotf_false;
    hwotf__w32(w, 0x00010000u);
    hwotf__w16(w, 10u), hwotf__w16(w, 36u), hwotf__w16(w, 50u);
    // scripts (10): DFLT and latn, one script table, its default language
    hwotf__w16(w, 2u);
    hwotf__w32(w, HWOTF_TAG('D', 'F', 'L', 'T')), hwotf__w16(w, 14u);
    hwotf__w32(w, HWOTF_TAG('l', 'a', 't', 'n')), hwotf__w16(w, 14u);
    hwotf__w16(w, 4u), hwotf__w16(w, 0u);
    hwotf__w16(w, 0u), hwotf__w16(w, 0xFFFFu), hwotf__w16(w, 1u), hwotf__w16(w, 0u);
    // features (36): kern, lookup 0
    hwotf__w16(w, 1u);
    hwotf__w32(w, HWOTF_TAG('k', 'e', 'r', 'n')), hwotf__w16(w, 8u);
    hwotf__w16(w, 0u), hwotf__w16(w, 1u), hwotf__w16(w, 0u);
    // lookups (50): one pair adjustment
    hwotf__w16(w, 1u), hwotf__w16(w, 4u);
    hwotf__w16(w, 2u), hwotf__w16(w, 0u), hwotf__w16(w, 1u), hwotf__w16(w, 8u);
    // the pair table: its sets, then its coverage
    hwotf__w16(w, 1u), hwotf__w16(w, (hwotf_u32)coverage), hwotf__w16(w, 4u), hwotf__w16(w, 0u), hwotf__w16(w, firsts);
    hwotf_size set = 10u + 2u * (hwotf_size)firsts;
    for (hwotf_u32 i = 0; i < n;)
    {
        hwotf_u32 j = i;
        while (j < n && (p[j].key >> 16) == (p[i].key >> 16)) j++;
        hwotf__w16(w, (hwotf_u32)set);
        set += 2u + 4u * (hwotf_size)(j - i);
        i = j;
    }
    for (hwotf_u32 i = 0; i < n;)
    {
        hwotf_u32 j = i;
        while (j < n && (p[j].key >> 16) == (p[i].key >> 16)) j++;
        hwotf__w16(w, j - i);
        for (hwotf_u32 k = i; k < j; k++) hwotf__w16(w, p[k].key & 0xFFFFu), hwotf__w16(w, (hwotf_u32)(hwotf_u16)p[k].value);
        i = j;
    }
    hwotf__w16(w, 1u), hwotf__w16(w, firsts);
    for (hwotf_u32 i = 0; i < n; i++)
    {
        if (i == 0u || (p[i].key >> 16) != (p[i - 1u].key >> 16)) hwotf__w16(w, p[i].key >> 16);
    }
    return hwotf_true;
}

static hwotf_size hwotf__gpos_bound(const hwotf_u32 pairs) { return 76u + 12u * (hwotf_size)pairs; }

/* ---- PNG (for CBDT): RGBA, stored (no compression) ---- */

static hwotf_u32 hwotf__crc(const hwotf__w * w, const hwotf_size from, const hwotf_size to)
{
    hwotf_u32 c = 0xFFFFFFFFu;
    for (hwotf_size i = from; i < to; i++)
    {
        c ^= w->d[i];
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return c ^ 0xFFFFFFFFu;
}

static hwotf_size hwotf__png_size(const hwotf_u32 width, const hwotf_u32 height)
{
    const hwotf_size raw = (hwotf_size)height * (1u + 4u * (hwotf_size)width);
    return 8u + 25u + 12u + 2u + raw + 5u * ((raw + 65534u) / 65535u) + 4u + 12u;
}

typedef struct hwotf__png
{
    hwotf__w * w;
    hwotf_size left, block; // raw bytes left, and in this block
    hwotf_u32 a, b;         // adler32
} hwotf__png;

static void hwotf__png_byte(hwotf__png * p, const hwotf_u32 v)
{
    if (p->block == 0u)
    {
        p->block = p->left < 65535u ? p->left : 65535u;
        hwotf__w8(p->w, p->block == p->left ? 1u : 0u);
        hwotf__w8(p->w, (hwotf_u32)p->block), hwotf__w8(p->w, (hwotf_u32)(p->block >> 8));
        hwotf__w8(p->w, (hwotf_u32)~p->block), hwotf__w8(p->w, (hwotf_u32)(~p->block >> 8));
    }
    hwotf__w8(p->w, v);
    p->a = (p->a + (v & 0xFFu)) % 65521u, p->b = (p->b + p->a) % 65521u;
    p->block--, p->left--;
}

static void hwotf__png_chunk_end(hwotf__w * w, const hwotf_size type)
{
    const hwotf_size len = w->n - type - 4u;
    hwotf__wset32(w, type - 4u, (hwotf_u32)len);
    const hwotf_u32 crc = w->n <= w->cap ? hwotf__crc(w, type, w->n) : 0u;
    hwotf__w32(w, crc);
}

static void hwotf__write_png(hwotf__w * w, const hwotf_u8 * page, const hwotf_u32 stride,
    const hwotf_u32 x, const hwotf_u32 y, const hwotf_u32 width, const hwotf_u32 height)
{
    static const hwotf_u8 signature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    for (int i = 0; i < 8; i++) hwotf__w8(w, signature[i]);
    hwotf__w32(w, 0u);
    hwotf_size type = w->n;
    hwotf__w32(w, HWOTF_TAG('I', 'H', 'D', 'R'));
    hwotf__w32(w, width), hwotf__w32(w, height);
    hwotf__w8(w, 8u), hwotf__w8(w, 6u), hwotf__w8(w, 0u), hwotf__w8(w, 0u), hwotf__w8(w, 0u);
    hwotf__png_chunk_end(w, type);
    hwotf__w32(w, 0u);
    type = w->n;
    hwotf__w32(w, HWOTF_TAG('I', 'D', 'A', 'T'));
    hwotf__w8(w, 0x78u), hwotf__w8(w, 0x01u);
    hwotf__png p = { .w = w, .left = (hwotf_size)height * (1u + 4u * (hwotf_size)width), .a = 1u };
    for (hwotf_u32 r = 0; r < height; r++)
    {
        hwotf__png_byte(&p, 0u);
        const hwotf_u8 * const row = page + ((hwotf_size)(y + r) * stride + x) * 4u;
        for (hwotf_u32 i = 0; i < 4u * width; i++) hwotf__png_byte(&p, row[i]);
    }
    hwotf__w32(w, (p.b << 16) | p.a);
    hwotf__png_chunk_end(w, type);
    hwotf__w32(w, 0u);
    type = w->n;
    hwotf__w32(w, HWOTF_TAG('I', 'E', 'N', 'D'));
    hwotf__png_chunk_end(w, type);
}

/* ---- bitmap fonts ---- */

// (UTF-8 to code points: its next, 0xFFFD where it's malformed)
static hwotf_u32 hwotf__utf8(const char ** s)
{
    const hwotf_u8 * p = (const hwotf_u8 *)*s;
    hwotf_u32 c = *p++, n = 0;
    if (c >= 0xF0u && c < 0xF8u) c &= 0x07u, n = 3;
    else if (c >= 0xE0u) c &= 0x0Fu, n = 2;
    else if (c >= 0xC0u) c &= 0x1Fu, n = 1;
    else if (c >= 0x80u) c = 0xFFFDu;
    for (; n > 0u; n--)
    {
        if ((*p & 0xC0u) != 0x80u) { c = 0xFFFDu; break; }
        c = (c << 6) | (*p++ & 0x3Fu);
    }
    *s = (const char *)p;
    return c > 0x10FFFFu ? 0xFFFDu : c;
}

static void hwotf__w_utf16(hwotf__w * w, const char * s, const hwotf_bool postscript)
{
    while (*s != '\0')
    {
        const hwotf_u32 c = hwotf__utf8(&s);
        if (postscript)
        {
            const hwotf_bool ok = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == '_';
            if (ok) hwotf__w16(w, c);
        }
        else if (c >= 0x10000u) hwotf__w16(w, 0xD800u + ((c - 0x10000u) >> 10)), hwotf__w16(w, 0xDC00u + ((c - 0x10000u) & 0x3FFu));
        else hwotf__w16(w, c);
    }
}

static hwotf_size hwotf__utf16_length(const char * s, const hwotf_bool postscript)
{
    hwotf__w w = { 0 };
    hwotf__w_utf16(&w, s, postscript);
    return w.n;
}

static void hwotf__sort_glyphs(const hwotf_bitmap_glyph_in * g, hwotf_u32 * order, const hwotf_u32 n)
{
    // (a heap sort by code point, as the pairs')
    for (hwotf_u32 k = n / 2u; k-- > 0u;)
    {
        for (hwotf_u32 i = k;;)
        {
            hwotf_u32 c = 2u * i + 1u;
            if (c >= n) break;
            if (c + 1u < n && g[order[c + 1u]].codepoint > g[order[c]].codepoint) c++;
            if (g[order[i]].codepoint >= g[order[c]].codepoint) break;
            const hwotf_u32 t = order[i];
            order[i] = order[c], order[c] = t, i = c;
        }
    }
    for (hwotf_u32 end = n; end-- > 1u;)
    {
        const hwotf_u32 t = order[0];
        order[0] = order[end], order[end] = t;
        for (hwotf_u32 i = 0;;)
        {
            hwotf_u32 c = 2u * i + 1u;
            if (c >= end) break;
            if (c + 1u < end && g[order[c + 1u]].codepoint > g[order[c]].codepoint) c++;
            if (g[order[i]].codepoint >= g[order[c]].codepoint) break;
            const hwotf_u32 u = order[i];
            order[i] = order[c], order[c] = u, i = c;
        }
    }
}

// a code point's glyph (sorted: from 1), 0 for none
static hwotf_u32 hwotf__find_glyph(const hwotf_bitmap_glyph_in * g, const hwotf_u32 * order, const hwotf_u32 n, const hwotf_u32 codepoint)
{
    hwotf_u32 lo = 0, hi = n;
    while (lo < hi)
    {
        const hwotf_u32 mid = lo + (hi - lo) / 2u;
        if (g[order[mid]].codepoint < codepoint) lo = mid + 1u;
        else hi = mid;
    }
    return lo < n && g[order[lo]].codepoint == codepoint ? lo + 1u : 0u;
}

static hwotf_bool hwotf__has_bitmap(const hwotf_bitmap_glyph_in * g) { return g->width > 0u && g->height > 0u; }

static hwotf_i32 hwotf__min(const hwotf_i32 a, const hwotf_i32 b) { return a < b ? a : b; }
static hwotf_i32 hwotf__max(const hwotf_i32 a, const hwotf_i32 b) { return a > b ? a : b; }

HWOTF_EXPORT hwotf_result hwotf_build_bitmap_font(const hwotf_bitmap_font_in * in, void * const out, const hwotf_size cap, hwotf_size * const size)
{
    if (in == HWOTF_NULL || size == HWOTF_NULL) return hwotf_error;
    const hwotf_u32 n = in->glyph_count;
    const hwotf_u32 ppem = in->size != 0u ? in->size : in->line_height;
    const hwotf_bool color = in->page_channels == 4u;
    if (n == 0u || n > 65533u || ppem == 0u || ppem > 255u || in->base > in->line_height || in->line_height > 255u) return hwotf_unsupported;
    if (in->page_channels != 1u && in->page_channels != 4u) return hwotf_error;
    if (in->kerning_count > 0u && in->kerning == HWOTF_NULL) return hwotf_error;
    const hwotf_u32 unit = ppem <= 163u ? 100u : 16384u / ppem;
    const char * const family = in->family != HWOTF_NULL && in->family[0] != '\0' ? in->family : "Bitmap";
    // each glyph checked; its strike's data and its box
    hwotf_size bitmaps = 0;
    hwotf_i32 x0 = 0, y0 = 0, x1 = 0, y1 = 0, before = -128, after = 127, origin = 127, advance_side = 127;
    hwotf_u32 width_max = 0, advance_max = 0, first = 0xFFFFFFFFu, last = 0, fixed = in->glyphs[0].advance;
    hwotf_size advance_sum = 0, advanced = 0;
    hwotf_bool any = hwotf_false;
    for (hwotf_u32 i = 0; i < n; i++)
    {
        const hwotf_bitmap_glyph_in * const g = &in->glyphs[i];
        if (g->codepoint > 0x10FFFFu) return hwotf_error;
        if (g->advance > 255u) return hwotf_unsupported;
        if (g->advance != fixed) fixed = 0xFFFFFFFFu;
        if (g->advance > advance_max) advance_max = g->advance;
        if (g->advance > 0u) advance_sum += g->advance, advanced++;
        if (g->codepoint < first) first = g->codepoint;
        if (g->codepoint > last) last = g->codepoint;
        if (!hwotf__has_bitmap(g)) continue;
        if (g->page >= in->page_count || in->pages == HWOTF_NULL || in->pages[g->page] == HWOTF_NULL) return hwotf_error;
        if ((hwotf_u32)g->x + g->width > in->page_width || (hwotf_u32)g->y + g->height > in->page_height) return hwotf_error;
        const hwotf_i32 bx = g->offset_x, by = (hwotf_i32)in->base - g->offset_y;
        if (g->width > 255u || g->height > 255u || bx < -128 || bx > 127 || by < -128 || by > 127) return hwotf_unsupported;
        bitmaps += 5u + (color ? 4u + hwotf__png_size(g->width, g->height) : (hwotf_size)g->width * g->height);
        x0 = any ? hwotf__min(x0, bx) : bx, x1 = any ? hwotf__max(x1, bx + g->width) : bx + g->width;
        y0 = any ? hwotf__min(y0, by - g->height) : by - g->height, y1 = any ? hwotf__max(y1, by) : by;
        any = hwotf_true;
        if (g->width > width_max) width_max = g->width;
        before = hwotf__max(before, by), after = hwotf__min(after, by - g->height);
        origin = hwotf__min(origin, bx), advance_side = hwotf__min(advance_side, (hwotf_i32)g->advance - bx - g->width);
    }
    if ((hwotf_size)advance_max * unit > 65535u) return hwotf_unsupported;
    // what it needs: the font (bounded: cmap's segments and the pairs at
    // most), then its order and its pairs
    const hwotf_size family_len = hwotf__utf16_length(family, hwotf_false);
    hwotf_size ps_len = hwotf__utf16_length(family, hwotf_true);
    if (ps_len == 0u) ps_len = 12u;
    const hwotf_size font_bound = 12u + 16u * 15u + 15u * 3u
        + 54u + 36u + 32u + 4u * ((hwotf_size)n + 1u) + 2u * ((hwotf_size)n + 2u) + 4u + 32u + 96u
        + 6u + 12u * 5u + family_len + 14u + ps_len
        + 28u + 16u + 8u * ((hwotf_size)n + 1u) + 16u + 12u * (hwotf_size)n
        + 64u + 4u * ((hwotf_size)n + 1u) + 4u + bitmaps
        + (in->kerning_count > 0u ? hwotf__gpos_bound(in->kerning_count) : 0u);
    const hwotf_size scratch = 4u * (hwotf_size)n + 8u * (hwotf_size)in->kerning_count;
    const hwotf_size need = hwotf__align8(font_bound) + scratch + 8u;
    if (out == HWOTF_NULL || cap < need)
    {
        *size = need;
        return hwotf_alloc;
    }
    // its order (by code point) and its pairs (by glyph), at the end
    hwotf_u8 * const end = (hwotf_u8 *)out + cap;
    hwotf_u32 * const order = (hwotf_u32 *)(void *)(end - (hwotf_size)end % 8u - scratch);
    for (hwotf_u32 i = 0; i < n; i++) order[i] = i;
    hwotf__sort_glyphs(in->glyphs, order, n);
    for (hwotf_u32 i = 1; i < n; i++)
    {
        if (in->glyphs[order[i]].codepoint == in->glyphs[order[i - 1u]].codepoint) return hwotf_error;
    }
    hwotf_u32 pair_count = 0;
    hwotf__pair * const pair_at = (hwotf__pair *)(void *)(order + n);
    for (hwotf_u32 i = 0; i < in->kerning_count; i++)
    {
        const hwotf_u32 a = hwotf__find_glyph(in->glyphs, order, n, in->kerning[i].first);
        const hwotf_u32 b = hwotf__find_glyph(in->glyphs, order, n, in->kerning[i].second);
        if (a == 0u || b == 0u || in->kerning[i].amount == 0) continue;
        pair_at[pair_count++] = (hwotf__pair){ (a << 16) | b, (hwotf_i32)in->kerning[i].amount * (hwotf_i32)unit };
    }
    hwotf__sort_pairs(pair_at, pair_count);
    pair_count = hwotf__merge_pairs(pair_at, pair_count);
    // cmap's runs of consecutive code points (and so glyphs)
    hwotf_u32 runs = 0, bmp_runs = 0;
    for (hwotf_u32 i = 0; i < n; i++)
    {
        const hwotf_u32 c = in->glyphs[order[i]].codepoint;
        if (i > 0u && c == in->glyphs[order[i - 1u]].codepoint + 1u && (c < 0xFFFFu) == (c - 1u < 0xFFFFu)) continue;
        runs++;
        if (c < 0xFFFFu) bmp_runs++;
    }
    if (16u + 8u * ((hwotf_size)bmp_runs + 1u) > 65535u) return hwotf_unsupported;
    const hwotf_u32 glyphs = n + 1u;
    const hwotf_i32 ascender = (hwotf_i32)in->base * (hwotf_i32)unit;
    const hwotf_i32 descender = -((hwotf_i32)in->line_height - (hwotf_i32)in->base) * (hwotf_i32)unit;
    const hwotf_u16 notdef_advance = (hwotf_u16)(advanced > 0u ? (advance_sum + advanced / 2u) / advanced : ppem / 2u);
    const hwotf_bool kern = pair_count > 0u;
    hwotf__w w = { .d = (hwotf_u8 *)out, .cap = (hwotf_size)((hwotf_u8 *)order - (hwotf_u8 *)out) };
    hwotf__sfnt s;
    hwotf__sfnt_begin(&s, &w, 13u + (kern ? 1u : 0u));
    // the strike: CBDT/CBLC or EBDT/EBLC (in tag order: data, then locations)
    const hwotf_u32 version = color ? 0x00030000u : 0x00020000u;
    hwotf__table_begin(&s);
    hwotf__w32(&w, version);
    for (hwotf_u32 k = 0; k < n; k++)
    {
        const hwotf_bitmap_glyph_in * const g = &in->glyphs[order[k]];
        if (!hwotf__has_bitmap(g)) continue;
        const hwotf_i32 bx = g->offset_x, by = (hwotf_i32)in->base - g->offset_y;
        hwotf__w8(&w, g->height), hwotf__w8(&w, g->width), hwotf__w8(&w, (hwotf_u32)(hwotf_u8)(hwotf_i8)bx), hwotf__w8(&w, (hwotf_u32)(hwotf_u8)(hwotf_i8)by), hwotf__w8(&w, g->advance);
        const hwotf_u8 * const page = in->pages[g->page];
        if (color)
        {
            hwotf__w32(&w, (hwotf_u32)hwotf__png_size(g->width, g->height));
            hwotf__write_png(&w, page, in->page_width, g->x, g->y, g->width, g->height);
            continue;
        }
        for (hwotf_u32 r = 0; r < g->height; r++)
        {
            const hwotf_u8 * const row = page + (hwotf_size)(g->y + r) * in->page_width + g->x;
            for (hwotf_u32 c = 0; c < g->width; c++) hwotf__w8(&w, row[c]);
        }
    }
    hwotf__table_end(&s, color ? HWOTF_TAG('C', 'B', 'D', 'T') : HWOTF_TAG('E', 'B', 'D', 'T'));
    hwotf__table_begin(&s);
    hwotf__w32(&w, version), hwotf__w32(&w, 1u);
    hwotf__w32(&w, 56u), hwotf__w32(&w, 16u + 4u * (hwotf_u32)(n + 1u)), hwotf__w32(&w, 1u), hwotf__w32(&w, 0u);
    for (int line = 0; line < 2; line++)
    {
        hwotf__w8(&w, (hwotf_u32)(hwotf_u8)(hwotf_i8)in->base), hwotf__w8(&w, (hwotf_u32)(hwotf_u8)(hwotf_i8)((hwotf_i32)in->base - (hwotf_i32)in->line_height));
        hwotf__w8(&w, width_max), hwotf__w8(&w, line == 0 ? 1u : 0u), hwotf__w8(&w, line == 0 ? 0u : 1u), hwotf__w8(&w, 0u);
        hwotf__w8(&w, (hwotf_u32)(hwotf_u8)(hwotf_i8)(any ? origin : 0)), hwotf__w8(&w, (hwotf_u32)(hwotf_u8)(hwotf_i8)(any ? hwotf__max(advance_side, -128) : 0));
        hwotf__w8(&w, (hwotf_u32)(hwotf_u8)(hwotf_i8)(any ? before : 0)), hwotf__w8(&w, (hwotf_u32)(hwotf_u8)(hwotf_i8)(any ? after : 0));
        hwotf__w16(&w, 0u);
    }
    hwotf__w16(&w, 1u), hwotf__w16(&w, n);
    hwotf__w8(&w, ppem), hwotf__w8(&w, ppem), hwotf__w8(&w, color ? 32u : 8u), hwotf__w8(&w, 1u);
    hwotf__w16(&w, 1u), hwotf__w16(&w, n), hwotf__w32(&w, 8u);
    hwotf__w16(&w, 1u), hwotf__w16(&w, color ? 17u : 1u), hwotf__w32(&w, 4u);
    hwotf_size at = 0;
    for (hwotf_u32 k = 0; k <= n; k++)
    {
        hwotf__w32(&w, (hwotf_u32)at);
        if (k == n) break;
        const hwotf_bitmap_glyph_in * const g = &in->glyphs[order[k]];
        if (hwotf__has_bitmap(g)) at += 5u + (color ? 4u + hwotf__png_size(g->width, g->height) : (hwotf_size)g->width * g->height);
    }
    hwotf__table_end(&s, color ? HWOTF_TAG('C', 'B', 'L', 'C') : HWOTF_TAG('E', 'B', 'L', 'C'));
    // GPOS
    if (kern)
    {
        hwotf__table_begin(&s);
        if (!hwotf__write_gpos(&w, pair_at, pair_count)) return hwotf_unsupported;
        hwotf__table_end(&s, HWOTF_TAG('G', 'P', 'O', 'S'));
    }
    // OS/2 (version 4)
    const hwotf_u32 fsel = 0x0040u | 0x0080u;
    hwotf__table_begin(&s);
    hwotf__w16(&w, 4u), hwotf__w16(&w, (hwotf_u32)notdef_advance * unit), hwotf__w16(&w, 400u), hwotf__w16(&w, 5u), hwotf__w16(&w, 0u);
    hwotf__wzero(&w, 16u);
    hwotf__w16(&w, unit), hwotf__w16(&w, (hwotf_u32)(ascender / 3));
    hwotf__wzero(&w, 2u + 10u);
    hwotf__w32(&w, 1u), hwotf__wzero(&w, 12u);
    hwotf__w32(&w, HWOTF_TAG('N', 'O', 'N', 'E'));
    hwotf__w16(&w, fsel);
    hwotf__w16(&w, first > 0xFFFFu ? 0xFFFFu : first), hwotf__w16(&w, last > 0xFFFFu ? 0xFFFFu : last);
    hwotf__w16(&w, (hwotf_u32)(hwotf_u16)ascender), hwotf__w16(&w, (hwotf_u32)(hwotf_u16)descender), hwotf__w16(&w, 0u);
    hwotf__w16(&w, (hwotf_u32)ascender), hwotf__w16(&w, (hwotf_u32)-descender);
    hwotf__w32(&w, 1u), hwotf__w32(&w, 0u);
    hwotf__w16(&w, 0u), hwotf__w16(&w, 0u), hwotf__w16(&w, 0u), hwotf__w16(&w, 32u), hwotf__w16(&w, kern ? 2u : 1u);
    hwotf__table_end(&s, HWOTF_TAG('O', 'S', '/', '2'));
    // cmap: 4 (the BMP) for Unicode and Windows, 12 (all) for Windows
    hwotf__table_begin(&s);
    const hwotf_u32 segments = bmp_runs + 1u;
    const hwotf_u32 format4 = 16u + 8u * segments;
    hwotf__w16(&w, 0u), hwotf__w16(&w, 3u);
    hwotf__w16(&w, 0u), hwotf__w16(&w, 3u), hwotf__w32(&w, 28u);
    hwotf__w16(&w, 3u), hwotf__w16(&w, 1u), hwotf__w32(&w, 28u);
    hwotf__w16(&w, 3u), hwotf__w16(&w, 10u), hwotf__w32(&w, 28u + format4);
    hwotf_u32 range = 1u, selector = 0u;
    while (range * 2u <= segments) range *= 2u, selector++;
    hwotf__w16(&w, 4u), hwotf__w16(&w, format4), hwotf__w16(&w, 0u), hwotf__w16(&w, 2u * segments);
    hwotf__w16(&w, 2u * range), hwotf__w16(&w, selector), hwotf__w16(&w, 2u * segments - 2u * range);
    for (int part = 0; part < 4; part++)
    {
        // ends, (a pad,) starts, deltas, range offsets
        if (part == 1) hwotf__w16(&w, 0u);
        for (hwotf_u32 i = 0; i < n; i++)
        {
            const hwotf_u32 c = in->glyphs[order[i]].codepoint;
            if (c >= 0xFFFFu) break;
            const hwotf_bool starts = i == 0u || c != in->glyphs[order[i - 1u]].codepoint + 1u;
            const hwotf_bool ends = i + 1u == n || in->glyphs[order[i + 1u]].codepoint != c + 1u || c + 1u >= 0xFFFFu;
            if (part == 0 && ends) hwotf__w16(&w, c);
            if (part == 1 && starts) hwotf__w16(&w, c);
            if (part == 2 && starts) hwotf__w16(&w, (i + 1u - c) & 0xFFFFu);
            if (part == 3 && starts) hwotf__w16(&w, 0u);
        }
        hwotf__w16(&w, part == 2 ? 1u : part == 3 ? 0u : 0xFFFFu);
    }
    hwotf__w16(&w, 12u), hwotf__w16(&w, 0u), hwotf__w32(&w, 16u + 12u * runs), hwotf__w32(&w, 0u), hwotf__w32(&w, runs);
    for (hwotf_u32 i = 0; i < n; i++)
    {
        const hwotf_u32 c = in->glyphs[order[i]].codepoint;
        if (i > 0u && c == in->glyphs[order[i - 1u]].codepoint + 1u && (c < 0xFFFFu) == (c - 1u < 0xFFFFu)) continue;
        hwotf_u32 j = i;
        while (j + 1u < n && in->glyphs[order[j + 1u]].codepoint == in->glyphs[order[j]].codepoint + 1u
            && (in->glyphs[order[j + 1u]].codepoint < 0xFFFFu) == (c < 0xFFFFu)) j++;
        hwotf__w32(&w, c), hwotf__w32(&w, in->glyphs[order[j]].codepoint), hwotf__w32(&w, i + 1u);
    }
    hwotf__table_end(&s, HWOTF_TAG('c', 'm', 'a', 'p'));
    // glyf: empty (every glyph without an outline)
    hwotf__table_begin(&s);
    hwotf__w32(&w, 0u);
    hwotf__table_end(&s, HWOTF_TAG('g', 'l', 'y', 'f'));
    // head
    hwotf__table_begin(&s);
    hwotf__w32(&w, 0x00010000u), hwotf__w32(&w, 0x00010000u), hwotf__w32(&w, 0u), hwotf__w32(&w, 0x5F0F3CF5u);
    hwotf__w16(&w, 0x000Bu), hwotf__w16(&w, ppem * unit);
    hwotf__wzero(&w, 16u);
    hwotf__w16(&w, (hwotf_u32)(hwotf_u16)(x0 * (hwotf_i32)unit)), hwotf__w16(&w, (hwotf_u32)(hwotf_u16)(y0 * (hwotf_i32)unit));
    hwotf__w16(&w, (hwotf_u32)(hwotf_u16)(x1 * (hwotf_i32)unit)), hwotf__w16(&w, (hwotf_u32)(hwotf_u16)(y1 * (hwotf_i32)unit));
    hwotf__w16(&w, 0u), hwotf__w16(&w, ppem), hwotf__w16(&w, 2u), hwotf__w16(&w, 0u), hwotf__w16(&w, 0u);
    hwotf__table_end(&s, HWOTF_TAG('h', 'e', 'a', 'd'));
    // hhea
    hwotf__table_begin(&s);
    hwotf__w32(&w, 0x00010000u);
    hwotf__w16(&w, (hwotf_u32)(hwotf_u16)ascender), hwotf__w16(&w, (hwotf_u32)(hwotf_u16)descender), hwotf__w16(&w, 0u);
    hwotf__w16(&w, advance_max * unit);
    hwotf__w16(&w, (hwotf_u32)(hwotf_u16)((any ? origin : 0) * (hwotf_i32)unit));
    hwotf__w16(&w, (hwotf_u32)(hwotf_u16)((any ? advance_side : 0) * (hwotf_i32)unit));
    hwotf__w16(&w, (hwotf_u32)(hwotf_u16)(x1 * (hwotf_i32)unit));
    hwotf__w16(&w, 1u), hwotf__w16(&w, 0u), hwotf__w16(&w, 0u);
    hwotf__wzero(&w, 10u);
    hwotf__w16(&w, glyphs);
    hwotf__table_end(&s, HWOTF_TAG('h', 'h', 'e', 'a'));
    // hmtx: advances and left bearings in units
    hwotf__table_begin(&s);
    hwotf__w16(&w, (hwotf_u32)notdef_advance * unit), hwotf__w16(&w, 0u);
    for (hwotf_u32 k = 0; k < n; k++)
    {
        const hwotf_bitmap_glyph_in * const g = &in->glyphs[order[k]];
        hwotf__w16(&w, (hwotf_u32)g->advance * unit), hwotf__w16(&w, (hwotf_u32)(hwotf_u16)(hwotf__has_bitmap(g) ? g->offset_x * (hwotf_i32)unit : 0));
    }
    hwotf__table_end(&s, HWOTF_TAG('h', 'm', 't', 'x'));
    // loca: every glyph empty
    hwotf__table_begin(&s);
    hwotf__wzero(&w, 2u * ((hwotf_size)glyphs + 1u));
    hwotf__table_end(&s, HWOTF_TAG('l', 'o', 'c', 'a'));
    // maxp (version 1)
    hwotf__table_begin(&s);
    hwotf__w32(&w, 0x00010000u), hwotf__w16(&w, glyphs);
    hwotf__wzero(&w, 8u), hwotf__w16(&w, 1u), hwotf__wzero(&w, 16u);
    hwotf__table_end(&s, HWOTF_TAG('m', 'a', 'x', 'p'));
    // name: family (1, 3, 4), Regular (2), its PostScript name (6), Windows Unicode
    hwotf__table_begin(&s);
    static const char regular[] = "Regular";
    const hwotf_u32 ids[5] = { 1u, 2u, 3u, 4u, 6u };
    hwotf__w16(&w, 0u), hwotf__w16(&w, 5u), hwotf__w16(&w, 6u + 12u * 5u);
    for (int i = 0; i < 5; i++)
    {
        const hwotf_size len = ids[i] == 2u ? 14u : ids[i] == 6u ? ps_len : family_len;
        const hwotf_size off = ids[i] == 2u ? family_len : ids[i] == 6u ? family_len + 14u : 0u;
        hwotf__w16(&w, 3u), hwotf__w16(&w, 1u), hwotf__w16(&w, 0x0409u), hwotf__w16(&w, ids[i]);
        hwotf__w16(&w, (hwotf_u32)len), hwotf__w16(&w, (hwotf_u32)off);
    }
    hwotf__w_utf16(&w, family, hwotf_false);
    hwotf__w_utf16(&w, regular, hwotf_false);
    if (hwotf__utf16_length(family, hwotf_true) > 0u) hwotf__w_utf16(&w, family, hwotf_true);
    else hwotf__w_utf16(&w, "Bitmap", hwotf_false);
    hwotf__table_end(&s, HWOTF_TAG('n', 'a', 'm', 'e'));
    // post (version 3: no names)
    hwotf__table_begin(&s);
    hwotf__w32(&w, 0x00030000u), hwotf__w32(&w, 0u);
    hwotf__w16(&w, (hwotf_u32)(hwotf_u16)(-(hwotf_i32)unit)), hwotf__w16(&w, unit);
    hwotf__w32(&w, fixed != 0xFFFFFFFFu ? 1u : 0u), hwotf__wzero(&w, 16u);
    hwotf__table_end(&s, HWOTF_TAG('p', 'o', 's', 't'));
    hwotf__sfnt_end(&s);
    if (w.n > w.cap) return hwotf_error; // (the bound was short: a bug)
    *size = w.n;
    return hwotf_ok;
}

/* ---- grid sheets ---- */

HWOTF_EXPORT hwotf_result hwotf_grid_sheet_glyphs(const hwotf_grid_sheet * sheet, hwotf_bitmap_glyph_in * out, const hwotf_u32 cap, hwotf_u32 * const count)
{
    if (sheet == HWOTF_NULL || count == HWOTF_NULL || sheet->pixels == HWOTF_NULL || sheet->channels == 0u) return hwotf_error;
    if (sheet->cell_width == 0u || sheet->cell_height == 0u || sheet->x >= sheet->width) return hwotf_error;
    const hwotf_u32 fit = (sheet->width - sheet->x) / sheet->cell_width;
    const hwotf_u32 columns = sheet->columns != 0u && sheet->columns < fit ? sheet->columns : fit;
    if (columns == 0u) return hwotf_error;
    hwotf_u32 m = 0, space = 0xFFFFFFFFu;
    hwotf_bool inked_space = hwotf_false;
    for (hwotf_u32 k = 0; k < sheet->codepoint_count; k++)
    {
        const hwotf_u32 c = sheet->codepoints[k];
        if (c == 0u) continue;
        const hwotf_u32 cx = sheet->x + (k % columns) * sheet->cell_width, cy = sheet->y + (k / columns) * sheet->cell_height;
        if ((hwotf_size)cy + sheet->cell_height > sheet->height) break;
        // its inked box
        hwotf_u32 i0 = sheet->cell_width, i1 = 0, j0 = sheet->cell_height, j1 = 0;
        for (hwotf_u32 j = 0; j < sheet->cell_height; j++)
        {
            const hwotf_u8 * const row = sheet->pixels + ((hwotf_size)(cy + j) * sheet->width + cx) * sheet->channels + sheet->channels - 1u;
            for (hwotf_u32 i = 0; i < sheet->cell_width; i++)
            {
                if (row[(hwotf_size)i * sheet->channels] == 0u) continue;
                if (i < i0) i0 = i;
                if (i + 1u > i1) i1 = i + 1u;
                if (j < j0) j0 = j;
                if (j + 1u > j1) j1 = j + 1u;
            }
        }
        const hwotf_bool blank = i0 >= i1;
        if (blank && (c != ' ' || space != 0xFFFFFFFFu)) continue;
        if (!blank && c == ' ') inked_space = hwotf_true;
        hwotf_bitmap_glyph_in g = { .codepoint = c, .page = 0 };
        if (!blank)
        {
            g.x = (hwotf_u16)(cx + i0), g.y = (hwotf_u16)(cy + j0);
            g.width = (hwotf_u16)(i1 - i0), g.height = (hwotf_u16)(j1 - j0);
            g.offset_x = (hwotf_i16)(sheet->monospace ? i0 : 0u), g.offset_y = (hwotf_i16)j0;
            g.advance = (hwotf_u16)(sheet->monospace ? sheet->cell_width : g.width + sheet->spacing);
        }
        else space = m;
        if (m < cap) out[m] = g;
        m++;
    }
    // a space: the glyphs' most common advance
    if (inked_space) space = 0xFFFFFFFFu;
    else if (space == 0xFFFFFFFFu) space = m++;
    if (!inked_space && space < cap && m <= cap)
    {
        hwotf_u32 best = sheet->monospace ? sheet->cell_width : 0u, best_n = 0;
        for (hwotf_u32 i = 0; i < m && !sheet->monospace; i++)
        {
            if (i == space) continue;
            hwotf_u32 same = 0;
            for (hwotf_u32 j = 0; j < m; j++) same += j != space && out[j].advance == out[i].advance;
            if (same > best_n || (same == best_n && out[i].advance < best)) best = out[i].advance, best_n = same;
        }
        if (best == 0u) best = (sheet->cell_width + 1u) / 2u;
        out[space] = (hwotf_bitmap_glyph_in){ .codepoint = ' ', .advance = (hwotf_u16)best };
    }
    *count = m;
    return m > cap ? hwotf_alloc : hwotf_ok;
}

/* ---- BMFont ---- */

typedef struct hwotf__bm
{
    hwotf_bitmap_font_in * f;
    hwotf_u8 * arena;
    hwotf_size cap, used;
    hwotf_bool fill;
    hwotf_u32 glyphs, pairs, pages, page_names, bad;
    hwotf_bitmap_glyph_in * glyph;
    hwotf_kerning_pair * pair;
    const char ** page_files;
} hwotf__bm;

// (a dry run counts; the second fills its arena)
static char * hwotf__bm_string(hwotf__bm * b, const char * s, const hwotf_size len)
{
    char * const at = b->fill ? (char *)b->arena + b->used : HWOTF_NULL;
    if (at != HWOTF_NULL)
    {
        for (hwotf_size i = 0; i < len; i++) at[i] = s[i];
        at[len] = '\0';
    }
    b->used += len + 1u;
    return at;
}

static void hwotf__bm_char(hwotf__bm * b, const hwotf_i32 * v)
{
    // id x y width height xoffset yoffset xadvance page chnl
    if (v[0] < 0 || v[0] > 0x10FFFF) return;
    if (b->fill)
    {
        b->glyph[b->glyphs] = (hwotf_bitmap_glyph_in){
            .codepoint = (hwotf_u32)v[0], .x = (hwotf_u16)v[1], .y = (hwotf_u16)v[2], .width = (hwotf_u16)v[3], .height = (hwotf_u16)v[4],
            .offset_x = (hwotf_i16)v[5], .offset_y = (hwotf_i16)v[6], .advance = (hwotf_u16)(v[7] < 0 ? 0 : v[7]), .page = (hwotf_u8)v[8],
        };
    }
    if (v[1] < 0 || v[2] < 0 || v[3] < 0 || v[4] < 0 || v[1] > 65535 || v[2] > 65535 || v[3] > 65535 || v[4] > 65535 || v[8] < 0 || v[8] > 255) b->bad++;
    if (v[9] != 15 && v[9] != 0) b->bad++; // (packed into a channel)
    b->glyphs++;
}

static void hwotf__bm_pair(hwotf__bm * b, const hwotf_i32 first, const hwotf_i32 second, const hwotf_i32 amount)
{
    if (first < 0 || second < 0) return;
    if (b->fill) b->pair[b->pairs] = (hwotf_kerning_pair){ (hwotf_u32)first, (hwotf_u32)second, (hwotf_i16)amount };
    b->pairs++;
}

static void hwotf__bm_page(hwotf__bm * b, const hwotf_i32 id, const char * name, const hwotf_size len)
{
    char * const s = hwotf__bm_string(b, name, len);
    if (id < 0 || id > 255) { b->bad++; return; }
    if (b->fill && (hwotf_u32)id < b->pages) b->page_files[id] = s;
    if ((hwotf_u32)id >= b->page_names) b->page_names = (hwotf_u32)id + 1u;
}

static hwotf_bool hwotf__same(const char * a, const char * b, const hwotf_size n)
{
    for (hwotf_size i = 0; i < n; i++)
    {
        if (a[i] != b[i]) return hwotf_false;
    }
    return hwotf_true;
}

static hwotf_bool hwotf__bm_space(const char c) { return c == ' ' || c == '\t' || c == '\r'; }
static hwotf_bool hwotf__bm_word(const char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }

// the text and XML forms: elements (a line's first word, or after <), their
// attributes (key=value, key="value") to a line's end or the element's >
static hwotf_result hwotf__bm_text(hwotf__bm * b, const char * p, const char * const end)
{
    const char * q = p;
    while (q < end && (hwotf__bm_space(*q) || *q == '\n')) q++;
    // (XML's elements end at their >, across lines; the text's at its line's end)
    const char stop = q < end && *q == '<' ? '>' : '\n';
    while (p < end)
    {
        while (p < end && (hwotf__bm_space(*p) || *p == '\n' || *p == '<')) p++;
        const char * const name = p;
        while (p < end && hwotf__bm_word(*p)) p++;
        const hwotf_size name_len = (hwotf_size)(p - name);
        if (name_len == 0u)
        {
            // (a comment, a declaration, a closing tag: to its end)
            while (p < end && *p != stop) p++;
            if (p < end) p++;
            continue;
        }
        hwotf_i32 v[10] = { -1, 0, 0, 0, 0, 0, 0, 0, 0, 15 };
        hwotf_i32 size = 0, line = -1, base = -1, scale_w = 0, scale_h = 0, pages = -1, packed = 0, id = -1, first = -1, second = -1, amount = 0;
        const char * face = HWOTF_NULL, * file = HWOTF_NULL;
        hwotf_size face_len = 0, file_len = 0;
        while (p < end && *p != stop)
        {
            while (p < end && (hwotf__bm_space(*p) || *p == '/' || (stop == '>' && *p == '\n'))) p++;
            const char * const key = p;
            while (p < end && hwotf__bm_word(*p)) p++;
            const hwotf_size key_len = (hwotf_size)(p - key);
            if (key_len == 0u)
            {
                if (p < end && *p != stop) p++;
                continue;
            }
            if (p >= end || *p != '=') continue;
            p++;
            const char * value = p;
            hwotf_size value_len = 0;
            if (p < end && *p == '"')
            {
                value = ++p;
                while (p < end && *p != '"' && *p != stop) p++;
                value_len = (hwotf_size)(p - value);
                if (p < end && *p == '"') p++;
            }
            else
            {
                while (p < end && !hwotf__bm_space(*p) && *p != '\n' && *p != stop && *p != '/') p++;
                value_len = (hwotf_size)(p - value);
            }
            // its number (a list's first)
            hwotf_i32 number = 0, sign = 1;
            hwotf_size i = 0;
            if (i < value_len && value[i] == '-') sign = -1, i++;
            for (; i < value_len && value[i] >= '0' && value[i] <= '9'; i++) number = number * 10 + (value[i] - '0');
            if (number > 1000000) number = 1000000;
            number *= sign;
#define HWOTF__KEY(s) (key_len == sizeof(s) - 1u && hwotf__same(key, s, key_len))
            if (HWOTF__KEY("face")) face = value, face_len = value_len;
            else if (HWOTF__KEY("file")) file = value, file_len = value_len;
            else if (HWOTF__KEY("size")) size = number;
            else if (HWOTF__KEY("lineHeight")) line = number;
            else if (HWOTF__KEY("base")) base = number;
            else if (HWOTF__KEY("scaleW")) scale_w = number;
            else if (HWOTF__KEY("scaleH")) scale_h = number;
            else if (HWOTF__KEY("pages")) pages = number;
            else if (HWOTF__KEY("packed")) packed = number;
            else if (HWOTF__KEY("id")) id = number, v[0] = number;
            else if (HWOTF__KEY("x")) v[1] = number;
            else if (HWOTF__KEY("y")) v[2] = number;
            else if (HWOTF__KEY("width")) v[3] = number;
            else if (HWOTF__KEY("height")) v[4] = number;
            else if (HWOTF__KEY("xoffset")) v[5] = number;
            else if (HWOTF__KEY("yoffset")) v[6] = number;
            else if (HWOTF__KEY("xadvance")) v[7] = number;
            else if (HWOTF__KEY("page")) v[8] = number;
            else if (HWOTF__KEY("chnl")) v[9] = number;
            else if (HWOTF__KEY("first")) first = number;
            else if (HWOTF__KEY("second")) second = number;
            else if (HWOTF__KEY("amount")) amount = number;
#undef HWOTF__KEY
        }
        if (p < end) p++;
#define HWOTF__NAME(s) (name_len == sizeof(s) - 1u && hwotf__same(name, s, name_len))
        if (HWOTF__NAME("info"))
        {
            b->f->size = (hwotf_u16)(size < 0 ? -size : size);
            if (face != HWOTF_NULL) b->f->family = hwotf__bm_string(b, face, face_len);
        }
        else if (HWOTF__NAME("common"))
        {
            if (line < 0 || base < 0 || line > 65535 || base > 65535 || scale_w <= 0 || scale_h <= 0 || scale_w > 65535 || scale_h > 65535) b->bad++;
            b->f->line_height = (hwotf_u16)line, b->f->base = (hwotf_u16)base;
            b->f->page_width = (hwotf_u16)scale_w, b->f->page_height = (hwotf_u16)scale_h;
            if (pages > 0 && pages <= 256) b->pages = (hwotf_u32)pages;
            if (packed != 0) b->bad++;
        }
        else if (HWOTF__NAME("page")) hwotf__bm_page(b, id, file != HWOTF_NULL ? file : "", file_len);
        else if (HWOTF__NAME("char")) hwotf__bm_char(b, v);
        else if (HWOTF__NAME("kerning")) hwotf__bm_pair(b, first, second, amount);
#undef HWOTF__NAME
    }
    return hwotf_ok;
}

static hwotf_u32 hwotf__le16(const hwotf_u8 * p) { return (hwotf_u32)p[0] | ((hwotf_u32)p[1] << 8); }
static hwotf_u32 hwotf__le32(const hwotf_u8 * p) { return hwotf__le16(p) | (hwotf__le16(p + 2) << 16); }

// the binary form (version 3): blocks of info, common, pages, chars, kerning
static hwotf_result hwotf__bm_binary(hwotf__bm * b, const hwotf_u8 * p, const hwotf_size len)
{
    if (len < 4u || p[3] != 3u) return hwotf_unsupported;
    hwotf_size at = 4u;
    while (at + 5u <= len)
    {
        const hwotf_u32 type = p[at];
        const hwotf_size size = hwotf__le32(p + at + 1u);
        at += 5u;
        if (size > len - at) return hwotf_error;
        const hwotf_u8 * const q = p + at;
        if (type == 1u && size >= 15u)
        {
            const hwotf_i32 s = (hwotf_i32)(hwotf_i16)hwotf__le16(q);
            b->f->size = (hwotf_u16)(s < 0 ? -s : s);
            hwotf_size n = 0;
            while (14u + n < size && q[14u + n] != 0u) n++;
            b->f->family = hwotf__bm_string(b, (const char *)q + 14u, n);
        }
        else if (type == 2u && size >= 15u)
        {
            b->f->line_height = (hwotf_u16)hwotf__le16(q), b->f->base = (hwotf_u16)hwotf__le16(q + 2u);
            b->f->page_width = (hwotf_u16)hwotf__le16(q + 4u), b->f->page_height = (hwotf_u16)hwotf__le16(q + 6u);
            const hwotf_u32 pages = hwotf__le16(q + 8u);
            if (pages > 0u && pages <= 256u) b->pages = pages;
            if ((q[10] & 0x80u) != 0u || b->f->page_width == 0u || b->f->page_height == 0u) b->bad++;
        }
        else if (type == 3u)
        {
            hwotf_size i = 0;
            for (hwotf_i32 id = 0; i < size; id++)
            {
                hwotf_size n = 0;
                while (i + n < size && q[i + n] != 0u) n++;
                hwotf__bm_page(b, id, (const char *)q + i, n);
                i += n + 1u;
            }
        }
        else if (type == 4u)
        {
            for (hwotf_size i = 0; i + 20u <= size; i += 20u)
            {
                const hwotf_u8 * const c = q + i;
                const hwotf_i32 v[10] = {
                    (hwotf_i32)hwotf__le32(c), (hwotf_i32)hwotf__le16(c + 4u), (hwotf_i32)hwotf__le16(c + 6u), (hwotf_i32)hwotf__le16(c + 8u),
                    (hwotf_i32)hwotf__le16(c + 10u), (hwotf_i16)hwotf__le16(c + 12u), (hwotf_i16)hwotf__le16(c + 14u), (hwotf_i16)hwotf__le16(c + 16u),
                    c[18], c[19],
                };
                hwotf__bm_char(b, v);
            }
        }
        else if (type == 5u)
        {
            for (hwotf_size i = 0; i + 10u <= size; i += 10u)
            {
                hwotf__bm_pair(b, (hwotf_i32)hwotf__le32(q + i), (hwotf_i32)hwotf__le32(q + i + 4u), (hwotf_i16)hwotf__le16(q + i + 8u));
            }
        }
        at += size;
    }
    return hwotf_ok;
}

HWOTF_EXPORT hwotf_result hwotf_parse_bmfont(const void * const fnt, const hwotf_size len, hwotf_bitmap_font_in * const out,
    void * const buffer, const hwotf_size cap, hwotf_size * const required_size)
{
    if (fnt == HWOTF_NULL || out == HWOTF_NULL) return hwotf_error;
    const hwotf_u8 * const p = (const hwotf_u8 *)fnt;
    const hwotf_bool binary = len >= 4u && p[0] == 'B' && p[1] == 'M' && p[2] == 'F';
    hwotf__bm b = { .f = out };
    // counted
    *out = (hwotf_bitmap_font_in){ .page_channels = 1 };
    hwotf_result r = binary ? hwotf__bm_binary(&b, p, len) : hwotf__bm_text(&b, (const char *)p, (const char *)p + len);
    if (r != hwotf_ok) return r;
    if (b.bad > 0u) return hwotf_unsupported;
    if (b.pages == 0u) b.pages = b.page_names;
    const hwotf_size glyphs = hwotf__align8((hwotf_size)b.glyphs * sizeof(hwotf_bitmap_glyph_in));
    const hwotf_size pairs = hwotf__align8((hwotf_size)b.pairs * sizeof(hwotf_kerning_pair));
    const hwotf_size names = hwotf__align8((hwotf_size)b.pages * sizeof(const char *));
    const hwotf_size need = glyphs + pairs + names + b.used + 8u;
    if (required_size != HWOTF_NULL) *required_size = need;
    if (buffer == HWOTF_NULL || cap < need) return hwotf_alloc;
    // filled
    hwotf_u8 * const base = (hwotf_u8 *)buffer + (8u - (hwotf_size)buffer % 8u) % 8u;
    const hwotf_u32 pages = b.pages;
    b = (hwotf__bm){
        .f = out, .fill = hwotf_true, .pages = pages,
        .glyph = (hwotf_bitmap_glyph_in *)(void *)base,
        .pair = (hwotf_kerning_pair *)(void *)(base + glyphs),
        .page_files = (const char **)(void *)(base + glyphs + pairs),
        .arena = base + glyphs + pairs + names, .cap = b.used,
    };
    for (hwotf_u32 i = 0; i < pages; i++) b.page_files[i] = "";
    *out = (hwotf_bitmap_font_in){ .page_channels = 1 };
    r = binary ? hwotf__bm_binary(&b, p, len) : hwotf__bm_text(&b, (const char *)p, (const char *)p + len);
    if (r != hwotf_ok) return r;
    out->glyphs = b.glyph, out->glyph_count = b.glyphs;
    out->kerning = b.pair, out->kerning_count = b.pairs;
    out->page_files = b.page_files, out->page_count = (hwotf_u16)pages;
    return hwotf_ok;
}

/* ---- kern to GPOS ---- */

// a kern table's format 0 pairs (Microsoft's version 0, Apple's 1.0;
// horizontal, not cross-stream, not minimums) into p (NULL: counted)
static hwotf_u32 hwotf__kern_pairs(const hwotf_font * f, const hwotf_table kern, hwotf__pair * p)
{
    hwotf_u32 m = 0;
    const hwotf_size end = (hwotf_size)kern.offset + kern.length;
    const hwotf_bool apple = hwotf__u32(f, kern.offset) == 0x00010000u;
    const hwotf_u32 tables = apple ? hwotf__u32(f, kern.offset + 4u) : hwotf__u16(f, kern.offset + 2u);
    hwotf_size at = (hwotf_size)kern.offset + (apple ? 8u : 4u);
    for (hwotf_u32 t = 0; t < tables && at + (apple ? 8u : 6u) <= end; t++)
    {
        hwotf_size length;
        hwotf_u32 format;
        hwotf_bool use;
        hwotf_size body;
        if (apple)
        {
            length = hwotf__u32(f, (hwotf_u32)at);
            const hwotf_u32 coverage = hwotf__u16(f, (hwotf_u32)at + 4u);
            format = coverage & 0xFFu, use = (coverage & 0xE000u) == 0u, body = at + 8u;
        }
        else
        {
            length = hwotf__u16(f, (hwotf_u32)at + 2u);
            const hwotf_u32 coverage = hwotf__u16(f, (hwotf_u32)at + 4u);
            format = coverage >> 8, use = (coverage & 0x7u) == 0x1u, body = at + 6u;
        }
        hwotf_u32 n = 0;
        if (format == 0u && body + 8u <= end)
        {
            n = hwotf__u16(f, (hwotf_u32)body);
            if (body + 8u + 6u * (hwotf_size)n > end) n = (hwotf_u32)((end - body - 8u) / 6u);
            // (a long subtable's 16-bit length wraps: its pairs say)
            if (!apple && length < 14u + 6u * (hwotf_size)n) length = 14u + 6u * (hwotf_size)n;
            for (hwotf_u32 i = 0; i < n && use; i++)
            {
                const hwotf_u32 o = (hwotf_u32)(body + 8u + 6u * i);
                const hwotf_u32 a = hwotf__u16(f, o), b = hwotf__u16(f, o + 2u);
                if (a >= f->glyph_count || b >= f->glyph_count) continue;
                if (p != HWOTF_NULL) p[m] = (hwotf__pair){ (a << 16) | b, hwotf__i16(f, o + 4u) };
                m++;
            }
        }
        if (length < 6u) break;
        at += length;
    }
    return m;
}

HWOTF_EXPORT hwotf_result hwotf_add_gpos_kerning(const void * const data, const hwotf_size data_size, const hwotf_u32 index,
    void * const out, const hwotf_size cap, hwotf_size * const size)
{
    if (size == HWOTF_NULL) return hwotf_error;
    hwotf_font font;
    hwotf_result r = hwotf_font_init(&font, data, data_size, index);
    if (r != hwotf_ok) return r;
    const hwotf_u32 directory = hwotf__u32(&font, 0) == HWOTF__COLLECTION ? hwotf__u32(&font, 12u + 4u * index) : 0u;
    const hwotf_u32 tables = hwotf__u16(&font, directory + 4u);
    if (tables > 4096u) return hwotf_error;
    if (hwotf__find_table(&font, directory, HWOTF_TAG('G', 'P', 'O', 'S')).length > 0u) return hwotf_unsupported;
    const hwotf_table kern = hwotf__find_table(&font, directory, HWOTF_TAG('k', 'e', 'r', 'n'));
    if (kern.length < 4u) return hwotf_unsupported;
    const hwotf_u32 pairs = hwotf__kern_pairs(&font, kern, HWOTF_NULL);
    if (pairs == 0u) return hwotf_unsupported;
    hwotf_size bound = 12u + 16u * ((hwotf_size)tables + 1u) + hwotf__gpos_bound(pairs) + 4u;
    for (hwotf_u32 i = 0; i < tables; i++)
    {
        const hwotf_table t = hwotf__find_table(&font, directory, hwotf__u32(&font, directory + 12u + 16u * i));
        bound += (hwotf_size)t.length + 4u;
    }
    const hwotf_size scratch = 8u * (hwotf_size)pairs;
    const hwotf_size need = hwotf__align8(bound) + scratch + 8u;
    if (out == HWOTF_NULL || cap < need)
    {
        *size = need;
        return hwotf_alloc;
    }
    hwotf_u8 * const end = (hwotf_u8 *)out + cap;
    hwotf__pair * const p = (hwotf__pair *)(void *)(end - (hwotf_size)end % 8u - scratch);
    hwotf_u32 n = hwotf__kern_pairs(&font, kern, p);
    hwotf__sort_pairs(p, n);
    n = hwotf__merge_pairs(p, n);
    if (n == 0u) return hwotf_unsupported;
    hwotf__w w = { .d = (hwotf_u8 *)out, .cap = (hwotf_size)((hwotf_u8 *)p - (hwotf_u8 *)out) };
    // its tables in tag order, GPOS among them (each table once: a
    // duplicate tag's first, as reading finds it)
    hwotf_u32 count = 1;
    for (hwotf_u32 i = 0; i < tables; i++)
    {
        const hwotf_u32 tag = hwotf__u32(&font, directory + 12u + 16u * i);
        hwotf_bool dupe = hwotf_false;
        for (hwotf_u32 j = 0; j < i && !dupe; j++) dupe = hwotf__u32(&font, directory + 12u + 16u * j) == tag;
        if (!dupe) count++;
    }
    hwotf__sfnt s;
    hwotf__sfnt_begin(&s, &w, count);
    hwotf_u32 previous = 0;
    hwotf_bool gpos = hwotf_false;
    for (hwotf_u32 k = 0; k < count; k++)
    {
        // the next tag up
        hwotf_u32 next = 0xFFFFFFFFu;
        for (hwotf_u32 i = 0; i < tables; i++)
        {
            const hwotf_u32 tag = hwotf__u32(&font, directory + 12u + 16u * i);
            if ((k == 0u || tag > previous) && tag < next) next = tag;
        }
        const hwotf_u32 gpos_tag = HWOTF_TAG('G', 'P', 'O', 'S');
        if (!gpos && gpos_tag < next && (k == 0u || gpos_tag > previous))
        {
            hwotf__table_begin(&s);
            if (!hwotf__write_gpos(&w, p, n)) return hwotf_unsupported;
            hwotf__table_end(&s, gpos_tag);
            gpos = hwotf_true, previous = gpos_tag;
            continue;
        }
        const hwotf_table t = hwotf__find_table(&font, directory, next);
        hwotf__table_begin(&s);
        for (hwotf_u32 i = 0; i < t.length; i++) hwotf__w8(&w, font.data[t.offset + i]);
        hwotf__table_end(&s, next);
        previous = next;
    }
    hwotf__sfnt_end(&s);
    if (w.n > w.cap) return hwotf_error;
    *size = w.n;
    return hwotf_ok;
}
#endif // HWOTF_WRITER

#endif // HWOTF_IMPLEMENTATION_DONE
#endif // HWOTF_IMPLEMENTATION
