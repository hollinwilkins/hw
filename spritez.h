// Copyright (C) 2026 Hollin Wilkins
// SPDX-License-Identifier: Zlib

#ifndef SPRITEZ_H
#define SPRITEZ_H

/*

spritez.h v0.1.0 - sprite atlases, nine-slices and sprite animation for C
by Hollin Wilkins

SECURITY
    This library provides NO SECURITY GUARANTEES whatsoever.

WHAT DOES THIS LIBRARY DO?
    Says which part of which image to draw, where, and when: a set of
    images (the host's textures, by index), sprites (a rect of an image,
    its trimmed art's place in its full size, a pivot, nine-slice insets)
    and animations (frames of sprites, each a duration). It draws nothing:
    a renderer draws its pieces (source rects to destination rects).

    -   sets built in code, or from Aseprite's JSON export (array or hash):
        frames as sprites (trimmed), frame tags as animations (forward,
        reverse, ping-pong, with their repeats), slices as nine-slice
        insets and pivots
    -   nine-slices: a sprite's corners as they are, its edges and centre
        tiled (whole tiles from the top left, the last cut), stretched or
        rounded (CSS's round: as many whole tiles as fit, scaled to fill)
    -   playback on animz.h (include it first): an animation as a tween
        (paused, sped up, sequenced, waited on as any tween is), its
        current frame written into a player
    -   names looked up in O(1); the caller's memory (a dry run sizes it),
        or a mems_allocator (hw_mems.h); no C runtime needed

API
    A set's capacity comes from spritez_set_options; spritez_set_init
    places it in a buffer (NULL: its size), spritez_set_init_alloc in an
    allocator's memory.

        spritez_add_image, spritez_add_sprite, spritez_add_animation
        spritez_load_aseprite     an Aseprite export's sprites and animations
        spritez_find_image, spritez_find_sprite, spritez_find_animation
        spritez_get_sprite, spritez_get_animation, spritez_get_frame
        spritez_place             a sprite at a point (its pivot there)
        spritez_nine_slice        a sprite's nine-slice into a rect

    With animz.h:

        spritez_register          the tween pool sprites play in
        spritez_play              an animation into a player (a tween)
        spritez_tween             the tween, for animz's nodes
        spritez_next_event        a frame's event, when its frame comes

    Results: spritez_ok, spritez_error (a bad argument, a malformed
    export), spritez_alloc (out of room: a bigger set), spritez_unsupported
    (rotated frames in an atlas).

COMPILING & LINKING
    In one C file that includes this file:
        #define SPRITEZ_IMPLEMENTATION
    SPRITEZ_STATIC declares its functions static; SPRITEZ_NO_CRT leaves the
    C library out (then provide the types: spritez_size and the rest).
*/

#ifndef SPRITEZ_NO_CRT
#   include <stddef.h>
#   include <stdint.h>
#endif

#ifndef SPRITEZ_NO_CRT
#   ifndef spritez_size
#       define spritez_size size_t
#   endif
#   ifndef spritez_u8
#       define spritez_u8 uint8_t
#   endif
#   ifndef spritez_u16
#       define spritez_u16 uint16_t
#   endif
#   ifndef spritez_i16
#       define spritez_i16 int16_t
#   endif
#   ifndef spritez_u32
#       define spritez_u32 uint32_t
#   endif
#   ifndef spritez_i32
#       define spritez_i32 int32_t
#   endif
#   ifndef spritez_u64
#       define spritez_u64 uint64_t
#   endif
#else
#   ifndef spritez_size
#       if defined(__SIZE_TYPE__)
#           define spritez_size __SIZE_TYPE__
#       else
#           define spritez_size unsigned long
#       endif
#   endif
#   ifndef spritez_u8
#       define spritez_u8 unsigned char
#   endif
#   ifndef spritez_u16
#       define spritez_u16 unsigned short
#   endif
#   ifndef spritez_i16
#       define spritez_i16 short
#   endif
#   ifndef spritez_u32
#       define spritez_u32 unsigned
#   endif
#   ifndef spritez_i32
#       define spritez_i32 int
#   endif
#   ifndef spritez_u64
#       define spritez_u64 unsigned long long
#   endif
#endif
#ifndef spritez_bool
#   define spritez_bool int
#endif
#ifndef SPRITEZ_NULL
#   define SPRITEZ_NULL 0
#endif

#ifndef SPRITEZ_EXPORT
#   ifdef SPRITEZ_STATIC
#       define SPRITEZ_EXPORT static
#   else
#       ifdef __cplusplus
#           define SPRITEZ_EXPORT extern "C"
#       else
#           define SPRITEZ_EXPORT extern
#       endif
#   endif
#endif

typedef enum spritez_result
{
    spritez_ok = 0,
    spritez_error,
    spritez_alloc,
    spritez_unsupported,
} spritez_result;

// no such sprite, animation or image
#define SPRITEZ_NONE 0xFFFFFFFFu

typedef struct spritez_rect
{
    spritez_u16 x, y, w, h;
} spritez_rect;

// how a nine-slice's edges and centre fill
typedef enum spritez_fill
{
    spritez_fill_tile = 0,    // whole tiles from the top left, the last cut
    spritez_fill_stretch = 1, // one piece, stretched
    spritez_fill_round = 2,   // as many whole tiles as fit, scaled to fill
} spritez_fill;

typedef struct spritez_sprite
{
    spritez_u32 name;             // its name's offset (spritez_name)
    spritez_u32 image;            // the set's image (the host's texture)
    spritez_rect rect;            // in the image
    // trimmed art: rect's place in the sprite's full size
    spritez_i16 offset_x, offset_y;
    spritez_u16 width, height;
    // its origin, from its full size's top left (a character's feet)
    spritez_i16 pivot_x, pivot_y;
    // nine-slice insets (all 0: none), and its edges' and centre's fill
    spritez_u16 slice_l, slice_t, slice_r, slice_b;
    spritez_u8 fill;
} spritez_sprite;

typedef struct spritez_frame
{
    spritez_u32 sprite;
    spritez_u16 duration;         // milliseconds
    spritez_u16 event;            // the host's (0: none): spritez_next_event
} spritez_frame;

typedef enum spritez_direction
{
    spritez_forward = 0,
    spritez_reverse = 1,
    spritez_ping_pong = 2,        // 0 .. n-1 .. 1, the ends once
    spritez_ping_pong_reverse = 3,
} spritez_direction;

typedef struct spritez_animation
{
    spritez_u32 name;
    spritez_u32 first, count;     // frames [first, first + count)
    spritez_u8 direction;
    spritez_u16 repeat;           // times through (0: forever)
} spritez_animation;

typedef struct spritez_image
{
    spritez_u32 name;
    spritez_u16 width, height;
} spritez_image;

typedef struct spritez_set_options
{
    spritez_u32 max_images, max_sprites, max_frames, max_animations;
    spritez_size names_capacity;  // bytes of names (each with its 0)
} spritez_set_options;

typedef struct spritez_set
{
    spritez_set_options options;
    spritez_u32 images_n, sprites_n, frames_n, animations_n;
    spritez_size names_n;
    spritez_image * images;
    spritez_sprite * sprites;
    spritez_frame * frames;
    spritez_animation * animations;
    char * names;
    // by name: open addressing (index + 1, 0 empty), a power of two each
    spritez_u32 * image_index, * sprite_index, * animation_index;
    spritez_u32 image_slots, sprite_slots, animation_slots;
} spritez_set;

// a sprite's description for spritez_add_sprite (width and height 0:
// rect's; offsets 0: untrimmed)
typedef struct spritez_sprite_desc
{
    const char * name;
    spritez_u32 image;
    spritez_rect rect;
    spritez_i16 offset_x, offset_y;
    spritez_u16 width, height;
    spritez_i16 pivot_x, pivot_y;
    spritez_u16 slice_l, slice_t, slice_r, slice_b;
    spritez_u8 fill;
} spritez_sprite_desc;

