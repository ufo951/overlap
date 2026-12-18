/* The gate sensor (gate.h).
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#include "config.h"

#include "gate.h"

#include <string.h>

#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

static const char *TAG = "gate";
static QueueHandle_t q;
static int64_t holdoff_us, last_us = -1000000000LL;

static void IRAM_ATTR on_edge(void *arg) {
    (void)arg;
    int64_t t = esp_timer_get_time();
    if (t - last_us < holdoff_us) return;
    last_us = t;
    BaseType_t woke = pdFALSE;
    xQueueSendFromISR(q, &t, &woke);
    if (woke) portYIELD_FROM_ISR();
}

int gate_init(int gpio, int active_low, int pull, int holdoff_ms) {
    q = xQueueCreate(16, sizeof(int64_t));
    if (gpio < 0) { ESP_LOGI(TAG, "no gate sensor: laps from the console or the demo"); return 0; }
    holdoff_us = (int64_t)holdoff_ms * 1000;
    gpio_config_t c;
    memset(&c, 0, sizeof c);
    c.pin_bit_mask = 1ULL << gpio;
    c.mode = GPIO_MODE_INPUT;
    c.pull_up_en = pull && active_low ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE;
    c.pull_down_en = pull && !active_low ? GPIO_PULLDOWN_ENABLE : GPIO_PULLDOWN_DISABLE;
    c.intr_type = active_low ? GPIO_INTR_NEGEDGE : GPIO_INTR_POSEDGE;
    esp_err_t e = gpio_config(&c);
    if (e == ESP_OK) {
        e = gpio_install_isr_service(0);
        if (e == ESP_ERR_INVALID_STATE) e = ESP_OK;   /* already installed */
    }
    if (e == ESP_OK) e = gpio_isr_handler_add((gpio_num_t)gpio, on_edge, NULL);
    if (e != ESP_OK) { ESP_LOGE(TAG, "GPIO %d: %s", gpio, esp_err_to_name(e)); return -1; }
    ESP_LOGI(TAG, "gate on GPIO %d, active %s, holdoff %d ms", gpio, active_low ? "low" : "high", holdoff_ms);
    return 0;
}

int gate_take(int64_t *t_ms) {
    int64_t us;
    if (!q || xQueueReceive(q, &us, 0) != pdTRUE) return 0;
    *t_ms = us / 1000;
    return 1;
}
