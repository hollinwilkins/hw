#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>

#include "coroz.h"
#include "hw_mems.h"
#include "unity.h"
#include "unity_internals.h"

#define ANIMZ_COROZ_ENABLED

#define ANIMZ_IMPLEMENTATION
#define COROZ_IMPLEMENTATION
#define MEMS_IMPLEMENTATION
#define HWDS_IMPLEMENTATION
#define HWDS_MEMS_ENABLED
#define KB_TEXT_SHAPE_IMPLEMENTATION
#define STB_TRUETYPE_IMPLEMENTATION

#include "animz.h"

#define MINICORO_IMPL

#include "minicoro.h"

#define TOL 1e-6

coroz_api * cz;
animz_api * api;
animz_u32 float_pool_id;

void float_sample(
    const animz_size len,
    const float * const t,
    const void * const state,
    void * const output
)
{
    float * const ofs = (float *)output;

    for (animz_size i = 0; i < len; i++)
    {
        const float cur_t = t[i];
        const float * fs = (float *)state + (2 * i);
        ofs[i] = fs[0] + (fs[1] - fs[0]) * t[i];
    }
}

typedef struct node_complete
{
    animz_bool complete;
    animz_status status;
} node_complete;

static void node_on_complete(
    animz_api * const api,
    const animz_u64 userdata,
    const animz_status status
)
{
    node_complete * const complete = (node_complete *)userdata;
    complete->complete = animz_true;
    complete->status = status;
}

void setUp(void)
{
    ANIMZ_ENSURE(coroz_api_init_alloc(
        &cz,
        COROZ_NULL,
        &mems_system_allocator
    ) == coroz_ok);

    const animz_options options = (animz_options){
        .cz = cz,
    };

    ANIMZ_ENSURE(animz_api_init_alloc(
        &api,
        &options,
        &mems_system_allocator
    ) == animz_ok);

    ANIMZ_ENSURE(animz_register_tween(
        api,
        &(animz_tween_pool_options){
            .input_align = MEMS_ALIGNOF(float[2]),
            .input_size = sizeof(float[2]),
            .output_align = MEMS_ALIGNOF(float),
            .output_size = sizeof(float),
            .state_align = MEMS_ALIGNOF(float[2]),
            .state_size = sizeof(float[2]),
            .sample = float_sample,
        },
        &float_pool_id
    ) == animz_ok);
}

void tearDown(void)
{
    animz_api_deinit_alloc(api, &mems_system_allocator);
    coroz_api_deinit_alloc(cz, &mems_system_allocator);
}

void test_tween_basic()
{
    float value1 = 10.0f;
    animz_u64 tween1;
    ANIMZ_ENSURE(animz_run_tween(
        api,
        &(animz_tween){
            .values = (float[2]){ 10.0f, 20.0f },
            .ease = 0,
            .pool_id = float_pool_id,
            .duration = 100,
            .tag = (animz_u64)&value1,
        },
        &tween1
    ) == animz_ok);

    animz_tick(api, 10);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 11.0f, value1);
    animz_tick(api, 10);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 12.0f, value1);
    animz_tick(api, 80);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 20.0f, value1);
    animz_tick(api, 100);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 20.0f, value1);
}

void test_tween_loop()
{
    float value1 = 10.0f;
    float value2 = 10.0f;
    animz_u64 tween1, tween2;

    ANIMZ_ENSURE(animz_run_tween(
        api,
        &(animz_tween){
            .values = (float[2]){ 10.0f, 20.0f },
            .ease = 0,
            .pool_id = float_pool_id,
            .duration = 100,
            .deadline = 300,
            .tag = (animz_u64)&value1,
            .loops = (animz_u32)-1,
        },
        &tween1
    ) == animz_ok);

    ANIMZ_ENSURE(animz_run_tween(
        api,
        &(animz_tween){
            .values = (float[2]){ 10.0f, 20.0f },
            .ease = 0,
            .pool_id = float_pool_id,
            .duration = 100,
            .tag = (animz_u64)&value2,
            .loops = (animz_u32)-1,
            .pingpong = animz_true,
        },
        &tween2
    ) == animz_ok);

    animz_tick(api, 100);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 10.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 20.0f, value2);
    animz_tick(api, 20);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 12.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 18.0f, value2);
    animz_tick(api, 60);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 18.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 12.0f, value2);
    animz_tick(api, 20);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 10.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 10.0f, value2);
    animz_tick(api, 100);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 20.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 20.0f, value2);
    animz_tick(api, 40);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 20.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 16.0f, value2);
}

