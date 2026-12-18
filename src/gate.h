/* The gate sensor: a GPIO edge (IR break-beam, laser, RSSI comparator, a timer's lap pulse…), timestamped in the ISR.
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef GATE_H
#define GATE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* gpio < 0: no sensor. holdoff_ms: edges this soon after the last one are bounce, dropped in the ISR. */
int gate_init(int gpio, int active_low, int pull, int holdoff_ms);
/* The next crossing's time (ms, esp_timer clock) into *t_ms; 0 if none waits. */
int gate_take(int64_t *t_ms);

#ifdef __cplusplus
}
#endif

#endif
