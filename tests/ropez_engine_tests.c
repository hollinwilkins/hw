#include "unity.h"
#include "unity_internals.h"

// (hw_mems.h's own warnings aren't this test's)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-variable"
#define MEMS_IMPLEMENTATION
#define MEMS_SYSTEM
#include "hw_mems.h"
#pragma GCC diagnostic pop

#define ROPEZ_IMPLEMENTATION
#define ROPEZ_ENGINE
#include "ropez.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void setUp(void) {}
void tearDown(void) {}

// ropez.h's engine: xi-editor's engine tests, then random edits against old
// revisions, undos and garbage collection against a model of the union
// string kept a character at a time

static ropez_pool * pool;
static const mems_allocator * alloc = &mems_system_allocator;

static ropez_rope rope_of(const char * const s)
{
    ropez_rope r = { NULL };
    TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(pool, s, strlen(s), &r));
    return r;
}

static char text_buf[1 << 16];
static const char * str_of(const ropez_rope r)
{
    const size_t n = ropez_copy(r, 0, ropez_len(r), text_buf);
    text_buf[n] = 0;
    return text_buf;
}

#define ASSERT_HEAD(e, s) TEST_ASSERT_EQUAL_STRING(s, str_of(ropez_engine_head(e)))

// xi's delta Builder: replacements in order
typedef struct builder
{
    ropez_delta d;
    size_t pos;
} builder;

static void b_init(builder * const b, const size_t base_len)
{
    ropez_delta_init(&b->d, base_len, alloc);
    b->pos = 0;
}

static void b_replace(builder * const b, const size_t start, const size_t end, const char * const text)
{
    TEST_ASSERT_EQUAL(ropez_ok, ropez_delta_copy(&b->d, b->pos, start));
    if (text[0] != 0)
    {
        ropez_rope r = rope_of(text);
        TEST_ASSERT_EQUAL(ropez_ok, ropez_delta_insert(&b->d, r));
        ropez_release(pool, r);
    }
    b->pos = end;
}

static ropez_delta * b_build(builder * const b)
{
    TEST_ASSERT_EQUAL(ropez_ok, ropez_delta_copy(&b->d, b->pos, b->d.base_len));
    return &b->d;
}

static const char TEST_STR[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
#define TEST_LEN (sizeof(TEST_STR) - 1u)

static ropez_engine engine_of(const char * const s)
{
    ropez_engine e;
    ropez_rope r = rope_of(s);
    TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_init(&e, pool, alloc, r));
    ropez_release(pool, r);
    return e;
}

static void edit(ropez_engine * const e, const ropez_rev base, builder * const b, const uint32_t group, const uint32_t priority)
{
    TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_edit(e, base, b_build(b), group, priority));
    ropez_delta_deinit(pool, &b->d);
}

static void simple(ropez_engine * const e, const ropez_rev base, size_t s, size_t t, const char * text, size_t len, uint32_t group)
{
    builder b;
    b_init(&b, len);
    b_replace(&b, s, t, text);
    edit(e, base, &b, group, 1);
}

static void delta_1(builder * const b)
{
    b_init(b, TEST_LEN);
    b_replace(b, 10, 36, "");
    b_replace(b, 39, 42, "DEEF");
    b_replace(b, 54, 54, "999");
    b_replace(b, 58, 61, "");
}

static void delta_2(builder * const b)
{
    b_init(b, TEST_LEN);
    b_replace(b, 1, 3, "!");
    b_replace(b, 10, 36, "");
    b_replace(b, 42, 45, "GI");
    b_replace(b, 54, 54, "888");
    b_replace(b, 59, 60, "HI");
}

static void undo(ropez_engine * const e, const uint32_t * const groups, const size_t n)
{
    TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_undo(e, groups, n));
}

static void finish(ropez_engine * const e)
{
    ropez_engine_deinit(e);
    TEST_ASSERT_EQUAL_UINT64(0, ropez_pool_nodes_used(pool));
}

/* ---- xi's tests ---- */

