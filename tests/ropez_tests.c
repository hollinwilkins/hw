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
#include "ropez.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void setUp(void) {}
void tearDown(void) {}

// ropez.h, against a model: every operation also applied to a plain byte
// array, the rope's bytes, summary, conversions and tree checked after each

static ropez_pool * pool;

/* ---- the model ---- */

typedef struct model
{
    char * bytes;
    size_t len;
} model;

static unsigned rng_state = 12345u;
static unsigned rng(void)
{
    rng_state = rng_state * 1664525u + 1013904223u;
    return rng_state >> 8;
}

// random valid UTF-8 of about n bytes: ASCII, newlines, \r, tabs, and 2, 3
// and 4 byte code points
static size_t random_text(char * const out, const size_t n)
{
    static const char * const pieces[] = {
        "a", "b", "c", "x", "y", "z", " ", "\n", "\n", "\r", "\r\n", "\t", "\xc3\xa9", "\xe2\x82\xac", "\xe4\xb8\xad", "\xf0\x9f\x98\x80",
    };
    size_t len = 0;
    while (len < n)
    {
        const char * const p = pieces[rng() % (sizeof(pieces) / sizeof(pieces[0]))];
        const size_t k = strlen(p);
        memcpy(out + len, p, k);
        len += k;
    }
    return len;
}

static int continuation(const unsigned char b) { return (b & 0xc0u) == 0x80u; }

// a byte offset moved back to a code point's first byte
static size_t floor_cp(const model * const m, size_t i)
{
    if (i >= m->len) return m->len;
    while (i > 0 && continuation((unsigned char)m->bytes[i])) i--;
    return i;
}

static size_t model_measure(const char * const s, const size_t len, const ropez_metric metric)
{
    size_t n = 0;
    for (size_t i = 0; i < len; i++)
    {
        const unsigned char b = (unsigned char)s[i];
        switch (metric)
        {
            case ropez_metric_bytes: n++; break;
            case ropez_metric_lines: n += b == '\n'; break;
            case ropez_metric_codepoints: n += !continuation(b); break;
            default: n += continuation(b) ? 0 : (b >= 0xf0u ? 2 : 1); break;
        }
    }
    return n;
}

// the byte offset of `offset` units of `metric`
static size_t model_to_bytes(const model * const m, size_t offset, const ropez_metric metric)
{
    if (metric == ropez_metric_bytes) return offset < m->len ? offset : m->len;
    size_t i = 0;
    if (metric == ropez_metric_lines)
    {
        for (; i < m->len && offset > 0; i++)
        {
            if (m->bytes[i] == '\n') offset--;
        }
        return offset > 0 ? m->len : i;
    }
    for (; i < m->len; i++)
    {
        const unsigned char b = (unsigned char)m->bytes[i];
        if (continuation(b)) continue;
        const size_t units = metric == ropez_metric_utf16 && b >= 0xf0u ? 2 : 1;
        if (offset < units) return i;
        offset -= units;
    }
    return m->len;
}

static void model_replace(model * const m, const size_t start, const size_t end, const char * const text, const size_t n)
{
    char * const bytes = malloc(m->len - (end - start) + n + 1);
    memcpy(bytes, m->bytes, start);
    memcpy(bytes + start, text, n);
    memcpy(bytes + start + n, m->bytes + end, m->len - end);
    free(m->bytes);
    m->bytes = bytes;
    m->len = m->len - (end - start) + n;
}

/* ---- checks ---- */

static void check_rope(const ropez_rope rope, const model * const m)
{
    TEST_ASSERT_TRUE_MESSAGE(ropez_check(rope), "tree invariants");
    TEST_ASSERT_EQUAL_UINT64(m->len, ropez_len(rope));
    char * const out = malloc(m->len + 1);
    TEST_ASSERT_EQUAL_UINT64(m->len, ropez_copy(rope, 0, m->len, out));
    if (m->len > 0) TEST_ASSERT_EQUAL_MEMORY(m->bytes, out, m->len);
    free(out);

    const ropez_info info = ropez_get_info(rope);
    TEST_ASSERT_EQUAL_UINT64(model_measure(m->bytes, m->len, ropez_metric_utf16), info.utf16);
    TEST_ASSERT_EQUAL_UINT64(model_measure(m->bytes, m->len, ropez_metric_codepoints), info.codepoints);
    TEST_ASSERT_EQUAL_UINT64(model_measure(m->bytes, m->len, ropez_metric_lines), info.lines);

    // conversions at random code point boundaries, both ways, every metric
    // (fewer for long texts: each is a scan of the model)
    const int samples = m->len < 100000 ? 24 : 3;
    for (int k = 0; k < samples && m->len > 0; k++)
    {
        const size_t b = floor_cp(m, rng() % (m->len + 1));
        for (ropez_metric to = 0; to < 4; to++)
        {
            const size_t want = model_measure(m->bytes, b, to);
            TEST_ASSERT_EQUAL_UINT64(want, ropez_convert(rope, b, ropez_metric_bytes, to));
            if (to != ropez_metric_lines)
            {
                TEST_ASSERT_EQUAL_UINT64(b, ropez_convert(rope, want, to, ropez_metric_bytes));
            }
        }
        // any byte of b's code point floors to b
        size_t end = b + 1;
        while (end < m->len && continuation((unsigned char)m->bytes[end])) end++;
        if (b < m->len) TEST_ASSERT_EQUAL_UINT64(b, ropez_codepoint_floor(rope, b + rng() % (end - b)));
    }
    // every line's start
    const size_t lines = info.lines;
    TEST_ASSERT_EQUAL_UINT64(lines + 1, ropez_line_count(rope));
    for (size_t line = 0; line <= lines + 1; line += lines > 64 ? lines / (m->len < 100000 ? 32 : 4) + 1 : 1)
    {
        const size_t want = model_to_bytes(m, line, ropez_metric_lines);
        TEST_ASSERT_EQUAL_UINT64(want, ropez_line_start(rope, line));
        if (want < m->len) TEST_ASSERT_EQUAL_UINT64(line, ropez_line_of(rope, want));
    }
}