void test_node_basic()
{
    float value1 = 10.0f;
    animz_u64 node1;
    node_complete node1_complete = {0};
    ANIMZ_ENSURE(animz_run(
        api,
        &(animz_node){
            .kind = animz_node_kind_tween,
            .data.tween = &(animz_tween){
                .values = (float[2]){ 10.0f, 20.0f },
                .ease = 0,
                .pool_id = float_pool_id,
                .duration = 100,
                .tag = (animz_u64)&value1,
            },
            .on_complete = node_on_complete,
            .userdata = (animz_u64)&node1_complete,
        },
        &node1
    ) == animz_ok);

    animz_tick(api, 10);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 11.0f, value1);
    animz_tick(api, 10);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 12.0f, value1);
    animz_tick(api, 80);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 20.0f, value1);
    animz_tick(api, 100);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 20.0f, value1);
    TEST_ASSERT_TRUE(node1_complete.complete);
    TEST_ASSERT_EQUAL(animz_complete, node1_complete.status);
}

void test_node_sequence()
{
    float value1 = 10.0f;
    float value2 = 10.0f;
    animz_u64 node1;
    node_complete node1_complete = {0};
    ANIMZ_ENSURE(animz_run(
        api,
        &(animz_node){
            .kind = animz_node_kind_sequence,
            .data.list = &(animz_list){
                .len = 2,
                .nodes = (animz_node[]){
                    (animz_node){
                        .kind = animz_node_kind_tween,
                        .data.tween = &(animz_tween){
                            .values = (float[2]){ 10.0f, 20.0f },
                            .ease = 0,
                            .pool_id = float_pool_id,
                            .duration = 100,
                            .tag = (animz_u64)&value1,
                        },
                    },
                    (animz_node){
                        .data.tween = &(animz_tween){
                            .values = (float[2]){ 40.0f, 60.0f },
                            .ease = 0,
                            .pool_id = float_pool_id,
                            .duration = 100,
                            .tag = (animz_u64)&value2,
                        },
                    },
                },
            },
            .on_complete = node_on_complete,
            .userdata = (animz_u64)&node1_complete,
        },
        &node1
    ) == animz_ok);

    animz_tick(api, 10);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 11.0f, value1);
    animz_tick(api, 10);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 12.0f, value1);
    animz_tick(api, 80);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 20.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 40.0f, value2);
    animz_tick(api, 25);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 45.0f, value2);
    animz_tick(api, 25);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 50.0f, value2);
    animz_tick(api, 25);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 55.0f, value2);
    TEST_ASSERT_FALSE(node1_complete.complete);
    TEST_ASSERT_EQUAL(animz_status_init, node1_complete.status);
    animz_tick(api, 25);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 60.0f, value2);
    TEST_ASSERT_TRUE(node1_complete.complete);
    TEST_ASSERT_EQUAL(animz_complete, node1_complete.status);
}

void test_node_sequence_skip()
{
    float value1 = 10.0f;
    float value2 = 10.0f;
    animz_u64 node1;
    node_complete node1_complete = {0};
    ANIMZ_ENSURE(animz_run(
        api,
        &(animz_node){
            .kind = animz_node_kind_sequence,
            .data.list = &(animz_list){
                .len = 2,
                .nodes = (animz_node[]){
                    (animz_node){
                        .kind = animz_node_kind_tween,
                        .data.tween = &(animz_tween){
                            .values = (float[2]){ 10.0f, 20.0f },
                            .ease = 0,
                            .pool_id = float_pool_id,
                            .duration = 100,
                            .tag = (animz_u64)&value1,
                        },
                    },
                    (animz_node){
                        .data.tween = &(animz_tween){
                            .values = (float[2]){ 40.0f, 60.0f },
                            .ease = 0,
                            .pool_id = float_pool_id,
                            .duration = 100,
                            .tag = (animz_u64)&value2,
                        },
                    },
                },
            },
            .on_complete = node_on_complete,
            .userdata = (animz_u64)&node1_complete,
        },
        &node1
    ) == animz_ok);

    TEST_ASSERT_FALSE(node1_complete.complete);
    TEST_ASSERT_EQUAL(animz_status_init, node1_complete.status);
    animz_tick(api, 200);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 20.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 60.0f, value2);
    TEST_ASSERT_TRUE(node1_complete.complete);
    TEST_ASSERT_EQUAL(animz_complete, node1_complete.status);
}