// a piece to draw: its image's src rect to dst (pixels at scale 1)
typedef struct spritez_piece
{
    spritez_u32 image;
    float sx, sy, sw, sh;
    float dx, dy, dw, dh;
} spritez_piece;

SPRITEZ_EXPORT spritez_result spritez_set_init(spritez_set ** set, const spritez_set_options * options,
    spritez_size buffer_len, void * buffer, spritez_size * required_size);
SPRITEZ_EXPORT void spritez_set_reset(spritez_set * set);

SPRITEZ_EXPORT spritez_result spritez_add_image(spritez_set * set, const char * name, spritez_u16 width, spritez_u16 height, spritez_u32 * id);
SPRITEZ_EXPORT spritez_result spritez_add_sprite(spritez_set * set, const spritez_sprite_desc * desc, spritez_u32 * id);
// an animation of frames (copied): a name, its frames, direction, repeat
SPRITEZ_EXPORT spritez_result spritez_add_animation(spritez_set * set, const char * name, const spritez_frame * frames,
    spritez_u32 count, spritez_direction direction, spritez_u16 repeat, spritez_u32 * id);
// Aseprite's JSON export (array or hash; --list-tags, --list-slices): its
// image added by meta.image's name (once: a second export of it shares
// it), its frames as sprites named as they are, its tags as animations, its
// slices' centres as their frames' nine-slice insets (a slice the frame's
// size) or as sprites of their own (a slice in it, named as the slice), and
// pivots as pivots; *image the image's id (NULL: not wanted)
SPRITEZ_EXPORT spritez_result spritez_load_aseprite(spritez_set * set, const char * json, spritez_size len, spritez_u32 * image);

SPRITEZ_EXPORT spritez_u32 spritez_find_image(const spritez_set * set, const char * name);
SPRITEZ_EXPORT spritez_u32 spritez_find_sprite(const spritez_set * set, const char * name);
SPRITEZ_EXPORT spritez_u32 spritez_find_animation(const spritez_set * set, const char * name);
SPRITEZ_EXPORT const char * spritez_name(const spritez_set * set, spritez_u32 name);
SPRITEZ_EXPORT const spritez_sprite * spritez_get_sprite(const spritez_set * set, spritez_u32 sprite);
SPRITEZ_EXPORT const spritez_animation * spritez_get_animation(const spritez_set * set, spritez_u32 animation);
SPRITEZ_EXPORT const spritez_frame * spritez_get_frame(const spritez_set * set, spritez_u32 animation, spritez_u32 frame);
// an animation's length through once (ping-pong: there and back), ms
SPRITEZ_EXPORT spritez_u32 spritez_animation_duration(const spritez_set * set, spritez_u32 animation);
// an animation's frame (its index in it) at ms into a time through
SPRITEZ_EXPORT spritez_u32 spritez_frame_at(const spritez_set * set, spritez_u32 animation, spritez_u32 ms);

// a sprite with its pivot at (x, y): its trimmed art's piece
SPRITEZ_EXPORT spritez_result spritez_place(const spritez_set * set, spritez_u32 sprite, float x, float y, spritez_piece * out);
// a sprite's nine-slice filling (x, y, w, h): its corners as they are, its
// edges and centre by its fill (tiles: whole from the top left, the last
// cut), its insets shrunk to fit a rect smaller than them; the pieces into
// out up to cap, all of them counted (the return); an untrimmed sprite's
// (a trimmed one's: its rect as it is)
SPRITEZ_EXPORT spritez_size spritez_nine_slice(const spritez_set * set, spritez_u32 sprite, float x, float y, float w, float h,
    spritez_piece * out, spritez_size cap);
// the same with its fill given (CSS's border-image: tile, stretch, round),
// and its centre only when center (CSS's fill keyword)
SPRITEZ_EXPORT spritez_size spritez_nine_slice_with(const spritez_set * set, spritez_u32 sprite, float x, float y, float w, float h,
    spritez_fill fill, spritez_bool center, spritez_piece * out, spritez_size cap);

#ifdef MEMS_H
SPRITEZ_EXPORT spritez_result spritez_set_init_alloc(spritez_set ** set, const spritez_set_options * options, const mems_allocator * allocator);
SPRITEZ_EXPORT void spritez_set_deinit_alloc(spritez_set * set, const mems_allocator * allocator);
#endif

#ifdef ANIMZ_H
// a player: what an animation shows now (written as animz ticks), and its
// last frame an event was asked for
typedef struct spritez_now
{
    spritez_u32 sprite;           // SPRITEZ_NONE before it starts
    spritez_u32 frame;            // its index in the animation
} spritez_now;

typedef struct spritez_player
{
    spritez_now now;
    const spritez_set * set;
    spritez_u32 animation;
    spritez_u32 seen_frame;
    animz_u64 instance;
} spritez_player;

// the tween pool animations play in (once an animz api)
SPRITEZ_EXPORT spritez_result spritez_register(animz_api * anim, animz_u32 * pool_id);
// an animation's tween for animz's nodes (sequences, on_complete): speed
// times as fast (1: as it's drawn); its repeat, or loops (0: its own);
// its values in values (kept while it runs)
typedef struct spritez_tween_values
{
    const spritez_set * set;
    spritez_u32 animation;
} spritez_tween_values;
SPRITEZ_EXPORT spritez_result spritez_tween(const spritez_set * set, animz_u32 pool_id, spritez_u32 animation, float speed,
    spritez_player * player, spritez_tween_values * values, animz_tween * out);
// an animation played into player (its tween run): speed as spritez_tween's
SPRITEZ_EXPORT spritez_result spritez_play(animz_api * anim, animz_u32 pool_id, const spritez_set * set, spritez_u32 animation,
    float speed, spritez_player * player);
// the event of the frame it's on, once a frame (it came since the last
// ask): true and *event, else false
SPRITEZ_EXPORT spritez_bool spritez_next_event(spritez_player * player, spritez_u16 * event);
#endif

#endif // SPRITEZ_H

#ifdef SPRITEZ_IMPLEMENTATION
#ifndef SPRITEZ_IMPLEMENTATION_DONE
#define SPRITEZ_IMPLEMENTATION_DONE

static spritez_size spritez__align(const spritez_size n) { return (n + 15u) & ~(spritez_size)15u; }

static spritez_u32 spritez__pow2(const spritez_u32 n)
{
    spritez_u32 p = 1u;
    while (p < n * 2u && p < 0x80000000u) p <<= 1;
    return p;
}

static spritez_size spritez__strlen(const char * s)
{
    spritez_size n = 0;
    while (s[n] != '\0') n++;
    return n;
}

static spritez_bool spritez__same(const char * a, const char * b, const spritez_size n)
{
    for (spritez_size i = 0; i < n; i++)
    {
        if (a[i] != b[i]) return 0;
    }
    return b[n] == '\0';
}

static spritez_u32 spritez__hash(const char * s, const spritez_size n)
{
    spritez_u32 h = 2166136261u;
    for (spritez_size i = 0; i < n; i++) h = (h ^ (spritez_u8)s[i]) * 16777619u;
    return h;
}

