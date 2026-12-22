#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>

#include "hw_mems.h"
#include "unity.h"
#include "unity_internals.h"

#define COROZ_IMPLEMENTATION
#define MEMS_IMPLEMENTATION
#define HWDS_IMPLEMENTATION
#define HWDS_MEMS_ENABLED
#define MINICORO_IMPL
#define KB_TEXT_SHAPE_IMPLEMENTATION
#define STB_TRUETYPE_IMPLEMENTATION

#include "coroz.h"

coroz_api * api;

typedef struct fiber_complete
{
    coroz_bool complete;
    coroz_status status;
} fiber_complete;

typedef struct run_child_state
{
    fiber_complete complete;
    fiber_complete child_complete;
    coroz_fiber child;
} run_child_state;

void setUp()
{
    COROZ_ENSURE(coroz_api_init_alloc(
        &api,
        COROZ_NULL,
        &mems_system_allocator
    ) == coroz_ok);
}

void tearDown()
{
    // leak detection
    TEST_ASSERT_TRUE(api->fibers.len >= api->fibers.free_len);
    const size_t live = api->fibers.len - api->fibers.free_len;
    TEST_ASSERT_EQUAL(0, api->fibers.len - api->fibers.free_len);
    TEST_ASSERT_EQUAL(0, mems_pool_get_outstanding(&api->links));

    coroz_api_deinit_alloc(api, &mems_system_allocator);
}

void basic_on_complete(const coroz_fiber fiber, const coroz_u64 userdata, const coroz_status status)
{
    fiber_complete * const complete = (fiber_complete *)userdata;
    complete->complete = coroz_true;
    complete->status = status;
}

void child_on_complete(const coroz_fiber fiber, const coroz_u64 userdata, const coroz_status status)
{
    run_child_state * const state = (run_child_state *)userdata;
    state->complete.complete = coroz_true;
    state->complete.status = status;
}

void run_empty(const coroz_fiber fiber)
{
}

void run_cancel_self(const coroz_fiber fiber)
{
    coroz_cancel();
}

void run_yield(const coroz_fiber fiber)
{
    coroz_yield();
}

void run_yield3(const coroz_fiber fiber)
{
    coroz_yield();
    coroz_yield();
    coroz_yield();
}

void run_child(const coroz_fiber fiber)
{
    run_child_state * const state = (run_child_state *)coroz_get_fiber_userdata(api, fiber);

    COROZ_ENSURE(coroz_spawn(
        &(coroz_desc){
            .run = run_empty,
            .on_complete = basic_on_complete,
            .userdata = (coroz_u64)&state->child_complete,
        },
        &state->child
    ) == coroz_ok);
}

void test_basic()
{
    fiber_complete fiber1_complete = {0};
    const coroz_desc desc = (coroz_desc){
        .run = run_empty,
        .on_complete = basic_on_complete,
        .userdata = (coroz_u64)&fiber1_complete,
    };

    coroz_fiber fiber;
    COROZ_ENSURE(coroz_run(api, &desc, &fiber) == coroz_ok);
    coroz_tick(api);

    TEST_ASSERT_TRUE(fiber1_complete.complete);
    TEST_ASSERT_EQUAL(coroz_complete, fiber1_complete.status);
}

void test_child()
{
    run_child_state state = {0};
    const coroz_desc desc = (coroz_desc){
        .run = run_child,
        .on_complete = child_on_complete,
        .userdata = (coroz_u64)&state,
    };

    coroz_fiber fiber;
    COROZ_ENSURE(coroz_run(api, &desc, &fiber) == coroz_ok);

    coroz_tick(api);

    TEST_ASSERT_TRUE(state.complete.complete);
    TEST_ASSERT_EQUAL(coroz_complete, state.complete.status);
    TEST_ASSERT_TRUE(state.child_complete.complete);
    TEST_ASSERT_EQUAL(coroz_complete, state.child_complete.status);
}

typedef struct run_children_state
{
    fiber_complete complete;
    coroz_size children_len;
    fiber_complete * children_completes;
    coroz_fiber * children;
} run_children_state;

void run_children(const coroz_fiber fiber)
{
    run_children_state * const state = (run_children_state *)coroz_get_fiber_userdata(api, fiber);

    for (coroz_size i = 0; i < state->children_len; i++)
    {
        COROZ_ENSURE(coroz_spawn(
            &(coroz_desc){
                .run = run_empty,
                .on_complete = basic_on_complete,
                .userdata = (coroz_u64)(state->children_completes + i),
            },
            state->children + i
        ) == coroz_ok);
    }
}

void children_on_complete(const coroz_fiber fiber, const coroz_u64 userdata, const coroz_status status)
{
    run_children_state * const state = (run_children_state *)userdata;
    state->complete.complete = coroz_true;
    state->complete.status = status;
}