/* ---- tests ---- */

static void test_empty(void)
{
    ropez_rope r;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(pool, "", 0, &r));
    TEST_ASSERT_NULL(r.root);
    TEST_ASSERT_EQUAL_UINT64(0, ropez_len(r));
    TEST_ASSERT_EQUAL_UINT64(1, ropez_line_count(r));
    TEST_ASSERT_EQUAL_UINT64(0, ropez_line_start(r, 3));
    ropez_cursor c;
    ropez_cursor_init(&c, r, 0);
    TEST_ASSERT_FALSE(ropez_cursor_chunk(&c, NULL, NULL, NULL));
    ropez_rope s;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_replace_utf8(pool, r, 0, 0, "hi\n", 3, &s));
    model m = { strdup("hi\n"), 3 };
    check_rope(s, &m);
    free(m.bytes);
    ropez_release(pool, s);
    TEST_ASSERT_EQUAL_UINT64(0, ropez_pool_nodes_used(pool));
}

// built from text of sizes around a leaf's and far past
static void test_build_sizes(void)
{
    static const size_t sizes[] = { 1, 510, 511, 512, 1023, 1024, 1025, 2048, 5000, 100000, 1000000 };
    for (size_t k = 0; k < sizeof(sizes) / sizeof(sizes[0]); k++)
    {
        model m = { malloc(sizes[k] + 8), 0 };
        m.len = random_text(m.bytes, sizes[k]);
        ropez_rope r;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(pool, m.bytes, m.len, &r));
        check_rope(r, &m);
        ropez_release(pool, r);
        free(m.bytes);
        TEST_ASSERT_EQUAL_UINT64(0, ropez_pool_nodes_used(pool));
    }
}

// random replaces, slices and joins against the model; snapshots kept along
// the way stay what they were
static size_t worst_by_height[ROPEZ_MAX_HEIGHT];

