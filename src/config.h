/* Every setting, as OVL_* macros.
 * ESP-IDF: from `idf.py menuconfig` (Kconfig.projbuild, "OverLap gate").
 * PlatformIO / Arduino (no menuconfig): the defaults below; override any of them in platformio.ini, e.g.
 *     build_flags = -D OVL_WIFI_PASSWORD=\"secret\" -D OVL_GATE_GPIO=13 -D OVL_TARGET_LAPS=5
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef OVERLAP_CONFIG_H
#define OVERLAP_CONFIG_H

#include "sdkconfig.h"

#ifdef CONFIG_OVERLAP_GATE_GPIO                  /* ESP-IDF with this project's Kconfig */
#define OVL_WIFI_SSID CONFIG_OVERLAP_WIFI_SSID
#define OVL_WIFI_PASSWORD CONFIG_OVERLAP_WIFI_PASSWORD
#ifdef CONFIG_OVERLAP_WIFI_AP
#define OVL_WIFI_AP 1
#define OVL_WIFI_CHANNEL CONFIG_OVERLAP_WIFI_CHANNEL
#else
#define OVL_WIFI_AP 0
#endif
#define OVL_GOGGLES_IP CONFIG_OVERLAP_GOGGLES_IP
#define OVL_GATE_GPIO CONFIG_OVERLAP_GATE_GPIO
#ifdef CONFIG_OVERLAP_GATE_ACTIVE_LOW
#define OVL_GATE_ACTIVE_LOW 1
#else
#define OVL_GATE_ACTIVE_LOW 0
#endif
#ifdef CONFIG_OVERLAP_GATE_PULL
#define OVL_GATE_PULL 1
#else
#define OVL_GATE_PULL 0
#endif
#define OVL_GATE_HOLDOFF_MS CONFIG_OVERLAP_GATE_HOLDOFF_MS
#define OVL_BUTTON_GPIO CONFIG_OVERLAP_BUTTON_GPIO
#define OVL_LAP_GPIO CONFIG_OVERLAP_LAP_GPIO
#define OVL_COUNTDOWN_S CONFIG_OVERLAP_COUNTDOWN_S
#define OVL_TARGET_LAPS CONFIG_OVERLAP_TARGET_LAPS
#define OVL_SERIES_N CONFIG_OVERLAP_SERIES_N
#define OVL_MIN_LAP_MS CONFIG_OVERLAP_MIN_LAP_MS
#if defined(CONFIG_OVERLAP_COMPARE_PREV)
#define OVL_COMPARE 0
#elif defined(CONFIG_OVERLAP_COMPARE_PB)
#define OVL_COMPARE 2
#else
#define OVL_COMPARE 1
#endif
#ifdef CONFIG_OVERLAP_PACK_COUNTER
#define OVL_PACK_COUNTER 1
#else
#define OVL_PACK_COUNTER 0
#endif
#ifdef CONFIG_OVERLAP_SEND_LOOK
#define OVL_SEND_LOOK 1
#define OVL_LOOK_ANCHOR CONFIG_OVERLAP_LOOK_ANCHOR
#define OVL_LOOK_SHOW CONFIG_OVERLAP_LOOK_SHOW
#define OVL_LOOK_OPACITY CONFIG_OVERLAP_LOOK_OPACITY
#ifdef CONFIG_OVERLAP_LOOK_COMPACT
#define OVL_LOOK_COMPACT 1
#else
#define OVL_LOOK_COMPACT 0
#endif
#else
#define OVL_SEND_LOOK 0
#endif
#ifdef CONFIG_OVERLAP_DEMO
#define OVL_DEMO 1
#else
#define OVL_DEMO 0
#endif
#endif

/* The defaults (the same as Kconfig's). */
#ifndef OVL_WIFI_SSID
#define OVL_WIFI_SSID "tinkerglass"      /* the network to join, or (OVL_WIFI_AP) to bring up */
#endif
#ifndef OVL_WIFI_PASSWORD
#define OVL_WIFI_PASSWORD "tinkerglass"             /* empty: an open network */
#endif
#ifndef OVL_WIFI_AP
#define OVL_WIFI_AP 0                    /* 1: be the access point, the goggles join it */
#endif
#ifndef OVL_WIFI_CHANNEL
#define OVL_WIFI_CHANNEL 1
#endif
#ifndef OVL_GOGGLES_IP
#define OVL_GOGGLES_IP ""                /* empty: find them */
#endif
#ifndef OVL_GATE_GPIO
#define OVL_GATE_GPIO 19                  /* -1: no sensor */
#endif
#ifndef OVL_GATE_ACTIVE_LOW
#define OVL_GATE_ACTIVE_LOW 0
#endif
#ifndef OVL_GATE_PULL
#define OVL_GATE_PULL 0
#endif
#ifndef OVL_GATE_HOLDOFF_MS
#define OVL_GATE_HOLDOFF_MS 300
#endif
#ifndef OVL_BUTTON_GPIO
#define OVL_BUTTON_GPIO 18                /* BOOT; -1: none */
#endif
#ifndef OVL_LAP_GPIO
#define OVL_LAP_GPIO 26                  /* output, toggles as each completed lap is sent; -1: none */
#endif
#ifndef OVL_COUNTDOWN_S
#define OVL_COUNTDOWN_S 5                /* 0: the first crossing starts the clock */
#endif
#ifndef OVL_TARGET_LAPS
#define OVL_TARGET_LAPS 0                /* 0: a free race, stopped with the button */
#endif
#ifndef OVL_SERIES_N
#define OVL_SERIES_N 0                   /* N laps in a row; 0 or 1: the best lap */
#endif
#ifndef OVL_MIN_LAP_MS
#define OVL_MIN_LAP_MS 4000
#endif
#ifndef OVL_COMPARE
#define OVL_COMPARE 1                    /* the gap against: 0 the lap before, 1 the race's best, 2 the PB */
#endif
#ifndef OVL_PACK_COUNTER
#define OVL_PACK_COUNTER 1
#endif
#ifndef OVL_SEND_LOOK
#define OVL_SEND_LOOK 0                  /* 1: send the layout below (else the goggles' own setting holds) */
#endif
#ifndef OVL_LOOK_ANCHOR
#define OVL_LOOK_ANCHOR "top_center"
#endif
#ifndef OVL_LOOK_COMPACT
#define OVL_LOOK_COMPACT 0
#endif
#ifndef OVL_LOOK_SHOW
#define OVL_LOOK_SHOW "last,delta,pack,land"
#endif
#ifndef OVL_LOOK_OPACITY
#define OVL_LOOK_OPACITY 82
#endif
#ifndef OVL_DEMO
#define OVL_DEMO 0                       /* 1: a fake pilot, no sensor needed */
#endif

/* Arduino's prebuilt core logs errors only: let this project's ESP_LOGI through. */
#if defined(ARDUINO) && !defined(LOG_LOCAL_LEVEL)
#define LOG_LOCAL_LEVEL ESP_LOG_INFO
#endif

#endif
