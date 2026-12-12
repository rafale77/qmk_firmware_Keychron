// Copyright 2022 luantty2 (@luantty2)
// SPDX-License-Identifier: GPL-2.0-or-later
#include QMK_KEYBOARD_H
#include "boot_greeting.h"
#include "physical_chords.h"

// Bootmagic (holding the bootmagic key at power-up) only enters the bootloader here. QMK's default also clears the
// EEPROM, which wiped the settings every time the key was used to get into DFU. Settings are cleared on purpose
// instead (Fn + Backspace below, or the EE_CLR keycode).
void bootmagic_reset_eeprom(void) {}

// Settings reset: hold Fn, then Backspace. The chord fires after 1.5 s; keep holding Backspace 3 s more to erase
// the EEPROM (the same as on the R100). The chord is tied to matrix positions, so VIA cannot change it.
const physical_chord_t physical_chords[] = {
    {1, 13, EE_CLR}, // Fn + Backspace: settings reset (keep holding 3 s more)
};
const uint8_t physical_chords_count = ARRAY_SIZE(physical_chords);

#define EE_CLR_HOLD_MS 3000  // keep holding this long after the chord fires: the Backspace LED blinks red meanwhile
#define EE_CLR_SOLID_MS 1000 // then solid red for this long, then the settings are erased

enum { EE_CLR_IDLE, EE_CLR_HOLDING, EE_CLR_CONFIRMED };
static uint8_t  ee_clr_state = EE_CLR_IDLE;
static uint16_t ee_clr_t0;

// The chord module calls process_record_kb() directly, so QMK's own EE_CLR handling is not reached: it is done here.
// Releasing Backspace before the hold time cancels; once confirmed, the erase goes ahead.
bool process_record_kb(uint16_t keycode, keyrecord_t *record) {
    if (keycode == EE_CLR) {
        if (ee_clr_state != EE_CLR_CONFIRMED) {
            ee_clr_state = record->event.pressed ? EE_CLR_HOLDING : EE_CLR_IDLE;
            ee_clr_t0    = timer_read();
        }
        return false;
    }
    return process_record_user(keycode, record);
}

void housekeeping_task_kb(void) {
    if (ee_clr_state == EE_CLR_HOLDING && timer_elapsed(ee_clr_t0) >= EE_CLR_HOLD_MS) {
        ee_clr_state = EE_CLR_CONFIRMED;
        ee_clr_t0    = timer_read();
    } else if (ee_clr_state == EE_CLR_CONFIRMED && timer_elapsed(ee_clr_t0) >= EE_CLR_SOLID_MS) {
        eeconfig_disable(); // invalid EEPROM: the defaults are written on the next start
        soft_reset_keyboard();
    }
}

// Boot greeting (boot_greeting module): "Hi!" across the letter keys at power-up.
//   H: 4 6 / R T Y / F H / V N    i: 8 / K / ,    !: 0 / P / /
const boot_greeting_key_t boot_greeting_keys[] = {
    {1, 4}, {1, 6}, {2, 4}, {2, 5}, {2, 6}, {3, 4}, {3, 6}, {4, 4}, {4, 6}, // H
    {1, 8}, {3, 8}, {4, 8},                                                 // i
    {1, 10}, {2, 10}, {4, 10},                                              // !
};
const uint8_t boot_greeting_keys_count = ARRAY_SIZE(boot_greeting_keys);

#ifdef RGB_MATRIX_ENABLE
#    include "color_trim.h"

// ---- Color correction: called by the IS31FL3733 driver for every LED it sets ----

// value * gain / 256; gain 255 returns the value unchanged (and skips the multiply)
static inline uint8_t trim_scale(uint8_t value, uint8_t gain) {
    if (gain == 255 || value == 0) return value;
    return (uint8_t)(((uint16_t)value * gain) >> 8);
}

void is31fl3733_trim_color(int index, uint8_t *r, uint8_t *g, uint8_t *b);
void is31fl3733_trim_color(int index, uint8_t *r, uint8_t *g, uint8_t *b) {
    *r = trim_scale(*r, AARU87_GAIN_R);
    *g = trim_scale(*g, AARU87_GAIN_G);
    *b = trim_scale(*b, AARU87_GAIN_B);
    if (index >= 0 && index < (int)ARRAY_SIZE(led_trim)) {
        uint8_t tr = pgm_read_byte(&led_trim[index][0]);
        uint8_t tg = pgm_read_byte(&led_trim[index][1]);
        uint8_t tb = pgm_read_byte(&led_trim[index][2]);
        *r = trim_scale(*r, tr);
        *g = trim_scale(*g, tg);
        *b = trim_scale(*b, tb);
    }
}

