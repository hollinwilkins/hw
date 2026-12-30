#include "unity.h"
#include "unity_internals.h"

#define MEMS_IMPLEMENTATION
#define HWDS_IMPLEMENTATION
#define SCRIPZ_IMPLEMENTATION
#define KB_TEXT_SHAPE_IMPLEMENTATION
#define HWOTF_IMPLEMENTATION
#include "scripz.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define PLEX_REGULAR "assets/fonts/IBM_Plex_Mono/IBMPlexMono-Regular.ttf"
#define PLEX_BOLD "assets/fonts/IBM_Plex_Mono/IBMPlexMono-Bold.ttf"
#define OPEN_SANS "assets/fonts/open-sans/OpenSans[wdth,wght].ttf"
#define ADOBE_VF "assets/fonts/adobe-vf-prototype/AdobeVFPrototype.otf"
#define MXPLUS "assets/fonts/mxplus-ibm-bios/MxPlus_IBM_BIOS.ttf"
#define FIVE_BY_SEVEN "assets/fonts/5by7/5by7.ttf"

static scripz_fonts * fonts;
static scripz_api * sz;
static scripz_display_iter * iter;

static void add_font(const char * path)
{
    FILE * fp = fopen(path, "rb");
    TEST_ASSERT_NOT_NULL_MESSAGE(fp, path);
    fseek(fp, 0, SEEK_END);
    const long size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    void * data = malloc((size_t)size);
    TEST_ASSERT_EQUAL(1, fread(data, (size_t)size, 1, fp));
    fclose(fp);
    TEST_ASSERT_EQUAL(scripz_ok, scripz_fonts_add_font(fonts, (scripz_size)size, data));
    free(data);
}

void setUp(void)
{
}

void tearDown(void)
{
}

static scripz_text * text_new(void)
{
    scripz_text * text = NULL;
    TEST_ASSERT_EQUAL(scripz_ok, scripz_text_init_alloc(&text, 1 << 20, &mems_system_allocator));
    return text;
}

static void finish(scripz_text * text)
{
    TEST_ASSERT_EQUAL(scripz_ok, scripz_end(sz));
    TEST_ASSERT_EQUAL(scripz_ok, scripz_text_flow(text, 100000.0f));
}

// Every glyph's shaped advance (kerning off) equals hw_otf's at its run's coordinates (to a
// rounded unit): shaping and outlines vary with the same instance.
static int check_advances(scripz_text * text)
{
    TEST_ASSERT_EQUAL(scripz_ok, scripz_display_iter_begin(iter, text, scripz_align_left));
    scripz_display display;
    scripz_display_segment segment = {0};
    hwotf_font * otf = NULL;
    float coords[HWOTF_MAX_AXES] = {0};
    int glyphs = 0;
    while (scripz_display_iter_next(iter, &display))
    {
        if (display.kind == scripz_display_kind_segment)
        {
            segment = display.data.segment;
            TEST_ASSERT_EQUAL(scripz_ok, scripz_fonts_get_font_otf(fonts, segment.font_id, &otf));
            for (int a = 0; a < HWOTF_MAX_AXES; a++) coords[a] = 0.0f;
            for (scripz_u32 a = 0; a < segment.axis_count; a++) coords[a] = (float)segment.coords[a] / 16384.0f;
            TEST_ASSERT_TRUE(segment.axis_count == 0u || segment.coords != NULL);
        }
        else if (display.kind == scripz_display_kind_glyph)
        {
            float advance;
            TEST_ASSERT_EQUAL(hwotf_ok, hwotf_glyph_advance(otf, coords, display.data.glyph.id, 0, NULL, NULL, &advance));
            // kbts rounds advances to whole font units
            TEST_ASSERT_FLOAT_WITHIN(0.51f, advance, display.data.glyph.advance_x / segment.scale);
            glyphs++;
        }
    }
    return glyphs;
}

