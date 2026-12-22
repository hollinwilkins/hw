// The few checks hw's tests use, in Unity's names, with no dependency:
// a failed check reports and ends its test; RUN_TEST counts the failures.

#ifndef HW_CHECK_H
#define HW_CHECK_H

#include <math.h>
#include <setjmp.h>
#include <stdio.h>

static jmp_buf check__jump;
static int check__failed;
static int check__run;

#define CHECK__FAIL(...) do { \
    printf("%s:%d: ", __FILE__, __LINE__); \
    printf(__VA_ARGS__); \
    printf("\n"); \
    longjmp(check__jump, 1); \
} while (0)

#define TEST_ASSERT_TRUE(c) do { if (!(c)) CHECK__FAIL("expected %s", #c); } while (0)
#define TEST_ASSERT_EQUAL(e, a) do { \
    const long long check__e = (long long)(e), check__a = (long long)(a); \
    if (check__e != check__a) CHECK__FAIL("expected %lld, was %lld (%s)", check__e, check__a, #a); \
} while (0)
#define TEST_ASSERT_EQUAL_FLOAT(e, a) do { \
    const double check__e = (double)(e), check__a = (double)(a); \
    if (fabs(check__e - check__a) > 1e-4 * (1.0 + fabs(check__e))) CHECK__FAIL("expected %g, was %g (%s)", check__e, check__a, #a); \
} while (0)
#define TEST_ASSERT_EQUAL_PTR(e, a) do { \
    if ((const void *)(e) != (const void *)(a)) CHECK__FAIL("expected %s, was another pointer (%s)", #e, #a); \
} while (0)
#define TEST_ASSERT_NULL(a) TEST_ASSERT_EQUAL_PTR(NULL, a)

#define UNITY_BEGIN() (check__failed = 0, check__run = 0)
#define RUN_TEST(test) do { \
    check__run++; \
    if (setjmp(check__jump) == 0) { test(); printf("%s: ok\n", #test); } \
    else { check__failed++; printf("%s: FAILED\n", #test); } \
} while (0)
#define UNITY_END() (printf("%d tests, %d failed\n", check__run, check__failed), check__failed != 0)

#endif // HW_CHECK_H
