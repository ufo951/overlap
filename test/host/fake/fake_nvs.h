/* Test controls for the fake NVS (fake_nvs.c).
 *
 * The fake keeps i32 values per namespace in memory. A set is held by its handle until nvs_commit, and
 * fake_nvs_reboot() drops anything not committed, so a test can check that a value survives a power cut.
 * Like the real NVS it refuses keys and namespaces over 15 characters, a get before init, a set on a
 * read-only handle, and leaves the out value untouched when a get fails.
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef FAKE_NVS_H
#define FAKE_NVS_H

#include <setjmp.h>
#include <stdint.h>

#include "nvs.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    esp_err_t init_rc;            /* what nvs_flash_init returns until the next erase (default ESP_OK) */
    esp_err_t init_rc_after_erase;/* what it returns after nvs_flash_erase (default ESP_OK) */
    esp_err_t erase_rc;           /* what nvs_flash_erase returns (default ESP_OK) */
    esp_err_t open_rc;            /* forced nvs_open result, ESP_OK for the normal checks */
    esp_err_t set_rc;             /* forced nvs_set_i32 result, ESP_OK for the normal checks */
    int capacity;                 /* most keys stored in all namespaces, 0 for the default (64) */
    /* counters, for the test to read */
    int inits, erases, opens, gets, sets, commits;
} fake_nvs_t;

extern fake_nvs_t fake_nvs;

/* Empties the flash, closes all handles, clears the settings and counters. */
void fake_nvs_reset(void);
/* A power cut: uncommitted values are lost, handles closed, flash needs nvs_flash_init again. Settings and counters kept. */
void fake_nvs_reboot(void);
/* Put a committed value straight into flash, as if saved by an earlier run. */
void fake_nvs_seed_i32(const char *ns, const char *key, int32_t v);
/* The committed value in flash. Returns 1 if there is one. */
int fake_nvs_peek_i32(const char *ns, const char *key, int32_t *out);

/* A failed ESP_ERROR_CHECK aborts the program, as on the device, unless it happens inside fake_expect_abort:
 * that runs fn(arg) and returns 1 if it hit one (its code in fake_abort_rc), else 0. */
extern esp_err_t fake_abort_rc;
int fake_expect_abort(void (*fn)(void *), void *arg);

#ifdef __cplusplus
}
#endif

#endif