const is31fl3733_led_t PROGMEM g_is31fl3733_leds[IS31FL3733_LED_COUNT] = {
    /* driver, R, G, B */
    {0, SW11_CS1, SW12_CS1, SW10_CS1},
    {0, SW11_CS2, SW12_CS2, SW10_CS2},
    {0, SW11_CS3, SW12_CS3, SW10_CS3},
    {0, SW11_CS4, SW12_CS4, SW10_CS4},
    {0, SW11_CS5, SW12_CS5, SW10_CS5},
    {0, SW11_CS6, SW12_CS6, SW10_CS6},
    {0, SW11_CS7, SW12_CS7, SW10_CS7},
    {0, SW11_CS8, SW12_CS8, SW10_CS8},
    {0, SW11_CS9, SW12_CS9, SW10_CS9},
    {0, SW11_CS10, SW12_CS10, SW10_CS10},
    {0, SW11_CS11, SW12_CS11, SW10_CS11},
    {0, SW11_CS12, SW12_CS12, SW10_CS12},
    {0, SW11_CS13, SW12_CS13, SW10_CS13},
    {0, SW11_CS14, SW12_CS14, SW10_CS14},
    {0, SW11_CS15, SW12_CS15, SW10_CS15},
    {0, SW11_CS16, SW12_CS16, SW10_CS16},

    /*row1*/
    {0, SW8_CS1, SW9_CS1, SW7_CS1},
    {0, SW8_CS2, SW9_CS2, SW7_CS2},
    {0, SW8_CS3, SW9_CS3, SW7_CS3},
    {0, SW8_CS4, SW9_CS4, SW7_CS4},
    {0, SW8_CS5, SW9_CS5, SW7_CS5},
    {0, SW8_CS6, SW9_CS6, SW7_CS6},
    {0, SW8_CS7, SW9_CS7, SW7_CS7},
    {0, SW8_CS8, SW9_CS8, SW7_CS8},
    {0, SW8_CS9, SW9_CS9, SW7_CS9},
    {0, SW8_CS10, SW9_CS10, SW7_CS10},
    {0, SW8_CS11, SW9_CS11, SW7_CS11},
    {0, SW8_CS12, SW9_CS12, SW7_CS12},
    {0, SW8_CS13, SW9_CS13, SW7_CS13},
    {0, SW8_CS14, SW9_CS14, SW7_CS14},
    {0, SW8_CS15, SW9_CS15, SW7_CS15},
    {0, SW8_CS16, SW9_CS16, SW7_CS16},
    {1, SW2_CS13, SW3_CS13, SW1_CS13},

    /*row2*/
    {0, SW5_CS1, SW6_CS1, SW4_CS1},
    {0, SW5_CS2, SW6_CS2, SW4_CS2},
    {0, SW5_CS3, SW6_CS3, SW4_CS3},
    {0, SW5_CS4, SW6_CS4, SW4_CS4},
    {0, SW5_CS5, SW6_CS5, SW4_CS5},
    {0, SW5_CS6, SW6_CS6, SW4_CS6},
    {0, SW5_CS7, SW6_CS7, SW4_CS7},
    {0, SW5_CS8, SW6_CS8, SW4_CS8},
    {0, SW5_CS9, SW6_CS9, SW4_CS9},
    {0, SW5_CS10, SW6_CS10, SW4_CS10},
    {0, SW5_CS11, SW6_CS11, SW4_CS11},
    {0, SW5_CS12, SW6_CS12, SW4_CS12},
    {0, SW5_CS13, SW6_CS13, SW4_CS13},
    {0, SW5_CS14, SW6_CS14, SW4_CS14},
    {0, SW5_CS15, SW6_CS15, SW4_CS15},
    {0, SW5_CS16, SW6_CS16, SW4_CS16},
    {1, SW2_CS12, SW3_CS12, SW1_CS12},

    /*row3*/
    {0, SW2_CS1, SW3_CS1, SW1_CS1},
    {0, SW2_CS2, SW3_CS2, SW1_CS2},
    {0, SW2_CS3, SW3_CS3, SW1_CS3},
    {0, SW2_CS4, SW3_CS4, SW1_CS4},
    {0, SW2_CS5, SW3_CS5, SW1_CS5},
    {0, SW2_CS6, SW3_CS6, SW1_CS6},
    {0, SW2_CS7, SW3_CS7, SW1_CS7},
    {0, SW2_CS8, SW3_CS8, SW1_CS8},
    {0, SW2_CS9, SW3_CS9, SW1_CS9},
    {0, SW2_CS10, SW3_CS10, SW1_CS10},
    {0, SW2_CS11, SW3_CS11, SW1_CS11},
    {0, SW2_CS12, SW3_CS12, SW1_CS12},
    {0, SW2_CS13, SW3_CS13, SW1_CS13},

    /*row4*/
    {1, SW5_CS1, SW6_CS1, SW4_CS1},
    {1, SW5_CS2, SW6_CS2, SW4_CS2},
    {1, SW5_CS3, SW6_CS3, SW4_CS3},
    {1, SW5_CS4, SW6_CS4, SW4_CS4},
    {1, SW5_CS5, SW6_CS5, SW4_CS5},
    {1, SW5_CS6, SW6_CS6, SW4_CS6},
    {1, SW5_CS7, SW6_CS7, SW4_CS7},
    {1, SW5_CS8, SW6_CS8, SW4_CS8},
    {1, SW5_CS14, SW6_CS14, SW4_CS14},
    {1, SW5_CS15, SW6_CS15, SW4_CS15},
    {1, SW5_CS16, SW6_CS16, SW4_CS16},
    {1, SW5_CS12, SW6_CS12, SW4_CS12},
    {1, SW5_CS13, SW6_CS13, SW4_CS13},

    /*row5*/
    {1, SW2_CS1, SW3_CS1, SW1_CS1},
    {1, SW2_CS2, SW3_CS2, SW1_CS2},
    {1, SW2_CS3, SW3_CS3, SW1_CS3},
    {1, SW2_CS4, SW3_CS4, SW1_CS4},
    {1, SW2_CS5, SW3_CS5, SW1_CS5},
    {1, SW2_CS6, SW3_CS6, SW1_CS6},
    {1, SW2_CS7, SW3_CS7, SW1_CS7},
    {1, SW2_CS8, SW3_CS8, SW1_CS8},
    {1, SW2_CS14, SW3_CS14, SW1_CS14},
    {1, SW2_CS15, SW3_CS15, SW1_CS15},
    {1, SW2_CS16, SW3_CS16, SW1_CS16},
};