void test_node_sequence_deadline()
{
    float value1 = 10.0f;
    float value2 = 10.0f;
    animz_u64 node1;
    node_complete node1_complete = {0};
    ANIMZ_ENSURE(animz_run(
        api,
        &(animz_node){
            .kind = animz_node_kind_sequence,
            .data.list = &(animz_list){
                .deadline = 150,
                .len = 2,
                .nodes = (animz_node[]){
                    (animz_node){
                        .kind = animz_node_kind_tween,
                        .data.tween = &(animz_tween){
                            .values = (float[2]){ 10.0f, 20.0f },
                            .ease = 0,
                            .pool_id = float_pool_id,
                            .duration = 100,
                            .tag = (animz_u64)&value1,
                        },
                    },
                    (animz_node){
                        .kind = animz_node_kind_tween,
                        .data.tween = &(animz_tween){
                            .values = (float[2]){ 40.0f, 60.0f },
                            .ease = 0,
                            .pool_id = float_pool_id,
                            .duration = 100,
                            .tag = (animz_u64)&value2,
                        },
                    },
                },
            },
            .on_complete = node_on_complete,
            .userdata = (animz_u64)&node1_complete,
        },
        &node1
    ) == animz_ok);

    animz_tick(api, 10);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 11.0f, value1);
    animz_tick(api, 10);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 12.0f, value1);
    animz_tick(api, 80);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 20.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 40.0f, value2);
    TEST_ASSERT_FALSE(node1_complete.complete);
    TEST_ASSERT_EQUAL(animz_status_init, node1_complete.status);
    animz_tick(api, 25);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 45.0f, value2);
    animz_tick(api, 25);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 50.0f, value2);
    TEST_ASSERT_TRUE(node1_complete.complete);
    TEST_ASSERT_EQUAL(animz_complete, node1_complete.status);
    animz_tick(api, 25);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 50.0f, value2);
}

void test_node_sequence_deadline_skip()
{
    float value1 = 10.0f;
    float value2 = 10.0f;
    animz_u64 node1;
    node_complete node1_complete = {0};
    ANIMZ_ENSURE(animz_run(
        api,
        &(animz_node){
            .kind = animz_node_kind_sequence,
            .data.list = &(animz_list){
                .deadline = 150,
                .len = 2,
                .nodes = (animz_node[]){
                    (animz_node){
                        .kind = animz_node_kind_tween,
                        .data.tween = &(animz_tween){
                            .values = (float[2]){ 10.0f, 20.0f },
                            .ease = 0,
                            .pool_id = float_pool_id,
                            .duration = 100,
                            .tag = (animz_u64)&value1,
                        },
                    },
                    (animz_node){
                        .kind = animz_node_kind_tween,
                        .data.tween = &(animz_tween){
                            .values = (float[2]){ 40.0f, 60.0f },
                            .ease = 0,
                            .pool_id = float_pool_id,
                            .duration = 100,
                            .tag = (animz_u64)&value2,
                        },
                    },
                },
            },
            .on_complete = node_on_complete,
            .userdata = (animz_u64)&node1_complete,
        },
        &node1
    ) == animz_ok);

    TEST_ASSERT_FALSE(node1_complete.complete);
    TEST_ASSERT_EQUAL(animz_status_init, node1_complete.status);
    animz_tick(api, 150);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 20.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 50.0f, value2);
    TEST_ASSERT_TRUE(node1_complete.complete);
    TEST_ASSERT_EQUAL(animz_complete, node1_complete.status);
}

