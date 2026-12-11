// SPDX-License-Identifier: GPL-2.0-or-later
#include QMK_KEYBOARD_H
#include "hostkeys.h"
#include "wireless.h"

#define HK_FLASH_MS 1000
#define HK_BLINK_MS 500
#define HK_SLOW_BLINK_MS 1000

typedef struct {
    uint8_t row, col;
} hk_pos_t;

// Host keys 1, 2, 3 (matrix positions): their LEDs show the host state
static const hk_pos_t hk_keys[3] = {{3, 0}, {3, 1}, {3, 2}};

typedef enum { FLASH_NONE, FLASH_WHITE, FLASH_GREEN, FLASH_RED } flash_t;

static flash_t  flash_kind = FLASH_NONE;
static uint32_t flash_until;
static uint8_t  flash_host = 1;

static void start_flash(flash_t kind, uint8_t host) {
    flash_kind  = kind;
    flash_host  = host;
    flash_until = timer_read32() + HK_FLASH_MS;
}

bool hostkeys_process(uint16_t keycode, keyrecord_t *record) {
    if (keycode < HK_HOST_1 || keycode > HK_PAIR) return true;
    if (record->event.pressed) {
        if (keycode == HK_PAIR) {
            wireless_start_pairing();
        } else {
            uint8_t host = keycode - HK_HOST_1 + 1;
            start_flash(FLASH_WHITE, host);
            wireless_select_host(host);
        }
    }
    return false;
}

void hostkeys_task(void) {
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
