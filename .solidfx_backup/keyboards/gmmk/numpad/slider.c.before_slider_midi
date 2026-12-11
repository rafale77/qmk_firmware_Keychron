// SPDX-License-Identifier: GPL-2.0-or-later
#include QMK_KEYBOARD_H
#include "slider.h"
#include "analog.h"

#define SLIDER_MIN_READING 8   // reading with the slider at the bottom stop
#define SLIDER_MAX_READING 950 // the value you settled on
#define SLIDER_HYSTERESIS 5

void slider_task(void) {
    static uint8_t divisor  = 0;
    static int16_t last_val = -1; // brightness the slider last applied; -1 = not synced yet
    if (divisor++) return;        // run once every 256 passes

    uint16_t reading = analogReadPin(SLIDER_PIN);
    if (reading < SLIDER_MIN_READING) reading = SLIDER_MIN_READING;
    if (reading > SLIDER_MAX_READING) reading = SLIDER_MAX_READING;
    uint8_t val = ((uint32_t)(reading - SLIDER_MIN_READING) * RGB_MATRIX_MAXIMUM_BRIGHTNESS) / (SLIDER_MAX_READING - SLIDER_MIN_READING);

    if (last_val < 0) { // first read after boot: remember the position, keep the saved brightness
        last_val = val;
        return;
    }
    bool at_end = (val == 0 || val == RGB_MATRIX_MAXIMUM_BRIGHTNESS);
    if (abs((int16_t)val - last_val) >= SLIDER_HYSTERESIS || (at_end && val != last_val)) {
        last_val  = val;
        hsv_t hsv = rgb_matrix_get_hsv();
        rgb_matrix_sethsv(hsv.h, hsv.s, val);
    }
}
