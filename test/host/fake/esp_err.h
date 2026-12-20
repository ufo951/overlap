/* Host stand-in for ESP-IDF's esp_err.h: only what the host-tested sources use.
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef ESP_ERR_H
#define ESP_ERR_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int esp_err_t;

#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_NO_MEM 0x101
#define ESP_ERR_INVALID_ARG 0x102
#define ESP_ERR_INVALID_STATE 0x103

const char *esp_err_to_name(esp_err_t e);

/* As on the device, a failed ESP_ERROR_CHECK aborts; a test can catch it with FAKE_EXPECT_ABORT (fake_nvs.h). */
void fake_error_check_failed(esp_err_t e, const char *expr, const char *file, int line);
#define ESP_ERROR_CHECK(x)                                                    \
    do {                                                                      \
        esp_err_t err_rc_ = (x);                                              \
        if (err_rc_ != ESP_OK) fake_error_check_failed(err_rc_, #x, __FILE__, __LINE__); \
    } while (0)

#ifdef __cplusplus
}
#endif

#endif