static void test_xi_edits(void)
{
    builder b;
    {
        ropez_engine e = engine_of(TEST_STR);
        const ropez_rev first = ropez_engine_head_rev(&e);
        delta_1(&b);
        edit(&e, first, &b, 1, 0);
        ASSERT_HEAD(&e, "0123456789abcDEEFghijklmnopqr999stuvz");
        finish(&e);
    }
    {
        // an empty edit, twice
        ropez_engine e = engine_of(TEST_STR);
        const ropez_rev first = ropez_engine_head_rev(&e);
        for (int k = 0; k < 2; k++)
        {
            b_init(&b, TEST_LEN);
            edit(&e, first, &b, 1, 0);
            ASSERT_HEAD(&e, TEST_STR);
        }
        finish(&e);
    }
    {
        // concurrent
        ropez_engine e = engine_of(TEST_STR);
        const ropez_rev first = ropez_engine_head_rev(&e);
        delta_1(&b);
        edit(&e, first, &b, 1, 1);
        delta_2(&b);
        edit(&e, first, &b, 2, 0);
        ASSERT_HEAD(&e, "0!3456789abcDEEFGIjklmnopqr888999stuvHIz");
        finish(&e);
    }
    {
        // a delta of the wrong length
        ropez_engine e = engine_of("hello");
        simple(&e, ropez_engine_head_rev(&e), 1, 1, "1", 5, 1);
        b_init(&b, 5);
        b_replace(&b, 1, 1, "2");
        TEST_ASSERT_EQUAL(ropez_error, ropez_engine_edit(&e, ropez_engine_head_rev(&e), b_build(&b), 2, 1));
        ropez_delta_deinit(pool, &b.d);
        b_init(&b, 6);
        TEST_ASSERT_EQUAL(ropez_error, ropez_engine_edit(&e, 999, b_build(&b), 2, 1));
        ropez_delta_deinit(pool, &b.d);
        ASSERT_HEAD(&e, "h1ello");
        finish(&e);
    }
}

static void undo_test(const ropez_bool before, const uint32_t * const groups, const size_t n, const char * const want)
{
    ropez_engine e = engine_of(TEST_STR);
    const ropez_rev first = ropez_engine_head_rev(&e);
    if (before) undo(&e, groups, n);
    builder b;
    delta_1(&b);
    edit(&e, first, &b, 1, 1);
    delta_2(&b);
    edit(&e, first, &b, 2, 0);
    if (!before) undo(&e, groups, n);
    ASSERT_HEAD(&e, want);
    finish(&e);
}

static void test_xi_undo(void)
{
    static const uint32_t g12[] = { 1, 2 }, g2[] = { 2 }, g1[] = { 1 }, g13[] = { 1, 3 };
    for (int before = 1; before >= 0; before--)
    {
        undo_test(before, g12, 2, TEST_STR);
        undo_test(before, g2, 1, "0123456789abcDEEFghijklmnopqr999stuvz");
        undo_test(before, g1, 1, "0!3456789abcdefGIjklmnopqr888stuvwHIyz");
    }
    {
        ropez_engine e = engine_of(TEST_STR);
        simple(&e, ropez_engine_head_rev(&e), 0, 0, "a", TEST_LEN, 1);
        const ropez_rev new_head = ropez_engine_head_rev(&e);
        undo(&e, g1, 1);
        // (based on the edit before its undo)
        simple(&e, new_head, 0, 0, "a", TEST_LEN + 1u, 2);
        simple(&e, ropez_engine_head_rev(&e), 0, 0, "b", TEST_LEN + 1u, 3);
        undo(&e, g13, 2);
        ASSERT_HEAD(&e, "a0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz");
        finish(&e);
    }
    {
        ropez_engine e = engine_of(TEST_STR);
        const ropez_rev first = ropez_engine_head_rev(&e);
        simple(&e, first, 0, 10, "", TEST_LEN, 1);
        simple(&e, first, 0, 10, "", TEST_LEN, 2);
        undo(&e, g1, 1);
        ASSERT_HEAD(&e, TEST_STR + 10);
        undo(&e, g12, 2);
        ASSERT_HEAD(&e, TEST_STR);
        undo(&e, NULL, 0);
        ASSERT_HEAD(&e, TEST_STR + 10);
        finish(&e);
    }
}