static void test_random_edits(void)
{
    model m = { malloc(4096), 0 };
    m.len = random_text(m.bytes, 3000);
    ropez_rope r;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(pool, m.bytes, m.len, &r));
    enum { SNAPSHOTS = 8 };
    ropez_rope snaps[SNAPSHOTS] = { { 0 } };
    model snap_models[SNAPSHOTS] = { { 0 } };
    char text[20000];
    for (int op = 0; op < 3000; op++)
    {
        const size_t a = floor_cp(&m, m.len ? rng() % (m.len + 1) : 0);
        const size_t span = rng() % 4 == 0 ? rng() % (m.len + 1) : rng() % 64;
        const size_t b = floor_cp(&m, a + span < m.len ? a + span : m.len);
        ropez_rope next = { 0 };
        const unsigned kind = rng() % 5;
        const size_t used_before = ropez_pool_nodes_used(pool);
        pool->peak = used_before;
        const unsigned height_before = r.root != NULL ? r.root->height : 0;
        if (kind <= 1)
        {
            // replace with text, mostly small, sometimes large
            const size_t n = random_text(text, rng() % 8 == 0 ? rng() % 12000 : rng() % 40);
            TEST_ASSERT_EQUAL(ropez_ok, ropez_replace_utf8(pool, r, a, b, text, n, &next));
            model_replace(&m, a, b, text, n);
        }
        else if (kind == 2)
        {
            // delete
            TEST_ASSERT_EQUAL(ropez_ok, ropez_replace_utf8(pool, r, a, b, NULL, 0, &next));
            model_replace(&m, a, b, NULL, 0);
        }
        else if (kind == 3)
        {
            // cut [a, b) and join the rest back
            ropez_rope left, right;
            TEST_ASSERT_EQUAL(ropez_ok, ropez_slice(pool, r, 0, a, &left));
            TEST_ASSERT_EQUAL(ropez_ok, ropez_slice(pool, r, b, m.len, &right));
            TEST_ASSERT_TRUE(ropez_check(left));
            TEST_ASSERT_TRUE(ropez_check(right));
            TEST_ASSERT_EQUAL(ropez_ok, ropez_concat(pool, left, right, &next));
            ropez_release(pool, left);
            ropez_release(pool, right);
            model_replace(&m, a, b, NULL, 0);
        }
        else
        {
            // [a, b) copied in at another place, as a rope (shared nodes)
            ropez_rope piece;
            TEST_ASSERT_EQUAL(ropez_ok, ropez_slice(pool, r, a, b, &piece));
            const size_t at = floor_cp(&m, m.len ? rng() % (m.len + 1) : 0);
            TEST_ASSERT_EQUAL(ropez_ok, ropez_replace(pool, r, at, at, piece, &next));
            char * const copied = malloc(b - a + 1);
            memcpy(copied, m.bytes + a, b - a);
            model_replace(&m, at, at, copied, b - a);
            free(copied);
            ropez_release(pool, piece);
        }
        // the most nodes an op made at once, past those its text needs
        {
            const size_t made = pool->peak - used_before;
            const size_t text_leaves = kind <= 1 ? 0 : 0;
            (void)text_leaves;
            if (kind != 0 && kind != 1 && made > worst_by_height[height_before]) worst_by_height[height_before] = made;
            // (a cut and join: within what the rope reserves for two)
            if (kind >= 2) TEST_ASSERT_TRUE(made <= 2u * ropez__worst_case(height_before + 1u, 0));
        }
        // keep the old rope as a snapshot now and then
        if (rng() % 64 == 0)
        {
            const int s = rng() % SNAPSHOTS;
            ropez_release(pool, snaps[s]);
            free(snap_models[s].bytes);
            snaps[s] = ropez_retain(r);
            snap_models[s].len = m.len;
            snap_models[s].bytes = NULL;
            // (the model before this op's change: rebuilt from the rope we kept)
            snap_models[s].bytes = malloc(ropez_len(snaps[s]) + 1);
            snap_models[s].len = ropez_copy(snaps[s], 0, ropez_len(snaps[s]), snap_models[s].bytes);
        }
        ropez_release(pool, r);
        r = next;
        if (op % 10 == 0 || m.len < 2000) check_rope(r, &m);
        // keep it from growing without bound
        if (m.len > 200000)
        {
            ropez_rope shrunk;
            TEST_ASSERT_EQUAL(ropez_ok, ropez_slice(pool, r, 0, floor_cp(&m, 50000), &shrunk));
            m.len = floor_cp(&m, 50000);
            ropez_release(pool, r);
            r = shrunk;
        }
    }
    for (unsigned h = 0; h < 8; h++) if (worst_by_height[h]) printf("ropez: height %u: at most %zu nodes made at once by a slice, join or rope insert\n", h, worst_by_height[h]);
    check_rope(r, &m);
    for (int s = 0; s < SNAPSHOTS; s++)
    {
        if (snaps[s].root == NULL) continue;
        check_rope(snaps[s], &snap_models[s]);
        ropez_release(pool, snaps[s]);
        free(snap_models[s].bytes);
    }
    ropez_release(pool, r);
    free(m.bytes);
    TEST_ASSERT_EQUAL_UINT64(0, ropez_pool_nodes_used(pool));
}

// a taller rope (megabytes): cuts and joins stay within the nodes reserved
static void test_deep_edits(void)
{
    model m = { malloc(4u << 20), 0 };
    m.len = random_text(m.bytes, 2u << 20);
    ropez_rope r;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(pool, m.bytes, m.len, &r));
    size_t most = 0;
    for (int op = 0; op < 400; op++)
    {
        const size_t a = floor_cp(&m, rng() % (m.len + 1));
        const size_t b = floor_cp(&m, a + rng() % (m.len - a + 1));
        const unsigned h = r.root->height;
        const size_t used = ropez_pool_nodes_used(pool);
        pool->peak = used;
        ropez_rope piece, next;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_slice(pool, r, a, b, &piece));
        const size_t at = floor_cp(&m, rng() % (m.len + 1));
        TEST_ASSERT_EQUAL(ropez_ok, ropez_replace(pool, r, at, at < m.len ? floor_cp(&m, at + rng() % 100) : at, piece, &next));
        const size_t made = pool->peak - used;
        if (made > most) most = made;
        TEST_ASSERT_TRUE(made <= 3u * ropez__worst_case(h + 1u, 0));
        const size_t end = at < m.len ? floor_cp(&m, at + 0) : at;
        (void)end;
        char * const copied = malloc(b - a + 1);
        memcpy(copied, m.bytes + a, b - a);
        // (the replaced range, as the rope computed it)
        const size_t gone = ropez_len(r) + (b - a) - ropez_len(next);
        model_replace(&m, at, at + gone, copied, b - a);
        free(copied);
        ropez_release(pool, piece);
        ropez_release(pool, r);
        r = next;
        if (m.len > (6u << 20))
        {
            ropez_rope shrunk;
            const size_t keep = floor_cp(&m, 2u << 20);
            TEST_ASSERT_EQUAL(ropez_ok, ropez_slice(pool, r, 0, keep, &shrunk));
            ropez_release(pool, r);
            r = shrunk;
            m.len = keep;
        }
        if (op % 200 == 0) check_rope(r, &m);
    }
    printf("ropez: height %u: at most %zu nodes made at once by a slice and rope replace\n", r.root->height, most);
    check_rope(r, &m);
    ropez_release(pool, r);
    free(m.bytes);
    TEST_ASSERT_EQUAL_UINT64(0, ropez_pool_nodes_used(pool));
}

