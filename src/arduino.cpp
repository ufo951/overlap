/* PlatformIO / Arduino entry: the core owns app_main, so the app runs from setup() and loop().
 * ESP-IDF builds leave this file out (main/CMakeLists.txt). Settings: config.h, through build_flags.
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#ifdef ARDUINO
#include <Arduino.h>

#include "app.h"

void setup() {
    Serial.begin(115200);
    overlap_setup();
}

void loop() {
    while (Serial.available() > 0) overlap_key((char)Serial.read());
    overlap_step();
    delay(10);
}
#endif