static void test_xi_delta_since(void)
{
    builder b;
    for (int k = 0; k < 3; k++)
    {
        ropez_engine e = engine_of(TEST_STR);
        const ropez_rev first = ropez_engine_head_rev(&e);
        delta_1(&b);
        edit(&e, first, &b, 1, 1);
        const ropez_rev after_first = ropez_engine_head_rev(&e);
        if (k > 0)
        {
            delta_2(&b);
            edit(&e, first, &b, 2, 0);
        }
        const ropez_rev from = k == 2 ? after_first : first;
        ropez_delta d;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_delta_since(&e, from, &d));
        ropez_rope old, applied;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_get_rev(&e, from, &old));
        TEST_ASSERT_EQUAL_STRING(k == 2 ? "0123456789abcDEEFghijklmnopqr999stuvz" : TEST_STR, str_of(old));
        TEST_ASSERT_EQUAL(ropez_ok, ropez_apply(pool, old, &d, &applied));
        char got[256];
        strcpy(got, str_of(applied));
        TEST_ASSERT_EQUAL_STRING(str_of(ropez_engine_head(&e)), got);
        ropez_release(pool, old);
        ropez_release(pool, applied);
        ropez_delta_deinit(pool, &d);
        TEST_ASSERT_EQUAL(ropez_error, ropez_engine_delta_since(&e, 12345, &d));
        ropez_delta_deinit(pool, &d);
        finish(&e);
    }
}

static void gc_scenario(const uint32_t edits, const uint32_t max_undos)
{
    ropez_engine e = engine_of("");
    for (uint32_t i = 0; i < edits; i++)
    {
        simple(&e, ropez_engine_head_rev(&e), 0, 0, "b", i, i + 1u);
        if (i >= max_undos)
        {
            const uint32_t g = i - max_undos;
            TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_gc(&e, &g, 1));
        }
    }
    // cmd+z until the history runs out
    uint32_t to_undo[64];
    size_t n = 0;
    for (uint32_t i = edits; i-- > edits - max_undos;)
    {
        to_undo[n++] = i + 1u;
        undo(&e, to_undo, n);
    }
    simple(&e, ropez_engine_head_rev(&e), 0, 0, "h", ropez_len(ropez_engine_head(&e)), edits + 1u);
    TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_gc(&e, to_undo, n));
    const size_t left = edits - max_undos + 1u;
    simple(&e, ropez_engine_head_rev(&e), left, left, "f", ropez_len(ropez_engine_head(&e)), edits + 1u);
    char want[64] = "h";
    for (uint32_t i = 0; i < edits - max_undos; i++) strcat(want, "b");
    strcat(want, "f");
    ASSERT_HEAD(&e, want);
    TEST_ASSERT_EQUAL_UINT64(0, ropez_engine_tombstones_len(&e));
    finish(&e);
}