// the first segment's coordinates and font
static scripz_display_segment first_segment(scripz_text * text)
{
    TEST_ASSERT_EQUAL(scripz_ok, scripz_display_iter_begin(iter, text, scripz_align_left));
    scripz_display display;
    while (scripz_display_iter_next(iter, &display))
    {
        if (display.kind == scripz_display_kind_segment) return display.data.segment;
    }
    TEST_FAIL_MESSAGE("no segment");
    return (scripz_display_segment){0};
}

// a user value on one axis (the rest at their defaults), normalized
static float user_to_coord(scripz_u32 font_id, hwotf_u32 axis_index, float value)
{
    hwotf_font * otf;
    scripz_fonts_get_font_otf(fonts, font_id, &otf);
    float user[HWOTF_MAX_AXES], coords[HWOTF_MAX_AXES];
    for (hwotf_u32 a = 0; a < hwotf_axis_count(otf); a++)
    {
        hwotf_axis axis;
        hwotf_get_axis(otf, a, &axis);
        user[a] = a == axis_index ? value : axis.def;
    }
    hwotf_normalize(otf, user, coords);
    return coords[axis_index];
}

static void test_variations_vary_shaping_and_outlines(void)
{
    const char * families[] = { "Open Sans", "Adobe Variable Font Prototype" };
    for (int f = 0; f < 2; f++)
    {
        scripz_text * text = text_new();
        TEST_ASSERT_EQUAL(scripz_ok, scripz_begin(sz, text));
        scripz_set_family(sz, families[f]);
        scripz_set_feature(sz, scripz_feature_kerning, 0);
        for (scripz_u32 weight = 200; weight <= 900; weight += 100)
        {
            scripz_push_scope(sz);
            scripz_set_weight(sz, weight);
            scripz_write(sz, "Wght Agjx ");
            scripz_pop_scope(sz);
        }
        scripz_push_scope(sz);
        scripz_set_variation(sz, SCRIPZ_TAG('w', 'd', 't', 'h'), 75.0f);
        scripz_set_variation(sz, SCRIPZ_TAG('C', 'N', 'T', 'R'), 80.0f);
        scripz_write(sz, "Wdth Cntr");
        scripz_pop_scope(sz);
        finish(text);
        TEST_ASSERT_GREATER_THAN(80, check_advances(text));
        scripz_text_deinit_alloc(text, &mems_system_allocator);
    }
}

// a family list: its names trimmed, one not found skipped (before a ';'
// too: it once read the same name forever), and nothing read past its end
// (each copied to an allocation of exactly its bytes)
static void test_family_lists(void)
{
    const char * const lists[] = { "Open Sans", " Open Sans ", "Missing; Open Sans", "Open Sans;", "Open Sans; Missing" };
    for (size_t i = 0; i < sizeof(lists) / sizeof(lists[0]); i++)
    {
        const size_t n = strlen(lists[i]) + 1;
        char * const name = (char *)malloc(n);
        memcpy(name, lists[i], n);
        scripz_text * const text = text_new();
        TEST_ASSERT_EQUAL(scripz_ok, scripz_begin(sz, text));
        scripz_set_family(sz, name);
        scripz_write(sz, "Wdth");
        finish(text);
        float w = 0.0f, h = 0.0f;
        scripz_text_measure(text, &w, &h);
        TEST_ASSERT_GREATER_THAN_FLOAT(0.0f, w);
        scripz_text_deinit_alloc(text, &mems_system_allocator);
        free(name);
    }
}

