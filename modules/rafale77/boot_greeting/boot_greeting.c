// Copyright 2026 rafale77
// SPDX-License-Identifier: GPL-2.0-or-later
#include QMK_KEYBOARD_H
#include "boot_greeting.h"

ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(1, 1, 0);

#if BOOT_GREETING_ENABLE // off: QMK's empty default hooks are used instead

static bool     active;
static bool     was_enabled; // lighting state before the greeting
static bool     ramping;     // we still own the brightness (the user has not changed it)
static uint8_t  saved_val;   // brightness to fade the normal effect up to
static uint8_t  set_val;     // brightness we last set
static uint32_t start;

static void set_brightness(uint8_t v) {
    set_val = v;
    rgb_matrix_sethsv_noeeprom(rgb_matrix_get_hue(), rgb_matrix_get_sat(), v);
}

void keyboard_post_init_boot_greeting(void) {
    was_enabled = rgb_matrix_is_enabled();
    if (!was_enabled) rgb_matrix_enable_noeeprom();
    saved_val = rgb_matrix_get_val();
    ramping   = true;
    set_brightness(0); // normal effect starts dark
    start  = timer_read32();
    active = true;
}

void housekeeping_task_boot_greeting(void) {
    if (!active) return;
    uint32_t t = timer_elapsed32(start);
    if (ramping && rgb_matrix_get_val() != set_val) ramping = false; // brightness changed by the user: leave it
    if (t >= BOOT_GREETING_SHOW_MS + BOOT_GREETING_FADE_MS) {
        if (ramping) set_brightness(saved_val);
        if (!was_enabled) rgb_matrix_disable_noeeprom();
        active = false;
    } else if (t >= BOOT_GREETING_SHOW_MS && ramping && was_enabled) {
        uint8_t v = (uint8_t)(((uint32_t)saved_val * (t - BOOT_GREETING_SHOW_MS)) / BOOT_GREETING_FADE_MS);
        if (v != set_val) set_brightness(v);
    }
}

#    if BOOT_GREETING_STYLE == BOOT_GREETING_RAINBOW
// A rainbow band (red at its leading edge through violet at its trailing edge) sweeps
// from left to right across a dark board, with soft edges. Afterwards the
// normal effect fades in (housekeeping_task_boot_greeting).
bool rgb_matrix_indicators_advanced_boot_greeting(uint8_t led_min, uint8_t led_max) {
    if (!active) return true;
    uint32_t t = timer_elapsed32(start);
    if (t >= BOOT_GREETING_SHOW_MS) return true; // sweep done: the effect is fading in
    const int16_t w    = BOOT_GREETING_RAINBOW_WIDTH;
    const int16_t lead = (int16_t)(((int32_t)(224 + w) * t) / BOOT_GREETING_SHOW_MS); // band's leading edge
    for (uint8_t i = led_min; i < led_max; i++) {
        int16_t d = lead - (int16_t)g_led_config.point[i].x; // how far the band has run past this LED
        if (d < 0 || d >= w) {
            rgb_matrix_set_color(i, 0, 0, 0);
            continue;
        }
        int16_t edge  = d < w - 1 - d ? d : w - 1 - d; // distance to the band's nearer edge
        uint8_t level = edge >= w / 5 ? 255 : (uint8_t)(((int32_t)edge * 255) / (w / 5)); // soft edges, full inside
        hsv_t   hsv   = {(uint8_t)(((int32_t)d * 213) / w), 255, (uint8_t)(((uint16_t)level * RGB_MATRIX_MAXIMUM_BRIGHTNESS) / 255)};
        rgb_t   c     = hsv_to_rgb(hsv);
        rgb_matrix_set_color(i, c.r, c.g, c.b);
    }
    return true;
}
#    else
bool rgb_matrix_indicators_advanced_boot_greeting(uint8_t led_min, uint8_t led_max) {
    if (!active) return true;
    uint32_t t = timer_elapsed32(start);
    if (t >= BOOT_GREETING_SHOW_MS + BOOT_GREETING_FADE_MS) return true;

    // pattern brightness: full while shown, then a linear fade
    uint32_t level = 255;
    if (t >= BOOT_GREETING_SHOW_MS) level = 255 - (255 * (t - BOOT_GREETING_SHOW_MS)) / BOOT_GREETING_FADE_MS;
    const rgb_t full = {BOOT_GREETING_COLOR};
    uint32_t    k    = level * RGB_MATRIX_MAXIMUM_BRIGHTNESS; // 0 .. 255*255
    rgb_t       c    = {(uint8_t)(full.r * k / 65025), (uint8_t)(full.g * k / 65025), (uint8_t)(full.b * k / 65025)};

    if (t < BOOT_GREETING_SHOW_MS) {
        // the pattern alone on a dark board (some effects draw regardless of brightness)
        for (uint8_t i = led_min; i < led_max; i++) rgb_matrix_set_color(i, 0, 0, 0);
    }
    for (uint8_t n = 0; n < boot_greeting_keys_count; n++) {
        uint8_t led = g_led_config.matrix_co[boot_greeting_keys[n].row][boot_greeting_keys[n].col];
        if (led != NO_LED && led >= led_min && led < led_max) rgb_matrix_set_color(led, c.r, c.g, c.b);
    }
    return true;
}

#    endif // BOOT_GREETING_STYLE

#endif // BOOT_GREETING_ENABLE
