// SPDX-License-Identifier: GPL-2.0-or-later
#include QMK_KEYBOARD_H
#include "hostkeys.h"
#include "wireless.h"

#define HK_HOLD_MS 3000
#define HK_FLASH_MS 1000
#define HK_BLINK_MS 500
#define HK_SLOW_BLINK_MS 1000

typedef struct {
    uint8_t row, col;
} hk_pos_t;

// Matrix positions, not keycodes: VIA keymap changes cannot affect these
static const hk_pos_t hk_num     = {0, 0};                          // Num Lock
static const hk_pos_t hk_keys[4] = {{3, 0}, {3, 1}, {3, 2}, {1, 3}}; // 1, 2, 3, +

typedef enum { FLASH_NONE, FLASH_WHITE, FLASH_GREEN, FLASH_RED } flash_t;

static bool     num_down       = false;
static bool     num_used       = false;
static bool     replay_pending = false;
static bool     replaying      = false;
static bool     consumed[4];
static int8_t   chord = -1;
static uint32_t chord_t;
static bool     chord_fired;
static flash_t  flash_kind = FLASH_NONE;
static uint32_t flash_until;
static uint8_t  flash_host = 1;

static int8_t key_index(uint8_t row, uint8_t col) {
    for (int8_t i = 0; i < 4; i++) {
        if (hk_keys[i].row == row && hk_keys[i].col == col) return i;
    }
    return -1;
}

static void start_flash(flash_t kind, uint8_t host) {
    flash_kind  = kind;
    flash_host  = host;
    flash_until = timer_read32() + HK_FLASH_MS;
}

bool hostkeys_process(keyrecord_t *record) {
    if (replaying) return true;
    uint8_t row     = record->event.key.row;
    uint8_t col     = record->event.key.col;
    bool    pressed = record->event.pressed;

    if (pressed) wireless_wake(); // any key wakes a sleeping radio

    if (row == hk_num.row && col == hk_num.col) {
        if (pressed) {
            num_down = true;
            num_used = false;
        } else {
            num_down = false;
            chord    = -1;
            if (!num_used) replay_pending = true; // plain tap: replay it from the task
        }
        return false;
    }
    int8_t idx = key_index(row, col);
    if (idx >= 0) {
        if (pressed && num_down) {
            consumed[idx] = true;
            num_used      = true;
            chord         = idx;
            chord_t       = timer_read32();
            chord_fired   = false;
            return false;
        }
        if (!pressed && consumed[idx]) {
            consumed[idx] = false;
            if (chord == idx) chord = -1;
            return false;
        }
    }
    return true;
}

void hostkeys_task(void) {
    if (replay_pending) {
        replay_pending = false;
        replaying      = true;
        action_exec(MAKE_KEYEVENT(hk_num.row, hk_num.col, true));
        action_exec(MAKE_KEYEVENT(hk_num.row, hk_num.col, false));
        replaying = false;
    }
    if (chord >= 0 && !chord_fired && timer_elapsed32(chord_t) >= HK_HOLD_MS) {
        chord_fired = true;
        if (chord < 3) {
            start_flash(FLASH_WHITE, chord + 1);
            wireless_select_host(chord + 1);
        } else {
            wireless_start_pairing();
        }
    }
    switch (wireless_pop_event()) { // result of a connection attempt
        case WL_EVENT_CONNECTED: start_flash(FLASH_GREEN, wireless_host()); break;
        case WL_EVENT_TIMEOUT: start_flash(FLASH_RED, wireless_host()); break;
        default: break;
    }
}

void hostkeys_indicators(uint8_t led_min, uint8_t led_max) {
    bool    flashing = flash_kind != FLASH_NONE && (int32_t)(flash_until - timer_read32()) > 0;
    uint8_t host     = flashing ? flash_host : wireless_host();
    uint8_t led;
    if (host < 1 || host > 3 || !rgb_matrix_map_row_column_to_led(hk_keys[host - 1].row, hk_keys[host - 1].col, &led)) return;
    if (led < led_min || led >= led_max) return;

    uint8_t v = RGB_MATRIX_MAXIMUM_BRIGHTNESS;
    if (flashing) {
        switch (flash_kind) {
            case FLASH_WHITE: rgb_matrix_set_color(led, v, v, v); break; // host selected
            case FLASH_GREEN: rgb_matrix_set_color(led, 0, v, 0); break; // connected
            case FLASH_RED: rgb_matrix_set_color(led, v, 0, 0); break;   // gave up, going to sleep
            default: break;
        }
    } else if (wireless_pairing()) {
        if ((timer_read32() / HK_BLINK_MS) & 1) rgb_matrix_set_color(led, 0, v, 0); // green blink: discoverable
        else rgb_matrix_set_color(led, 0, 0, 0);
    } else if (wireless_connecting()) {
        if ((timer_read32() / HK_SLOW_BLINK_MS) & 1) rgb_matrix_set_color(led, 0, 0, v); // slow blue blink: reconnecting
        else rgb_matrix_set_color(led, 0, 0, 0);
    }
}