static void test_variation_coordinates(void)
{
    // wdth 75 is the axis minimum: -1, and narrower than the default
    scripz_text * narrow = text_new();
    TEST_ASSERT_EQUAL(scripz_ok, scripz_begin(sz, narrow));
    scripz_set_family(sz, "Open Sans");
    scripz_set_variation(sz, SCRIPZ_TAG('w', 'd', 't', 'h'), 75.0f);
    scripz_write(sz, "Wdth");
    finish(narrow);
    const scripz_display_segment s = first_segment(narrow);
    TEST_ASSERT_EQUAL_UINT32(2, s.axis_count);
    TEST_ASSERT_EQUAL_INT16(0, s.coords[0]);
    TEST_ASSERT_EQUAL_INT16(-16384, s.coords[1]);

    scripz_text * wide = text_new();
    TEST_ASSERT_EQUAL(scripz_ok, scripz_begin(sz, wide));
    scripz_set_family(sz, "Open Sans");
    scripz_write(sz, "Wdth");
    finish(wide);
    TEST_ASSERT_EQUAL_UINT32(0, first_segment(wide).axis_count);
    TEST_ASSERT_NULL(first_segment(wide).coords);

    float narrow_width, wide_width, height;
    scripz_text_measure(narrow, &narrow_width, &height);
    scripz_text_measure(wide, &wide_width, &height);
    TEST_ASSERT_LESS_THAN_FLOAT(wide_width * 0.8f, narrow_width);

    // the weight drives wght, and an explicit wght wins over it
    scripz_text * bold = text_new();
    TEST_ASSERT_EQUAL(scripz_ok, scripz_begin(sz, bold));
    scripz_set_family(sz, "Open Sans");
    scripz_set_weight(sz, 650);
    scripz_write(sz, "a");
    scripz_push_scope(sz);
    scripz_set_variation(sz, SCRIPZ_TAG('w', 'g', 'h', 't'), 350.0f);
    scripz_write(sz, "b");
    scripz_pop_scope(sz);
    finish(bold);
    const scripz_display_segment b = first_segment(bold);
    TEST_ASSERT_EQUAL_INT((int)(user_to_coord(b.font_id, 0, 650.0f) * 16384.0f), b.coords[0]);
    const scripz_run * light = scripz_text_get_run(bold, 1);
    TEST_ASSERT_NOT_NULL(light);
    TEST_ASSERT_EQUAL_INT((int)(user_to_coord(b.font_id, 0, 350.0f) * 16384.0f), light->coords[0]);

    scripz_text_deinit_alloc(narrow, &mems_system_allocator);
    scripz_text_deinit_alloc(wide, &mems_system_allocator);
    scripz_text_deinit_alloc(bold, &mems_system_allocator);
}

static void test_static_fonts_have_no_coordinates(void)
{
    scripz_text * text = text_new();
    TEST_ASSERT_EQUAL(scripz_ok, scripz_begin(sz, text));
    scripz_set_family(sz, "IBM Plex Mono");
    scripz_set_weight(sz, 680);
    scripz_set_variation(sz, SCRIPZ_TAG('w', 'd', 't', 'h'), 75.0f);
    scripz_write(sz, "Plex");
    finish(text);
    const scripz_display_segment s = first_segment(text);
    TEST_ASSERT_EQUAL_UINT32(0, s.axis_count);
    // the closest static weight: bold
    hwotf_font * otf;
    scripz_fonts_get_font_otf(fonts, s.font_id, &otf);
    const hwotf_u8 * name;
    hwotf_u32 len;
    TEST_ASSERT_EQUAL(hwotf_ok, hwotf_font_name(otf, 2, 3, 1, 0x409, &name, &len));
    TEST_ASSERT_EQUAL_UINT32(8, len);
    TEST_ASSERT_EQUAL_UINT8('B', name[1]);
    TEST_ASSERT_GREATER_THAN(3, check_advances(text));
    scripz_text_deinit_alloc(text, &mems_system_allocator);
}

