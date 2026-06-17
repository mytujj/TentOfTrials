#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <time.h>

#include "../include/buddy.h"

#define MAX_TESTS 64
#define TEST_NAME_MAX 128

typedef struct {
    const char *name;
    int (*func)(void);
    int failed;
    double duration_ms;
} test_case_t;

static test_case_t tests[MAX_TESTS];
static int test_count = 0;
static int tests_passed = 0;
static int tests_failed = 0;

static jmp_buf assert_jmp;
static int assert_failed = 0;
static char assert_msg[1024];

#define TEST(test_id) \
    static int test_##test_id(void); \
    __attribute__((constructor)) static void register_##test_id(void) { \
        if (test_count < MAX_TESTS) { \
            tests[test_count].name = #test_id; \
            tests[test_count].func = test_##test_id; \
            tests[test_count].failed = 0; \
            test_count++; \
        } \
    } \
    static int test_##test_id(void)

#define ASSERT(cond, msg, ...) do { \
    if (!(cond)) { \
        snprintf(assert_msg, sizeof(assert_msg), "ASSERT FAILED: " msg, ##__VA_ARGS__); \
        assert_failed = 1; \
        longjmp(assert_jmp, 1); \
    } \
} while(0)

#define ASSERT_EQ(a, b, msg, ...) ASSERT((a) == (b), "Expected " msg, ##__VA_ARGS__)
#define ASSERT_NOT_NULL(ptr) ASSERT((ptr) != NULL, "Expected non-NULL pointer")
#define ASSERT_NULL(ptr) ASSERT((ptr) == NULL, "Expected NULL pointer")

static double get_time_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1000000.0;
}

static int run_all_tests(void)
{
    printf("\n");
    printf("========================================\n");
    printf("  BUDDY ALLOCATOR TEST SUITE\n");
    printf("========================================\n\n");

    for (int i = 0; i < test_count; i++) {
        test_case_t *test = &tests[i];
        printf("  [%2d/%2d] %-45s ", i + 1, test_count, test->name);

        double start = get_time_ms();
        assert_failed = 0;

        if (setjmp(assert_jmp) == 0) {
            int result = test->func();
            if (result == 0) {
                tests_passed++;
                printf("PASS (%.1fms)\n", get_time_ms() - start);
            } else {
                tests_failed++;
                test->failed = 1;
                printf("FAIL (ret %d)\n", result);
            }
        } else {
            tests_failed++;
            test->failed = 1;
            printf("FAIL (%.1fms)\n", get_time_ms() - start);
            printf("         %s\n", assert_msg);
        }
    }

    printf("\n");
    printf("========================================\n");
    printf("  RESULTS: %d passed, %d failed out of %d\n",
           tests_passed, tests_failed, test_count);
    printf("========================================\n\n");

    return tests_failed;
}

static buddy_t *test_buddy = NULL;

static int setup(void)
{
    test_buddy = buddy_create(1024 * 1024);
    if (!test_buddy) {
        printf("FAILED: buddy_create returned NULL\n");
        return -1;
    }
    return 0;
}

static int teardown(void)
{
    if (test_buddy) {
        buddy_destroy(test_buddy);
        test_buddy = NULL;
    }
    return 0;
}

TEST(test_buddy_create)
{
    buddy_t *b = buddy_create(4096);
    ASSERT_NOT_NULL(b);
    buddy_stats_t stats = buddy_get_stats(b);
    ASSERT_EQ(stats.total_size, 4096U, "total_size should be 4096");
    ASSERT_EQ(stats.free_size, 4096U, "free_size should be 4096");
    ASSERT_EQ(stats.allocated_size, 0U, "allocated_size should be 0");
    buddy_destroy(b);
    return 0;
}

TEST(test_buddy_create_default)
{
    buddy_t *b = buddy_create(0);
    ASSERT_NOT_NULL(b);
    buddy_stats_t stats = buddy_get_stats(b);
    ASSERT(stats.total_size > 0, "default pool should have positive size");
    ASSERT_EQ(stats.free_size, stats.total_size, "free should equal total");
    buddy_destroy(b);
    return 0;
}

TEST(test_buddy_alloc_small)
{
    void *p = buddy_alloc(test_buddy, 16);
    ASSERT_NOT_NULL(p);
    memset(p, 0xAB, 16);
    buddy_stats_t stats = buddy_get_stats(test_buddy);
    ASSERT_EQ(stats.alloc_count, 1U, "should have 1 allocation");
    buddy_free(test_buddy, p);
    stats = buddy_get_stats(test_buddy);
    ASSERT_EQ(stats.free_count, 1U, "should have 1 free");
    return 0;
}

TEST(test_buddy_alloc_large)
{
    void *p = buddy_alloc(test_buddy, 512 * 1024);
    ASSERT_NOT_NULL(p);
    memset(p, 0x42, 512 * 1024);
    buddy_stats_t stats = buddy_get_stats(test_buddy);
    ASSERT(stats.allocated_size >= 512 * 1024,
           "allocated should be at least 512KB");
    buddy_free(test_buddy, p);
    return 0;
}

