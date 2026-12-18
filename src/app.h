/* The application's entry points, for ESP-IDF's app_main (main.c) or Arduino's setup/loop (arduino.cpp).
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef OVERLAP_APP_H
#define OVERLAP_APP_H

#ifdef __cplusplus
extern "C" {
#endif

void overlap_setup(void);
/* One pass of the loop: call every ~10 ms. */
void overlap_step(void);
/* A console key: s start/stop, l lap, x close/open, p status. */
void overlap_key(char k);
const char *overlap_version(void);

#ifdef __cplusplus
}
#endif

#endif