SPRITEZ_EXPORT spritez_result spritez_set_init(spritez_set ** const out, const spritez_set_options * const options,
    const spritez_size buffer_len, void * const buffer, spritez_size * const required_size)
{
    if (out == SPRITEZ_NULL || options == SPRITEZ_NULL) return spritez_error;
    const spritez_set_options o = *options;
    if (o.max_images > 0x10000000u || o.max_sprites > 0x10000000u || o.max_frames > 0x10000000u || o.max_animations > 0x10000000u) return spritez_error;
    const spritez_u32 is = spritez__pow2(o.max_images), ss = spritez__pow2(o.max_sprites), as = spritez__pow2(o.max_animations);
    spritez_size at = spritez__align(sizeof(spritez_set));
    const spritez_size images = at; at = spritez__align(at + (spritez_size)o.max_images * sizeof(spritez_image));
    const spritez_size sprites = at; at = spritez__align(at + (spritez_size)o.max_sprites * sizeof(spritez_sprite));
    const spritez_size frames = at; at = spritez__align(at + (spritez_size)o.max_frames * sizeof(spritez_frame));
    const spritez_size animations = at; at = spritez__align(at + (spritez_size)o.max_animations * sizeof(spritez_animation));
    const spritez_size image_index = at; at = spritez__align(at + (spritez_size)is * 4u);
    const spritez_size sprite_index = at; at = spritez__align(at + (spritez_size)ss * 4u);
    const spritez_size animation_index = at; at = spritez__align(at + (spritez_size)as * 4u);
    const spritez_size names = at; at = spritez__align(at + o.names_capacity);
    const spritez_size need = at + 16u;
    if (required_size != SPRITEZ_NULL) *required_size = need;
    if (buffer == SPRITEZ_NULL || buffer_len < need) return spritez_alloc;
    spritez_u8 * const base = (spritez_u8 *)buffer + ((16u - ((spritez_size)buffer & 15u)) & 15u);
    spritez_set * const set = (spritez_set *)(void *)base;
    *set = (spritez_set){
        .options = o,
        .images = (spritez_image *)(void *)(base + images),
        .sprites = (spritez_sprite *)(void *)(base + sprites),
        .frames = (spritez_frame *)(void *)(base + frames),
        .animations = (spritez_animation *)(void *)(base + animations),
        .names = (char *)(base + names),
        .image_index = (spritez_u32 *)(void *)(base + image_index),
        .sprite_index = (spritez_u32 *)(void *)(base + sprite_index),
        .animation_index = (spritez_u32 *)(void *)(base + animation_index),
        .image_slots = is, .sprite_slots = ss, .animation_slots = as,
    };
    spritez_set_reset(set);
    *out = set;
    return spritez_ok;
}

SPRITEZ_EXPORT void spritez_set_reset(spritez_set * const set)
{
    set->images_n = set->sprites_n = set->frames_n = set->animations_n = 0;
    set->names_n = 0;
    for (spritez_u32 i = 0; i < set->image_slots; i++) set->image_index[i] = 0;
    for (spritez_u32 i = 0; i < set->sprite_slots; i++) set->sprite_index[i] = 0;
    for (spritez_u32 i = 0; i < set->animation_slots; i++) set->animation_index[i] = 0;
}

// a name kept (its offset), n bytes of s
static spritez_result spritez__name(spritez_set * const set, const char * const s, const spritez_size n, spritez_u32 * const out)
{
    if (set->names_n + n + 1u > set->options.names_capacity) return spritez_alloc;
    for (spritez_size i = 0; i < n; i++) set->names[set->names_n + i] = s[i];
    set->names[set->names_n + n] = '\0';
    *out = (spritez_u32)set->names_n;
    set->names_n += n + 1u;
    return spritez_ok;
}

// (an index's slot for a name: its item's, or the empty one it goes in)
static spritez_u32 * spritez__slot(const spritez_set * const set, spritez_u32 * const index, const spritez_u32 slots,
    const void * const items, const spritez_size stride, const char * const s, const spritez_size n)
{
    const spritez_u32 mask = slots - 1u;
    for (spritez_u32 i = spritez__hash(s, n) & mask, k = 0; k < slots; i = (i + 1u) & mask, k++)
    {
        if (index[i] == 0u) return &index[i];
        const spritez_u32 name = *(const spritez_u32 *)(const void *)((const spritez_u8 *)items + (spritez_size)(index[i] - 1u) * stride);
        if (spritez__same(s, set->names + name, n)) return &index[i];
    }
    return SPRITEZ_NULL;
}

SPRITEZ_EXPORT spritez_result spritez_add_image(spritez_set * const set, const char * const name, const spritez_u16 width, const spritez_u16 height, spritez_u32 * const id)
{
    if (set == SPRITEZ_NULL || name == SPRITEZ_NULL) return spritez_error;
    const spritez_size n = spritez__strlen(name);
    spritez_u32 * const slot = spritez__slot(set, set->image_index, set->image_slots, set->images, sizeof(spritez_image), name, n);
    if (slot != SPRITEZ_NULL && *slot != 0u) return spritez_error;
    if (slot == SPRITEZ_NULL || set->images_n >= set->options.max_images) return spritez_alloc;
    spritez_image image = { .width = width, .height = height };
    const spritez_result r = spritez__name(set, name, n, &image.name);
    if (r != spritez_ok) return r;
    set->images[set->images_n] = image;
    *slot = ++set->images_n;
    if (id != SPRITEZ_NULL) *id = set->images_n - 1u;
    return spritez_ok;
}

SPRITEZ_EXPORT spritez_result spritez_add_sprite(spritez_set * const set, const spritez_sprite_desc * const d, spritez_u32 * const id)
{
    if (set == SPRITEZ_NULL || d == SPRITEZ_NULL || d->name == SPRITEZ_NULL || d->image >= set->images_n || d->fill > spritez_fill_round) return spritez_error;
    const spritez_image * const image = &set->images[d->image];
    if ((spritez_u32)d->rect.x + d->rect.w > image->width || (spritez_u32)d->rect.y + d->rect.h > image->height) return spritez_error;
    const spritez_u16 w = d->width != 0u ? d->width : d->rect.w, h = d->height != 0u ? d->height : d->rect.h;
    if ((spritez_u32)d->slice_l + d->slice_r > w || (spritez_u32)d->slice_t + d->slice_b > h) return spritez_error;
    const spritez_size n = spritez__strlen(d->name);
    spritez_u32 * const slot = spritez__slot(set, set->sprite_index, set->sprite_slots, set->sprites, sizeof(spritez_sprite), d->name, n);
    if (slot != SPRITEZ_NULL && *slot != 0u) return spritez_error;
    if (slot == SPRITEZ_NULL || set->sprites_n >= set->options.max_sprites) return spritez_alloc;
    spritez_sprite s = {
        .image = d->image, .rect = d->rect, .offset_x = d->offset_x, .offset_y = d->offset_y, .width = w, .height = h,
        .pivot_x = d->pivot_x, .pivot_y = d->pivot_y,
        .slice_l = d->slice_l, .slice_t = d->slice_t, .slice_r = d->slice_r, .slice_b = d->slice_b, .fill = d->fill,
    };
    const spritez_result r = spritez__name(set, d->name, n, &s.name);
    if (r != spritez_ok) return r;
    set->sprites[set->sprites_n] = s;
    *slot = ++set->sprites_n;
    if (id != SPRITEZ_NULL) *id = set->sprites_n - 1u;
    return spritez_ok;
}

