// spritez.h: sets built in code and from Aseprite's JSON, nine-slices,
// frame timing in each direction, and playback on animz.h
#include "unity.h"
#include "unity_internals.h"

#define ANIMZ_IMPLEMENTATION
#define MEMS_IMPLEMENTATION
#define HWDS_IMPLEMENTATION
#define HWDS_MEMS_ENABLED
#define SPRITEZ_IMPLEMENTATION

#include "animz.h"
#include "spritez.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static spritez_set * set;
static const spritez_set_options options = { .max_images = 4, .max_sprites = 64, .max_frames = 128, .max_animations = 16, .names_capacity = 4096 };

void setUp(void)
{
    TEST_ASSERT_EQUAL(spritez_ok, spritez_set_init_alloc(&set, &options, &mems_system_allocator));
}

void tearDown(void)
{
    spritez_set_deinit_alloc(set, &mems_system_allocator);
}

static spritez_u32 add(const char * name, spritez_u16 x, spritez_u16 y, spritez_u16 w, spritez_u16 h)
{
    spritez_u32 id = SPRITEZ_NONE;
    TEST_ASSERT_EQUAL(spritez_ok, spritez_add_sprite(set, &(spritez_sprite_desc){ .name = name, .image = 0, .rect = { x, y, w, h } }, &id));
    return id;
}

static void test_build_in_code(void)
{
    spritez_size need = 0;
    spritez_set * dry;
    TEST_ASSERT_EQUAL(spritez_alloc, spritez_set_init(&dry, &options, 0, NULL, &need));
    TEST_ASSERT_TRUE(need > sizeof(spritez_set));
    spritez_u32 ui;
    TEST_ASSERT_EQUAL(spritez_ok, spritez_add_image(set, "ui", 1024, 512, &ui));
    TEST_ASSERT_EQUAL_UINT32(0, ui);
    TEST_ASSERT_EQUAL(spritez_error, spritez_add_image(set, "ui", 1, 1, NULL));
    const spritez_u32 a = add("slot", 10, 20, 22, 20), b = add("portrait", 40, 20, 32, 32);
    TEST_ASSERT_EQUAL_UINT32(a, spritez_find_sprite(set, "slot"));
    TEST_ASSERT_EQUAL_UINT32(b, spritez_find_sprite(set, "portrait"));
    TEST_ASSERT_EQUAL_UINT32(SPRITEZ_NONE, spritez_find_sprite(set, "slo"));
    TEST_ASSERT_EQUAL_STRING("portrait", spritez_name(set, spritez_get_sprite(set, b)->name));
    TEST_ASSERT_EQUAL_UINT16(22, spritez_get_sprite(set, a)->width);
    // refused: a name twice, off its image, insets past its size
    TEST_ASSERT_EQUAL(spritez_error, spritez_add_sprite(set, &(spritez_sprite_desc){ .name = "slot", .rect = { 0, 0, 1, 1 } }, NULL));
    TEST_ASSERT_EQUAL(spritez_error, spritez_add_sprite(set, &(spritez_sprite_desc){ .name = "off", .rect = { 1020, 0, 8, 8 } }, NULL));
    TEST_ASSERT_EQUAL(spritez_error, spritez_add_sprite(set, &(spritez_sprite_desc){ .name = "wide", .rect = { 0, 0, 8, 8 }, .slice_l = 5, .slice_r = 5 }, NULL));
    // full: alloc
    char name[16];
    spritez_result r = spritez_ok;
    for (int i = 0; r == spritez_ok; i++)
    {
        snprintf(name, sizeof(name), "s%d", i);
        r = spritez_add_sprite(set, &(spritez_sprite_desc){ .name = name, .rect = { 0, 0, 1, 1 } }, NULL);
    }
    TEST_ASSERT_EQUAL(spritez_alloc, r);
    TEST_ASSERT_EQUAL_UINT32(64, set->sprites_n);
    // every one found
    for (int i = 0; i < 62; i++)
    {
        snprintf(name, sizeof(name), "s%d", i);
        TEST_ASSERT_EQUAL_UINT32((spritez_u32)i + 2u, spritez_find_sprite(set, name));
    }
}

