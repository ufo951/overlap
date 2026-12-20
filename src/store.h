/* Persisted values (PBs, the pack counter) in NVS. Without NVS (store_open failed), reads give 0 and writes do nothing.
 * Host tests link store.c against a fake NVS: test/host.
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef STORE_H
#define STORE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Initialises NVS flash (erasing it if it is full or from a newer format) and opens namespace ns.
 * Returns 1 if the store is usable. */
int store_open(const char *ns);
/* The value saved under key, 0 if none. */
int32_t store_i32(const char *key);
/* Saves and commits v under key. */
void store_put_i32(const char *key, int32_t v);

#ifdef __cplusplus
}
#endif

#endif
