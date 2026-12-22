// animz.h without coroz.h (ANIMZ_COROZ_ENABLED off): a tween run and
// ticked to its end, and stopped
#include "unity.h"
#include "unity_internals.h"

#define ANIMZ_IMPLEMENTATION
#define MEMS_IMPLEMENTATION
#define HWDS_IMPLEMENTATION
#define HWDS_MEMS_ENABLED

#include "animz.h"

static animz_api * api;
static animz_u32 pool;

static void lerp(const animz_size len, const float * const t, const void * const state, void * const output)
{
    const float * const s = (const float *)state;
    float * const o = (float *)output;
    for (animz_size i = 0; i < len; i++) o[i] = s[2u * i] + (s[2u * i + 1u] - s[2u * i]) * t[i];
}

void setUp(void)
{
    TEST_ASSERT_EQUAL(animz_ok, animz_api_init_alloc(&api, ANIMZ_NULL, &mems_system_allocator));
    TEST_ASSERT_EQUAL(animz_ok, animz_register_tween(api, &(animz_tween_pool_options){
        .sample = lerp,
        .input_size = sizeof(float[2]), .input_align = MEMS_ALIGNOF(float[2]),
        .state_size = sizeof(float[2]), .state_align = MEMS_ALIGNOF(float[2]),
        .output_size = sizeof(float), .output_align = MEMS_ALIGNOF(float),
    }, &pool));
}

void tearDown(void)
{
    animz_api_deinit_alloc(api, &mems_system_allocator);
}

static void test_tween_without_coroz(void)
{
    float value = 0.0f;
    animz_u64 id;
    TEST_ASSERT_EQUAL(animz_ok, animz_run_tween(api, &(animz_tween){
        .values = (float[2]){ 10.0f, 20.0f }, .pool_id = pool, .duration = 100, .tag = (animz_u64)&value,
    }, &id));
    animz_tick(api, 50);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 15.0f, value);
    animz_tick(api, 50);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 20.0f, value);
}

static void test_stop_without_coroz(void)
{
    float value = 0.0f;
    animz_u64 id;
    TEST_ASSERT_EQUAL(animz_ok, animz_run_tween(api, &(animz_tween){
        .values = (float[2]){ 0.0f, 100.0f }, .pool_id = pool, .duration = 100, .tag = (animz_u64)&value,
    }, &id));
    animz_tick(api, 25);
    animz_stop(api, id);
    animz_tick(api, 50);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 25.0f, value);
    // stopping one that's gone: nothing
    animz_stop(api, id);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_tween_without_coroz);
    RUN_TEST(test_stop_without_coroz);
    return UNITY_END();
}