void test_node_parallel()
{
    float value1 = 10.0f;
    float value2 = 10.0f;
    animz_u64 node1;
    node_complete complete = {0};
    node_complete node1_complete = {0}, node2_complete = {0};
    ANIMZ_ENSURE(animz_run(
        api,
        &(animz_node){
            .kind = animz_node_kind_parallel,
            .data.list = &(animz_list){
                .len = 2,
                .nodes = (animz_node[]){
                    (animz_node){
                        .kind = animz_node_kind_tween,
                        .data.tween = &(animz_tween){
                            .values = (float[2]){ 10.0f, 20.0f },
                            .ease = 0,
                            .pool_id = float_pool_id,
                            .duration = 100,
                            .tag = (animz_u64)&value1,
                        },
                        .on_complete = node_on_complete,
                        .userdata = (animz_u64)&node1_complete,
                    },
                    (animz_node){
                        .kind = animz_node_kind_tween,
                        .data.tween = &(animz_tween){
                            .values = (float[2]){ 40.0f, 60.0f },
                            .ease = 0,
                            .pool_id = float_pool_id,
                            .duration = 200,
                            .tag = (animz_u64)&value2,
                        },
                        .on_complete = node_on_complete,
                        .userdata = (animz_u64)&node2_complete,
                    },
                },
            },
            .on_complete = node_on_complete,
            .userdata = (animz_u64)&complete,
        },
        &node1
    ) == animz_ok);

    animz_tick(api, 40);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 14.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 44.0f, value2);
    animz_tick(api, 40);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 18.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 48.0f, value2);
    TEST_ASSERT_EQUAL(animz_status_init, node1_complete.status);
    TEST_ASSERT_FALSE(node1_complete.complete);
    animz_tick(api, 40);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 20.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 52.0f, value2);
    TEST_ASSERT_EQUAL(animz_complete, node1_complete.status);
    TEST_ASSERT_TRUE(node1_complete.complete);
    animz_tick(api, 40);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 56.0f, value2);
    TEST_ASSERT_EQUAL(animz_status_init, node2_complete.status);
    TEST_ASSERT_FALSE(node2_complete.complete);
    TEST_ASSERT_EQUAL(animz_status_init, complete.status);
    TEST_ASSERT_FALSE(complete.complete);
    animz_tick(api, 40);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 60.0f, value2);
    TEST_ASSERT_EQUAL(animz_complete, node2_complete.status);
    TEST_ASSERT_TRUE(node2_complete.complete);
    TEST_ASSERT_EQUAL(animz_complete, complete.status);
    TEST_ASSERT_TRUE(complete.complete);
}

void test_node_parallel_deadline()
{
    float value1 = 10.0f;
    float value2 = 10.0f;
    animz_u64 node1;
    node_complete complete = {0};
    node_complete node1_complete = {0}, node2_complete = {0};
    ANIMZ_ENSURE(animz_run(
        api,
        &(animz_node){
            .kind = animz_node_kind_parallel,
            .data.list = &(animz_list){
                .len = 2,
                .nodes = (animz_node[]){
                    (animz_node){
                        .kind = animz_node_kind_tween,
                        .data.tween = &(animz_tween){
                            .values = (float[2]){ 10.0f, 20.0f },
                            .ease = 0,
                            .pool_id = float_pool_id,
                            .duration = 100,
                            .tag = (animz_u64)&value1,
                        },
                        .on_complete = node_on_complete,
                        .userdata = (animz_u64)&node1_complete,
                    },
                    (animz_node){
                        .kind = animz_node_kind_tween,
                        .data.tween = &(animz_tween){
                            .values = (float[2]){ 40.0f, 60.0f },
                            .ease = 0,
                            .pool_id = float_pool_id,
                            .duration = 100,
                            .deadline = 150,
                            .loops = (animz_u32)-1,
                            .tag = (animz_u64)&value2,
                        },
                        .on_complete = node_on_complete,
                        .userdata = (animz_u64)&node2_complete,
                    },
                },
            },
            .on_complete = node_on_complete,
            .userdata = (animz_u64)&complete,
        },
        &node1
    ) == animz_ok);

    animz_tick(api, 50);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 15.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 50.0f, value2);
    TEST_ASSERT_EQUAL(animz_status_init, node1_complete.status);
    TEST_ASSERT_FALSE(node1_complete.complete);
    animz_tick(api, 50);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 20.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 40.0f, value2);
    TEST_ASSERT_EQUAL(animz_complete, node1_complete.status);
    TEST_ASSERT_TRUE(node1_complete.complete);
    TEST_ASSERT_EQUAL(animz_status_init, node2_complete.status);
    TEST_ASSERT_FALSE(node2_complete.complete);
    TEST_ASSERT_EQUAL(animz_status_init, complete.status);
    TEST_ASSERT_FALSE(complete.complete);
    animz_tick(api, 50);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 50.0f, value2);
    TEST_ASSERT_EQUAL(animz_complete, node2_complete.status);
    TEST_ASSERT_TRUE(node2_complete.complete);
    TEST_ASSERT_EQUAL(animz_complete, complete.status);
    TEST_ASSERT_TRUE(complete.complete);
}