static void test_xi_gc(void)
{
    static const uint32_t g1[] = { 1 }, g2[] = { 2 }, g12[] = { 1, 2 }, g3[] = { 3 };
    {
        ropez_engine e = engine_of(TEST_STR);
        simple(&e, ropez_engine_head_rev(&e), 0, 0, "c", TEST_LEN, 1);
        const ropez_rev new_head = ropez_engine_head_rev(&e);
        undo(&e, g1, 1);
        simple(&e, new_head, 0, 0, "a", TEST_LEN + 1u, 2);
        TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_gc(&e, g1, 1));
        simple(&e, ropez_engine_head_rev(&e), 0, 0, "b", TEST_LEN + 1u, 3);
        undo(&e, g3, 1);
        ASSERT_HEAD(&e, "a0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz");
        finish(&e);
    }
    gc_scenario(4, 3);
    gc_scenario(35, 20);
    {
        ropez_engine e = engine_of(TEST_STR);
        const ropez_rev first = ropez_engine_head_rev(&e);
        simple(&e, first, 0, 10, "", TEST_LEN, 1);
        simple(&e, first, 0, 10, "", TEST_LEN, 2);
        TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_gc(&e, g1, 1));
        // (1 is gc'd: its deletion stays)
        undo(&e, g12, 2);
        ASSERT_HEAD(&e, TEST_STR + 10);
        finish(&e);
    }
    {
        ropez_engine e = engine_of(TEST_STR);
        const ropez_rev first = ropez_engine_head_rev(&e);
        undo(&e, g1, 1);
        simple(&e, first, 0, 10, "", TEST_LEN, 1);
        simple(&e, first, 0, 10, "", TEST_LEN, 2);
        TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_gc(&e, g1, 1));
        ASSERT_HEAD(&e, TEST_STR + 10);
        // (1 was undone when gc'd: its deletion is gone)
        undo(&e, g2, 1);
        ASSERT_HEAD(&e, TEST_STR);
        finish(&e);
    }
    {
        ropez_engine e = engine_of(TEST_STR);
        const ropez_rev first = ropez_engine_head_rev(&e);
        simple(&e, first, 0, 10, "", TEST_LEN, 1);
        undo(&e, g12, 2);
        simple(&e, first, 0, 10, "", TEST_LEN, 2);
        TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_gc(&e, g1, 1));
        ASSERT_HEAD(&e, TEST_STR);
        undo(&e, NULL, 0);
        ASSERT_HEAD(&e, TEST_STR + 10);
        finish(&e);
    }
}

/* ---- the model ---- */

static unsigned rng_state = 4242u;
static unsigned rng(void)
{
    rng_state = rng_state * 1664525u + 1013904223u;
    return rng_state >> 8;
}

#define MAX_CHARS 20000
#define MAX_REVS 1200
#define MAX_DELETERS 64

typedef struct mchar
{
    char byte;
    // the model revision that inserted it, and its group
    uint32_t rev;
    uint32_t group;
    uint32_t deleters[MAX_DELETERS];
    uint32_t deleters_n;
} mchar;

typedef struct mrev
{
    ropez_rev id;
    ropez_bool is_undo;
    uint32_t priority;
    // the visible characters right after it, in order
    uint32_t * visible;
    size_t visible_n;
} mrev;

static mchar chars[MAX_CHARS];
static size_t chars_n;
// the union string: character ids in order
static uint32_t order[MAX_CHARS];
static size_t order_n;
static mrev revs[MAX_REVS];
static size_t revs_n;
static uint32_t undone[64];
static size_t undone_n;

static ropez_bool is_undone(const uint32_t g)
{
    for (size_t i = 0; i < undone_n; i++)
    {
        if (undone[i] == g) return true;
    }
    return false;
}

static ropez_bool visible(const mchar * const c)
{
    if (is_undone(c->group)) return false;
    for (uint32_t i = 0; i < c->deleters_n; i++)
    {
        if (!is_undone(c->deleters[i])) return false;
    }
    return true;
}

static void snapshot(const ropez_rev id, const ropez_bool is_undo, const uint32_t priority)
{
    TEST_ASSERT_TRUE(revs_n < MAX_REVS);
    mrev * const r = &revs[revs_n++];
    r->id = id;
    r->is_undo = is_undo;
    r->priority = priority;
    r->visible = malloc((order_n + 1u) * sizeof(uint32_t));
    r->visible_n = 0;
    for (size_t i = 0; i < order_n; i++)
    {
        if (visible(&chars[order[i]])) r->visible[r->visible_n++] = order[i];
    }
}

static size_t rev_text(const size_t r, char * const out)
{
    for (size_t i = 0; i < revs[r].visible_n; i++) out[i] = chars[revs[r].visible[i]].byte;
    out[revs[r].visible_n] = 0;
    return revs[r].visible_n;
}

