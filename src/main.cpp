/* OverLap gate: an ESP32 lap timer that feeds the overlap goggle mod over Wi-Fi, in the phone's place.
 * A gate sensor on a GPIO times the laps; the race runs here (race.c) and goes to the goggles as OLP1 (olp_tx.c,
 * ../../PROTOCOL.md): every change at once, and a heartbeat every second.
 * Builds as C (ESP-IDF) or C++ (copied into an Arduino sketch as main.cpp); settings in config.h.
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#include "config.h"

#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "lwip/inet.h"
#include "nvs.h"
#include "nvs_flash.h"

#include "app.h"
#include "gate.h"
#include "link.h"
#include "olp_tx.h"
#include "race.h"

#define VERSION "0.1.0"
#define TICK_MS 10
#define HEARTBEAT_MS 1000
#define LOOK_EVERY_MS 5000
#define LONG_PRESS_MS 1500

static const char *TAG = "overlap";

const char *overlap_version(void) { return VERSION; }

static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }

static uint32_t new_sid(void) {
    uint32_t s;
    do s = esp_random(); while (!s);
    return s;
}

/* ESP_ERR_INVALID_STATE: already done (Arduino's core may have) */
static void check_init(esp_err_t e, const char *what) {
    if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "%s: %s", what, esp_err_to_name(e));
        ESP_ERROR_CHECK(e);
    }
}

/* ---- persisted: PBs and the pack counter ---- */

static nvs_handle_t nvs;

static int32_t nvs_i32(const char *key) {
    int32_t v = 0;
    if (nvs) nvs_get_i32(nvs, key, &v);
    return v;
}

static void nvs_put_i32(const char *key, int32_t v) {
    if (!nvs) return;
    nvs_set_i32(nvs, key, v);
    nvs_commit(nvs);
}

/* ---- Wi-Fi: set from the event task, applied by the loop ---- */

static volatile uint32_t net_gen, net_gw, net_bc;
static volatile int net_ok;

static void net_changed(void) { net_gen = net_gen + 1; }

static void on_wifi(void *arg, esp_event_base_t base, int32_t id, void *data) {
    (void)arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) esp_wifi_connect();
    else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        if (net_ok) ESP_LOGW(TAG, "Wi-Fi lost: reconnecting");
        net_ok = 0;
        net_changed();
        esp_wifi_connect();
    }
    else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *e = (const ip_event_got_ip_t *)data;
        uint32_t ip = ntohl(e->ip_info.ip.addr), mask = ntohl(e->ip_info.netmask.addr);
        net_gw = ntohl(e->ip_info.gw.addr);
        net_bc = (ip & mask) | ~mask;
        net_ok = 1;
        net_changed();
        ESP_LOGI(TAG, "on Wi-Fi as " IPSTR ", gateway " IPSTR, IP2STR(&e->ip_info.ip), IP2STR(&e->ip_info.gw));
    }
    else if (base == IP_EVENT && id == IP_EVENT_AP_STAIPASSIGNED) {
        const ip_event_ap_staipassigned_t *e = (const ip_event_ap_staipassigned_t *)data;
        net_gw = ntohl(e->ip.addr);           /* the goggles, most likely: hello them directly */
        net_bc = ntohl(inet_addr("192.168.4.255"));
        net_ok = 1;
        net_changed();
        ESP_LOGI(TAG, "a station joined: " IPSTR, IP2STR(&e->ip));
    }
}

static void wifi_start(void) {
    check_init(esp_netif_init(), "netif");
    check_init(esp_event_loop_create_default(), "event loop");
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, ESP_EVENT_ANY_ID, on_wifi, NULL));
    wifi_config_t c;
    memset(&c, 0, sizeof c);