SPRITEZ_EXPORT spritez_result spritez_add_animation(spritez_set * const set, const char * const name, const spritez_frame * const frames,
    const spritez_u32 count, const spritez_direction direction, const spritez_u16 repeat, spritez_u32 * const id)
{
    if (set == SPRITEZ_NULL || name == SPRITEZ_NULL || frames == SPRITEZ_NULL || count == 0u || (spritez_u32)direction > 3u) return spritez_error;
    for (spritez_u32 i = 0; i < count; i++)
    {
        if (frames[i].sprite >= set->sprites_n || frames[i].duration == 0u) return spritez_error;
    }
    const spritez_size n = spritez__strlen(name);
    spritez_u32 * const slot = spritez__slot(set, set->animation_index, set->animation_slots, set->animations, sizeof(spritez_animation), name, n);
    if (slot != SPRITEZ_NULL && *slot != 0u) return spritez_error;
    if (slot == SPRITEZ_NULL || set->animations_n >= set->options.max_animations || set->frames_n + count > set->options.max_frames) return spritez_alloc;
    spritez_animation a = { .first = set->frames_n, .count = count, .direction = (spritez_u8)direction, .repeat = repeat };
    const spritez_result r = spritez__name(set, name, n, &a.name);
    if (r != spritez_ok) return r;
    for (spritez_u32 i = 0; i < count; i++) set->frames[set->frames_n + i] = frames[i];
    set->frames_n += count;
    set->animations[set->animations_n] = a;
    *slot = ++set->animations_n;
    if (id != SPRITEZ_NULL) *id = set->animations_n - 1u;
    return spritez_ok;
}

#define SPRITEZ__FIND(kind, index, slots, items, type) \
    if (set == SPRITEZ_NULL || name == SPRITEZ_NULL) return SPRITEZ_NONE; \
    const spritez_u32 * const slot = spritez__slot(set, (spritez_u32 *)set->index, set->slots, set->items, sizeof(type), name, spritez__strlen(name)); \
    return slot != SPRITEZ_NULL && *slot != 0u ? *slot - 1u : SPRITEZ_NONE;

SPRITEZ_EXPORT spritez_u32 spritez_find_image(const spritez_set * const set, const char * const name) { SPRITEZ__FIND(image, image_index, image_slots, images, spritez_image) }
SPRITEZ_EXPORT spritez_u32 spritez_find_sprite(const spritez_set * const set, const char * const name) { SPRITEZ__FIND(sprite, sprite_index, sprite_slots, sprites, spritez_sprite) }
SPRITEZ_EXPORT spritez_u32 spritez_find_animation(const spritez_set * const set, const char * const name) { SPRITEZ__FIND(animation, animation_index, animation_slots, animations, spritez_animation) }

SPRITEZ_EXPORT const char * spritez_name(const spritez_set * const set, const spritez_u32 name)
{
    return set != SPRITEZ_NULL && name < set->names_n ? set->names + name : SPRITEZ_NULL;
}

SPRITEZ_EXPORT const spritez_sprite * spritez_get_sprite(const spritez_set * const set, const spritez_u32 sprite)
{
    return set != SPRITEZ_NULL && sprite < set->sprites_n ? &set->sprites[sprite] : SPRITEZ_NULL;
}

SPRITEZ_EXPORT const spritez_animation * spritez_get_animation(const spritez_set * const set, const spritez_u32 animation)
{
    return set != SPRITEZ_NULL && animation < set->animations_n ? &set->animations[animation] : SPRITEZ_NULL;
}

SPRITEZ_EXPORT const spritez_frame * spritez_get_frame(const spritez_set * const set, const spritez_u32 animation, const spritez_u32 frame)
{
    const spritez_animation * const a = spritez_get_animation(set, animation);
    return a != SPRITEZ_NULL && frame < a->count ? &set->frames[a->first + frame] : SPRITEZ_NULL;
}

// (a time through's steps: forward or back over its frames, ping-pong's
// both ways without its ends twice)
static spritez_u32 spritez__steps(const spritez_animation * const a)
{
    return a->direction >= spritez_ping_pong && a->count > 2u ? 2u * a->count - 2u : a->count;
}

static spritez_u32 spritez__step_frame(const spritez_animation * const a, const spritez_u32 step)
{
    const spritez_u32 n = a->count;
    spritez_u32 i = step;
    if (a->direction >= spritez_ping_pong && i >= n) i = 2u * n - 2u - i;
    if (a->direction == spritez_reverse || a->direction == spritez_ping_pong_reverse) i = n - 1u - i;
    return i;
}

SPRITEZ_EXPORT spritez_u32 spritez_animation_duration(const spritez_set * const set, const spritez_u32 animation)
{
    const spritez_animation * const a = spritez_get_animation(set, animation);
    if (a == SPRITEZ_NULL) return 0u;
    spritez_u32 ms = 0;
    for (spritez_u32 s = 0; s < spritez__steps(a); s++) ms += set->frames[a->first + spritez__step_frame(a, s)].duration;
    return ms;
}

SPRITEZ_EXPORT spritez_u32 spritez_frame_at(const spritez_set * const set, const spritez_u32 animation, const spritez_u32 ms)
{
    const spritez_animation * const a = spritez_get_animation(set, animation);
    if (a == SPRITEZ_NULL) return SPRITEZ_NONE;
    spritez_u32 at = 0;
    const spritez_u32 steps = spritez__steps(a);
    for (spritez_u32 s = 0; s < steps; s++)
    {
        const spritez_u32 f = spritez__step_frame(a, s);
        at += set->frames[a->first + f].duration;
        if (ms < at) return f;
    }
    return spritez__step_frame(a, steps - 1u);
}

SPRITEZ_EXPORT spritez_result spritez_place(const spritez_set * const set, const spritez_u32 sprite, const float x, const float y, spritez_piece * const out)
{
    const spritez_sprite * const s = spritez_get_sprite(set, sprite);
    if (s == SPRITEZ_NULL || out == SPRITEZ_NULL) return spritez_error;
    *out = (spritez_piece){
        .image = s->image, .sx = s->rect.x, .sy = s->rect.y, .sw = s->rect.w, .sh = s->rect.h,
        .dx = x - (float)s->pivot_x + (float)s->offset_x, .dy = y - (float)s->pivot_y + (float)s->offset_y,
        .dw = s->rect.w, .dh = s->rect.h,
    };
    return spritez_ok;
}

// (pieces: counted, kept while there's room)
typedef struct spritez__pieces
{
    spritez_piece * out;
    spritez_size cap, n;
    spritez_u32 image;
} spritez__pieces;

static void spritez__piece(spritez__pieces * const p, const float sx, const float sy, const float sw, const float sh,
    const float dx, const float dy, const float dw, const float dh)
{
    if (!(sw > 0.0f) || !(sh > 0.0f) || !(dw > 0.0f) || !(dh > 0.0f)) return;
    if (p->n < p->cap) p->out[p->n] = (spritez_piece){ p->image, sx, sy, sw, sh, dx, dy, dw, dh };
    p->n++;
}

// (one axis of a fill: a source span s0..s0+sl into d0..d0+dl, as pieces
// of it: their source starts and lengths, and their places)
typedef struct spritez__span
{
    float s, sl, d, dl;
} spritez__span;

static spritez_size spritez__fill_axis(const spritez_u8 fill, const float s0, const float sl, const float d0, const float dl,
    spritez__span * const out, const spritez_size cap)
{
    if (!(sl > 0.0f) || !(dl > 0.0f)) return 0;
    if (fill == spritez_fill_stretch)
    {
        if (cap > 0u) out[0] = (spritez__span){ s0, sl, d0, dl };
        return 1;
    }
    if (fill == spritez_fill_round)
    {
        spritez_size n = (spritez_size)(dl / sl + 0.5f);
        if (n < 1u) n = 1u;
        const float step = dl / (float)n;
        for (spritez_size i = 0; i < n && i < cap; i++) out[i] = (spritez__span){ s0, sl, d0 + step * (float)i, step };
        return n;
    }
    // (tiles: whole ones from the start, the last cut)
    spritez_size n = 0;
    for (float d = 0.0f; d < dl; d += sl, n++)
    {
        const float len = dl - d < sl ? dl - d : sl;
        if (n < cap) out[n] = (spritez__span){ s0, len, d0 + d, len };
    }
    return n;
}