static size_t order_index(const uint32_t id)
{
    for (size_t i = 0; i < order_n; i++)
    {
        if (order[i] == id) return i;
    }
    TEST_FAIL_MESSAGE("no such character");
    return 0;
}

// where an insert made at visible position s of revision base goes, as xi
// places it: after base's tombstones there, then past each later revision's
// inserts at that place unless they have a higher priority
static size_t insert_at(const size_t base, const size_t s, const uint32_t priority)
{
    // the character it goes before (order_n: the end)
    size_t anchor = s < revs[base].visible_n ? order_index(revs[base].visible[s]) : order_n;
    for (size_t k = base + 1u; k < revs_n; k++)
    {
        if (revs[k].is_undo) continue;
        // k's characters just before the anchor, in the union string as of k
        size_t first = anchor;
        for (size_t i = anchor; i-- > 0;)
        {
            const uint32_t rv = chars[order[i]].rev;
            if (rv > k) continue;
            if (rv < k) break;
            first = i;
        }
        if (first != anchor && priority < revs[k].priority) anchor = first;
    }
    return anchor;
}

typedef struct mrep
{
    size_t start;
    size_t end;
    char text[8];
} mrep;

static void model_edit(const size_t base, const mrep * const reps, const size_t n, const uint32_t group, const uint32_t priority)
{
    const size_t rev = revs_n;
    // (positions first: they're of the union before the edit. An insert is
    // where the last copied text ends, as xi's deltas put it, so one right
    // after a deletion goes before the deleted text)
    size_t at[8];
    size_t from = 0;
    for (size_t k = 0; k < n; k++)
    {
        if (k == 0 || reps[k - 1u].end != reps[k].start) from = reps[k].start;
        at[k] = insert_at(base, from, priority);
    }
    for (size_t k = 0; k < n; k++)
    {
        for (size_t i = reps[k].start; i < reps[k].end; i++)
        {
            mchar * const c = &chars[revs[base].visible[i]];
            TEST_ASSERT_TRUE(c->deleters_n < MAX_DELETERS);
            c->deleters[c->deleters_n++] = group;
        }
    }
    // inserted right to left, so earlier positions stand
    for (size_t k = n; k-- > 0;)
    {
        const size_t len = strlen(reps[k].text);
        TEST_ASSERT_TRUE(order_n + len <= MAX_CHARS);
        memmove(order + at[k] + len, order + at[k], (order_n - at[k]) * sizeof(uint32_t));
        for (size_t i = 0; i < len; i++)
        {
            chars[chars_n] = (mchar){ .byte = reps[k].text[i], .rev = (uint32_t)rev, .group = group };
            order[at[k] + i] = (uint32_t)chars_n++;
        }
        order_n += len;
    }
}

static void model_reset(void)
{
    for (size_t i = 0; i < revs_n; i++) free(revs[i].visible);
    chars_n = order_n = revs_n = undone_n = 0;
}

static void check_head(const ropez_engine * const e)
{
    static char want[MAX_CHARS + 1];
    rev_text(revs_n - 1u, want);
    TEST_ASSERT_TRUE(ropez_check(ropez_engine_head(e)));
    TEST_ASSERT_EQUAL_STRING(want, str_of(ropez_engine_head(e)));
}

// revision r's text, from the engine, and the delta from it to the head
static void check_rev(const ropez_engine * const e, const size_t r)
{
    static char want[MAX_CHARS + 1];
    rev_text(r, want);
    ropez_rope old, applied;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_get_rev(e, revs[r].id, &old));
    TEST_ASSERT_EQUAL_STRING(want, str_of(old));
    ropez_delta d;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_delta_since(e, revs[r].id, &d));
    TEST_ASSERT_EQUAL(ropez_ok, ropez_apply(pool, old, &d, &applied));
    rev_text(revs_n - 1u, want);
    TEST_ASSERT_EQUAL_STRING(want, str_of(applied));
    ropez_delta_deinit(pool, &d);
    ropez_release(pool, old);
    ropez_release(pool, applied);
}