#if OVL_WIFI_AP
    esp_netif_create_default_wifi_ap();
    snprintf((char *)c.ap.ssid, sizeof c.ap.ssid, "%s", OVL_WIFI_SSID);
    c.ap.ssid_len = (uint8_t)strlen((char *)c.ap.ssid);
    snprintf((char *)c.ap.password, sizeof c.ap.password, "%s", OVL_WIFI_PASSWORD);
    c.ap.authmode = c.ap.password[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    c.ap.channel = OVL_WIFI_CHANNEL;
    c.ap.max_connection = 4;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &c));
    ESP_LOGI(TAG, "access point \"%s\" on 192.168.4.1: join the goggles to it (Network → Mode → join)", OVL_WIFI_SSID);
    net_bc = ntohl(inet_addr("192.168.4.255"));
    net_ok = 1;
    net_changed();
#else
    esp_netif_create_default_wifi_sta();
    snprintf((char *)c.sta.ssid, sizeof c.sta.ssid, "%s", OVL_WIFI_SSID);
    snprintf((char *)c.sta.password, sizeof c.sta.password, "%s", OVL_WIFI_PASSWORD);
    c.sta.threshold.authmode = c.sta.password[0] ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &c));
    ESP_LOGI(TAG, "joining \"%s\"", OVL_WIFI_SSID);
#endif
    ESP_ERROR_CHECK(esp_wifi_start());
    esp_wifi_set_ps(WIFI_PS_NONE);            /* a lap should reach the goggles now, not at the next DTIM */
}

/* ---- console keys: from stdin (ESP-IDF) or Serial (arduino.cpp) ---- */

static QueueHandle_t keys;

void overlap_key(char k) {
    if (keys) xQueueSend(keys, &k, 0);
}

#ifndef ARDUINO
static void console_task(void *arg) {
    (void)arg;
    setvbuf(stdin, NULL, _IONBF, 0);
    for (;;) {
        int c = getchar();
        if (c == EOF) { clearerr(stdin); vTaskDelay(pdMS_TO_TICKS(20)); continue; }
        overlap_key((char)c);
    }
}
#endif

/* ---- the button: short press start/stop, long press close/open the race screen ---- */

typedef enum { BTN_NONE, BTN_SHORT, BTN_LONG } btn_event;

static btn_event button_poll(int64_t now) {
#if OVL_BUTTON_GPIO >= 0
    static int64_t down_at = -1, raw_at;
    static int long_sent, stable, last_raw;
    int raw = gpio_get_level((gpio_num_t)OVL_BUTTON_GPIO) == 0;
    if (raw != last_raw) { last_raw = raw; raw_at = now; }
    if (now - raw_at < 30 || raw == stable) {
        if (stable && !long_sent && down_at >= 0 && now - down_at >= LONG_PRESS_MS) { long_sent = 1; return BTN_LONG; }
        return BTN_NONE;
    }
    stable = raw;
    if (stable) { down_at = now; long_sent = 0; return BTN_NONE; }
    btn_event e = !long_sent && down_at >= 0 ? BTN_SHORT : BTN_NONE;
    down_at = -1;
    return e;
#else
    (void)now;
    return BTN_NONE;
#endif
}

/* ---- the race ---- */

static race_t race;
static int bye_left;
static int64_t bye_at;
static char series_key[8];

#if OVL_PACK_COUNTER
static int32_t pack_no;
static void label_pack(int32_t n) {
    char p[16];
    snprintf(p, sizeof p, "#%ld", (long)n);
    race_set_pack(&race, p);
}
#endif

static void start(int64_t now) {
    if (!race_start(&race, now)) return;
#if OVL_PACK_COUNTER
    nvs_put_i32("pack", ++pack_no);
    label_pack(pack_no);
#endif
}

static void short_press(int64_t now) {
    switch (race.phase) {
    case OLPT_IDLE: race_open(&race, new_sid()); break;
    case OLPT_READY:
    case OLPT_RESULT: start(now); break;
    default: race_stop(&race, now); break;
    }
}

static void long_press(void) {
    if (race.phase == OLPT_IDLE) { race_open(&race, new_sid()); return; }
    race_close(&race);
    bye_left = 3;                             /* UDP: say it more than once */
    bye_at = 0;
}