SPRITEZ_EXPORT spritez_size spritez_nine_slice(const spritez_set * const set, const spritez_u32 sprite, const float x, const float y,
    const float w, const float h, spritez_piece * const out, const spritez_size cap)
{
    const spritez_sprite * const s = spritez_get_sprite(set, sprite);
    if (s == SPRITEZ_NULL) return 0;
    return spritez_nine_slice_with(set, sprite, x, y, w, h, (spritez_fill)s->fill, 1, out, cap);
}

SPRITEZ_EXPORT spritez_size spritez_nine_slice_with(const spritez_set * const set, const spritez_u32 sprite, const float x, const float y,
    const float w, const float h, const spritez_fill fill, const spritez_bool center, spritez_piece * const out, const spritez_size cap)
{
    const spritez_sprite * const s = spritez_get_sprite(set, sprite);
    if (s == SPRITEZ_NULL || !(w > 0.0f) || !(h > 0.0f) || (spritez_u32)fill > spritez_fill_round) return 0;
    spritez__pieces p = { out, out != SPRITEZ_NULL ? cap : 0u, 0, s->image };
    const float sx = s->rect.x, sy = s->rect.y, sw = s->rect.w, sh = s->rect.h;
    // its insets, shrunk (in proportion) where the rect's smaller than them
    float l = s->slice_l, r = s->slice_r, t = s->slice_t, b = s->slice_b;
    const float kx = l + r > w ? w / (l + r) : 1.0f, ky = t + b > h ? h / (t + b) : 1.0f;
    const float dl = l * kx, dr = r * kx, dt = t * ky, db = b * ky;
    const float cs = sw - l - r, cts = sh - t - b, cw = w - dl - dr, ch = h - dt - db;
    // corners
    spritez__piece(&p, sx, sy, l, t, x, y, dl, dt);
    spritez__piece(&p, sx + sw - r, sy, r, t, x + w - dr, y, dr, dt);
    spritez__piece(&p, sx, sy + sh - b, l, b, x, y + h - db, dl, db);
    spritez__piece(&p, sx + sw - r, sy + sh - b, r, b, x + w - dr, y + h - db, dr, db);
    // edges and centre, each axis spanned by its fill
    spritez__span xs[256], ys[256];
    const spritez_u8 f = (spritez_u8)fill;
    const spritez_size nx = spritez__fill_axis(f, sx + l, cs, x + dl, cw, xs, 256);
    const spritez_size ny = spritez__fill_axis(f, sy + t, cts, y + dt, ch, ys, 256);
    if (nx > 256u || ny > 256u)
    {
        // (more tiles than a span holds: counted, not kept)
        return p.n + 2u * nx + 2u * ny + (center ? nx * ny : 0u);
    }
    for (spritez_size i = 0; i < nx; i++)
    {
        spritez__piece(&p, xs[i].s, sy, xs[i].sl, t, xs[i].d, y, xs[i].dl, dt);
        spritez__piece(&p, xs[i].s, sy + sh - b, xs[i].sl, b, xs[i].d, y + h - db, xs[i].dl, db);
    }
    for (spritez_size j = 0; j < ny; j++)
    {
        spritez__piece(&p, sx, ys[j].s, l, ys[j].sl, x, ys[j].d, dl, ys[j].dl);
        spritez__piece(&p, sx + sw - r, ys[j].s, r, ys[j].sl, x + w - dr, ys[j].d, dr, ys[j].dl);
    }
    for (spritez_size j = 0; j < ny && center; j++)
    {
        for (spritez_size i = 0; i < nx; i++) spritez__piece(&p, xs[i].s, ys[j].s, xs[i].sl, ys[j].sl, xs[i].d, ys[j].d, xs[i].dl, ys[j].dl);
    }
    return p.n;
}

/* ---- Aseprite's JSON ---- */

// (a JSON cursor: values skipped or read where they're wanted)
typedef struct spritez__json
{
    const char * p, * end;
    spritez_bool bad;
} spritez__json;

static void spritez__ws(spritez__json * const j)
{
    while (j->p < j->end && (*j->p == ' ' || *j->p == '\t' || *j->p == '\n' || *j->p == '\r')) j->p++;
}

static spritez_bool spritez__eat(spritez__json * const j, const char c)
{
    spritez__ws(j);
    if (j->p < j->end && *j->p == c) { j->p++; return 1; }
    return 0;
}

// a string's text (escapes left as they are: names are plain), n bytes
static spritez_bool spritez__string(spritez__json * const j, const char ** const s, spritez_size * const n)
{
    spritez__ws(j);
    if (j->p >= j->end || *j->p != '"') { j->bad = 1; return 0; }
    const char * const start = ++j->p;
    while (j->p < j->end && *j->p != '"')
    {
        if (*j->p == '\\' && j->p + 1 < j->end) j->p++;
        j->p++;
    }
    if (j->p >= j->end) { j->bad = 1; return 0; }
    *s = start, *n = (spritez_size)(j->p - start);
    j->p++;
    return 1;
}

static void spritez__skip(spritez__json * const j)
{
    spritez__ws(j);
    if (j->p >= j->end) { j->bad = 1; return; }
    if (*j->p == '"')
    {
        const char * s;
        spritez_size n;
        spritez__string(j, &s, &n);
        return;
    }
    if (*j->p == '{' || *j->p == '[')
    {
        int depth = 0;
        while (j->p < j->end)
        {
            const char c = *j->p;
            if (c == '"')
            {
                const char * s;
                spritez_size n;
                if (!spritez__string(j, &s, &n)) return;
                continue;
            }
            if (c == '{' || c == '[') depth++;
            if (c == '}' || c == ']') depth--;
            j->p++;
            if (depth == 0) return;
        }
        j->bad = 1;
        return;
    }
    while (j->p < j->end && *j->p != ',' && *j->p != '}' && *j->p != ']') j->p++;
}

static double spritez__number(spritez__json * const j)
{
    spritez__ws(j);
    if (j->p < j->end && *j->p == '"')
    {
        // (Aseprite's tag repeat is a number in a string)
        const char * s;
        spritez_size n;
        spritez__string(j, &s, &n);
        spritez__json inner = { s, s + n, 0 };
        return spritez__number(&inner);
    }
    double sign = 1.0, v = 0.0, scale = 0.0;
    if (j->p < j->end && *j->p == '-') sign = -1.0, j->p++;
    const char * const start = j->p;
    for (; j->p < j->end && ((*j->p >= '0' && *j->p <= '9') || *j->p == '.'); j->p++)
    {
        if (*j->p == '.') { scale = 1.0; continue; }
        v = v * 10.0 + (double)(*j->p - '0');
        if (scale > 0.0) scale *= 10.0;
    }
    if (j->p == start) j->bad = 1;
    while (j->p < j->end && (*j->p == 'e' || *j->p == 'E' || *j->p == '+' || *j->p == '-' || (*j->p >= '0' && *j->p <= '9'))) j->p++;
    return sign * (scale > 0.0 ? v / scale : v);
}

// an object's members in turn: true with its key (j at its value), false
// at its end
static spritez_bool spritez__member(spritez__json * const j, spritez_bool * const first, const char ** const key, spritez_size * const n)
{
    if (j->bad) return 0;
    if (*first)
    {
        *first = 0;
        if (!spritez__eat(j, '{')) { j->bad = 1; return 0; }
        if (spritez__eat(j, '}')) return 0;
    }
    else
    {
        if (spritez__eat(j, '}')) return 0;
        if (!spritez__eat(j, ',')) { j->bad = 1; return 0; }
    }
    if (!spritez__string(j, key, n) || !spritez__eat(j, ':')) { j->bad = 1; return 0; }
    return 1;
}