// Paragraphs at newlines, each its own codepoints (an empty line's newline
// not carried into the next), and their count.
static void test_paragraphs(void)
{
    scripz_text * text = text_new();
    TEST_ASSERT_EQUAL(scripz_ok, scripz_begin(sz, text));
    scripz_set_family(sz, "IBM Plex Mono");
    scripz_write(sz, "ab\n\ncd\n");
    finish(text);
    TEST_ASSERT_EQUAL_UINT32(3, scripz_text_get_paragraphs_len(text));
    const scripz_u32 clusters[] = { 0, 3, 4 }, lens[] = { 3, 1, 3 };
    for (scripz_size i = 0; i < 3; i++)
    {
        const scripz_paragraph * const p = scripz_text_get_paragraph(text, i);
        TEST_ASSERT_EQUAL_UINT32(clusters[i], p->cluster);
        TEST_ASSERT_EQUAL_UINT32(lens[i], scripz_paragraph_get_codepoints_len(p));
    }
    TEST_ASSERT_EQUAL_INT32('c', scripz_paragraph_get_codepoints(scripz_text_get_paragraph(text, 2))[0]);
    // (the last line's glyphs from its first codepoint)
    TEST_ASSERT_EQUAL(scripz_ok, scripz_display_iter_begin(iter, text, scripz_align_left));
    scripz_display d;
    scripz_u32 first = 99;
    while (scripz_display_iter_next(iter, &d)) if (d.kind == scripz_display_kind_glyph && first == 99 && d.data.glyph.y > 40.0f) first = d.data.glyph.cluster;
    TEST_ASSERT_EQUAL_UINT32(0, first);
    scripz_text_deinit_alloc(text, &mems_system_allocator);
}

// A flow out of room (its buffer enough to shape, not to wrap into many
// lines) leaves its text in error and lineless: nothing to display, no line
// of an earlier flow; built again in more, it flows.
static void test_flow_out_of_room(void)
{
    const char * const words = "aa bb cc dd ee ff gg hh ii jj kk ll mm nn oo pp qq rr ss tt";
    int tried = 0;
    for (scripz_size capacity = 1024; capacity < (1u << 16) && tried == 0; capacity += 64)
    {
        scripz_text * text = NULL;
        TEST_ASSERT_EQUAL(scripz_ok, scripz_text_init_alloc(&text, capacity, &mems_system_allocator));
        TEST_ASSERT_EQUAL(scripz_ok, scripz_begin(sz, text));
        scripz_set_family(sz, "IBM Plex Mono");
        scripz_write(sz, words);
        if (scripz_end(sz) == scripz_ok && scripz_text_flow(text, 100000.0f) == scripz_ok && scripz_text_flow(text, 10.0f) != scripz_ok)
        {
            tried = 1;
            TEST_ASSERT_NULL(scripz_text_get_line(text, 0));
            float w, h;
            TEST_ASSERT_NOT_EQUAL(scripz_ok, scripz_text_measure(text, &w, &h));
            TEST_ASSERT_NOT_EQUAL(scripz_ok, scripz_display_iter_begin(iter, text, scripz_align_left));
            scripz_display d;
            TEST_ASSERT_FALSE(scripz_display_iter_next(iter, &d));
        }
        scripz_text_deinit_alloc(text, &mems_system_allocator);
    }
    TEST_ASSERT_EQUAL_INT(1, tried);
}

static void test_too_many_variations(void)
{
    scripz_text * text = text_new();
    TEST_ASSERT_EQUAL(scripz_ok, scripz_begin(sz, text));
    for (scripz_u32 i = 0; i < SCRIPZ_MAX_VARIATIONS; i++)
    {
        TEST_ASSERT_EQUAL(scripz_ok, scripz_set_variation(sz, SCRIPZ_TAG('x', 'x', 'x', (char)('a' + i)), 1.0f));
    }
    // setting one again replaces it
    TEST_ASSERT_EQUAL(scripz_ok, scripz_set_variation(sz, SCRIPZ_TAG('x', 'x', 'x', 'a'), 2.0f));
    TEST_ASSERT_EQUAL(scripz_error, scripz_set_variation(sz, SCRIPZ_TAG('w', 'g', 'h', 't'), 700.0f));
    scripz_end(sz);
    scripz_text_deinit_alloc(text, &mems_system_allocator);
}