#if OVL_DEMO
/* No sensor at hand: fly a fake pilot, to see the cards in the goggles. */
static void demo(int64_t now) {
    static int64_t next;
    if (race.phase == OLPT_READY || race.phase == OLPT_RESULT) {
        next = 0;
        if (now - race.phase_at > (race.phase == OLPT_RESULT ? 15000 : 6000)) start(now);
        return;
    }
    if (race.phase != OLPT_RACING && race.phase != OLPT_ARMED) { next = 0; return; }
    if (!next) {
        if (race.phase == OLPT_ARMED) next = now + 2000;
        else if (!race.crossed) next = race.go_at + 1500 + (int64_t)(esp_random() % 2000);
        else next = race.lap_at + 16000 + (int64_t)(esp_random() % 8000);
    }
    if (now < next) return;
    race_crossing(&race, next);
    next = 0;
    if (race.cfg.target == 0 && race.laps >= 6) race_stop(&race, now);
}
#endif

static void log_change(const race_t *r) {
    static int phase = -1, laps = -1, crossed = -1;
    if ((int)r->phase != phase) ESP_LOGI(TAG, "%s", olpt_phase_name(r->phase));
    if (r->phase == OLPT_RACING && r->crossed && crossed == 0 && r->laps == 0)
        ESP_LOGI(TAG, "holeshot %ld.%03ld s", (long)(r->holeshot / 1000), (long)(r->holeshot % 1000));
    if (r->laps != laps && r->laps > 0)
        ESP_LOGI(TAG, "lap %d: %ld.%03ld s%s", r->laps, (long)(r->last / 1000), (long)(r->last % 1000),
                 r->newbest ? " (new best)" : "");
    phase = (int)r->phase;
    laps = r->laps;
    crossed = r->crossed;
}

#if OVL_SEND_LOOK
static int look_format(char *out, size_t cap, uint32_t ver) {
    return olpt_look_format(out, cap, ver, OVL_LOOK_ANCHOR, OVL_LOOK_COMPACT ? "compact" : "standard", OVL_LOOK_SHOW,
                            OVL_LOOK_OPACITY);
}

/* The layout's version: a hash of the layout, so a changed setting is a new version and a reboot is not. */
static uint32_t look_ver(void) {
    char b[OLPT_MAX];
    int n = look_format(b, sizeof b, 0);
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) h = (h ^ (uint8_t)b[i]) * 16777619u;
    return h ? h : 1;
}

static uint32_t lver;
static int64_t look_at = -LOOK_EVERY_MS;
#endif

static uint32_t seen_gen, seq;
static int64_t sent_at;

void overlap_setup(void) {
#ifdef ARDUINO
    esp_log_level_set("*", ESP_LOG_INFO);
#endif
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        e = nvs_flash_init();
    }
    ESP_ERROR_CHECK(e);
    if (nvs_open("overlap", NVS_READWRITE, &nvs) != ESP_OK) nvs = 0;

    race_cfg cfg = {
        OVL_COUNTDOWN_S,                      /* countdown_s */
        OVL_TARGET_LAPS,                      /* target */
        OVL_SERIES_N,                         /* series_n */
        OVL_MIN_LAP_MS,                       /* min_lap_ms */
        (race_cmp)OVL_COMPARE,                /* cmp */
    };
    snprintf(series_key, sizeof series_key, "pb%d", cfg.series_n > 1 ? cfg.series_n : 1);
    race_init(&race, &cfg, new_sid(), nvs_i32("pb1"), cfg.series_n > 1 ? nvs_i32(series_key) : 0);
#if OVL_PACK_COUNTER
    pack_no = nvs_i32("pack");
    label_pack(pack_no + 1);
