/* Copyright 2026 rafale77
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include "test_common.h"
#include "color.h" // rgb_t / hsv_t / RGB_WHITE, used by the module

// Community modules are written for keyboard builds. Two things a host test
// build does not have:
//   QMK_KEYBOARD_H  - the keyboard's own header; quantum.h is enough here
//   ASSERT_COMMUNITY_MODULES_MIN_API_VERSION - generated into community_modules.h
#define QMK_KEYBOARD_H "quantum.h"
#define ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(a, b, c)

// ---- Stand-ins for RGB Matrix, which is not compiled on the host ----
// The test provides the definitions (see test_boot_greeting.cpp) and records
// what the module asked the lighting to do.
#define NO_LED 255
#define RGB_MATRIX_MAXIMUM_BRIGHTNESS 255

typedef struct {
    uint8_t matrix_co[MATRIX_ROWS][MATRIX_COLS];
} led_config_t;

#ifdef __cplusplus
extern "C" {
#endif

extern const led_config_t g_led_config;

uint8_t rgb_matrix_is_enabled(void);
void    rgb_matrix_enable_noeeprom(void);
void    rgb_matrix_disable_noeeprom(void);
uint8_t rgb_matrix_get_hue(void);
uint8_t rgb_matrix_get_sat(void);
uint8_t rgb_matrix_get_val(void);
void    rgb_matrix_sethsv_noeeprom(uint16_t hue, uint8_t sat, uint8_t val);
void    rgb_matrix_set_color(int index, uint8_t r, uint8_t g, uint8_t b);

#ifdef __cplusplus
}
#endif