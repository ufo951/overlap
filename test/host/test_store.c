/* Host tests for src/store.c against the fake NVS.
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#include <string.h>

#include "check.h"
#include "fake_nvs.h"
#include "store.h"

#define NS "overlap"

/* A fresh device: empty flash, store opened as overlap_setup() does. */
static void fresh(void) {
    fake_nvs_reset();
    store_open(NS);
}

/* A power cut and restart, with the store opened again. */
static void reboot(void) {
    fake_nvs_reboot();
    store_open(NS);
}

static void test_empty_store_reads_zero(void) {
    fresh();
    CHECK_EQ(store_i32("pb1"), 0);
    CHECK_EQ(store_i32("pack"), 0);
}

static void test_reads_value_from_earlier_run(void) {
    int32_t v = rand_i32();
    fake_nvs_reset();
    fake_nvs_seed_i32(NS, "pb1", v);
    store_open(NS);
    CHECK_EQ(store_i32("pb1"), v);
    CHECK_EQ(store_i32("pb5"), 0);
}

static void test_put_then_read(void) {
    fresh();
    for (int i = 0; i < 100; i++) {
        int32_t v = rand_i32();
        store_put_i32("pb1", v);
        CHECK_EQ(store_i32("pb1"), v);
    }
}

static void test_extremes(void) {
    fresh();
    store_put_i32("lo", INT32_MIN);
    store_put_i32("hi", INT32_MAX);
    store_put_i32("zero", 0);
    store_put_i32("neg", -1);
    CHECK_EQ(store_i32("lo"), INT32_MIN);
    CHECK_EQ(store_i32("hi"), INT32_MAX);
    CHECK_EQ(store_i32("zero"), 0);
    CHECK_EQ(store_i32("neg"), -1);
}

static void test_put_survives_power_cut(void) {
    int32_t pb = rand_range(1, 600000), pack = rand_range(0, 9999);
    fresh();
    store_put_i32("pb1", pb);
    store_put_i32("pack", pack);
    reboot();
    CHECK_EQ(store_i32("pb1"), pb);
    CHECK_EQ(store_i32("pack"), pack);
    int32_t got = 0;
    CHECK(fake_nvs_peek_i32(NS, "pb1", &got));
    CHECK_EQ(got, pb);
}

static void test_each_put_commits(void) {
    fresh();
    store_put_i32("pb1", 1);
    store_put_i32("pb5", 2);
    CHECK_EQ(fake_nvs.sets, 2);
    CHECK_EQ(fake_nvs.commits, 2);
}

static void test_keys_are_separate(void) {
    int32_t a = rand_i32(), b = rand_i32(), c = rand_i32();
    fresh();
    store_put_i32("pb1", a);
    store_put_i32("pb5", b);
    store_put_i32("pack", c);
    CHECK_EQ(store_i32("pb1"), a);
    CHECK_EQ(store_i32("pb5"), b);
    CHECK_EQ(store_i32("pack"), c);
}

static void test_pack_counter_over_restarts(void) {
    /* what main.cpp does: read the counter at boot, ++ and save it on each race start */
    int starts = rand_range(1, 50);
    fresh();
    for (int i = 0; i < starts; i++) {
        int32_t pack_no = store_i32("pack");
        store_put_i32("pack", ++pack_no);
        reboot();
    }
    CHECK_EQ(store_i32("pack"), starts);
}

static void test_open_fails_reads_zero_writes_nothing(void) {
    fake_nvs_reset();
    fake_nvs_seed_i32(NS, "pb1", 1234);
    fake_nvs.open_rc = ESP_ERR_NO_MEM;
    CHECK_EQ(store_open(NS), 0);
    CHECK_EQ(store_i32("pb1"), 0);
    store_put_i32("pb1", 99);
    CHECK_EQ(fake_nvs.sets, 0);
    int32_t got = 0;
    CHECK(fake_nvs_peek_i32(NS, "pb1", &got));
    CHECK_EQ(got, 1234);
}

static void test_full_flash_is_erased_at_open(void) {
    fake_nvs_reset();
    fake_nvs_seed_i32(NS, "pb1", 1234);
    fake_nvs.init_rc = ESP_ERR_NVS_NO_FREE_PAGES;
    CHECK_EQ(store_open(NS), 1);
    CHECK_EQ(fake_nvs.erases, 1);
    CHECK_EQ(fake_nvs.inits, 2);
    CHECK_EQ(store_i32("pb1"), 0); /* erased: the old PB is gone */
}

static void test_new_nvs_version_is_erased_at_open(void) {
    fake_nvs_reset();
    fake_nvs.init_rc = ESP_ERR_NVS_NEW_VERSION_FOUND;
    CHECK_EQ(store_open(NS), 1);
    CHECK_EQ(fake_nvs.erases, 1);
}

static void open_ns(void *arg) { store_open((const char *)arg); }

static void test_init_failure_aborts(void) {
    fake_nvs_reset();
    fake_nvs.init_rc = ESP_FAIL;
    CHECK(fake_expect_abort(open_ns, NS));
    CHECK_EQ(fake_abort_rc, ESP_FAIL);
    CHECK_EQ(fake_nvs.erases, 0);

    fake_nvs_reset();
    fake_nvs.init_rc = ESP_ERR_NVS_NO_FREE_PAGES;
    fake_nvs.init_rc_after_erase = ESP_FAIL;
    CHECK(fake_expect_abort(open_ns, NS));
    CHECK_EQ(fake_abort_rc, ESP_FAIL);

    fake_nvs_reset();
    fake_nvs.init_rc = ESP_ERR_NVS_NO_FREE_PAGES;
    fake_nvs.erase_rc = ESP_FAIL;
    CHECK(fake_expect_abort(open_ns, NS));
    CHECK_EQ(fake_abort_rc, ESP_FAIL);
}

static void test_failed_set_keeps_old_value(void) {
    fresh();
    store_put_i32("pb1", 500);
    fake_nvs.set_rc = ESP_ERR_NVS_NOT_ENOUGH_SPACE;
    store_put_i32("pb1", 400);
    CHECK_EQ(store_i32("pb1"), 500);
}

static void test_series_keys_fit_nvs(void) {
    /* main.cpp saves the series PB as "pb%d" for series_n up to RACE_MAX_SERIES (10) */
    fresh();
    for (int n = 1; n <= 10; n++) {
        char key[16];
        int32_t v = rand_range(1, 600000);
        snprintf(key, sizeof key, "pb%d", n);
        store_put_i32(key, v);
        CHECK_EQ(store_i32(key), v);
    }
}

static void test_too_long_key_is_not_saved(void) {
    fresh();
    store_put_i32("a_key_of_16_char", 7); /* NVS keys are at most 15 characters */
    CHECK_EQ(store_i32("a_key_of_16_char"), 0);
}

int main(int argc, char **argv) {
    check_begin(argc, argv);
    RUN(test_empty_store_reads_zero);
    RUN(test_reads_value_from_earlier_run);
    RUN(test_put_then_read);
    RUN(test_extremes);
    RUN(test_put_survives_power_cut);
    RUN(test_each_put_commits);
    RUN(test_keys_are_separate);
    RUN(test_pack_counter_over_restarts);
    RUN(test_open_fails_reads_zero_writes_nothing);
    RUN(test_full_flash_is_erased_at_open);
    RUN(test_new_nvs_version_is_erased_at_open);
    RUN(test_init_failure_aborts);
    RUN(test_failed_set_keeps_old_value);
    RUN(test_series_keys_fit_nvs);
    RUN(test_too_long_key_is_not_saved);
    return check_end();
}