// a narrow Open Sans text's first segment's instance id
static scripz_u64 narrow_instance(scripz_text * text, float width)
{
    TEST_ASSERT_EQUAL(scripz_ok, scripz_begin(sz, text));
    scripz_set_family(sz, "Open Sans");
    scripz_set_variation(sz, SCRIPZ_TAG('w', 'd', 't', 'h'), width);
    scripz_write(sz, "Wdth");
    finish(text);
    return first_segment(text).instance_id;
}

static void test_instance_ids(void)
{
    // the same font and coords share an id across texts; others don't; the default is 0
    scripz_text * a = text_new();
    scripz_text * b = text_new();
    scripz_text * c = text_new();
    scripz_text * d = text_new();
    const scripz_u64 id = narrow_instance(a, 75.0f);
    TEST_ASSERT_NOT_EQUAL_UINT64(0u, id);
    TEST_ASSERT_EQUAL_UINT64(id, narrow_instance(b, 75.0f));
    TEST_ASSERT_NOT_EQUAL_UINT64(id, narrow_instance(c, 87.5f));
    TEST_ASSERT_EQUAL(scripz_ok, scripz_begin(sz, d));
    scripz_set_family(sz, "Open Sans");
    scripz_write(sz, "Wdth");
    finish(d);
    TEST_ASSERT_EQUAL_UINT64(0u, first_segment(d).instance_id);
    const scripz_run * const run = scripz_text_get_run(a, 0);
    TEST_ASSERT_EQUAL_UINT64(id, (scripz_u64)run->instance_id[0] | (scripz_u64)run->instance_id[1] << 32);
    scripz_text_deinit_alloc(a, &mems_system_allocator);
    scripz_text_deinit_alloc(b, &mems_system_allocator);
    scripz_text_deinit_alloc(c, &mems_system_allocator);
    scripz_text_deinit_alloc(d, &mems_system_allocator);
}

static void test_instance_slots_reused(void)
{
    // three slots: a fourth instance reuses the oldest's at its next
    // generation, so no id ever names two instances
    scripz_fonts * small = NULL;
    scripz_fonts_options options = { .capacity = 1 << 16, .max_instances = 3 };
    TEST_ASSERT_EQUAL(scripz_ok, scripz_fonts_init_alloc(&small, &options, &mems_system_allocator));
    scripz_i16 coords[SCRIPZ_MAX_AXES] = {0};
    scripz_u64 ids[8];
    for (int i = 0; i < 8; i++)
    {
        coords[0] = (scripz_i16)(100 + i);
        ids[i] = scripz__fonts_instance(small, 1u, coords);
        TEST_ASSERT_EQUAL_UINT64((scripz_u64)(i % 3) + 1u, ids[i] & 0xffffffffu);
        TEST_ASSERT_EQUAL_UINT64((scripz_u64)(i / 3), ids[i] >> 32);
        for (int j = 0; j < i; j++) TEST_ASSERT_NOT_EQUAL_UINT64(ids[j], ids[i]);
    }
    // the live ones are found again; an evicted one gets a new id
    for (int i = 5; i < 8; i++)
    {
        coords[0] = (scripz_i16)(100 + i);
        TEST_ASSERT_EQUAL_UINT64(ids[i], scripz__fonts_instance(small, 1u, coords));
    }
    coords[0] = 100;
    const scripz_u64 again = scripz__fonts_instance(small, 1u, coords);
    for (int j = 0; j < 8; j++) TEST_ASSERT_NOT_EQUAL_UINT64(ids[j], again);
    // another font with the same coords is another instance; zero coords are the default
    TEST_ASSERT_NOT_EQUAL_UINT64(again, scripz__fonts_instance(small, 2u, coords));
    coords[0] = 0;
    TEST_ASSERT_EQUAL_UINT64(0u, scripz__fonts_instance(small, 1u, coords));
    scripz_fonts_deinit_alloc(small, &mems_system_allocator);
}