static void random_text(char * const out, const size_t max)
{
    const size_t n = rng() % (max + 1u);
    for (size_t i = 0; i < n; i++) out[i] = (char)('a' + rng() % 26);
    out[n] = 0;
}

static void model_round(const unsigned seed, const int ops)
{
    rng_state = seed;
    model_reset();
    // the first revision: empty
    ropez_engine e;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_init(&e, pool, alloc, (ropez_rope){ NULL }));
    snapshot(ropez_engine_head_rev(&e), true, 0);
    // groups: 1.. as made; gc'd ones below `kept_from`, never toggled again
    uint32_t groups = 0, kept_from = 1;
    // edits are made against revisions from `bases_from` on
    size_t bases_from = 0;
    static char text[MAX_CHARS + 1];
    for (int op = 0; op < ops; op++)
    {
        const unsigned kind = rng() % 20;
        if (kind < 13 || groups == 0)
        {
            size_t base = revs_n - 1u;
            if (rng() % 5 < 2) base = bases_from + rng() % (revs_n - bases_from);
            const size_t len = rev_text(base, text);
            uint32_t group = groups > kept_from && rng() % 3 == 0 ? groups - rng() % 2 : ++groups;
            if (group < kept_from) group = ++groups;
            const uint32_t priority = rng() % 4;
            mrep reps[8];
            size_t n = 0, pos = 0;
            const size_t want = 1u + rng() % 3;
            ropez_delta d;
            ropez_delta_init(&d, len, alloc);
            while (n < want && pos <= len)
            {
                const size_t s = pos + rng() % (len - pos + 1u < 12u ? len - pos + 1u : 12u);
                const size_t t = s + rng() % (len - s + 1u < 6u ? len - s + 1u : 6u);
                reps[n].start = s;
                reps[n].end = rng() % 3 == 0 ? s : t;
                random_text(reps[n].text, len < 20 ? 7 : 3);
                TEST_ASSERT_EQUAL(ropez_ok, ropez_delta_copy(&d, pos, s));
                if (reps[n].text[0] != 0)
                {
                    ropez_rope r = rope_of(reps[n].text);
                    TEST_ASSERT_EQUAL(ropez_ok, ropez_delta_insert(&d, r));
                    ropez_release(pool, r);
                }
                pos = reps[n].end;
                n++;
                if (pos == len) break;
            }
            TEST_ASSERT_EQUAL(ropez_ok, ropez_delta_copy(&d, pos, len));
            TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_edit(&e, revs[base].id, &d, group, priority));
            ropez_delta_deinit(pool, &d);
            model_edit(base, reps, n, group, priority);
            snapshot(ropez_engine_head_rev(&e), false, priority);
        }
        else if (kind < 18)
        {
            // a new set of undone groups: the gc'd ones' as they were, the
            // rest at random (mostly the latest, as an editor's undo is)
            uint32_t set[64];
            size_t n = 0;
            for (size_t i = 0; i < undone_n; i++)
            {
                if (undone[i] < kept_from) set[n++] = undone[i];
            }
            for (uint32_t g = groups; g >= kept_from && g > 0 && n < 64; g--)
            {
                if (groups - g > 12) break;
                if (rng() % 3 == 0) set[n++] = g;
            }
            TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_undo(&e, set, n));
            memcpy(undone, set, n * sizeof(uint32_t));
            undone_n = n;
            snapshot(ropez_engine_head_rev(&e), true, 0);
        }
        else if (kind == 18)
        {
            // the oldest groups made permanent
            if (groups - kept_from < 4) continue;
            const uint32_t upto = kept_from + rng() % (groups - kept_from - 2u);
            uint32_t set[1024];
            size_t n = 0;
            for (uint32_t g = 0; g < upto && n < 1024; g++) set[n++] = g;
            TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_gc(&e, set, n));
            kept_from = upto;
            bases_from = revs_n - 1u;
            // (dropped: the groups' revisions, and the undos but the head)
            TEST_ASSERT_TRUE(ropez_engine_has_rev(&e, revs[revs_n - 1u].id));
        }
        else if (revs_n > bases_from)
        {
            // an old revision, still there
            const size_t r = bases_from + rng() % (revs_n - bases_from);
            if (ropez_engine_has_rev(&e, revs[r].id)) check_rev(&e, r);
        }
        check_head(&e);
    }
    // undo everything since the last gc and redo it
    {
        uint32_t set[64];
        size_t n = 0;
        for (size_t i = 0; i < undone_n; i++)
        {
            if (undone[i] < kept_from) set[n++] = undone[i];
        }
        const size_t kept = n;
        for (uint32_t g = kept_from; g <= groups && n < 64; g++) set[n++] = g;
        if (n < 64)
        {
            TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_undo(&e, set, n));
            memcpy(undone, set, n * sizeof(uint32_t));
            undone_n = n;
            snapshot(ropez_engine_head_rev(&e), true, 0);
            check_head(&e);
            TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_undo(&e, set, kept));
            undone_n = kept;
            snapshot(ropez_engine_head_rev(&e), true, 0);
            check_head(&e);
        }
    }
    ropez_engine_deinit(&e);
    model_reset();
    TEST_ASSERT_EQUAL_UINT64(0, ropez_pool_nodes_used(pool));
}