// an array's items in turn: true at its next (j at it), false at its end
static spritez_bool spritez__item(spritez__json * const j, spritez_bool * const first)
{
    if (j->bad) return 0;
    if (*first)
    {
        *first = 0;
        if (!spritez__eat(j, '[')) { j->bad = 1; return 0; }
        return !spritez__eat(j, ']');
    }
    if (spritez__eat(j, ']')) return 0;
    if (!spritez__eat(j, ',')) { j->bad = 1; return 0; }
    return 1;
}

static spritez_bool spritez__key(const char * const key, const spritez_size n, const char * const word)
{
    return spritez__same(key, word, n);
}

// {"x": .., "y": .., "w": .., "h": ..} (as many as it has)
static void spritez__xywh(spritez__json * const j, double * const v)
{
    const char * key;
    spritez_size n;
    spritez_bool first = 1;
    while (spritez__member(j, &first, &key, &n))
    {
        if (spritez__key(key, n, "x")) v[0] = spritez__number(j);
        else if (spritez__key(key, n, "y")) v[1] = spritez__number(j);
        else if (spritez__key(key, n, "w")) v[2] = spritez__number(j);
        else if (spritez__key(key, n, "h")) v[3] = spritez__number(j);
        else spritez__skip(j);
    }
}

// an Aseprite frame: its atlas rect, trim, full size, duration
typedef struct spritez__ase_frame
{
    const char * name;
    spritez_size name_n;
    double frame[4], source[4], size[4];
    double duration;
    spritez_bool rotated;
} spritez__ase_frame;

static void spritez__ase_frame_read(spritez__json * const j, spritez__ase_frame * const f)
{
    const char * key;
    spritez_size n;
    spritez_bool first = 1;
    f->duration = 100.0;
    while (spritez__member(j, &first, &key, &n))
    {
        if (spritez__key(key, n, "filename")) spritez__string(j, &f->name, &f->name_n);
        else if (spritez__key(key, n, "frame")) spritez__xywh(j, f->frame);
        else if (spritez__key(key, n, "spriteSourceSize")) spritez__xywh(j, f->source);
        else if (spritez__key(key, n, "sourceSize")) { double v[4] = { 0, 0, 0, 0 }; spritez__xywh(j, v); f->size[2] = v[2], f->size[3] = v[3]; }
        else if (spritez__key(key, n, "duration")) f->duration = spritez__number(j);
        else if (spritez__key(key, n, "rotated"))
        {
            spritez__ws(j);
            f->rotated = j->p < j->end && *j->p == 't';
            spritez__skip(j);
        }
        else spritez__skip(j);
    }
}

static spritez_bool spritez__u16(const double v) { return v >= 0.0 && v <= 65535.0; }

// (the export's frames, the nth's: walked again for each pass)
static spritez_bool spritez__ase_nth_frame(const char * json, const spritez_size len, const spritez_u32 want, spritez__ase_frame * const f)
{
    spritez__json j = { json, json + len, 0 };
    const char * key;
    spritez_size n;
    spritez_bool first = 1;
    while (spritez__member(&j, &first, &key, &n))
    {
        if (!spritez__key(key, n, "frames")) { spritez__skip(&j); continue; }
        spritez__ws(&j);
        spritez_u32 at = 0;
        if (j.p < j.end && *j.p == '[')
        {
            spritez_bool f1 = 1;
            while (spritez__item(&j, &f1))
            {
                if (at++ == want) { *f = (spritez__ase_frame){0}; spritez__ase_frame_read(&j, f); return !j.bad; }
                spritez__skip(&j);
            }
        }
        else
        {
            // (the hash: its keys the frames' names)
            spritez_bool f1 = 1;
            const char * name;
            spritez_size name_n;
            while (spritez__member(&j, &f1, &name, &name_n))
            {
                if (at++ == want)
                {
                    *f = (spritez__ase_frame){0};
                    spritez__ase_frame_read(&j, f);
                    f->name = name, f->name_n = name_n;
                    return !j.bad;
                }
                spritez__skip(&j);
            }
        }
        return 0;
    }
    return 0;
}