static void test_place(void)
{
    spritez_add_image(set, "chars", 256, 256, NULL);
    spritez_u32 id;
    // trimmed: its 10x12 art at (3, 4) of 16x16, its feet at (8, 15)
    TEST_ASSERT_EQUAL(spritez_ok, spritez_add_sprite(set, &(spritez_sprite_desc){
        .name = "hero", .rect = { 50, 60, 10, 12 }, .offset_x = 3, .offset_y = 4, .width = 16, .height = 16, .pivot_x = 8, .pivot_y = 15,
    }, &id));
    spritez_piece p;
    TEST_ASSERT_EQUAL(spritez_ok, spritez_place(set, id, 100.0f, 200.0f, &p));
    TEST_ASSERT_EQUAL_FLOAT(50.0f, p.sx);
    TEST_ASSERT_EQUAL_FLOAT(10.0f, p.sw);
    TEST_ASSERT_EQUAL_FLOAT(100.0f - 8.0f + 3.0f, p.dx);
    TEST_ASSERT_EQUAL_FLOAT(200.0f - 15.0f + 4.0f, p.dy);
    TEST_ASSERT_EQUAL_FLOAT(12.0f, p.dh);
}

// pieces cover the rect once: their areas sum to it, none outside, each
// source as big as its place (tiles) or in proportion
static void check_cover(const spritez_piece * p, spritez_size n, float x, float y, float w, float h)
{
    double area = 0.0;
    for (spritez_size i = 0; i < n; i++)
    {
        TEST_ASSERT_TRUE(p[i].dx >= x - 1e-4f && p[i].dy >= y - 1e-4f);
        TEST_ASSERT_TRUE(p[i].dx + p[i].dw <= x + w + 1e-3f && p[i].dy + p[i].dh <= y + h + 1e-3f);
        area += (double)p[i].dw * p[i].dh;
    }
    TEST_ASSERT_FLOAT_WITHIN(0.01f, w * h, (float)area);
}

static void test_nine_slice(void)
{
    spritez_add_image(set, "ui", 1024, 512, NULL);
    spritez_u32 tile, stretch, round_, plain;
    // a 24x24 frame, insets 8 (its edges and centre 8 wide)
    spritez_add_sprite(set, &(spritez_sprite_desc){ .name = "tile", .rect = { 100, 100, 24, 24 }, .slice_l = 8, .slice_t = 8, .slice_r = 8, .slice_b = 8 }, &tile);
    spritez_add_sprite(set, &(spritez_sprite_desc){ .name = "stretch", .rect = { 100, 100, 24, 24 }, .slice_l = 8, .slice_t = 8, .slice_r = 8, .slice_b = 8, .fill = spritez_fill_stretch }, &stretch);
    spritez_add_sprite(set, &(spritez_sprite_desc){ .name = "round", .rect = { 100, 100, 24, 24 }, .slice_l = 8, .slice_t = 8, .slice_r = 8, .slice_b = 8, .fill = spritez_fill_round }, &round_);
    spritez_add_sprite(set, &(spritez_sprite_desc){ .name = "plain", .rect = { 0, 0, 16, 16 } }, &plain);
    spritez_piece p[256];
    // stretched: nine
    spritez_size n = spritez_nine_slice(set, stretch, 10, 20, 100, 60, p, 256);
    TEST_ASSERT_EQUAL_UINT32(9, n);
    check_cover(p, n, 10, 20, 100, 60);
    // tiled: 28 wide of centre is 3 whole tiles and a cut one (4 wide)
    n = spritez_nine_slice(set, tile, 0, 0, 44, 24, p, 256);
    check_cover(p, n, 0, 0, 44, 24);
    TEST_ASSERT_EQUAL_UINT32(4 + 4 * 2 + 1 * 2 + 4 * 1, n);
    int cut = 0;
    for (spritez_size i = 0; i < n; i++)
    {
        TEST_ASSERT_EQUAL_FLOAT(p[i].sw, p[i].dw); // (tiles: never scaled)
        TEST_ASSERT_EQUAL_FLOAT(p[i].sh, p[i].dh);
        if (p[i].dw == 4.0f) cut++, TEST_ASSERT_EQUAL_FLOAT(108.0f, p[i].sx); // (cut from its start)
    }
    TEST_ASSERT_EQUAL_INT(3, cut); // (its top, middle and bottom rows)
    // rounded: 28 is 3.5 tiles: 4, each 7 wide
    n = spritez_nine_slice(set, round_, 0, 0, 44, 24, p, 256);
    check_cover(p, n, 0, 0, 44, 24);
    for (spritez_size i = 0; i < n; i++)
    {
        if (p[i].dx >= 8.0f && p[i].dx < 36.0f) TEST_ASSERT_EQUAL_FLOAT(7.0f, p[i].dw);
    }
    // smaller than its insets: shrunk to fit, still covering it
    n = spritez_nine_slice(set, tile, 5, 5, 10, 12, p, 256);
    TEST_ASSERT_EQUAL_UINT32(4, n);
    check_cover(p, n, 5, 5, 10, 12);
    // no insets: the whole sprite tiled (a background)
    n = spritez_nine_slice(set, plain, 0, 0, 40, 40, p, 256);
    check_cover(p, n, 0, 0, 40, 40);
    TEST_ASSERT_EQUAL_UINT32(9, n);
    // its fill given, without its centre (CSS's border-image without fill):
    // the frame's ring only, stretched
    n = spritez_nine_slice_with(set, tile, 0, 0, 44, 24, spritez_fill_stretch, 0, p, 256);
    TEST_ASSERT_EQUAL_UINT32(8, n);
    double ring = 0.0;
    for (spritez_size i = 0; i < n; i++) ring += (double)p[i].dw * p[i].dh;
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 44.0f * 24.0f - 28.0f * 8.0f, (float)ring);
    // counted past cap
    TEST_ASSERT_EQUAL_UINT32(9, spritez_nine_slice(set, plain, 0, 0, 40, 40, p, 2));
    TEST_ASSERT_EQUAL_UINT32(9, spritez_nine_slice(set, plain, 0, 0, 40, 40, NULL, 0));
}

