/* Host stand-in for ESP-IDF's nvs_flash.h, backed by fake_nvs.c.
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef NVS_FLASH_H
#define NVS_FLASH_H

#include "nvs.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t nvs_flash_init(void);
esp_err_t nvs_flash_erase(void);

#ifdef __cplusplus
}
#endif

#endif