SPRITEZ_EXPORT spritez_result spritez_load_aseprite(spritez_set * const set, const char * const json, const spritez_size len, spritez_u32 * const image_out)
{
    if (set == SPRITEZ_NULL || json == SPRITEZ_NULL) return spritez_error;
    // meta: its image's name and size; then frames counted
    const char * image_name = SPRITEZ_NULL;
    spritez_size image_name_n = 0;
    double size[4] = { 0, 0, 0, 0 };
    spritez_u32 frames = 0;
    {
        spritez__json j = { json, json + len, 0 };
        const char * key;
        spritez_size n;
        spritez_bool first = 1;
        while (spritez__member(&j, &first, &key, &n))
        {
            if (spritez__key(key, n, "meta"))
            {
                spritez_bool f1 = 1;
                const char * k2;
                spritez_size n2;
                while (spritez__member(&j, &f1, &k2, &n2))
                {
                    if (spritez__key(k2, n2, "image")) spritez__string(&j, &image_name, &image_name_n);
                    else if (spritez__key(k2, n2, "size")) spritez__xywh(&j, size);
                    else spritez__skip(&j);
                }
            }
            else if (spritez__key(key, n, "frames"))
            {
                spritez__ws(&j);
                spritez_bool f1 = 1;
                if (j.p < j.end && *j.p == '[') while (spritez__item(&j, &f1)) spritez__skip(&j), frames++;
                else
                {
                    const char * k2;
                    spritez_size n2;
                    while (spritez__member(&j, &f1, &k2, &n2)) spritez__skip(&j), frames++;
                }
            }
            else spritez__skip(&j);
        }
        if (j.bad || image_name == SPRITEZ_NULL || !spritez__u16(size[2]) || !spritez__u16(size[3]) || frames == 0u) return spritez_error;
    }
    // its image: by its name, added once
    char name[512];
    if (image_name_n >= sizeof(name)) return spritez_error;
    for (spritez_size i = 0; i < image_name_n; i++) name[i] = image_name[i];
    name[image_name_n] = '\0';
    spritez_u32 image = spritez_find_image(set, name);
    if (image == SPRITEZ_NONE)
    {
        const spritez_result r = spritez_add_image(set, name, (spritez_u16)size[2], (spritez_u16)size[3], &image);
        if (r != spritez_ok) return r;
    }
    if (image_out != SPRITEZ_NULL) *image_out = image;
    // its frames as sprites (the first's id: the frames' are in turn)
    const spritez_u32 first_sprite = set->sprites_n;
    for (spritez_u32 i = 0; i < frames; i++)
    {
        spritez__ase_frame f;
        if (!spritez__ase_nth_frame(json, len, i, &f)) return spritez_error;
        if (f.rotated) return spritez_unsupported;
        if (f.name == SPRITEZ_NULL || f.name_n >= sizeof(name)) return spritez_error;
        for (int k = 0; k < 4; k++)
        {
            if (!spritez__u16(f.frame[k]) || !spritez__u16(f.source[k])) return spritez_error;
        }
        if (f.source[0] > 32767.0 || f.source[1] > 32767.0) return spritez_error;
        if (f.size[2] == 0.0) f.size[2] = f.frame[2], f.size[3] = f.frame[3];
        if (!spritez__u16(f.size[2]) || !spritez__u16(f.size[3]) || !(f.duration >= 1.0 && f.duration <= 65535.0)) return spritez_error;
        for (spritez_size k = 0; k < f.name_n; k++) name[k] = f.name[k];
        name[f.name_n] = '\0';
        const spritez_result r = spritez_add_sprite(set, &(spritez_sprite_desc){
            .name = name, .image = image,
            .rect = { (spritez_u16)f.frame[0], (spritez_u16)f.frame[1], (spritez_u16)f.frame[2], (spritez_u16)f.frame[3] },
            .offset_x = (spritez_i16)f.source[0], .offset_y = (spritez_i16)f.source[1],
            .width = (spritez_u16)f.size[2], .height = (spritez_u16)f.size[3],
        }, SPRITEZ_NULL);
        if (r != spritez_ok) return r;
    }
    // tags as animations (none: one of all its frames, its image's name),
    // slices as insets and pivots
    spritez__json j = { json, json + len, 0 };
    const char * key;
    spritez_size n;
    spritez_bool first = 1, tagged = 0;
    while (spritez__member(&j, &first, &key, &n))
    {
        if (!spritez__key(key, n, "meta")) { spritez__skip(&j); continue; }
        spritez_bool f1 = 1;
        const char * k2;
        spritez_size n2;
        while (spritez__member(&j, &f1, &k2, &n2))
        {
            if (spritez__key(k2, n2, "frameTags"))
            {
                spritez_bool f2 = 1;
                while (spritez__item(&j, &f2))
                {
                    const char * tag = SPRITEZ_NULL, * dir = SPRITEZ_NULL;
                    spritez_size tag_n = 0, dir_n = 0;
                    double from = 0, to = 0, repeat = 0;
                    spritez_bool f3 = 1;
                    const char * k3;
                    spritez_size n3;
                    while (spritez__member(&j, &f3, &k3, &n3))
                    {
                        if (spritez__key(k3, n3, "name")) spritez__string(&j, &tag, &tag_n);
                        else if (spritez__key(k3, n3, "from")) from = spritez__number(&j);
                        else if (spritez__key(k3, n3, "to")) to = spritez__number(&j);
                        else if (spritez__key(k3, n3, "direction")) spritez__string(&j, &dir, &dir_n);
                        else if (spritez__key(k3, n3, "repeat")) repeat = spritez__number(&j);
                        else spritez__skip(&j);
                    }
                    if (j.bad || tag == SPRITEZ_NULL || tag_n >= sizeof(name) || !(from >= 0.0) || !(to >= from) || to >= (double)frames || !spritez__u16(repeat)) return spritez_error;
                    spritez_direction d = spritez_forward;
                    if (dir != SPRITEZ_NULL && spritez__same(dir, "reverse", dir_n)) d = spritez_reverse;
                    if (dir != SPRITEZ_NULL && spritez__same(dir, "pingpong", dir_n)) d = spritez_ping_pong;
                    if (dir != SPRITEZ_NULL && spritez__same(dir, "pingpong_reverse", dir_n)) d = spritez_ping_pong_reverse;
                    spritez_frame list[1024];
                    const spritez_u32 count = (spritez_u32)(to - from) + 1u;
                    if (count > 1024u) return spritez_alloc;
                    for (spritez_u32 i = 0; i < count; i++)
                    {
                        spritez__ase_frame f;
                        if (!spritez__ase_nth_frame(json, len, (spritez_u32)from + i, &f)) return spritez_error;
                        list[i] = (spritez_frame){ .sprite = first_sprite + (spritez_u32)from + i, .duration = (spritez_u16)f.duration };
                    }
                    for (spritez_size k = 0; k < tag_n; k++) name[k] = tag[k];
                    name[tag_n] = '\0';
                    const spritez_result r = spritez_add_animation(set, name, list, count, d, (spritez_u16)repeat, SPRITEZ_NULL);
                    if (r != spritez_ok) return r;
                    tagged = 1;
                }
            }
            else if (spritez__key(k2, n2, "slices"))
            {
                spritez_bool f2 = 1;
                while (spritez__item(&j, &f2))
                {
                    const char * slice = SPRITEZ_NULL;
                    spritez_size slice_n = 0;
                    spritez_bool f3 = 1;
                    const char * k3;
                    spritez_size n3;
                    while (spritez__member(&j, &f3, &k3, &n3))
                    {
                        if (spritez__key(k3, n3, "name")) { spritez__string(&j, &slice, &slice_n); continue; }
                        if (!spritez__key(k3, n3, "keys")) { spritez__skip(&j); continue; }
                        // its keys: from their frame on, until the next's
                        spritez_bool f4 = 1;
                        spritez_u32 keys = 0;
                        while (spritez__item(&j, &f4))
                        {
                            double frame = 0, bounds[4] = { 0, 0, 0, 0 }, center[4] = { -1, -1, -1, -1 }, pivot[4] = { -1e9, -1e9, 0, 0 };
                            spritez_bool f5 = 1;
                            const char * k5;
                            spritez_size n5;
                            while (spritez__member(&j, &f5, &k5, &n5))
                            {
                                if (spritez__key(k5, n5, "frame")) frame = spritez__number(&j);
                                else if (spritez__key(k5, n5, "bounds")) spritez__xywh(&j, bounds);
                                else if (spritez__key(k5, n5, "center")) spritez__xywh(&j, center);
                                else if (spritez__key(k5, n5, "pivot")) spritez__xywh(&j, pivot);
                                else spritez__skip(&j);
                            }
                            if (j.bad || slice == SPRITEZ_NULL || !(frame >= 0.0) || frame >= (double)frames) return spritez_error;
                            for (int k = 0; k < 4; k++)
                            {
                                if (!spritez__u16(bounds[k])) return spritez_error;
                            }
                            const spritez_bool has_center = center[2] >= 0.0 && center[3] >= 0.0;
                            const spritez_bool has_pivot = pivot[0] > -1e8;
                            // (a centre inside its bounds; a pivot a 16-bit one)
                            if (has_center && !(center[0] >= 0.0 && center[1] >= 0.0 && center[0] + center[2] <= bounds[2] && center[1] + center[3] <= bounds[3])) return spritez_error;
                            if (has_pivot && !(pivot[0] >= -32768.0 && pivot[0] <= 32767.0 && pivot[1] >= -32768.0 && pivot[1] <= 32767.0)) return spritez_error;
                            spritez_sprite * const fs = &set->sprites[first_sprite + (spritez_u32)frame];
                            const spritez_bool whole = bounds[0] == 0.0 && bounds[1] == 0.0 && bounds[2] == (double)fs->width && bounds[3] == (double)fs->height;
                            if (whole)
                            {
                                // (the frame's own: its insets and pivot, from this
                                // frame on, on those of its size: a packed sheet's
                                // frames differ, an animation's are one canvas)
                                for (spritez_u32 i = (spritez_u32)frame; i < frames; i++)
                                {
                                    spritez_sprite * const s = &set->sprites[first_sprite + i];
                                    if ((double)s->width != bounds[2] || (double)s->height != bounds[3]) continue;
                                    if (has_center)
                                    {
                                        s->slice_l = (spritez_u16)center[0], s->slice_t = (spritez_u16)center[1];
                                        s->slice_r = (spritez_u16)(bounds[2] - center[0] - center[2]), s->slice_b = (spritez_u16)(bounds[3] - center[1] - center[3]);
                                    }
                                    if (has_pivot) s->pivot_x = (spritez_i16)pivot[0], s->pivot_y = (spritez_i16)pivot[1];
                                }
                            }
                            else if (keys == 0u && (has_center || has_pivot))
                            {
                                // (a part of the frame: a sprite of its own, its
                                // rect in the frame's art; untrimmed frames only)
                                if (fs->offset_x != 0 || fs->offset_y != 0 || fs->rect.w != fs->width || fs->rect.h != fs->height) return spritez_unsupported;
                                if (bounds[0] + bounds[2] > (double)fs->rect.w || bounds[1] + bounds[3] > (double)fs->rect.h || slice_n >= sizeof(name)) return spritez_error;
                                for (spritez_size k = 0; k < slice_n; k++) name[k] = slice[k];
                                name[slice_n] = '\0';
                                const spritez_result r = spritez_add_sprite(set, &(spritez_sprite_desc){
                                    .name = name, .image = fs->image,
                                    .rect = { (spritez_u16)(fs->rect.x + bounds[0]), (spritez_u16)(fs->rect.y + bounds[1]), (spritez_u16)bounds[2], (spritez_u16)bounds[3] },
                                    .pivot_x = has_pivot ? (spritez_i16)pivot[0] : 0, .pivot_y = has_pivot ? (spritez_i16)pivot[1] : 0,
                                    .slice_l = has_center ? (spritez_u16)center[0] : 0, .slice_t = has_center ? (spritez_u16)center[1] : 0,
                                    .slice_r = has_center ? (spritez_u16)(bounds[2] - center[0] - center[2]) : 0,
                                    .slice_b = has_center ? (spritez_u16)(bounds[3] - center[1] - center[3]) : 0,
                                }, SPRITEZ_NULL);
                                if (r != spritez_ok) return r;
                            }
                            keys++;
                        }
                    }
                }
            }
            else spritez__skip(&j);
        }
    }
    if (j.bad) return spritez_error;
    if (!tagged)
    {
        spritez_frame list[1024];
        if (frames > 1024u) return spritez_alloc;
        for (spritez_u32 i = 0; i < frames; i++)
        {
            spritez__ase_frame f;
            if (!spritez__ase_nth_frame(json, len, i, &f)) return spritez_error;
            list[i] = (spritez_frame){ .sprite = first_sprite + i, .duration = (spritez_u16)f.duration };
        }
        for (spritez_size k = 0; k <= image_name_n; k++) name[k] = k < image_name_n ? image_name[k] : '\0';
        if (spritez_find_animation(set, name) == SPRITEZ_NONE)
        {
            const spritez_result r = spritez_add_animation(set, name, list, frames, spritez_forward, 0, SPRITEZ_NULL);
            if (r != spritez_ok) return r;
        }
    }
    return spritez_ok;
}