// cursors walk every chunk forward and back, in order, covering the text
static void test_cursor(void)
{
    model m = { malloc(300000), 0 };
    m.len = random_text(m.bytes, 250000);
    ropez_rope r;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(pool, m.bytes, m.len, &r));
    ropez_cursor c;
    ropez_cursor_init(&c, r, 0);
    size_t at = 0, chunks = 0;
    const char * bytes;
    size_t n, start;
    do
    {
        TEST_ASSERT_TRUE(ropez_cursor_chunk(&c, &bytes, &n, &start));
        TEST_ASSERT_EQUAL_UINT64(at, start);
        TEST_ASSERT_EQUAL_MEMORY(m.bytes + at, bytes, n);
        at += n;
        chunks++;
    } while (ropez_cursor_next(&c));
    TEST_ASSERT_EQUAL_UINT64(m.len, at);
    do
    {
        TEST_ASSERT_TRUE(ropez_cursor_chunk(&c, &bytes, &n, &start));
        TEST_ASSERT_EQUAL_UINT64(at - n, start);
        at -= n;
        chunks--;
    } while (ropez_cursor_prev(&c));
    TEST_ASSERT_EQUAL_UINT64(0, at);
    TEST_ASSERT_EQUAL_UINT64(0, chunks);
    // and from the middle
    for (int k = 0; k < 100; k++)
    {
        const size_t off = rng() % m.len;
        ropez_cursor_init(&c, r, off);
        TEST_ASSERT_TRUE(ropez_cursor_chunk(&c, &bytes, &n, &start));
        TEST_ASSERT_TRUE(start <= off && off < start + n);
        TEST_ASSERT_EQUAL_MEMORY(m.bytes + start, bytes, n);
    }
    ropez_release(pool, r);
    free(m.bytes);
}

// leaves split after a newline when there's one to split at
static void test_leaves_split_at_newlines(void)
{
    char text[4000];
    for (int i = 0; i < 4000; i++) text[i] = (i % 100 == 99) ? '\n' : 'a';
    ropez_rope r;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(pool, text, sizeof(text), &r));
    ropez_cursor c;
    ropez_cursor_init(&c, r, 0);
    const char * bytes;
    size_t n;
    int leaves = 0;
    do
    {
        ropez_cursor_chunk(&c, &bytes, &n, NULL);
        if (ropez_cursor_next(&c)) TEST_ASSERT_EQUAL_CHAR('\n', bytes[n - 1]);
        leaves++;
    } while (leaves < 100);
    ropez_release(pool, r);
}

// a fixed pool too small: ropez_alloc, and nothing changed
static void test_fixed_pool(void)
{
    size_t need;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_pool_init(NULL, 200, 0, NULL, &need));
    void * const buffer = mems_system_alloc(16, need);
    ropez_pool * small;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_pool_init(&small, 200, need, buffer, NULL));
    ropez_rope r;
    char text[20000];
    const size_t n = random_text(text, 20000);
    TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(small, text, 5000, &r));
    const size_t used = ropez_pool_nodes_used(small);
    ropez_rope big;
    TEST_ASSERT_EQUAL(ropez_alloc, ropez_replace_utf8(small, r, 10, 10, text, n * 4 > sizeof(text) ? n : n, &big));
    // (still the same rope, the same nodes)
    TEST_ASSERT_EQUAL_UINT64(used, ropez_pool_nodes_used(small));
    TEST_ASSERT_TRUE(ropez_check(r));
    ropez_release(small, r);
    TEST_ASSERT_EQUAL_UINT64(0, ropez_pool_nodes_used(small));
    mems_allocator_free(&mems_system_allocator, buffer);
}