static void test_directions(void)
{
    spritez_add_image(set, "ring", 64, 64, NULL);
    spritez_frame f[4];
    for (int i = 0; i < 4; i++)
    {
        char name[8];
        snprintf(name, sizeof(name), "r%d", i);
        f[i] = (spritez_frame){ .sprite = add(name, (spritez_u16)(i * 10), 0, 9, 10), .duration = (spritez_u16)(100 * (i + 1)) };
    }
    spritez_u32 fwd, rev, pp, ppr;
    TEST_ASSERT_EQUAL(spritez_ok, spritez_add_animation(set, "fwd", f, 4, spritez_forward, 0, &fwd));
    TEST_ASSERT_EQUAL(spritez_ok, spritez_add_animation(set, "rev", f, 4, spritez_reverse, 0, &rev));
    TEST_ASSERT_EQUAL(spritez_ok, spritez_add_animation(set, "pp", f, 4, spritez_ping_pong, 0, &pp));
    TEST_ASSERT_EQUAL(spritez_ok, spritez_add_animation(set, "ppr", f, 4, spritez_ping_pong_reverse, 0, &ppr));
    TEST_ASSERT_EQUAL_UINT32(fwd, spritez_find_animation(set, "fwd"));
    // durations 100, 200, 300, 400: forward 1000; ping-pong 0 1 2 3 2 1: 1500
    TEST_ASSERT_EQUAL_UINT32(1000, spritez_animation_duration(set, fwd));
    TEST_ASSERT_EQUAL_UINT32(1500, spritez_animation_duration(set, pp));
    const spritez_u32 at[] = { 0, 99, 100, 299, 300, 599, 600, 999, 1000, 1299, 1300, 1499 };
    const spritez_u32 want_fwd[] = { 0, 0, 1, 1, 2, 2, 3, 3, 3, 3, 3, 3 };
    const spritez_u32 want_pp[] = { 0, 0, 1, 1, 2, 2, 3, 3, 2, 2, 1, 1 };
    for (int i = 0; i < 12; i++)
    {
        TEST_ASSERT_EQUAL_UINT32(want_fwd[i], spritez_frame_at(set, fwd, at[i]));
        TEST_ASSERT_EQUAL_UINT32(want_pp[i], spritez_frame_at(set, pp, at[i]));
    }
    // reverse: 3 (400) 2 (300) 1 0; ping-pong reversed: 3 2 1 0 1 2
    TEST_ASSERT_EQUAL_UINT32(3, spritez_frame_at(set, rev, 399));
    TEST_ASSERT_EQUAL_UINT32(2, spritez_frame_at(set, rev, 400));
    TEST_ASSERT_EQUAL_UINT32(0, spritez_frame_at(set, rev, 999));
    TEST_ASSERT_EQUAL_UINT32(0, spritez_frame_at(set, ppr, 999));
    TEST_ASSERT_EQUAL_UINT32(1, spritez_frame_at(set, ppr, 1000));
    TEST_ASSERT_EQUAL_UINT32(2, spritez_frame_at(set, ppr, 1499));
    // refused: no frames, a frame of no sprite, a zero duration
    TEST_ASSERT_EQUAL(spritez_error, spritez_add_animation(set, "none", f, 0, spritez_forward, 0, NULL));
    spritez_frame bad = { .sprite = 99, .duration = 10 };
    TEST_ASSERT_EQUAL(spritez_error, spritez_add_animation(set, "bad", &bad, 1, spritez_forward, 0, NULL));
}