void test_node_delay()
{
    animz_u64 node1;
    node_complete node1_complete = {0};
    ANIMZ_ENSURE(animz_run(
        api,
        &(animz_node){
            .kind = animz_node_kind_delay,
            .data.delay = 100,
            .on_complete = node_on_complete,
            .userdata = (animz_u64)&node1_complete,
        },
        &node1
    ) == animz_ok);

    animz_tick(api, 10);
    TEST_ASSERT_EQUAL(animz_status_init, node1_complete.status);
    TEST_ASSERT_FALSE(node1_complete.complete);
    animz_tick(api, 10);
    TEST_ASSERT_EQUAL(animz_status_init, node1_complete.status);
    TEST_ASSERT_FALSE(node1_complete.complete);
    animz_tick(api, 10);
    TEST_ASSERT_EQUAL(animz_status_init, node1_complete.status);
    TEST_ASSERT_FALSE(node1_complete.complete);
    animz_tick(api, 70);
    TEST_ASSERT_EQUAL(animz_complete, node1_complete.status);
    TEST_ASSERT_TRUE(node1_complete.complete);
}

void test_node_delay_sequence()
{
    animz_u64 node1;
    node_complete node1_complete = {0}, node2_complete = {0};
    node_complete complete = {0};
    ANIMZ_ENSURE(animz_run(
        api,
        &(animz_node){
            .kind = animz_node_kind_sequence,
            .data.list = &(animz_list){
                .len = 2,
                .nodes = (animz_node[]){
                    (animz_node){
                        .kind = animz_node_kind_delay,
                        .data.delay = 100,
                        .on_complete = node_on_complete,
                        .userdata = (animz_u64)&node1_complete,
                    },
                    (animz_node){
                        .kind = animz_node_kind_delay,
                        .data.delay = 100,
                        .on_complete = node_on_complete,
                        .userdata = (animz_u64)&node2_complete,
                    },
                },
            },
            .on_complete = node_on_complete,
            .userdata = (animz_u64)&complete,
        },
        &node1
    ) == animz_ok);

    animz_tick(api, 10);
    animz_tick(api, 10);
    animz_tick(api, 10);
    animz_tick(api, 10);
    TEST_ASSERT_EQUAL(animz_status_init, node1_complete.status);
    TEST_ASSERT_FALSE(node1_complete.complete);
    animz_tick(api, 60);
    TEST_ASSERT_EQUAL(animz_complete, node1_complete.status);
    TEST_ASSERT_TRUE(node1_complete.complete);
}