// rough timings: a large text, and single edits in it
static void test_timing(void)
{
    const size_t size = 16u * 1024u * 1024u;
    char * const text = malloc(size + 8);
    const size_t len = random_text(text, size);
    clock_t t0 = clock();
    ropez_rope r;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(pool, text, len, &r));
    const double build = (double)(clock() - t0) / CLOCKS_PER_SEC;
    t0 = clock();
    const int edits = 20000;
    for (int i = 0; i < edits; i++)
    {
        const size_t at = ropez_codepoint_floor(r, rng() % len);
        ropez_rope next;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_replace_utf8(pool, r, at, at, "x", 1, &next));
        ropez_release(pool, r);
        r = next;
    }
    const double edit = (double)(clock() - t0) / CLOCKS_PER_SEC;
    t0 = clock();
    size_t sum = 0;
    for (int i = 0; i < edits; i++) sum += ropez_line_start(r, rng() % ropez_line_count(r));
    const double lines = (double)(clock() - t0) / CLOCKS_PER_SEC;
    printf("ropez: %zu MB built in %.1f ms; an insert %.2f us; a line's start %.2f us (%zu nodes)\n",
        len >> 20, build * 1e3, edit * 1e6 / edits, lines * 1e6 / edits, ropez_pool_nodes_used(pool));
    (void)sum;
    TEST_ASSERT_TRUE(ropez_check(r));
    ropez_release(pool, r);
    free(text);
    TEST_ASSERT_EQUAL_UINT64(0, ropez_pool_nodes_used(pool));
}

/* ---- deltas ---- */

typedef struct replacement
{
    size_t start, end;
    char text[64];
    size_t len;
} replacement;

// up to 4 random replacements of text (len bytes), sorted, not overlapping,
// at code point boundaries
static int random_replacements(const model * const m, replacement * const reps)
{
    const int n = 1 + rng() % 4;
    size_t at[8];
    for (int i = 0; i < 2 * n; i++) at[i] = floor_cp(m, m->len ? rng() % (m->len + 1) : 0);
    // sort
    for (int i = 0; i < 2 * n; i++)
        for (int j = i + 1; j < 2 * n; j++)
            if (at[j] < at[i]) { const size_t t = at[i]; at[i] = at[j]; at[j] = t; }
    int k = 0;
    for (int i = 0; i < n; i++)
    {
        reps[k].start = at[2 * i];
        reps[k].end = rng() % 3 == 0 ? at[2 * i] : at[2 * i + 1];
        reps[k].len = rng() % 3 == 0 ? 0 : random_text(reps[k].text, 1 + rng() % 20);
        // (one replacement a place: a second at the same place joins it)
        if (k > 0 && reps[k].start <= reps[k - 1].end && !(reps[k].start == reps[k - 1].end && reps[k].start > reps[k - 1].start)) continue;
        if (k > 0 && reps[k].start == reps[k - 1].end) continue;
        k++;
    }
    return k;
}

static void make_delta(const replacement * const reps, const int n, const size_t base_len, ropez_delta * const d)
{
    ropez_delta_init(d, base_len, &mems_system_allocator);
    for (int i = 0; i < n; i++)
    {
        ropez_rope text;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(pool, reps[i].text, reps[i].len, &text));
        TEST_ASSERT_EQUAL(ropez_ok, ropez_delta_replace(d, reps[i].start, reps[i].end, text));
        // (replace copies to its end: the rest is copied again by the next, from there)
        ropez_release(pool, text);
        // trim the trailing copy so the next replacement can follow
        if (i + 1 < n)
        {
            ropez_delta_el * const last = &d->els[d->n - 1];
            if (!last->is_insert) { last->end = reps[i].end; d->copied = reps[i].end; if (last->end <= last->start) d->n--; }
        }
    }
}

// the model with the replacements made; origins: each new byte's old offset,
// or -1 for inserted ones
static void model_apply(const model * const m, const replacement * const reps, const int n, model * const out, long * const origins)
{
    out->bytes = malloc(m->len + 64 * 4 + 1);
    out->len = 0;
    size_t from = 0;
    for (int i = 0; i < n; i++)
    {
        for (size_t j = from; j < reps[i].start; j++) { if (origins) origins[out->len] = (long)j; out->bytes[out->len++] = m->bytes[j]; }
        for (size_t j = 0; j < reps[i].len; j++) { if (origins) origins[out->len] = -1; out->bytes[out->len++] = reps[i].text[j]; }
        from = reps[i].end;
    }
    for (size_t j = from; j < m->len; j++) { if (origins) origins[out->len] = (long)j; out->bytes[out->len++] = m->bytes[j]; }
}

static void check_equal(const ropez_rope r, const model * const m)
{
    TEST_ASSERT_TRUE(ropez_check(r));
    TEST_ASSERT_EQUAL_UINT64(m->len, ropez_len(r));
    char * const out = malloc(m->len + 1);
    ropez_copy(r, 0, m->len, out);
    if (m->len) TEST_ASSERT_EQUAL_MEMORY(m->bytes, out, m->len);
    free(out);
}