#endif
    ESP_LOGI(TAG, "OverLap gate %s: %d laps%s, countdown %d s, min lap %d ms, PB %ld ms", VERSION, cfg.target,
             cfg.target ? "" : " (free race)", cfg.countdown_s, cfg.min_lap_ms, (long)race.pb_lap);

    gate_init(OVL_GATE_GPIO, OVL_GATE_ACTIVE_LOW, OVL_GATE_PULL, OVL_GATE_HOLDOFF_MS);
#if OVL_BUTTON_GPIO >= 0
    gpio_config_t bc;
    memset(&bc, 0, sizeof bc);
    bc.pin_bit_mask = 1ULL << OVL_BUTTON_GPIO;
    bc.mode = GPIO_MODE_INPUT;
    bc.pull_up_en = GPIO_PULLUP_ENABLE;
    gpio_config(&bc);
#endif
    keys = xQueueCreate(16, 1);
#ifndef ARDUINO
    xTaskCreate(console_task, "console", 3072, NULL, 3, NULL);
#endif
    printf("\nkeys: s start/stop, l lap, x close/open the race screen, p status\n");

    wifi_start();
    link_init(OVL_GOGGLES_IP);
#if OVL_SEND_LOOK
    lver = look_ver();
#endif
}

void overlap_step(void) {
    int64_t now = now_ms();

    if (net_gen != seen_gen) {
        seen_gen = net_gen;
        link_set_net(net_gw, net_bc);
        if (!net_ok) link_forget();
    }

    int64_t t;
    while (gate_take(&t)) race_crossing(&race, t);
    btn_event b = button_poll(now);
    if (b == BTN_SHORT) short_press(now);
    else if (b == BTN_LONG) long_press();
    char k;
    while (keys && xQueueReceive(keys, &k, 0) == pdTRUE) {
        if (k == 's') short_press(now);
        else if (k == 'l') race_crossing(&race, now);
        else if (k == 'x') long_press();
        else if (k == 'p') {
            link_status ls = link_get();
            printf("%s, %d laps, best %ld ms, PB %ld ms; goggles %s, link %s, card %s\n",
                   olpt_phase_name(race.phase), race.laps, (long)race.best, (long)race.pb_lap,
                   ls.found ? ls.addr : "not found", ls.up ? "up" : "down", ls.shown ? "shown" : "not shown");
        }
    }
#if OVL_DEMO
    demo(now);
#endif
    race_tick(&race, now);
    log_change(&race);

    if (race.pb_changed) {
        race.pb_changed = 0;
        nvs_put_i32("pb1", race.pb_lap);
        if (race.cfg.series_n > 1) nvs_put_i32(series_key, race.pb_series);
        ESP_LOGI(TAG, "PB saved: %ld ms", (long)race.pb_lap);
    }

    if (!net_ok) return;
    link_poll(now);
    char buf[OLPT_MAX];

    if (bye_left > 0 && now - bye_at >= 200) {
        int n = olpt_bye(buf, sizeof buf);
        if (n > 0) link_send(buf, (size_t)n, now);
        bye_left--;
        bye_at = now;
    }
    if (race.phase == OLPT_IDLE) { race.dirty = 0; return; }   /* closed: the goggles hold nothing */

#if OVL_SEND_LOOK
    link_status ls = link_get();
    if (ls.found && ls.look != lver && now - look_at >= LOOK_EVERY_MS) {
        int n = look_format(buf, sizeof buf, lver);
        if (n > 0) link_send(buf, (size_t)n, now);
        look_at = now;
    }
#endif
    if (race.dirty || now - sent_at >= HEARTBEAT_MS) {
        olpt_state s;
        race_snapshot(&race, now, &s);
        s.seq = ++seq;                        /* every datagram: the goggles drop a seq that is not newer */
        int n = olpt_state_format(buf, sizeof buf, &s);
        if (n > 0) link_send(buf, (size_t)n, now);
        race.dirty = 0;
        sent_at = now;
    }
}

#ifndef ARDUINO
#ifdef __cplusplus
extern "C" void app_main(void);
#endif
void app_main(void) {
    overlap_setup();
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(TICK_MS));
        overlap_step();
    }
}
#endif