static void test_instance_index_model(void)
{
    // random interning against a model of the live slots: a live instance
    // keeps its id, a new one takes the oldest's slot
    scripz_fonts * small = NULL;
    scripz_fonts_options options = { .capacity = 1 << 16, .max_instances = 5 };
    TEST_ASSERT_EQUAL(scripz_ok, scripz_fonts_init_alloc(&small, &options, &mems_system_allocator));
    int live_value[5];
    scripz_u64 live_id[5];
    int live_n = 0, next = 0;
    scripz_u32 seed = 12345u;
    for (int step = 0; step < 5000; step++)
    {
        seed = seed * 1664525u + 1013904223u;
        const int value = 1 + (int)((seed >> 16) % 13u);
        scripz_i16 coords[SCRIPZ_MAX_AXES] = {0};
        coords[(seed >> 8) & 1u] = (scripz_i16)value;
        const int key = value * 2 + (int)((seed >> 8) & 1u);
        const scripz_u64 id = scripz__fonts_instance(small, 7u, coords);
        int found = -1;
        for (int i = 0; i < live_n; i++) if (live_value[i] == key) found = i;
        if (found >= 0)
        {
            TEST_ASSERT_EQUAL_UINT64(live_id[found], id);
            continue;
        }
        int slot;
        if (live_n < 5) slot = live_n++;
        else { slot = next; next = (next + 1) % 5; }
        TEST_ASSERT_EQUAL_UINT64((scripz_u64)slot + 1u, id & 0xffffffffu);
        live_value[slot] = key;
        live_id[slot] = id;
    }
    scripz_fonts_deinit_alloc(small, &mems_system_allocator);
}

// ---- pixel grid ----

#define WHOLE(v) TEST_ASSERT_EQUAL_FLOAT_MESSAGE(floorf(v), (v), "not a whole pixel")

typedef struct laid
{
    int n, lines;
    float x[256], y[256], advance[256], line_y[16];
    scripz_u32 pixel_scale;
    float scale, underline_y, underline_size, strike_y, strike_size;
} laid;

// a text on a pixel grid (or not) at a size, flowed in width and laid out
static laid lay_out(const char * family, float size, scripz_bool grid, float width, scripz_align align, const char * words)
{
    scripz_text * text = text_new();
    TEST_ASSERT_EQUAL(scripz_ok, scripz_begin(sz, text));
    scripz_set_family(sz, family);
    scripz_set_size(sz, size);
    scripz_set_pixel_grid(sz, grid);
    scripz_set_underline(sz, scripz_true);
    scripz_write(sz, words);
    TEST_ASSERT_EQUAL(scripz_ok, scripz_end(sz));
    TEST_ASSERT_EQUAL(scripz_ok, scripz_text_flow(text, width));
    TEST_ASSERT_EQUAL(scripz_ok, scripz_display_iter_begin(iter, text, align));
    laid l = { 0 };
    scripz_display d;
    while (scripz_display_iter_next(iter, &d))
    {
        if (d.kind == scripz_display_kind_line && l.lines < 16) l.line_y[l.lines++] = d.data.line.y;
        if (d.kind == scripz_display_kind_segment)
        {
            l.pixel_scale = d.data.segment.pixel_scale, l.scale = d.data.segment.scale;
            l.underline_y = d.data.segment.underline_y, l.underline_size = d.data.segment.underline_size;
            l.strike_y = d.data.segment.strike_y, l.strike_size = d.data.segment.strike_size;
        }
        if (d.kind == scripz_display_kind_glyph && l.n < 256)
        {
            l.x[l.n] = d.data.glyph.x + d.data.glyph.offset_x, l.y[l.n] = d.data.glyph.y + d.data.glyph.offset_y;
            l.advance[l.n++] = d.data.glyph.advance_x;
        }
    }
    scripz_text_deinit_alloc(text, &mems_system_allocator);
    return l;
}

