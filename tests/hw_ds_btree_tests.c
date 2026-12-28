#include "unity.h"
#include "unity_internals.h"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-variable"
#define MEMS_IMPLEMENTATION
#define MEMS_SYSTEM
#include "hw_mems.h"
#pragma GCC diagnostic pop

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

// hw_ds.h's summary B-tree, against an array model: items are characters,
// summarized as rope science's bracket depth (total, lowest prefix), a
// non-commutative monoid

typedef struct depth
{
    int total;
    // the lowest running depth within (0 when it never dips)
    int min;
} depth;

static depth depth_identity(void) { return (depth){ 0, 0 }; }
static depth depth_of(const char * const c)
{
    const int d = *c == '(' ? 1 : *c == ')' ? -1 : 0;
    return (depth){ d, d < 0 ? d : 0 };
}
static depth depth_combine(const depth a, const depth b)
{
    const int m = a.total + b.min;
    return (depth){ a.total + b.total, a.min < m ? a.min : m };
}

#define HWDS_IMPLEMENTATION
#define HWDS_BTREE_DECLARATION
#define HWDS_BTREE_IMPLEMENTATION
#define HWDS_NAME brackets
#define HWDS_ITEM char
#define HWDS_SUMMARY depth
#define HWDS_SUMMARY_IDENTITY() depth_identity()
#define HWDS_SUMMARY_OF(item) depth_of(item)
#define HWDS_SUMMARY_COMBINE(a, b) depth_combine(a, b)
#define HWDS_BTREE_LEAF_ITEMS 16
// (hw_ds.h's other types' helpers, unused here)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "hw_ds.h"
#pragma GCC diagnostic pop

static brackets_pool * pool;

static unsigned rng_state = 777u;
static unsigned rng(void)
{
    rng_state = rng_state * 1664525u + 1013904223u;
    return rng_state >> 8;
}

static char random_char(void)
{
    static const char cs[] = "((())x";
    return cs[rng() % 6];
}

typedef struct model
{
    char * items;
    size_t n;
} model;

static depth model_prefix(const model * const m, const size_t i)
{
    depth d = depth_identity();
    for (size_t k = 0; k < i && k < m->n; k++) d = depth_combine(d, depth_of(&m->items[k]));
    return d;
}

static void check_tree(const brackets t, const model * const m)
{
    TEST_ASSERT_TRUE_MESSAGE(brackets_check(t), "tree invariants");
    TEST_ASSERT_EQUAL_UINT64(m->n, brackets_count(t));
    for (size_t k = 0; k < 16 && m->n > 0; k++)
    {
        const size_t i = rng() % m->n;
        TEST_ASSERT_EQUAL_CHAR(m->items[i], *brackets_get(t, i));
        const depth want = model_prefix(m, i);
        const depth got = brackets_prefix(t, i);
        TEST_ASSERT_EQUAL_INT(want.total, got.total);
        TEST_ASSERT_EQUAL_INT(want.min, got.min);
    }
    const depth all = brackets_summary(t);
    const depth want = model_prefix(m, m->n);
    TEST_ASSERT_EQUAL_INT(want.total, all.total);
    TEST_ASSERT_EQUAL_INT(want.min, all.min);
}

// a ')' matching the '(' at i: where the depth after it first drops to the
// depth before i
typedef struct match_query
{
    int target;
} match_query;

static hwds_bool below(void * const context, const depth * const with)
{
    const match_query * const q = context;
    return with->min <= q->target;
}

static size_t most[8];