void test_children()
{
    run_children_state state = {0};

    state.children_len = 10;
    state.children_completes = (fiber_complete *)malloc(10 * sizeof(fiber_complete));
    state.children = (coroz_fiber *)malloc(10 * sizeof(coroz_fiber));

    const coroz_desc desc = (coroz_desc){
        .run = run_children,
        .on_complete = children_on_complete,
        .userdata = (coroz_u64)&state,
    };

    coroz_fiber fiber;
    COROZ_ENSURE(coroz_run(api, &desc, &fiber) == coroz_ok);

    coroz_tick(api);

    TEST_ASSERT_TRUE(state.complete.complete);
    TEST_ASSERT_EQUAL(coroz_complete, state.complete.status);

    for (coroz_size i = 0; i < state.children_len; i++)
    {
        TEST_ASSERT_TRUE(state.children_completes[i].complete);
        TEST_ASSERT_EQUAL(coroz_complete, state.children_completes[i].status);
    }
}

typedef struct run_join_state
{
    fiber_complete complete;
    coroz_size join_len;
    fiber_complete * join_completes;
    coroz_fiber * join;
    coroz_status * statuses;
} run_join_state;

void run_join(const coroz_fiber fiber)
{
    run_join_state * const state = (run_join_state *)coroz_get_fiber_userdata(api, fiber);

    for (coroz_size i = 0; i < state->join_len; i++)
    {
        coroz_fiber_run_cb run = ((i % 2 == 0) || i > 5) ?
            run_empty :
            run_cancel_self;

        COROZ_ENSURE(coroz_spawn_daemon(
            &(coroz_desc){
                .run = run,
                .on_complete = basic_on_complete,
                .userdata = (coroz_u64)(state->join_completes + i),
            },
            state->join + i
        ) == coroz_ok);
    }

    coroz_join_n(
        state->join_len,
        state->join,
        state->statuses
    );
}

void join_on_complete(const coroz_fiber fiber, const coroz_u64 userdata, const coroz_status status)
{
    run_join_state * const state = (run_join_state *)userdata;
    state->complete.complete = coroz_true;
    state->complete.status = status;
}

void test_join()
{
    run_join_state state = {0};

    state.join_len = 1;
    state.join_completes = (fiber_complete *)malloc(state.join_len * sizeof(fiber_complete));
    state.join = (coroz_fiber *)malloc(state.join_len * sizeof(coroz_fiber));
    state.statuses = (coroz_status *)malloc(state.join_len * sizeof(coroz_status));

    const coroz_desc desc = (coroz_desc){
        .run = run_join,
        .on_complete = join_on_complete,
        .userdata = (coroz_u64)&state,
    };

    coroz_fiber fiber;
    COROZ_ENSURE(coroz_run(api, &desc, &fiber) == coroz_ok);

    coroz_tick(api);

    TEST_ASSERT_TRUE(state.complete.complete);
    TEST_ASSERT_EQUAL(coroz_complete, state.complete.status);

    for (coroz_size i = 0; i < state.join_len; i++)
    {
        TEST_ASSERT_TRUE(state.join_completes[i].complete);

        if ((i % 2 == 0) || i > 5)
        {
            TEST_ASSERT_EQUAL(coroz_complete, state.join_completes[i].status);
            TEST_ASSERT_EQUAL(coroz_complete, state.statuses[i]);
        }
        else
        {
            TEST_ASSERT_EQUAL(coroz_cancelled, state.join_completes[i].status);
            TEST_ASSERT_EQUAL(coroz_cancelled, state.statuses[i]);
        }
    }
}

typedef struct run_stop_state
{
    fiber_complete complete;
    fiber_complete child_complete;
    coroz_fiber child;
    coroz_bool flag1;
    coroz_bool flag2;
} run_stop_state;

void run_stop(const coroz_fiber fiber)
{
    run_stop_state * const state = (run_stop_state *)coroz_get_userdata();

    COROZ_ENSURE(coroz_spawn(
        &(coroz_desc){
            .run = run_empty,
            .on_complete = basic_on_complete,
            .userdata = (coroz_u64)&state->child_complete,
        },
        &state->child
    ) == coroz_ok);

    state->flag1 = coroz_true;
    coroz_stop();
    state->flag2 = coroz_true;
}

void stop_on_complete(const coroz_fiber fiber, const coroz_u64 userdata, const coroz_status status)
{
    run_stop_state * const state = (run_stop_state *)userdata;
    state->complete.complete = coroz_true;
    state->complete.status = status;
}

void test_stop()
{
    run_stop_state state = {0};
    const coroz_desc desc = (coroz_desc){
        .run = run_stop,
        .on_complete = stop_on_complete,
        .userdata = (coroz_u64)&state,
    };

    coroz_fiber fiber;
    COROZ_ENSURE(coroz_run(api, &desc, &fiber) == coroz_ok);
    coroz_tick(api);

    TEST_ASSERT_TRUE(state.complete.complete);
    TEST_ASSERT_EQUAL(coroz_complete, state.complete.status);
    TEST_ASSERT_TRUE(state.child_complete.complete);
    TEST_ASSERT_EQUAL(coroz_complete, state.child_complete.status);
    TEST_ASSERT_TRUE(state.flag1);
    TEST_ASSERT_FALSE(state.flag2);
}