void test_node_mix_sequence()
{
    float value1 = 0.0f, value2 = 0.0f, value3 = 0.0f;
    animz_u64 node1;
    node_complete node1_complete = {0},
        node2_complete = {0},
        node3_complete = {0},
        node4_complete = {0},
        node5_complete = {0};
    node_complete parallel_complete = {0};
    node_complete complete = {0};
    ANIMZ_ENSURE(animz_run(
        api,
        &(animz_node){
            .kind = animz_node_kind_sequence,
            .data.list = &(animz_list){
                .len = 4,
                .nodes = (animz_node[]){
                    (animz_node){
                        .kind = animz_node_kind_delay,
                        .data.delay = 100,
                        .on_complete = node_on_complete,
                        .userdata = (animz_u64)&node1_complete,
                    },
                    (animz_node){
                        .kind = animz_node_kind_tween,
                        .data.tween = &(animz_tween){
                            .values = (float[2]){ 10.0f, 20.0f },
                            .ease = 0,
                            .pool_id = float_pool_id,
                            .duration = 100,
                            .tag = (animz_u64)&value1,
                        },
                        .on_complete = node_on_complete,
                        .userdata = (animz_u64)&node2_complete,
                    },
                    (animz_node){
                        .kind = animz_node_kind_parallel,
                        .data.list = &(animz_list){
                            .len = 2,
                            .nodes = (animz_node[]){
                                (animz_node){
                                    .kind = animz_node_kind_tween,
                                    .data.tween = &(animz_tween){
                                        .values = (float[2]){ 10.0f, 20.0f },
                                        .ease = 0,
                                        .pool_id = float_pool_id,
                                        .duration = 100,
                                        .tag = (animz_u64)&value2,
                                    },
                                    .on_complete = node_on_complete,
                                    .userdata = (animz_u64)&node3_complete,
                                },
                                (animz_node){
                                    .kind = animz_node_kind_tween,
                                    .data.tween = &(animz_tween){
                                        .values = (float[2]){ 40.0f, 60.0f },
                                        .ease = 0,
                                        .pool_id = float_pool_id,
                                        .duration = 100,
                                        .deadline = 150,
                                        .loops = (animz_u32)-1,
                                        .tag = (animz_u64)&value3,
                                        .pingpong = animz_true,
                                    },
                                    .on_complete = node_on_complete,
                                    .userdata = (animz_u64)&node4_complete,
                                },
                            },
                        },
                        .on_complete = node_on_complete,
                        .userdata = (animz_u64)&parallel_complete,
                    },
                    (animz_node){
                        .kind = animz_node_kind_delay,
                        .data.delay = 100,
                        .on_complete = node_on_complete,
                        .userdata = (animz_u64)&node5_complete,
                    },
                },
            },
            .on_complete = node_on_complete,
            .userdata = (animz_u64)&complete,
        },
        &node1
    ) == animz_ok);

    animz_tick(api, 50);
    TEST_ASSERT_EQUAL(animz_status_init, node1_complete.status);
    TEST_ASSERT_FALSE(node1_complete.complete);
    animz_tick(api, 50);
    TEST_ASSERT_EQUAL(animz_complete, node1_complete.status);
    TEST_ASSERT_TRUE(node1_complete.complete);
    animz_tick(api, 50);
    TEST_ASSERT_EQUAL(15.0f, value1);
    TEST_ASSERT_EQUAL(animz_status_init, node2_complete.status);
    TEST_ASSERT_FALSE(node2_complete.complete);
    animz_tick(api, 50);
    TEST_ASSERT_EQUAL(20.0f, value1);
    TEST_ASSERT_EQUAL(animz_complete, node2_complete.status);
    TEST_ASSERT_TRUE(node2_complete.complete);
    animz_tick(api, 50);
    TEST_ASSERT_EQUAL(15.0f, value2);
    TEST_ASSERT_EQUAL(50.0f, value3);
    TEST_ASSERT_EQUAL(animz_status_init, node3_complete.status);
    TEST_ASSERT_FALSE(node3_complete.complete);
    animz_tick(api, 50);
    TEST_ASSERT_EQUAL(animz_complete, node3_complete.status);
    TEST_ASSERT_TRUE(node3_complete.complete);
    TEST_ASSERT_EQUAL(20.0f, value2);
    TEST_ASSERT_EQUAL(60.0f, value3);
    TEST_ASSERT_EQUAL(animz_status_init, node4_complete.status);
    TEST_ASSERT_FALSE(node4_complete.complete);
    TEST_ASSERT_EQUAL(animz_status_init, parallel_complete.status);
    TEST_ASSERT_FALSE(parallel_complete.complete);
    animz_tick(api, 50);
    TEST_ASSERT_EQUAL(animz_complete, node4_complete.status);
    TEST_ASSERT_TRUE(node4_complete.complete);
    TEST_ASSERT_EQUAL(animz_complete, parallel_complete.status);
    TEST_ASSERT_TRUE(parallel_complete.complete);
    TEST_ASSERT_EQUAL(50.0f, value3);
    TEST_ASSERT_EQUAL(animz_status_init, node5_complete.status);
    TEST_ASSERT_FALSE(node5_complete.complete);
    TEST_ASSERT_EQUAL(animz_status_init, complete.status);
    TEST_ASSERT_FALSE(complete.complete);
    animz_tick(api, 100);
    TEST_ASSERT_EQUAL(animz_complete, node5_complete.status);
    TEST_ASSERT_TRUE(node5_complete.complete);
    TEST_ASSERT_EQUAL(animz_complete, complete.status);
    TEST_ASSERT_TRUE(complete.complete);
}