// an Aseprite export (array): a ring's 3 frames (the second trimmed), tags
// (forward, ping-pong repeated twice), a 9-slice and pivot on the whole
// frame, and a part of a frame as its own sprite
static const char ase_array[] =
    "{ \"frames\": [\n"
    "  { \"filename\": \"ring 0.aseprite\", \"frame\": { \"x\": 0, \"y\": 0, \"w\": 24, \"h\": 24 }, \"rotated\": false, \"trimmed\": false,\n"
    "    \"spriteSourceSize\": { \"x\": 0, \"y\": 0, \"w\": 24, \"h\": 24 }, \"sourceSize\": { \"w\": 24, \"h\": 24 }, \"duration\": 100 },\n"
    "  { \"filename\": \"ring 1.aseprite\", \"frame\": { \"x\": 24, \"y\": 0, \"w\": 20, \"h\": 22 }, \"rotated\": false, \"trimmed\": true,\n"
    "    \"spriteSourceSize\": { \"x\": 2, \"y\": 1, \"w\": 20, \"h\": 22 }, \"sourceSize\": { \"w\": 24, \"h\": 24 }, \"duration\": 150 },\n"
    "  { \"filename\": \"ring 2.aseprite\", \"frame\": { \"x\": 44, \"y\": 0, \"w\": 24, \"h\": 24 }, \"rotated\": false, \"trimmed\": false,\n"
    "    \"spriteSourceSize\": { \"x\": 0, \"y\": 0, \"w\": 24, \"h\": 24 }, \"sourceSize\": { \"w\": 24, \"h\": 24 }, \"duration\": 200 }\n"
    " ],\n"
    " \"meta\": { \"app\": \"https://www.aseprite.org/\", \"version\": \"1.3\", \"image\": \"ring.png\", \"format\": \"RGBA8888\",\n"
    "  \"size\": { \"w\": 68, \"h\": 24 }, \"scale\": \"1\",\n"
    "  \"frameTags\": [\n"
    "   { \"name\": \"turn\", \"from\": 0, \"to\": 2, \"direction\": \"forward\", \"color\": \"#000000ff\" },\n"
    "   { \"name\": \"wobble\", \"from\": 0, \"to\": 2, \"direction\": \"pingpong\", \"repeat\": \"2\", \"color\": \"#000000ff\", \"data\": \"x\" }\n"
    "  ],\n"
    "  \"layers\": [ { \"name\": \"Layer 1\", \"opacity\": 255, \"blendMode\": \"normal\" } ],\n"
    "  \"slices\": [\n"
    "   { \"name\": \"frame\", \"color\": \"#0000ffff\", \"keys\": [ { \"frame\": 0, \"bounds\": {\"x\": 0, \"y\": 0, \"w\": 24, \"h\": 24 },\n"
    "     \"center\": {\"x\": 6, \"y\": 5, \"w\": 12, \"h\": 13 }, \"pivot\": {\"x\": 12, \"y\": 23 } } ] },\n"
    "   { \"name\": \"gem\", \"color\": \"#0000ffff\", \"keys\": [ { \"frame\": 0, \"bounds\": {\"x\": 8, \"y\": 8, \"w\": 8, \"h\": 6 }, \"pivot\": {\"x\": 4, \"y\": 3 } } ] }\n"
    "  ]\n"
    " }\n"
    "}\n";