static void test_model(void)
{
    for (unsigned seed = 1; seed <= 24; seed++) model_round(seed * 7919u, 300);
}

// typing into a 1 MB text: a cursor wandering, inserts and backspaces, an
// undo group every 20 edits, an edit against a revision a few back now and
// then (a helper's), an undo and redo, the old groups collected every 500
static void test_timing(void)
{
    const size_t size = 1u << 20;
    char * const text = malloc(size + 1u);
    for (size_t i = 0; i < size; i++) text[i] = i % 61 == 60 ? '\n' : (char)('a' + rng() % 26);
    ropez_rope r;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(pool, text, size, &r));
    ropez_engine e;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_init(&e, pool, alloc, r));
    ropez_release(pool, r);
    ropez_rope x = rope_of("x");
    const int edits = 4000;
    size_t cursor = size / 2u;
    ropez_rev back[4] = { 0 };
    double edit_time = 0, undo_time = 0, gc_time = 0;
    int undos = 0, gcs = 0;
    for (int i = 0; i < edits; i++)
    {
        const uint32_t group = 1u + (uint32_t)i / 20u;
        if (rng() % 40 == 0) cursor = rng() % ropez_len(ropez_engine_head(&e));
        const ropez_bool helper = i > 8 && i % 50 == 0;
        const ropez_rev base = helper ? back[0] : ropez_engine_head_rev(&e);
        ropez_rope at_base = { NULL };
        if (helper) TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_get_rev(&e, base, &at_base));
        const size_t len = ropez_len(helper ? at_base : ropez_engine_head(&e));
        ropez_release(pool, at_base);
        if (cursor > len) cursor = len;
        ropez_delta d;
        ropez_delta_init(&d, len, alloc);
        if (rng() % 5 == 0 && cursor > 0)
        {
            TEST_ASSERT_EQUAL(ropez_ok, ropez_delta_replace(&d, cursor - 1u, cursor, (ropez_rope){ NULL }));
            cursor--;
        }
        else
        {
            TEST_ASSERT_EQUAL(ropez_ok, ropez_delta_replace(&d, cursor, cursor, x));
            cursor++;
        }
        clock_t t0 = clock();
        TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_edit(&e, base, &d, group, helper ? 0 : 1));
        edit_time += (double)(clock() - t0);
        ropez_delta_deinit(pool, &d);
        memmove(back, back + 1, 3 * sizeof(ropez_rev));
        back[3] = ropez_engine_head_rev(&e);
        if (i % 300 == 299)
        {
            t0 = clock();
            const uint32_t g[] = { group, group - 1u };
            TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_undo(&e, g, 2));
            TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_undo(&e, NULL, 0));
            undo_time += (double)(clock() - t0);
            undos += 2;
            for (int k = 0; k < 4; k++) back[k] = ropez_engine_head_rev(&e);
        }
        if (i % 500 == 499 && group > 10)
        {
            uint32_t g[256];
            size_t n = 0;
            for (uint32_t k = group - 10u; k-- > 0 && n < 256;) g[n++] = k;
            t0 = clock();
            TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_gc(&e, g, n));
            gc_time += (double)(clock() - t0);
            gcs++;
            for (int k = 0; k < 4; k++) back[k] = ropez_engine_head_rev(&e);
        }
    }
    printf("ropez engine: an edit %.1f us, an undo %.1f us, a gc %.1f us (%zu revisions, %zu tombstone bytes, %zu deletion runs)\n",
        edit_time * 1e6 / CLOCKS_PER_SEC / edits, undo_time * 1e6 / CLOCKS_PER_SEC / undos, gc_time * 1e6 / CLOCKS_PER_SEC / (gcs ? gcs : 1),
        e.revs_n, ropez_engine_tombstones_len(&e), e.deletes_from_union.n);
    TEST_ASSERT_TRUE(ropez_check(ropez_engine_head(&e)));
    ropez_release(pool, x);
    free(text);
    finish(&e);
}