#ifdef MEMS_H
SPRITEZ_EXPORT spritez_result spritez_set_init_alloc(spritez_set ** const set, const spritez_set_options * const options, const mems_allocator * const allocator)
{
    spritez_size need = 0;
    if (spritez_set_init(set, options, 0, SPRITEZ_NULL, &need) != spritez_alloc) return spritez_error;
    void * const buffer = mems_allocator_alloc(allocator, 16u, need);
    if (buffer == SPRITEZ_NULL) return spritez_alloc;
    const spritez_result r = spritez_set_init(set, options, need, buffer, &need);
    if (r != spritez_ok) { mems_allocator_free(allocator, buffer); return r; }
    // (the buffer's start: aligned already, so the set's)
    return spritez_ok;
}

SPRITEZ_EXPORT void spritez_set_deinit_alloc(spritez_set * const set, const mems_allocator * const allocator)
{
    if (set != SPRITEZ_NULL) mems_allocator_free(allocator, set);
}
#endif

/* ---- playback (animz.h) ---- */

#ifdef ANIMZ_H
typedef struct spritez__tween_state
{
    const spritez_set * set;
    spritez_u32 animation;
    spritez_u32 duration;
} spritez__tween_state;

// (each tween's t: its time through's ms, its frame and sprite)
static void spritez__sample(const animz_size len, const float * const t, const void * const state, void * const output)
{
    const spritez__tween_state * const s = (const spritez__tween_state *)state;
    spritez_now * const out = (spritez_now *)output;
    for (animz_size i = 0; i < len; i++)
    {
        float u = t[i] < 0.0f ? 0.0f : t[i] > 1.0f ? 1.0f : t[i];
        spritez_u32 ms = (spritez_u32)(u * (float)s[i].duration);
        if (ms >= s[i].duration && s[i].duration > 0u) ms = s[i].duration - 1u;
        const spritez_u32 frame = spritez_frame_at(s[i].set, s[i].animation, ms);
        const spritez_frame * const f = spritez_get_frame(s[i].set, s[i].animation, frame);
        out[i] = (spritez_now){ .sprite = f != SPRITEZ_NULL ? f->sprite : SPRITEZ_NONE, .frame = frame };
    }
}

static void spritez__encode(const void * const values, void * const state)
{
    const spritez_tween_values * const v = (const spritez_tween_values *)values;
    *(spritez__tween_state *)state = (spritez__tween_state){ v->set, v->animation, spritez_animation_duration(v->set, v->animation) };
}

SPRITEZ_EXPORT spritez_result spritez_register(animz_api * const anim, animz_u32 * const pool_id)
{
    if (anim == SPRITEZ_NULL || pool_id == SPRITEZ_NULL) return spritez_error;
    return animz_register_tween(anim, &(animz_tween_pool_options){
        .sample = spritez__sample, .encode = spritez__encode,
        .input_size = sizeof(spritez_tween_values), .input_align = MEMS_ALIGNOF(spritez_tween_values),
        .state_size = sizeof(spritez__tween_state), .state_align = MEMS_ALIGNOF(spritez__tween_state),
        .output_size = sizeof(spritez_now), .output_align = MEMS_ALIGNOF(spritez_now),
    }, pool_id) == animz_ok ? spritez_ok : spritez_alloc;
}

SPRITEZ_EXPORT spritez_result spritez_tween(const spritez_set * const set, const animz_u32 pool_id, const spritez_u32 animation, const float speed,
    spritez_player * const player, spritez_tween_values * const values, animz_tween * const out)
{
    const spritez_animation * const a = spritez_get_animation(set, animation);
    if (a == SPRITEZ_NULL || player == SPRITEZ_NULL || values == SPRITEZ_NULL || out == SPRITEZ_NULL || !(speed > 0.0f)) return spritez_error;
    const spritez_u32 duration = spritez_animation_duration(set, animation);
    spritez_u64 ms = (spritez_u64)((float)duration / speed + 0.5f);
    if (ms < 1u) ms = 1u;
    *player = (spritez_player){ .now = { .sprite = SPRITEZ_NONE }, .set = set, .animation = animation, .seen_frame = SPRITEZ_NONE };
    *values = (spritez_tween_values){ set, animation };
    *out = (animz_tween){
        .duration = ms, .values = values, .tag = (animz_u64)(spritez_size)&player->now, .pool_id = pool_id,
        .ease = animz_builtin_ease_linear, .loops = a->repeat == 0u ? (animz_u32)-1 : a->repeat,
    };
    return spritez_ok;
}

SPRITEZ_EXPORT spritez_result spritez_play(animz_api * const anim, const animz_u32 pool_id, const spritez_set * const set, const spritez_u32 animation,
    const float speed, spritez_player * const player)
{
    spritez_tween_values values;
    animz_tween tween;
    spritez_result r = spritez_tween(set, pool_id, animation, speed, player, &values, &tween);
    if (r != spritez_ok) return r;
    // (its values encoded as it runs: the stack's copy is enough)
    if (animz_run_tween(anim, &tween, &player->instance) != animz_ok) return spritez_alloc;
    // its first frame, before the first tick
    const spritez_u32 frame = spritez_frame_at(set, animation, 0u);
    player->now = (spritez_now){ .sprite = spritez_get_frame(set, animation, frame)->sprite, .frame = frame };
    return spritez_ok;
}

SPRITEZ_EXPORT spritez_bool spritez_next_event(spritez_player * const player, spritez_u16 * const event)
{
    if (player == SPRITEZ_NULL || player->now.sprite == SPRITEZ_NONE || player->now.frame == player->seen_frame) return 0;
    player->seen_frame = player->now.frame;
    const spritez_frame * const f = spritez_get_frame(player->set, player->animation, player->now.frame);
    if (f == SPRITEZ_NULL || f->event == 0u) return 0;
    if (event != SPRITEZ_NULL) *event = f->event;
    return 1;
}
#endif

#endif // SPRITEZ_IMPLEMENTATION_DONE
#endif // SPRITEZ_IMPLEMENTATION