bool rgb_matrix_indicators_advanced_kb(uint8_t led_min, uint8_t led_max) {
    if (!rgb_matrix_indicators_advanced_user(led_min, led_max)) {
        return false;
    }

    if (host_keyboard_led_state().caps_lock) {
        hsv_t hsv = rgb_matrix_get_hsv();
        if (hsv.h % 191 > 0) {
            hsv.h -= 191;
        }
        hsv.h += 64;
        rgb_t rgb = hsv_to_rgb(hsv);
        for (uint8_t i = led_min; i < led_max; i++) {
            if (HAS_FLAGS(g_led_config.flags[i], LED_FLAG_INDICATOR)) {
                rgb_matrix_set_color(i, rgb.r, rgb.g, rgb.b);
            }
        }
    }

    // Settings reset in progress (Fn + Backspace): the Backspace LED blinks red while the chord is held, then stays
    // red for a second before the settings are erased (as on the R100).
    if (ee_clr_state != EE_CLR_IDLE) {
        uint8_t led = g_led_config.matrix_co[1][13];
        if (led != NO_LED && led >= led_min && led < led_max) {
            bool on = ee_clr_state == EE_CLR_CONFIRMED || (timer_elapsed(ee_clr_t0) % 250) < 125;
            rgb_matrix_set_color(led, on ? 255 : 0, 0, 0);
        }
    }
    return false;
}

// ---- Original boot fade-in: only when the boot greeting is off (BOOT_GREETING_ENABLE 0); the greeting fades itself ----
#    if !BOOT_GREETING_ENABLE
#        define AARU87_BOOT_FADE_IN
#        define FADE_LENGTH 500

static uint8_t  target_val     = 0;
static uint8_t  current_val    = 0;
static uint32_t fade_timer     = 0;
static bool     fade_completed = false;

void matrix_scan_kb(void) {
    if (!fade_completed) { // one brightness step per scan, up to the saved brightness
        uint32_t timer_now = timer_read();
        if (TIMER_DIFF_32(timer_now, fade_timer) <= FADE_LENGTH) {
            rgb_matrix_sethsv_noeeprom(rgb_matrix_get_hue(), rgb_matrix_get_sat(), current_val);
            current_val += 1;
            if (current_val == target_val) fade_completed = true;
            fade_timer = timer_now;
        } else {
            fade_completed = true;
        }
    }
    matrix_scan_user();
}
#    endif
#endif // RGB_MATRIX_ENABLE

void keyboard_post_init_kb(void) {
#ifdef AARU87_BOOT_FADE_IN
    target_val = rgb_matrix_get_val();
#endif
    keyboard_post_init_user();
}

void eeconfig_init_kb(void) {
#ifdef RGBLIGHT_ENABLE
    rgblight_enable();
    rgblight_sethsv(27, 255, 255);
    rgblight_mode(RGBLIGHT_MODE_BREATHING + 1);
#endif
    eeconfig_init_user();
}