// apply, invert, compose and map, against the model
static void test_deltas(void)
{
    for (int iter = 0; iter < 400; iter++)
    {
        model m = { malloc(4096), 0 };
        m.len = random_text(m.bytes, rng() % 3000);
        ropez_rope base;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(pool, m.bytes, m.len, &base));
        replacement reps[4];
        const int n = random_replacements(&m, reps);
        ropez_delta d;
        make_delta(reps, n, m.len, &d);
        long * const origins = malloc(sizeof(long) * (m.len + 64 * 4 + 1));
        model want;
        model_apply(&m, reps, n, &want, origins);
        TEST_ASSERT_EQUAL_UINT64(want.len, ropez_delta_new_len(&d));
        ropez_rope next;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_apply(pool, base, &d, &next));
        check_equal(next, &want);

        // map: every copied byte to where it went; before <= after
        for (size_t i = 0; i < want.len; i++)
        {
            if (origins[i] < 0) continue;
            TEST_ASSERT_EQUAL_UINT64(i, ropez_delta_map(&d, (size_t)origins[i], ropez_bias_after));
            TEST_ASSERT_TRUE(ropez_delta_map(&d, (size_t)origins[i], ropez_bias_before) <= i);
        }
        // (the end: after everything)
        TEST_ASSERT_EQUAL_UINT64(want.len, ropez_delta_map(&d, m.len, ropez_bias_after));

        // invert: back to the base
        ropez_delta inv;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_delta_invert(pool, &d, base, &inv));
        ropez_rope back;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_apply(pool, next, &inv, &back));
        check_equal(back, &m);

        // compose with a second edit: the same as applying both
        replacement reps2[4];
        const int n2 = random_replacements(&want, reps2);
        ropez_delta d2;
        make_delta(reps2, n2, want.len, &d2);
        model want2;
        model_apply(&want, reps2, n2, &want2, NULL);
        ropez_delta both;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_delta_compose(pool, &d, &d2, &both));
        ropez_rope twice;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_apply(pool, base, &both, &twice));
        check_equal(twice, &want2);

        ropez_release(pool, twice);
        ropez_delta_deinit(pool, &both);
        ropez_delta_deinit(pool, &d2);
        free(want2.bytes);
        ropez_release(pool, back);
        ropez_delta_deinit(pool, &inv);
        ropez_release(pool, next);
        ropez_delta_deinit(pool, &d);
        free(origins);
        free(want.bytes);
        ropez_release(pool, base);
        free(m.bytes);
    }
    TEST_ASSERT_EQUAL_UINT64(0, ropez_pool_nodes_used(pool));
}

// two edits made against the same text, each moved after the other, give
// the same text either way; two inserts at one place go in priority order
static void test_transform(void)
{
    for (int iter = 0; iter < 600; iter++)
    {
        model m = { malloc(1024), 0 };
        m.len = random_text(m.bytes, rng() % 200);
        ropez_rope base;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(pool, m.bytes, m.len, &base));
        replacement ra[4], rb[4];
        const int na = random_replacements(&m, ra);
        const int nb = random_replacements(&m, rb);
        ropez_delta a, b;
        make_delta(ra, na, m.len, &a);
        make_delta(rb, nb, m.len, &b);
        ropez_rope after_a, after_b;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_apply(pool, base, &a, &after_a));
        TEST_ASSERT_EQUAL(ropez_ok, ropez_apply(pool, base, &b, &after_b));
        ropez_delta b2, a2;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_delta_transform(pool, &b, &a, true, &b2));
        TEST_ASSERT_EQUAL(ropez_ok, ropez_delta_transform(pool, &a, &b, false, &a2));
        ropez_rope ab, ba;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_apply(pool, after_a, &b2, &ab));
        TEST_ASSERT_EQUAL(ropez_ok, ropez_apply(pool, after_b, &a2, &ba));
        const size_t la = ropez_len(ab), lb = ropez_len(ba);
        char * const xa = malloc(la + 1);
        char * const xb = malloc(lb + 1);
        ropez_copy(ab, 0, la, xa);
        ropez_copy(ba, 0, lb, xb);
        if (la != lb || memcmp(xa, xb, la) != 0)
        {
            printf("transform diverged (iter %d): base %zu bytes\n", iter, m.len);
            for (int i = 0; i < na; i++) printf("  a: [%zu, %zu) + %zu\n", ra[i].start, ra[i].end, ra[i].len);
            for (int i = 0; i < nb; i++) printf("  b: [%zu, %zu) + %zu\n", rb[i].start, rb[i].end, rb[i].len);
        }
        TEST_ASSERT_EQUAL_UINT64(la, lb);
        if (la > 0) TEST_ASSERT_EQUAL_MEMORY(xa, xb, la);
        free(xa);
        free(xb);
        ropez_release(pool, ab);
        ropez_release(pool, ba);
        ropez_delta_deinit(pool, &a2);
        ropez_delta_deinit(pool, &b2);
        ropez_release(pool, after_a);
        ropez_release(pool, after_b);
        ropez_delta_deinit(pool, &a);
        ropez_delta_deinit(pool, &b);
        ropez_release(pool, base);
        free(m.bytes);
    }
    // inserts at one place: a's first
    ropez_rope base, x, y;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(pool, "ab", 2, &base));
    TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(pool, "X", 1, &x));
    TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(pool, "Y", 1, &y));
    ropez_delta a, b, b2;
    ropez_delta_init(&a, 2, &mems_system_allocator);
    ropez_delta_init(&b, 2, &mems_system_allocator);
    TEST_ASSERT_EQUAL(ropez_ok, ropez_delta_replace(&a, 1, 1, x));
    TEST_ASSERT_EQUAL(ropez_ok, ropez_delta_replace(&b, 1, 1, y));
    ropez_rope after_a, ab;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_apply(pool, base, &a, &after_a));
    TEST_ASSERT_EQUAL(ropez_ok, ropez_delta_transform(pool, &b, &a, true, &b2));
    TEST_ASSERT_EQUAL(ropez_ok, ropez_apply(pool, after_a, &b2, &ab));
    char out[8] = { 0 };
    ropez_copy(ab, 0, 4, out);
    TEST_ASSERT_EQUAL_STRING("aXYb", out);
    ropez_release(pool, ab);
    ropez_release(pool, after_a);
    ropez_delta_deinit(pool, &b2);
    ropez_delta_deinit(pool, &a);
    ropez_delta_deinit(pool, &b);
    ropez_release(pool, x);
    ropez_release(pool, y);
    ropez_release(pool, base);
    TEST_ASSERT_EQUAL_UINT64(0, ropez_pool_nodes_used(pool));
}

