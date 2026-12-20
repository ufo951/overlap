/* A tiny test harness for the host tests: checks that report and carry on, and random values from a seed.
 * The seed is printed on every run; pass it as the first argument to repeat a run exactly.
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef CHECK_H
#define CHECK_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static int check_failed, check_total;
static uint32_t check_rng;

#define CHECK(cond)                                                                   \
    do {                                                                              \
        check_total++;                                                                \
        if (!(cond)) {                                                                \
            check_failed++;                                                           \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                  \
        }                                                                             \
    } while (0)

#define CHECK_EQ(got, want)                                                           \
    do {                                                                              \
        long long g_ = (long long)(got), w_ = (long long)(want);                      \
        check_total++;                                                                \
        if (g_ != w_) {                                                               \
            check_failed++;                                                           \
            printf("  FAIL %s:%d: %s is %lld, want %lld\n", __FILE__, __LINE__, #got, g_, w_); \
        }                                                                             \
    } while (0)

#define RUN(test)                                                                     \
    do {                                                                              \
        int before_ = check_failed;                                                   \
        test();                                                                       \
        printf("%s %s\n", check_failed == before_ ? "ok  " : "FAIL", #test);          \
    } while (0)

/* xorshift32: the same numbers from the same seed on any compiler */
static uint32_t rand_u32(void) {
    uint32_t x = check_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return check_rng = x;
}

static int32_t rand_i32(void) { return (int32_t)rand_u32(); }

/* in [lo, hi] */
static int32_t rand_range(int32_t lo, int32_t hi) {
    return (int32_t)(lo + (int64_t)(rand_u32() % (uint32_t)((int64_t)hi - lo + 1)));
}

static void check_begin(int argc, char **argv) {
    uint32_t seed = argc > 1 ? (uint32_t)strtoul(argv[1], NULL, 0) : (uint32_t)time(NULL);
    if (!seed) seed = 1;
    check_rng = seed;
    printf("%s, seed %lu\n", argv[0], (unsigned long)seed);
}

static int check_end(void) {
    printf("%d checks, %d failed\n", check_total, check_failed);
    return check_failed ? 1 : 0;
}

#endif
