// hw_ds's segment list: runs from an index (segment_iter_init_at), items
// appended in runs (append_runs, append_items) and lists appended to lists
#include "unity.h"
#include "unity_internals.h"

#define MEMS_IMPLEMENTATION
#include "hw_mems.h"

#define HWDS_IMPLEMENTATION
#define HWDS_SEGMENT_LIST_DECLARATION
#define HWDS_SEGMENT_LIST_IMPLEMENTATION
#define HWDS_NAME ints
#define HWDS_ITEM int
#include "hw_ds.h"

void setUp(void) {}
void tearDown(void) {}

// the first segment holds 64 items, each after twice the last's: lengths
// around their bounds (64, 192, 448, 960)
static const hwds_size lens[] = { 0, 1, 2, 63, 64, 65, 100, 191, 192, 193, 447, 448, 449, 959, 960, 961, 2000 };
#define LENS (sizeof(lens) / sizeof(lens[0]))

static ints make(const hwds_size n)
{
    ints list;
    ints_init(&list);
    for (hwds_size i = 0; i < n; i++)
    {
        int * const item = ints_append_alloc(&list, &mems_system_allocator);
        TEST_ASSERT_NOT_NULL(item);
        *item = (int)i;
    }
    return list;
}

static void release(ints * const list)
{
    // (its buffers: one per segment, from the system allocator)
    for (hwds_u8 s = 0; s < list->used_segments; s++)
    {
        if (s == 0 || list->segments[s] != list->segments[s - 1] + ints_capacity_for_segment(s - 1)) free(list->segments[s]);
    }
}

// the runs from index cover [index, len) in order, each inside one segment
static void test_segment_iter_init_at(void)
{
    for (hwds_size l = 0; l < LENS; l++)
    {
        ints list = make(lens[l]);
        for (hwds_size index = 0; index <= lens[l] + 1; index++)
        {
            ints_segment_iter runs;
            ints_segment_iter_init_at(&runs, &list, index);
            hwds_size at = index < lens[l] ? index : lens[l];
            hwds_size len;
            int * items;
            while (ints_segment_iter_next(&runs, &len, &items))
            {
                TEST_ASSERT_TRUE(len > 0);
                TEST_ASSERT_EQUAL_PTR(ints_get(&list, at), items);
                TEST_ASSERT_EQUAL_PTR(ints_get(&list, at + len - 1), items + len - 1);
                for (hwds_size i = 0; i < len; i++) TEST_ASSERT_EQUAL_INT((int)(at + i), items[i]);
                at += len;
            }
            TEST_ASSERT_EQUAL_UINT64(lens[l], at);
        }
        release(&list);
    }
}

// segment_iter_init: the whole list, as before
static void test_segment_iter_init(void)
{
    for (hwds_size l = 0; l < LENS; l++)
    {
        ints list = make(lens[l]);
        ints_segment_iter runs;
        ints_segment_iter_init(&runs, &list);
        hwds_size at = 0, len;
        int * items;
        while (ints_segment_iter_next(&runs, &len, &items))
        {
            TEST_ASSERT_EQUAL_PTR(ints_get(&list, at), items);
            at += len;
        }
        TEST_ASSERT_EQUAL_UINT64(lens[l], at);
        release(&list);
    }
}

// n items copied onto a list of each length, its own items kept
static void test_append_items(void)
{
    int source[2000];
    for (int i = 0; i < 2000; i++) source[i] = 100000 + i;
    for (hwds_size l = 0; l < LENS; l++)
    {
        for (hwds_size m = 0; m < LENS; m++)
        {
            ints list = make(lens[l]);
            TEST_ASSERT_TRUE(ints_append_items_alloc(&list, &mems_system_allocator, lens[m], source));
            TEST_ASSERT_EQUAL_UINT64(lens[l] + lens[m], list.len);
            for (hwds_size i = 0; i < lens[l]; i++) TEST_ASSERT_EQUAL_INT((int)i, *ints_get(&list, i));
            for (hwds_size i = 0; i < lens[m]; i++) TEST_ASSERT_EQUAL_INT(source[i], *ints_get(&list, lens[l] + i));
            release(&list);
        }
    }
}

// append_runs: the new items' runs, filled through them
static void test_append_runs(void)
{
    for (hwds_size l = 0; l < LENS; l++)
    {
        for (hwds_size m = 0; m < LENS; m++)
        {
            ints list = make(lens[l]);
            ints_segment_iter runs;
            TEST_ASSERT_TRUE(ints_append_runs_alloc(&list, &mems_system_allocator, lens[m], &runs));
            hwds_size filled = 0, len;
            int * items;
            while (ints_segment_iter_next(&runs, &len, &items))
            {
                for (hwds_size i = 0; i < len; i++) items[i] = -(int)(filled + i) - 1;
                filled += len;
            }
            TEST_ASSERT_EQUAL_UINT64(lens[m], filled);
            for (hwds_size i = 0; i < lens[l]; i++) TEST_ASSERT_EQUAL_INT((int)i, *ints_get(&list, i));
            for (hwds_size i = 0; i < lens[m]; i++) TEST_ASSERT_EQUAL_INT(-(int)i - 1, *ints_get(&list, lens[l] + i));
            release(&list);
        }
    }
}

// without room: false, the list unchanged
static void test_append_without_room(void)
{
    ints list = make(64);
    ints_segment_iter runs;
    int one = 7;
    TEST_ASSERT_EQUAL_UINT8(1, list.used_segments);
    TEST_ASSERT_FALSE(ints_append_runs(&list, 1, &runs));
    TEST_ASSERT_FALSE(ints_append_items(&list, 1, &one));
    TEST_ASSERT_EQUAL_UINT64(64, list.len);
    TEST_ASSERT_TRUE(ints_append_items(&list, 0, &one));
    TEST_ASSERT_EQUAL_UINT64(64, list.len);
    release(&list);
}

// a list onto a list, and onto itself
static void test_append_list(void)
{
    for (hwds_size l = 0; l < LENS; l++)
    {
        for (hwds_size m = 0; m < LENS; m++)
        {
            ints list = make(lens[l]);
            ints other = make(lens[m]);
            TEST_ASSERT_TRUE(ints_append_list_alloc(&list, &mems_system_allocator, &other));
            TEST_ASSERT_EQUAL_UINT64(lens[l] + lens[m], list.len);
            for (hwds_size i = 0; i < lens[l]; i++) TEST_ASSERT_EQUAL_INT((int)i, *ints_get(&list, i));
            for (hwds_size i = 0; i < lens[m]; i++) TEST_ASSERT_EQUAL_INT((int)i, *ints_get(&list, lens[l] + i));
            release(&list);
            release(&other);
        }
        ints self = make(lens[l]);
        TEST_ASSERT_TRUE(ints_append_list_alloc(&self, &mems_system_allocator, &self));
        TEST_ASSERT_EQUAL_UINT64(2u * lens[l], self.len);
        for (hwds_size i = 0; i < 2u * lens[l]; i++) TEST_ASSERT_EQUAL_INT((int)(i % (lens[l] ? lens[l] : 1)), *ints_get(&self, i));
        release(&self);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_segment_iter_init_at);
    RUN_TEST(test_segment_iter_init);
    RUN_TEST(test_append_items);
    RUN_TEST(test_append_runs);
    RUN_TEST(test_append_without_room);
    RUN_TEST(test_append_list);
    return UNITY_END();
}