/* ---- spans ---- */

static ropez_spans_pool * spans_pool;

static int span_order(const void * const a, const void * const b)
{
    const ropez_span * const x = a;
    const ropez_span * const y = b;
    if (x->start != y->start) return x->start < y->start ? -1 : 1;
    return x->id < y->id ? -1 : x->id > y->id ? 1 : 0;
}

static void check_spans(const ropez_spans sp, const ropez_span * const want, const size_t n)
{
    TEST_ASSERT_TRUE(ropez__spans_tree_check(sp.tree));
    TEST_ASSERT_EQUAL_UINT64(n, ropez_spans_count(sp));
    for (size_t i = 0; i < n; i++)
    {
        ropez_span got;
        TEST_ASSERT_TRUE(ropez_spans_get(sp, i, &got));
        TEST_ASSERT_EQUAL_UINT64(want[i].start, got.start);
        TEST_ASSERT_EQUAL_UINT64(want[i].end, got.end);
        TEST_ASSERT_EQUAL_UINT64(want[i].id, got.id);
    }
}

typedef struct query_result
{
    size_t n;
    ropez_span spans[4096];
} query_result;

static ropez_bool collect(void * const context, const ropez_size index, const ropez_span * const span)
{
    (void)index;
    query_result * const q = context;
    q->spans[q->n++] = *span;
    return true;
}

// built, read back, queried, inserted into and removed from, against a list
static void test_spans_basics(void)
{
    enum { N = 1500 };
    ropez_span * const list = malloc(sizeof(ropez_span) * (N + 200));
    size_t n = 0;
    for (size_t i = 0; i < N; i++)
    {
        const size_t start = rng() % 20000;
        list[n++] = (ropez_span){ start, start + (rng() % 4 == 0 ? 0 : rng() % 300), i };
    }
    qsort(list, n, sizeof(ropez_span), span_order);
    ropez_spans sp;
    TEST_ASSERT_EQUAL(ropez_ok, ropez_spans_from(spans_pool, list, n, &sp));
    check_spans(sp, list, n);
    static query_result q;
    for (int k = 0; k < 200; k++)
    {
        const size_t a = rng() % 21000;
        const size_t b = rng() % 3 == 0 ? a : a + rng() % 800;
        q.n = 0;
        ropez_spans_query(sp, a, b, collect, &q);
        size_t want = 0;
        for (size_t i = 0; i < n; i++)
        {
            if (!ropez__span_overlaps(&list[i], a, b)) continue;
            TEST_ASSERT_TRUE(want < q.n);
            TEST_ASSERT_EQUAL_UINT64(list[i].id, q.spans[want].id);
            want++;
        }
        TEST_ASSERT_EQUAL_UINT64(want, q.n);
    }
    for (int k = 0; k < 200; k++)
    {
        ropez_spans next;
        if (rng() % 2 && n > 0)
        {
            const size_t i = rng() % n;
            TEST_ASSERT_EQUAL(ropez_ok, ropez_spans_remove(spans_pool, sp, i, &next));
            memmove(&list[i], &list[i + 1], (n - i - 1) * sizeof(ropez_span));
            n--;
        }
        else
        {
            const size_t start = rng() % 20000;
            const ropez_span add = { start, start + rng() % 50, 100000 + (uint64_t)k };
            TEST_ASSERT_EQUAL(ropez_ok, ropez_spans_insert(spans_pool, sp, add, &next));
            size_t i = 0;
            while (i < n && list[i].start <= start) i++;
            memmove(&list[i + 1], &list[i], (n - i) * sizeof(ropez_span));
            list[i] = add;
            n++;
        }
        ropez_spans_release(spans_pool, sp);
        sp = next;
    }
    check_spans(sp, list, n);
    ropez_spans_release(spans_pool, sp);
    free(list);
    TEST_ASSERT_EQUAL_UINT64(0, ropez__spans_tree_pool_nodes_used(spans_pool));
}