static const char pixel_words[] = "The quick brown fox, AVA! jumps over 12 lazy dogs; [pixels] {on} a grid.\nAnd a second paragraph.";

// MxPlus (a strike, 8 px) and 5by7 (outlines on a 100-unit grid, 10 px):
// at 1x to 4x every position, advance, baseline and line whole pixels; laid
// out left, k times 1x's (in k times the width); a size between multiples
// the lower one
static void test_pixel_grid(void)
{
    const char * const families[2] = { "MxPlus IBM BIOS", "5by7" };
    const float natives[2] = { 8.0f, 10.0f };
    for (int f = 0; f < 2; f++)
    {
        const laid one = lay_out(families[f], natives[f], scripz_true, 160.0f, scripz_align_left, pixel_words);
        TEST_ASSERT_EQUAL_UINT32(1, one.pixel_scale);
        TEST_ASSERT_TRUE(one.lines >= 3);
        for (int k = 1; k <= 4; k++)
        {
            const float kf = (float)k;
            // (a size short of the next multiple: this one)
            const laid l = lay_out(families[f], natives[f] * kf + natives[f] * 0.9f, scripz_true, 160.0f * kf, scripz_align_left, pixel_words);
            TEST_ASSERT_EQUAL_UINT32((scripz_u32)k, l.pixel_scale);
            TEST_ASSERT_EQUAL_INT(one.n, l.n);
            TEST_ASSERT_EQUAL_INT(one.lines, l.lines);
            for (int i = 0; i < l.n; i++)
            {
                WHOLE(l.x[i]), WHOLE(l.y[i]), WHOLE(l.advance[i]);
                TEST_ASSERT_EQUAL_FLOAT(one.x[i] * kf, l.x[i]);
                TEST_ASSERT_EQUAL_FLOAT(one.y[i] * kf, l.y[i]);
                TEST_ASSERT_EQUAL_FLOAT(one.advance[i] * kf, l.advance[i]);
            }
            for (int i = 0; i < l.lines; i++) TEST_ASSERT_EQUAL_FLOAT(one.line_y[i] * kf, l.line_y[i]);
            // a pixel's lines: k thick, on whole rows
            TEST_ASSERT_EQUAL_FLOAT(kf, l.underline_size);
            TEST_ASSERT_EQUAL_FLOAT(kf, l.strike_size);
            TEST_ASSERT_EQUAL_FLOAT(0.0f, fmodf(l.underline_y, kf));
            TEST_ASSERT_EQUAL_FLOAT(0.0f, fmodf(l.strike_y, kf));
            // centred and right: from whole pixels
            const scripz_align aligns[2] = { scripz_align_center, scripz_align_right };
            for (int a = 0; a < 2; a++)
            {
                const laid c = lay_out(families[f], natives[f] * kf, scripz_true, 160.0f * kf + 0.7f, aligns[a], pixel_words);
                for (int i = 0; i < c.n; i++) WHOLE(c.x[i]);
            }
        }
        // under its native size: 1x
        TEST_ASSERT_EQUAL_UINT32(1, lay_out(families[f], natives[f] * 0.5f, scripz_true, 160.0f, scripz_align_left, "ab").pixel_scale);
    }
    // off the grid, 5by7's advances aren't whole at 13 px; on it they are, at 1x
    const laid off = lay_out("5by7", 13.0f, scripz_false, 1000.0f, scripz_align_left, "abc");
    TEST_ASSERT_EQUAL_UINT32(0, off.pixel_scale);
    TEST_ASSERT_NOT_EQUAL(floorf(off.advance[0]), off.advance[0]);
    const laid on = lay_out("5by7", 13.0f, scripz_true, 1000.0f, scripz_align_left, "abc");
    TEST_ASSERT_EQUAL_UINT32(1, on.pixel_scale);
    TEST_ASSERT_EQUAL_FLOAT(6.0f, on.advance[0]);
}