static void test_random_edits(void)
{
    model m = { malloc(1 << 20), 0 };
    for (size_t i = 0; i < 500; i++) m.items[m.n++] = random_char();
    brackets t;
    TEST_ASSERT_EQUAL(hwds_ok, brackets_from_items(pool, m.items, m.n, &t));
    brackets snaps[4] = { { 0 } };
    model snap_models[4] = { { 0 } };
    char text[3000];
    for (int op = 0; op < 3000; op++)
    {
        const size_t i = m.n ? rng() % (m.n + 1) : 0;
        const size_t j = i + (rng() % 4 == 0 ? rng() % (m.n - i + 1) : rng() % ((m.n - i < 40 ? m.n - i : 40) + 1));
        brackets next;
        const unsigned kind = rng() % 3;
        const size_t used = brackets_pool_nodes_used(pool);
        pool->peak = used;
        const unsigned h = t.root != NULL ? t.root->height : 0;
        if (kind == 0)
        {
            const size_t k = rng() % 8 == 0 ? rng() % 2000 : rng() % 20;
            for (size_t x = 0; x < k; x++) text[x] = random_char();
            TEST_ASSERT_EQUAL(hwds_ok, brackets_replace_items(pool, t, i, j, text, k, &next));
            memmove(m.items + i + k, m.items + j, m.n - j);
            memcpy(m.items + i, text, k);
            m.n = m.n - (j - i) + k;
        }
        else if (kind == 1)
        {
            // cut and join the rest
            brackets left, right;
            TEST_ASSERT_EQUAL(hwds_ok, brackets_slice(pool, t, 0, i, &left));
            TEST_ASSERT_EQUAL(hwds_ok, brackets_slice(pool, t, j, m.n, &right));
            TEST_ASSERT_TRUE(brackets_check(left) && brackets_check(right));
            TEST_ASSERT_EQUAL(hwds_ok, brackets_concat(pool, left, right, &next));
            brackets_release(pool, left);
            brackets_release(pool, right);
            memmove(m.items + i, m.items + j, m.n - j);
            m.n -= j - i;
        }
        else
        {
            // [i, j) copied in at another place (shared nodes)
            brackets piece;
            TEST_ASSERT_EQUAL(hwds_ok, brackets_slice(pool, t, i, j, &piece));
            const size_t at = m.n ? rng() % (m.n + 1) : 0;
            TEST_ASSERT_EQUAL(hwds_ok, brackets_replace(pool, t, at, at, piece, &next));
            char * const copied = malloc(j - i + 1);
            memcpy(copied, m.items + i, j - i);
            memmove(m.items + at + (j - i), m.items + at, m.n - at);
            memcpy(m.items + at, copied, j - i);
            m.n += j - i;
            free(copied);
            brackets_release(pool, piece);
        }
        // (within what was reserved: a cut and join reserve two edits')
        if (kind != 0) TEST_ASSERT_TRUE(pool->peak - used <= 2u * brackets__worst(h + 1u, 0));
        if (pool->peak - used > most[h < 8 ? h : 7] && kind != 0) most[h < 8 ? h : 7] = pool->peak - used;
        if (rng() % 100 == 0)
        {
            const int s = rng() % 4;
            brackets_release(pool, snaps[s]);
            free(snap_models[s].items);
            snaps[s] = brackets_retain(next);
            snap_models[s].items = malloc(m.n + 1);
            memcpy(snap_models[s].items, m.items, m.n);
            snap_models[s].n = m.n;
        }
        brackets_release(pool, t);
        t = next;
        if (m.n > 200000)
        {
            brackets shrunk;
            TEST_ASSERT_EQUAL(hwds_ok, brackets_slice(pool, t, 0, 50000, &shrunk));
            brackets_release(pool, t);
            t = shrunk;
            m.n = 50000;
        }
        if (op % 20 == 0) check_tree(t, &m);
    }
    for (int h = 0; h < 8; h++) if (most[h]) printf("btree: height %d: at most %zu nodes made at once by a cut and join or tree insert (reserved %zu)\n", h, most[h], 2u * brackets__worst((hwds_u32)h + 1u, 0));
    check_tree(t, &m);
    for (int s = 0; s < 4; s++)
    {
        if (snaps[s].root == NULL) continue;
        check_tree(snaps[s], &snap_models[s]);
        brackets_release(pool, snaps[s]);
        free(snap_models[s].items);
    }
    brackets_release(pool, t);
    free(m.items);
    TEST_ASSERT_EQUAL_UINT64(0, brackets_pool_nodes_used(pool));
}

// find: each '(' matched to its ')' in O(log n), as the model scans
static void test_find_matching(void)
{
    model m = { malloc(20000), 0 };
    for (size_t i = 0; i < 20000; i++) m.items[m.n++] = random_char() == 'x' ? 'x' : (rng() % 2 ? '(' : ')');
    brackets t;
    TEST_ASSERT_EQUAL(hwds_ok, brackets_from_items(pool, m.items, m.n, &t));
    for (int k = 0; k < 400; k++)
    {
        const size_t i = rng() % m.n;
        if (m.items[i] != '(') continue;
        // depth before i, then the first place after i where it drops below
        const int before = model_prefix(&m, i).total;
        size_t want = m.n;
        int d = before;
        for (size_t x = i; x < m.n; x++)
        {
            d += m.items[x] == '(' ? 1 : m.items[x] == ')' ? -1 : 0;
            if (x > i && d == before) { want = x; break; }
        }
        // (the first item where the running minimum, from the start, reaches
        // `before` after i: searched over [i, n) as a slice)
        brackets rest;
        TEST_ASSERT_EQUAL(hwds_ok, brackets_slice(pool, t, i + 1, m.n, &rest));
        match_query q = { -1 };
        const size_t at = brackets_find(rest, below, &q, NULL);
        TEST_ASSERT_EQUAL_UINT64(want, at == brackets_count(rest) ? m.n : i + 1 + at);
        brackets_release(pool, rest);
    }
    brackets_release(pool, t);
    free(m.items);
    TEST_ASSERT_EQUAL_UINT64(0, brackets_pool_nodes_used(pool));
}

// a fixed pool too small: hwds_alloc, and nothing changed
static void test_fixed_pool(void)
{
    size_t need;
    TEST_ASSERT_EQUAL(hwds_ok, brackets_pool_init(NULL, 150, 0, NULL, &need));
    void * const buffer = mems_system_alloc(16, need);
    brackets_pool * small;
    TEST_ASSERT_EQUAL(hwds_ok, brackets_pool_init(&small, 150, need, buffer, NULL));
    char items[4000];
    for (int i = 0; i < 4000; i++) items[i] = random_char();
    brackets t;
    TEST_ASSERT_EQUAL(hwds_ok, brackets_from_items(small, items, 100, &t));
    const size_t used = brackets_pool_nodes_used(small);
    brackets big;
    TEST_ASSERT_EQUAL(hwds_alloc, brackets_replace_items(small, t, 10, 10, items, 4000, &big));
    TEST_ASSERT_EQUAL_UINT64(used, brackets_pool_nodes_used(small));
    TEST_ASSERT_TRUE(brackets_check(t));
    brackets_release(small, t);
    TEST_ASSERT_EQUAL_UINT64(0, brackets_pool_nodes_used(small));
    mems_allocator_free(&mems_system_allocator, buffer);
}

int main(void)
{
    UNITY_BEGIN();
    TEST_ASSERT_EQUAL(hwds_ok, brackets_pool_init_alloc(&pool, &mems_system_allocator));
    RUN_TEST(test_random_edits);
    RUN_TEST(test_find_matching);
    RUN_TEST(test_fixed_pool);
    brackets_pool_deinit_alloc(pool, &mems_system_allocator);
    return UNITY_END();
}
