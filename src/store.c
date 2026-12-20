/* Persisted values in NVS (store.h).
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#include "store.h"

#include "esp_err.h"
#include "nvs.h"
#include "nvs_flash.h"

static nvs_handle_t nvs;

int store_open(const char *ns) {
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        e = nvs_flash_init();
    }
    ESP_ERROR_CHECK(e);
    if (nvs_open(ns, NVS_READWRITE, &nvs) != ESP_OK) nvs = 0;
    return nvs != 0;
}

int32_t store_i32(const char *key) {
    int32_t v = 0;
    if (nvs) nvs_get_i32(nvs, key, &v);
    return v;
}

void store_put_i32(const char *key, int32_t v) {
    if (!nvs) return;
    nvs_set_i32(nvs, key, v);
    nvs_commit(nvs);
}
