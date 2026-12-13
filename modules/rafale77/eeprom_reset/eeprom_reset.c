// Copyright 2026 rafale77
// SPDX-License-Identifier: GPL-2.0-or-later
#include QMK_KEYBOARD_H
#include "eeprom_reset.h"

ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(1, 1, 0);

// IDLE, then HOLDING (EE_CLR down, the hold time is running, the LED blinks), then CONFIRMED (solid red, then erase)
enum { RESET_IDLE, RESET_HOLDING, RESET_CONFIRMED };
static uint8_t  state = RESET_IDLE;
static uint16_t t0;
#ifdef RGB_MATRIX_ENABLE
static uint8_t  led = NO_LED; // LED of the key that was pressed: the one that blinks
#endif

// Bootmagic only enters the bootloader: replaces QMK's weak version, which also erases the EEPROM.
// Define EEPROM_RESET_KEEP_BOOTMAGIC in config.h to keep QMK's default behaviour instead.
#ifndef EEPROM_RESET_KEEP_BOOTMAGIC
void bootmagic_reset_eeprom(void) {}
#endif

bool process_record_eeprom_reset(uint16_t keycode, keyrecord_t *record) {
    if (keycode != QK_CLEAR_EEPROM) return true;
    if (record->event.pressed) {
        state = RESET_HOLDING; // a new press restarts the blink, as on the R100
        t0    = timer_read();
#ifdef RGB_MATRIX_ENABLE
        uint8_t row = record->event.key.row, col = record->event.key.col; // for a chord: the chord's key
        led         = (row < MATRIX_ROWS && col < MATRIX_COLS) ? g_led_config.matrix_co[row][col] : NO_LED;
#endif
    } else {
        state = RESET_IDLE; // letting go cancels at any point, even during the solid red
    }
    return false;
}

void housekeeping_task_eeprom_reset(void) {
    if (state == RESET_HOLDING && timer_elapsed(t0) >= EEPROM_RESET_HOLD_MS) {
        state = RESET_CONFIRMED;
        t0    = timer_read();
    } else if (state == RESET_CONFIRMED && timer_elapsed(t0) >= EEPROM_RESET_SOLID_MS) {
        eeconfig_disable(); // invalid EEPROM: the defaults are written on the next start
        soft_reset_keyboard();
    }
}

#ifdef RGB_MATRIX_ENABLE
// Blinks the key's LED red while EE_CLR is held, then solid red until the erase.
bool rgb_matrix_indicators_advanced_eeprom_reset(uint8_t led_min, uint8_t led_max) {
    if (state != RESET_IDLE) {
        if (led != NO_LED && led >= led_min && led < led_max) {
            bool on = state == RESET_CONFIRMED || (timer_elapsed(t0) % 250) < 125;
            rgb_matrix_set_color(led, on ? 255 : 0, 0, 0);
        }
    }
    return true;
}
#endif