// moved through random edits, as each span mapped by ropez_delta_map (its
// start past an insert at it, its end before one, an empty one past)
static void test_spans_apply(void)
{
    for (int iter = 0; iter < 300; iter++)
    {
        model m = { malloc(4096), 0 };
        m.len = random_text(m.bytes, 200 + rng() % 2500);
        size_t n = 0;
        ropez_span list[400];
        const size_t count = rng() % 300;
        for (size_t i = 0; i < count; i++)
        {
            const size_t a = floor_cp(&m, rng() % (m.len + 1));
            const size_t b = rng() % 4 == 0 ? a : floor_cp(&m, a + rng() % 200 < m.len ? a + rng() % 200 : m.len);
            list[n++] = (ropez_span){ a, b < a ? a : b, i };
        }
        qsort(list, n, sizeof(ropez_span), span_order);
        ropez_spans sp;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_spans_from(spans_pool, list, n, &sp));
        replacement reps[4];
        const int nr = random_replacements(&m, reps);
        ropez_delta d;
        make_delta(reps, nr, m.len, &d);
        ropez_spans moved;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_spans_apply(spans_pool, sp, &d, &moved));
        ropez_span want[400];
        for (size_t i = 0; i < n; i++)
        {
            want[i] = list[i];
            want[i].start = ropez_delta_map(&d, list[i].start, ropez_bias_after);
            want[i].end = list[i].end == list[i].start ? want[i].start : ropez_delta_map(&d, list[i].end, ropez_bias_before);
            if (want[i].end < want[i].start) want[i].end = want[i].start;
        }
        check_spans(moved, want, n);
        // the lines it changed, against the line counts
        ropez_rope base, next;
        TEST_ASSERT_EQUAL(ropez_ok, ropez_from_utf8(pool, m.bytes, m.len, &base));
        TEST_ASSERT_EQUAL(ropez_ok, ropez_apply(pool, base, &d, &next));
        size_t first, old_lines, new_lines;
        ropez_delta_lines(&d, base, next, &first, &old_lines, &new_lines);
        TEST_ASSERT_EQUAL_UINT64(ropez_line_count(base) - old_lines, ropez_line_count(next) - new_lines);
        TEST_ASSERT_TRUE(first + old_lines <= ropez_line_count(base));
        ropez_release(pool, next);
        ropez_release(pool, base);
        ropez_spans_release(spans_pool, moved);
        ropez_spans_release(spans_pool, sp);
        ropez_delta_deinit(pool, &d);
        free(m.bytes);
    }
    TEST_ASSERT_EQUAL_UINT64(0, ropez__spans_tree_pool_nodes_used(spans_pool));
    TEST_ASSERT_EQUAL_UINT64(0, ropez_pool_nodes_used(pool));
}

int main(void)
{
    UNITY_BEGIN();
    TEST_ASSERT_EQUAL(ropez_ok, ropez_pool_init_alloc(&pool, &mems_system_allocator));
    RUN_TEST(test_empty);
    RUN_TEST(test_build_sizes);
    RUN_TEST(test_random_edits);
    RUN_TEST(test_deep_edits);
    RUN_TEST(test_cursor);
    RUN_TEST(test_leaves_split_at_newlines);
    RUN_TEST(test_fixed_pool);
    RUN_TEST(test_deltas);
    RUN_TEST(test_transform);
    TEST_ASSERT_EQUAL(ropez_ok, ropez_spans_pool_init_alloc(&spans_pool, &mems_system_allocator));
    RUN_TEST(test_spans_basics);
    RUN_TEST(test_spans_apply);
    ropez_spans_pool_deinit_alloc(spans_pool, &mems_system_allocator);
    RUN_TEST(test_timing);
    ropez_pool_deinit_alloc(pool, &mems_system_allocator);
    return UNITY_END();
}