void test_node_stop_parallel()
{
    float value1 = 10.0f;
    float value2 = 10.0f;
    animz_u64 node1;
    node_complete complete = {0};
    node_complete node1_complete = {0}, node2_complete = {0};
    ANIMZ_ENSURE(animz_run(
        api,
        &(animz_node){
            .kind = animz_node_kind_parallel,
            .data.list = &(animz_list){
                .len = 2,
                .nodes = (animz_node[]){
                    (animz_node){
                        .kind = animz_node_kind_tween,
                        .data.tween = &(animz_tween){
                            .values = (float[2]){ 10.0f, 20.0f },
                            .ease = 0,
                            .pool_id = float_pool_id,
                            .duration = 100,
                            .tag = (animz_u64)&value1,
                        },
                        .on_complete = node_on_complete,
                        .userdata = (animz_u64)&node1_complete,
                    },
                    (animz_node){
                        .kind = animz_node_kind_tween,
                        .data.tween = &(animz_tween){
                            .values = (float[2]){ 40.0f, 60.0f },
                            .ease = 0,
                            .pool_id = float_pool_id,
                            .duration = 200,
                            .tag = (animz_u64)&value2,
                        },
                        .on_complete = node_on_complete,
                        .userdata = (animz_u64)&node2_complete,
                    },
                },
            },
            .on_complete = node_on_complete,
            .userdata = (animz_u64)&complete,
        },
        &node1
    ) == animz_ok);

    animz_tick(api, 40);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 14.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 44.0f, value2);
    animz_tick(api, 40);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 18.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 48.0f, value2);
    TEST_ASSERT_EQUAL(animz_status_init, node1_complete.status);
    TEST_ASSERT_FALSE(node1_complete.complete);
    animz_tick(api, 40);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 20.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 52.0f, value2);
    TEST_ASSERT_EQUAL(animz_complete, node1_complete.status);
    TEST_ASSERT_TRUE(node1_complete.complete);
    animz_stop(api, node1);
    animz_tick(api, 40);
    TEST_ASSERT_EQUAL(animz_cancelled, node2_complete.status);
    TEST_ASSERT_TRUE(node2_complete.complete);
    TEST_ASSERT_EQUAL(animz_cancelled, complete.status);
    TEST_ASSERT_TRUE(complete.complete);
    animz_tick(api, 40);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 20.0f, value1);
    TEST_ASSERT_FLOAT_WITHIN(TOL, 52.0f, value2);
}

void test_node_sequence_stop()
{
    float value1 = 10.0f;
    float value2 = 10.0f;
    animz_u64 node1;
    node_complete node1_complete = {0}, node2_complete = {0},
        complete = {0};
    ANIMZ_ENSURE(animz_run(
        api,
        &(animz_node){
            .kind = animz_node_kind_sequence,
            .data.list = &(animz_list){
                .len = 2,
                .nodes = (animz_node[]){
                    (animz_node){
                        .kind = animz_node_kind_tween,
                        .data.tween = &(animz_tween){
                            .values = (float[2]){ 10.0f, 20.0f },
                            .ease = 0,
                            .pool_id = float_pool_id,
                            .duration = 100,
                            .tag = (animz_u64)&value1,
                        },
                        .on_complete = node_on_complete,
                        .userdata = (animz_u64)&node1_complete,
                    },
                    (animz_node){
                        .kind = animz_node_kind_tween,
                        .data.tween = &(animz_tween){
                            .values = (float[2]){ 40.0f, 60.0f },
                            .ease = 0,
                            .pool_id = float_pool_id,
                            .duration = 100,
                            .tag = (animz_u64)&value2,
                        },
                        .on_complete = node_on_complete,
                        .userdata = (animz_u64)&node2_complete,
                    },
                },
            },
            .on_complete = node_on_complete,
            .userdata = (animz_u64)&complete,
        },
        &node1
    ) == animz_ok);

    animz_tick(api, 10);
    animz_tick(api, 10);
    TEST_ASSERT_EQUAL(animz_status_init, node1_complete.status);
    TEST_ASSERT_FALSE(node1_complete.complete);
    animz_tick(api, 80);
    TEST_ASSERT_EQUAL(animz_complete, node1_complete.status);
    TEST_ASSERT_TRUE(node1_complete.complete);
    animz_tick(api, 25);
    animz_tick(api, 25);
    animz_tick(api, 25);
    TEST_ASSERT_EQUAL(animz_status_init, node2_complete.status);
    TEST_ASSERT_FALSE(node2_complete.complete);
    TEST_ASSERT_EQUAL(animz_status_init, complete.status);
    TEST_ASSERT_FALSE(complete.complete);
    animz_stop(api, node1);
    TEST_ASSERT_EQUAL(animz_cancelled, node2_complete.status);
    TEST_ASSERT_TRUE(node2_complete.complete);
    TEST_ASSERT_EQUAL(animz_cancelled, complete.status);
    TEST_ASSERT_TRUE(complete.complete);
}

typedef struct run_coroz_state
{
    node_complete complete;
    float value;
    coroz_bool fiber_complete;
    coroz_status fiber_status;
    animz_u64 instance_id;
} run_coroz_state;