// the same frames as a hash, no tags (one animation of them, the image's)
static const char ase_hash[] =
    "{\"frames\": {\n"
    " \"coin 0.png\": { \"frame\": {\"x\":0,\"y\":16,\"w\":8,\"h\":8}, \"rotated\": false, \"trimmed\": false, \"spriteSourceSize\": {\"x\":0,\"y\":0,\"w\":8,\"h\":8}, \"sourceSize\": {\"w\":8,\"h\":8}, \"duration\": 80 },\n"
    " \"coin 1.png\": { \"frame\": {\"x\":8,\"y\":16,\"w\":8,\"h\":8}, \"rotated\": false, \"trimmed\": false, \"spriteSourceSize\": {\"x\":0,\"y\":0,\"w\":8,\"h\":8}, \"sourceSize\": {\"w\":8,\"h\":8}, \"duration\": 120 }\n"
    "},\n"
    "\"meta\": {\"image\": \"ring.png\", \"size\": {\"w\":68,\"h\":24}, \"frameTags\": [], \"slices\": []}}\n";

static void test_aseprite(void)
{
    spritez_u32 image;
    TEST_ASSERT_EQUAL(spritez_ok, spritez_load_aseprite(set, ase_array, sizeof(ase_array) - 1, &image));
    TEST_ASSERT_EQUAL_UINT32(image, spritez_find_image(set, "ring.png"));
    TEST_ASSERT_EQUAL_UINT16(68, set->images[image].width);
    const spritez_u32 r0 = spritez_find_sprite(set, "ring 0.aseprite"), r1 = spritez_find_sprite(set, "ring 1.aseprite");
    TEST_ASSERT_NOT_EQUAL(SPRITEZ_NONE, r0);
    const spritez_sprite * const s1 = spritez_get_sprite(set, r1);
    TEST_ASSERT_EQUAL_UINT16(20, s1->rect.w);
    TEST_ASSERT_EQUAL_INT16(2, s1->offset_x);
    TEST_ASSERT_EQUAL_INT16(1, s1->offset_y);
    TEST_ASSERT_EQUAL_UINT16(24, s1->width);
    // the whole-frame slice: insets 6, 5, 6 (24 - 6 - 12), 6 (24 - 5 - 13);
    // its pivot; on every frame from its key's
    const spritez_sprite * const s0 = spritez_get_sprite(set, r0);
    TEST_ASSERT_EQUAL_UINT16(6, s0->slice_l);
    TEST_ASSERT_EQUAL_UINT16(5, s0->slice_t);
    TEST_ASSERT_EQUAL_UINT16(6, s0->slice_r);
    TEST_ASSERT_EQUAL_UINT16(6, s0->slice_b);
    TEST_ASSERT_EQUAL_INT16(23, s0->pivot_y);
    TEST_ASSERT_EQUAL_UINT16(6, spritez_get_sprite(set, spritez_find_sprite(set, "ring 2.aseprite"))->slice_l);
    // (ring 1: trimmed, of the same canvas: the slice's too)
    TEST_ASSERT_EQUAL_UINT16(6, spritez_get_sprite(set, r1)->slice_l);
    // the gem: a sprite of its own, a part of frame 0
    const spritez_sprite * const gem = spritez_get_sprite(set, spritez_find_sprite(set, "gem"));
    TEST_ASSERT_NOT_NULL(gem);
    TEST_ASSERT_EQUAL_UINT16(8, gem->rect.x);
    TEST_ASSERT_EQUAL_UINT16(6, gem->rect.h);
    TEST_ASSERT_EQUAL_INT16(4, gem->pivot_x);
    // tags
    const spritez_u32 turn = spritez_find_animation(set, "turn"), wobble = spritez_find_animation(set, "wobble");
    TEST_ASSERT_EQUAL_UINT32(3, spritez_get_animation(set, turn)->count);
    TEST_ASSERT_EQUAL_UINT16(150, spritez_get_frame(set, turn, 1)->duration);
    TEST_ASSERT_EQUAL_UINT32(r1, spritez_get_frame(set, turn, 1)->sprite);
    TEST_ASSERT_EQUAL(spritez_ping_pong, spritez_get_animation(set, wobble)->direction);
    TEST_ASSERT_EQUAL_UINT16(2, spritez_get_animation(set, wobble)->repeat);
    TEST_ASSERT_EQUAL_UINT32(100 + 150 + 200 + 150, spritez_animation_duration(set, wobble));
    // a second export of the same image: shares it; no tags: one animation
    spritez_u32 again;
    TEST_ASSERT_EQUAL(spritez_ok, spritez_load_aseprite(set, ase_hash, sizeof(ase_hash) - 1, &again));
    TEST_ASSERT_EQUAL_UINT32(image, again);
    TEST_ASSERT_EQUAL_UINT16(8, spritez_get_sprite(set, spritez_find_sprite(set, "coin 1.png"))->rect.x);
    const spritez_u32 all = spritez_find_animation(set, "ring.png");
    TEST_ASSERT_EQUAL_UINT32(2, spritez_get_animation(set, all)->count);
    TEST_ASSERT_EQUAL_UINT16(120, spritez_get_frame(set, all, 1)->duration);
    // rotated frames: unsupported; not JSON: error
    char rotated[sizeof(ase_array)];
    memcpy(rotated, ase_array, sizeof(ase_array));
    char * const at = strstr(rotated, "\"rotated\": false");
    memcpy(at, "\"rotated\":  true", 16);
    spritez_set_reset(set);
    TEST_ASSERT_EQUAL(spritez_unsupported, spritez_load_aseprite(set, rotated, sizeof(rotated) - 1, NULL));
    spritez_set_reset(set);
    TEST_ASSERT_EQUAL(spritez_error, spritez_load_aseprite(set, "{ \"frames\": [", 13, NULL));
}