TEST(test_buddy_alloc_multiple_free_reuse)
{
    void *a = buddy_alloc(test_buddy, 64);
    void *b = buddy_alloc(test_buddy, 64);
    void *c = buddy_alloc(test_buddy, 64);
    ASSERT_NOT_NULL(a);
    ASSERT_NOT_NULL(b);
    ASSERT_NOT_NULL(c);
    ASSERT(a != b, "a != b");
    ASSERT(b != c, "b != c");
    buddy_free(test_buddy, b);
    void *d = buddy_alloc(test_buddy, 64);
    ASSERT_NOT_NULL(d);
    buddy_free(test_buddy, a);
    buddy_free(test_buddy, c);
    buddy_free(test_buddy, d);
    buddy_stats_t stats = buddy_get_stats(test_buddy);
    ASSERT_EQ(stats.free_size, stats.total_size,
              "all memory should be freed");
    return 0;
}

TEST(test_buddy_coalesce)
{
    void *a = buddy_alloc(test_buddy, 64);
    void *b = buddy_alloc(test_buddy, 64);
    ASSERT_NOT_NULL(a);
    ASSERT_NOT_NULL(b);
    buddy_free(test_buddy, a);
    buddy_free(test_buddy, b);
    buddy_stats_t stats = buddy_get_stats(test_buddy);
    ASSERT_EQ(stats.free_size, stats.total_size,
              "buddies should coalesce to full free");
    return 0;
}

TEST(test_buddy_alloc_zero)
{
    void *p = buddy_alloc(test_buddy, 0);
    ASSERT_NULL(p);
    return 0;
}

TEST(test_buddy_alloc_too_large)
{
    void *p = buddy_alloc(test_buddy, 1024 * 1024 * 2);
    ASSERT_NULL(p);
    return 0;
}

TEST(test_buddy_calloc)
{
    void *p = buddy_calloc(test_buddy, 10, 32);
    ASSERT_NOT_NULL(p);
    unsigned char *bytes = (unsigned char *)p;
    for (int i = 0; i < 320; i++) {
        ASSERT_EQ(bytes[i], 0, "calloc should zero memory (byte %d)", i);
    }
    buddy_free(test_buddy, p);
    return 0;
}

TEST(test_buddy_free_null)
{
    buddy_free(test_buddy, NULL);
    return 0;
}

TEST(test_buddy_free_invalid_ptr)
{
    char fake;
    buddy_free(test_buddy, &fake);
    return 0;
}

TEST(test_buddy_double_free)
{
    void *p = buddy_alloc(test_buddy, 32);
    ASSERT_NOT_NULL(p);
    buddy_free(test_buddy, p);
    buddy_free(test_buddy, p);
    return 0;
}

TEST(test_buddy_stats_consistency)
{
    buddy_stats_t before = buddy_get_stats(test_buddy);
    size_t total_before = before.total_size;
    size_t free_before = before.free_size;

    void *p = buddy_alloc(test_buddy, 128);
    ASSERT_NOT_NULL(p);

    buddy_stats_t mid = buddy_get_stats(test_buddy);
    ASSERT(mid.allocated_size > 0, "allocated should be > 0 after alloc");
    ASSERT(mid.alloc_count == before.alloc_count + 1,
           "alloc_count should increase");

    buddy_free(test_buddy, p);

    buddy_stats_t after = buddy_get_stats(test_buddy);
    ASSERT_EQ(after.total_size, total_before, "total_size should be unchanged");
    ASSERT_EQ(after.free_size, free_before,
              "free_size should return to original");
    return 0;
}

TEST(test_buddy_many_small_allocs)
{
    void *ptrs[256];
    for (int i = 0; i < 256; i++) {
        ptrs[i] = buddy_alloc(test_buddy, 8);
        ASSERT_NOT_NULL(ptrs[i]);
    }
    for (int i = 0; i < 256; i++) {
        buddy_free(test_buddy, ptrs[i]);
    }
    buddy_stats_t stats = buddy_get_stats(test_buddy);
    ASSERT_EQ(stats.free_size, stats.total_size,
              "all memory should be reclaimed");
    return 0;
}

TEST(test_buddy_fragmentation)
{
    void *ptrs[64];
    for (int i = 0; i < 64; i++) {
        ptrs[i] = buddy_alloc(test_buddy, 256);
        ASSERT_NOT_NULL(ptrs[i]);
    }
    for (int i = 0; i < 64; i += 2) {
        buddy_free(test_buddy, ptrs[i]);
    }
    buddy_stats_t stats = buddy_get_stats(test_buddy);
    ASSERT(stats.fragmentation_percent > 0,
           "fragmentation should be > 0 after freeing every other block");
    ASSERT(stats.largest_free_block < stats.total_size,
           "largest free should be less than total after fragmentation");
    for (int i = 1; i < 64; i += 2) {
        buddy_free(test_buddy, ptrs[i]);
    }
    stats = buddy_get_stats(test_buddy);
    ASSERT_EQ(stats.free_size, stats.total_size,
              "all memory should be reclaimed after full free");
    return 0;
}

int main(void)
{
    printf("Buddy Allocator Test Suite\n");

    if (setup() != 0) {
        return 1;
    }

    int result = run_all_tests();

    if (teardown() != 0) {
        return 1;
    }

    return result;
}