// a fixed pool running out: ropez_alloc, the engine as it was
static void test_fixed_pool(void)
{
    size_t need;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_pool_init(NULL, 700, 0, NULL, &need));
    void * const buffer = mems_system_alloc(16, need);
    ropez_pool * small;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_pool_init(&small, 700, need, buffer, NULL));
    static char big[8000];
    memset(big, 'x', sizeof(big));
    ropez_rope r;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(small, "hello", 5, &r));
    ropez_engine e;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_engine_init(&e, small, alloc, r));
    ropez_release(small, r);
    ropez_rope x;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(small, big, sizeof(big), &x));
    ropez_result res = ropez_ok;
    int made = 0;
    for (; made < 100; made++)
    {
        const ropez_rev head = ropez_engine_head_rev(&e);
        const ropez_rope before = ropez_retain(ropez_engine_head(&e));
        const size_t used = ropez_pool_nodes_used(small);
        ropez_delta d;
        ropez_delta_init(&d, ropez_len(before), alloc);
        TEST_ASSERT_EQUAL(ropez_ok, ropez_delta_replace(&d, 2, made % 3 == 0 ? 4 : 2, x));
        res = ropez_engine_edit(&e, head, &d, (uint32_t)made + 1u, 0);
        ropez_delta_deinit(small, &d);
        if (res != ropez_ok)
        {
            TEST_ASSERT_EQUAL(ropez_alloc, res);
            TEST_ASSERT_EQUAL_UINT64(head, ropez_engine_head_rev(&e));
            TEST_ASSERT_TRUE(ropez_same(before, ropez_engine_head(&e)));
            TEST_ASSERT_EQUAL_UINT64(used, ropez_pool_nodes_used(small));
            ropez_release(small, before);
            break;
        }
        ropez_release(small, before);
    }
    TEST_ASSERT_EQUAL(ropez_alloc, res);
    TEST_ASSERT_TRUE(made > 0);
    ropez_release(small, x);
    ropez_engine_deinit(&e);
    TEST_ASSERT_EQUAL_UINT64(0, ropez_pool_nodes_used(small));
    mems_allocator_free(&mems_system_allocator, buffer);
}

int main(void)
{
    UNITY_BEGIN();
    TEST_ASSERT_EQUAL(ropez_ok, ropez_pool_init_alloc(&pool, &mems_system_allocator));
    RUN_TEST(test_xi_edits);
    RUN_TEST(test_xi_undo);
    RUN_TEST(test_xi_delta_since);
    RUN_TEST(test_xi_gc);
    RUN_TEST(test_model);
    RUN_TEST(test_fixed_pool);
    RUN_TEST(test_timing);
    ropez_pool_deinit_alloc(pool, &mems_system_allocator);
    return UNITY_END();
}