// corrupted exports: refused or loaded, never read past
static void test_aseprite_corrupted(void)
{
    char copy[sizeof(ase_array)];
    srand(9);
    int loaded = 0;
    for (int run = 0; run < 3000; run++)
    {
        memcpy(copy, ase_array, sizeof(ase_array));
        const int flips = 1 + rand() % 6;
        for (int i = 0; i < flips; i++) copy[rand() % (int)(sizeof(ase_array) - 1)] = "{}[],:\"0123456789 -"[rand() % 19];
        const spritez_size len = rand() % 5 == 0 ? (spritez_size)(rand() % (int)(sizeof(ase_array) - 1)) : sizeof(ase_array) - 1;
        char * const exact = malloc(len + 1);
        memcpy(exact, copy, len);
        spritez_set_reset(set);
        if (spritez_load_aseprite(set, exact, len, NULL) == spritez_ok) loaded++;
        free(exact);
    }
    TEST_ASSERT_TRUE(loaded > 0);
}

/* ---- playback ---- */

static animz_api * anim;
static animz_u32 pool;

static void start_anim(void)
{
    TEST_ASSERT_EQUAL(animz_ok, animz_api_init_alloc(&anim, ANIMZ_NULL, &mems_system_allocator));
    TEST_ASSERT_EQUAL(spritez_ok, spritez_register(anim, &pool));
}

static spritez_u32 ring(spritez_direction direction, spritez_u16 repeat, spritez_u32 * sprites)
{
    if (spritez_find_image(set, "ring") == SPRITEZ_NONE) spritez_add_image(set, "ring", 64, 64, NULL);
    spritez_frame f[3];
    for (int i = 0; i < 3; i++)
    {
        char name[16];
        snprintf(name, sizeof(name), "p%d.%d.%d", direction, repeat, i);
        sprites[i] = add(name, (spritez_u16)(i * 10), 0, 9, 10);
        f[i] = (spritez_frame){ .sprite = sprites[i], .duration = 100, .event = (spritez_u16)(i == 1 ? 7 : 0) };
    }
    char name[16];
    snprintf(name, sizeof(name), "a%d.%d", direction, repeat);
    spritez_u32 id;
    TEST_ASSERT_EQUAL(spritez_ok, spritez_add_animation(set, name, f, 3, direction, repeat, &id));
    return id;
}