void run_coroz(const coroz_fiber fiber)
{
    run_coroz_state * const state = (run_coroz_state *)coroz_get_userdata();

    animz_spawn(
        api,
        &(animz_node){
            .kind = animz_node_kind_tween,
            .data.tween = &(animz_tween){
                .values = (float[2]){ 10.0f, 20.0f },
                .ease = 0,
                .pool_id = float_pool_id,
                .duration = 100,
                .tag = (animz_u64)&state->value,
            },
            .on_complete = node_on_complete,
            .userdata = (animz_u64)&state->complete,
        },
        &state->instance_id
    );
}

void run_coroz_on_complete(const coroz_fiber fiber, const coroz_u64 userdata, const coroz_status status)
{
    run_coroz_state * const state = (run_coroz_state *)userdata;

    state->fiber_complete = coroz_true;
    state->fiber_status = status;
}

void test_coroz()
{
    run_coroz_state state = {0};

    const coroz_desc desc = (coroz_desc){
        .run = run_coroz,
        .on_complete = run_coroz_on_complete,
        .userdata = (coroz_u64)&state,
    };

    coroz_fiber fiber;
    ANIMZ_ENSURE(coroz_run(cz, &desc, &fiber) == coroz_ok);
    animz_tick(api, 50);
    TEST_ASSERT_EQUAL(15.0f, state.value);
    animz_tick(api, 50);
    TEST_ASSERT_EQUAL(20.0f, state.value);
    TEST_ASSERT_TRUE(state.complete.complete);
    TEST_ASSERT_EQUAL(animz_complete, state.complete.status);
    TEST_ASSERT_TRUE(state.fiber_complete);
    TEST_ASSERT_EQUAL(coroz_complete, state.fiber_status);
}

void test_coroz_cancel_fiber()
{
    run_coroz_state state = {0};

    const coroz_desc desc = (coroz_desc){
        .run = run_coroz,
        .on_complete = run_coroz_on_complete,
        .userdata = (coroz_u64)&state,
    };

    coroz_fiber fiber;
    ANIMZ_ENSURE(coroz_run(cz, &desc, &fiber) == coroz_ok);
    animz_tick(api, 50);
    TEST_ASSERT_EQUAL(15.0f, state.value);
    coroz_cancel_fiber(cz, fiber);
    animz_tick(api, 50);
    TEST_ASSERT_EQUAL(15.0f, state.value);
    TEST_ASSERT_TRUE(state.complete.complete);
    TEST_ASSERT_EQUAL(animz_cancelled, state.complete.status);
    TEST_ASSERT_TRUE(state.fiber_complete);
    TEST_ASSERT_EQUAL(coroz_cancelled, state.fiber_status);
}

void test_coroz_cancel_animation()
{
    run_coroz_state state = {0};

    const coroz_desc desc = (coroz_desc){
        .run = run_coroz,
        .on_complete = run_coroz_on_complete,
        .userdata = (coroz_u64)&state,
    };

    coroz_fiber fiber;
    ANIMZ_ENSURE(coroz_run(cz, &desc, &fiber) == coroz_ok);
    animz_tick(api, 50);
    TEST_ASSERT_EQUAL(15.0f, state.value);
    animz_stop(api, state.instance_id);
    animz_tick(api, 50);
    TEST_ASSERT_EQUAL(15.0f, state.value);
    TEST_ASSERT_TRUE(state.complete.complete);
    TEST_ASSERT_EQUAL(animz_cancelled, state.complete.status);
    TEST_ASSERT_TRUE(state.fiber_complete);
    TEST_ASSERT_EQUAL(coroz_cancelled, state.fiber_status);
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_tween_basic);
    RUN_TEST(test_tween_loop);
    RUN_TEST(test_node_basic);
    RUN_TEST(test_node_sequence);
    RUN_TEST(test_node_sequence_skip);
    RUN_TEST(test_node_sequence_deadline);
    RUN_TEST(test_node_sequence_deadline_skip);
    RUN_TEST(test_node_parallel);
    RUN_TEST(test_node_parallel_deadline);
    RUN_TEST(test_node_delay);
    RUN_TEST(test_node_delay_sequence);
    RUN_TEST(test_node_mix_sequence);
    RUN_TEST(test_node_stop_parallel);
    RUN_TEST(test_coroz);
    RUN_TEST(test_coroz_cancel_fiber);
    RUN_TEST(test_coroz_cancel_animation);
    return UNITY_END();
}