typedef struct run_cancel_state
{
    fiber_complete complete;
    fiber_complete child_complete;
    coroz_fiber child;
    coroz_bool flag1;
    coroz_bool flag2;
} run_cancel_state;

void run_cancel(const coroz_fiber fiber)
{
    run_cancel_state * const state = (run_cancel_state *)coroz_get_userdata();

    COROZ_ENSURE(coroz_spawn(
        &(coroz_desc){
            .run = run_empty,
            .on_complete = basic_on_complete,
            .userdata = (coroz_u64)&state->child_complete,
        },
        &state->child
    ) == coroz_ok);

    state->flag1 = coroz_true;
    coroz_cancel();
    state->flag2 = coroz_true;
}

void cancel_on_complete(const coroz_fiber fiber, const coroz_u64 userdata, const coroz_status status)
{
    run_cancel_state * const state = (run_cancel_state *)userdata;
    state->complete.complete = coroz_true;
    state->complete.status = status;
}

void test_cancel()
{
    run_cancel_state state = {0};
    const coroz_desc desc = (coroz_desc){
        .run = run_cancel,
        .on_complete = cancel_on_complete,
        .userdata = (coroz_u64)&state,
    };

    coroz_fiber fiber;
    COROZ_ENSURE(coroz_run(api, &desc, &fiber) == coroz_ok);
    coroz_tick(api);

    TEST_ASSERT_TRUE(state.complete.complete);
    TEST_ASSERT_EQUAL(coroz_cancelled, state.complete.status);
    TEST_ASSERT_TRUE(state.child_complete.complete);
    TEST_ASSERT_EQUAL(coroz_cancelled, state.child_complete.status);
    TEST_ASSERT_TRUE(state.flag1);
    TEST_ASSERT_FALSE(state.flag2);
}

void run_cancel_fiber(const coroz_fiber fiber)
{
    run_cancel_state * const state = (run_cancel_state *)coroz_get_userdata();

    COROZ_ENSURE(coroz_spawn(
        &(coroz_desc){
            .run = run_yield,
            .on_complete = basic_on_complete,
            .userdata = (coroz_u64)&state->child_complete,
        },
        &state->child
    ) == coroz_ok);

    state->flag1 = coroz_true;
    coroz_yield();
    state->flag2 = coroz_true;
}

void test_cancel_fiber()
{
    run_cancel_state state = {0};
    const coroz_desc desc = (coroz_desc){
        .run = run_cancel_fiber,
        .on_complete = cancel_on_complete,
        .userdata = (coroz_u64)&state,
    };

    coroz_fiber fiber;
    COROZ_ENSURE(coroz_run(api, &desc, &fiber) == coroz_ok);
    coroz_tick(api);
    COROZ_ENSURE(coroz_cancel_fiber(api, fiber) == coroz_ok);
    coroz_tick(api);

    TEST_ASSERT_TRUE(state.complete.complete);
    TEST_ASSERT_EQUAL(coroz_cancelled, state.complete.status);
    TEST_ASSERT_TRUE(state.child_complete.complete);
    TEST_ASSERT_EQUAL(coroz_cancelled, state.child_complete.status);
    TEST_ASSERT_TRUE(state.flag1);
    TEST_ASSERT_FALSE(state.flag2);
}

void test_resume()
{
    fiber_complete complete = {0};
    const coroz_desc desc = (coroz_desc){
        .run = run_yield3,
        .on_complete = basic_on_complete,
        .userdata = (coroz_u64)&complete,
    };

    coroz_fiber fiber;
    COROZ_ENSURE(coroz_run(api, &desc, &fiber) == coroz_ok);
    coroz_tick(api);

    TEST_ASSERT_FALSE(complete.complete);

    TEST_ASSERT_TRUE(coroz_resume_fiber(api, fiber));
    coroz_tick(api);

    TEST_ASSERT_FALSE(complete.complete);

    TEST_ASSERT_TRUE(coroz_resume_fiber(api, fiber));
    coroz_tick(api);

    TEST_ASSERT_FALSE(complete.complete);

    TEST_ASSERT_TRUE(coroz_resume_fiber(api, fiber));
    coroz_tick(api);

    TEST_ASSERT_TRUE(complete.complete);
    TEST_ASSERT_EQUAL(coroz_complete, complete.status);

    TEST_ASSERT_FALSE(coroz_resume_fiber(api, fiber));
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_basic);
    RUN_TEST(test_child);
    RUN_TEST(test_children);
    RUN_TEST(test_join);
    RUN_TEST(test_stop);
    RUN_TEST(test_cancel);
    RUN_TEST(test_cancel_fiber);
    RUN_TEST(test_resume);
    return UNITY_END();
}