static int completed;
static animz_status completed_status;

static void on_complete(animz_api * a, animz_u64 userdata, animz_status status)
{
    (void)a, (void)userdata;
    completed++;
    completed_status = status;
}

static void test_play(void)
{
    start_anim();
    spritez_u32 s[3];
    const spritez_u32 fwd = ring(spritez_forward, 0, s);
    spritez_player player;
    TEST_ASSERT_EQUAL(spritez_ok, spritez_play(anim, pool, set, fwd, 1.0f, &player));
    TEST_ASSERT_EQUAL_UINT32(s[0], player.now.sprite);
    // 100 ms a frame, looping forever
    const spritez_u32 want[] = { 0, 0, 1, 1, 2, 2, 0, 0, 1 };
    for (int i = 0; i < 9; i++)
    {
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(s[want[i]], player.now.sprite, "forward");
        animz_tick(anim, 50);
    }
    // its event (frame 1's 7): once, when it's on it
    spritez_u16 event = 0;
    animz_stop(anim, player.instance);
    TEST_ASSERT_EQUAL(spritez_ok, spritez_play(anim, pool, set, fwd, 1.0f, &player));
    TEST_ASSERT_FALSE(spritez_next_event(&player, &event));
    animz_tick(anim, 120);
    TEST_ASSERT_TRUE(spritez_next_event(&player, &event));
    TEST_ASSERT_EQUAL_UINT16(7, event);
    TEST_ASSERT_FALSE(spritez_next_event(&player, &event));
    animz_tick(anim, 10);
    TEST_ASSERT_FALSE(spritez_next_event(&player, &event));
    animz_stop(anim, player.instance);
    // twice as fast: 50 ms a frame
    TEST_ASSERT_EQUAL(spritez_ok, spritez_play(anim, pool, set, fwd, 2.0f, &player));
    animz_tick(anim, 60);
    TEST_ASSERT_EQUAL_UINT32(s[1], player.now.sprite);
    animz_tick(anim, 50);
    TEST_ASSERT_EQUAL_UINT32(s[2], player.now.sprite);
    animz_stop(anim, player.instance);
    // ping-pong, twice through (0 1 2 1, 0 1 2 1), as a node: then done,
    // on its last frame
    spritez_u32 p[3];
    const spritez_u32 pp = ring(spritez_ping_pong, 2, p);
    spritez_tween_values values;
    animz_tween tween;
    TEST_ASSERT_EQUAL(spritez_ok, spritez_tween(set, pool, pp, 1.0f, &player, &values, &tween));
    animz_u64 id;
    completed = 0;
    TEST_ASSERT_EQUAL(animz_ok, animz_run(anim, &(animz_node){ .kind = animz_node_kind_tween, .data.tween = &tween, .on_complete = on_complete }, &id));
    const spritez_u32 want_pp[] = { 0, 1, 2, 1, 0, 1, 2, 1 };
    animz_tick(anim, 50);
    for (int i = 0; i < 8; i++)
    {
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(p[want_pp[i]], player.now.sprite, "ping-pong");
        TEST_ASSERT_EQUAL_INT(0, completed);
        animz_tick(anim, 100);
    }
    TEST_ASSERT_EQUAL_INT(1, completed);
    TEST_ASSERT_EQUAL(animz_complete, completed_status);
    TEST_ASSERT_EQUAL_UINT32(p[1], player.now.sprite);
    animz_api_deinit_alloc(anim, &mems_system_allocator);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_build_in_code);
    RUN_TEST(test_place);
    RUN_TEST(test_nine_slice);
    RUN_TEST(test_directions);
    RUN_TEST(test_aseprite);
    RUN_TEST(test_aseprite_corrupted);
    RUN_TEST(test_play);
    return UNITY_END();
}