// an outline font (Plex) on the grid: no native size (pixel_scale 0), its
// advances and lines whole pixels at its own size
static void test_pixel_grid_outline_font(void)
{
    const laid l = lay_out("IBM Plex Mono", 13.0f, scripz_true, 200.0f, scripz_align_center, pixel_words);
    TEST_ASSERT_EQUAL_UINT32(0, l.pixel_scale);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 13.0f / 1000.0f, l.scale);
    for (int i = 0; i < l.n; i++) WHOLE(l.x[i]), WHOLE(l.y[i]), WHOLE(l.advance[i]);
    for (int i = 0; i < l.lines; i++) WHOLE(l.line_y[i]);
    TEST_ASSERT_EQUAL_FLOAT(1.0f, l.underline_size);
}

// a font added under a family of its own (CSS's @font-face): found by that
// name, its faces the same as by its own
static float width_in(const char * const family)
{
    scripz_text * const text = text_new();
    TEST_ASSERT_EQUAL(scripz_ok, scripz_begin(sz, text));
    scripz_set_family(sz, family);
    scripz_write(sz, "Wdth mono");
    finish(text);
    float w = 0.0f, h = 0.0f;
    scripz_text_measure(text, &w, &h);
    scripz_text_deinit_alloc(text, &mems_system_allocator);
    return w;
}

static void test_font_added_as(void)
{
    FILE * fp = fopen(PLEX_REGULAR, "rb");
    TEST_ASSERT_NOT_NULL(fp);
    fseek(fp, 0, SEEK_END);
    const long size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    void * data = malloc((size_t)size);
    TEST_ASSERT_EQUAL(1, fread(data, (size_t)size, 1, fp));
    fclose(fp);
    TEST_ASSERT_EQUAL(scripz_ok, scripz_fonts_add_font_as(fonts, (scripz_size)size, data, "Code Alias"));
    free(data);
    const float alias = width_in("Code Alias"), own = width_in("IBM Plex Mono"), other = width_in("Open Sans");
    TEST_ASSERT_GREATER_THAN_FLOAT(0.0f, alias);
    TEST_ASSERT_EQUAL_FLOAT(own, alias);
    TEST_ASSERT_TRUE(alias != other);
}

int main(void)
{
    scripz_fonts_options fonts_options = { .capacity = (scripz_size)64 << 20 };
    scripz_fonts_options_init(&fonts_options);
    TEST_ASSERT_EQUAL(scripz_ok, scripz_fonts_init_alloc(&fonts, &fonts_options, &mems_system_allocator));
    add_font(PLEX_REGULAR);
    add_font(PLEX_BOLD);
    add_font(OPEN_SANS);
    add_font(ADOBE_VF);
    add_font(MXPLUS);
    add_font(FIVE_BY_SEVEN);
    scripz_options options = {0};
    scripz_options_init(&options);
    TEST_ASSERT_EQUAL(scripz_ok, scripz_api_init_alloc(&sz, &options, fonts, &mems_system_allocator));
    TEST_ASSERT_EQUAL(scripz_ok, scripz_display_iter_init_alloc(&iter, &mems_system_allocator));

    UNITY_BEGIN();
    RUN_TEST(test_variations_vary_shaping_and_outlines);
    RUN_TEST(test_family_lists);
    RUN_TEST(test_font_added_as);
    RUN_TEST(test_variation_coordinates);
    RUN_TEST(test_static_fonts_have_no_coordinates);
    RUN_TEST(test_paragraphs);
    RUN_TEST(test_flow_out_of_room);
    RUN_TEST(test_too_many_variations);
    RUN_TEST(test_instance_ids);
    RUN_TEST(test_instance_slots_reused);
    RUN_TEST(test_instance_index_model);
    RUN_TEST(test_pixel_grid);
    RUN_TEST(test_pixel_grid_outline_font);
    return UNITY_END();
}
