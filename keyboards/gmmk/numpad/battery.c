// SPDX-License-Identifier: GPL-2.0-or-later
#include QMK_KEYBOARD_H
#include "battery.h"
#include "wireless.h"
#include "analog.h"

// Calibration taken from the stock firmware (12-bit ADC counts)
#define BAT_RAW_EMPTY 2091
#define BAT_RAW_FULL 2568
#define BAT_SAMPLE_MS 100
#define BAT_SAMPLES 20 // average of 20 samples, about 2 s

// Level thresholds (percent) and behaviour
#define BAT_WARNING_PCT 20 // blink the sidelights red
#define BAT_LOW_PCT 10     // cap brightness
#define BAT_CRITICAL_PCT 5 // lights off
#define BAT_SHUTDOWN_PCT 2 // radio and LED power off, wait for the charger
#define BAT_HYSTERESIS 3
#define BAT_LOW_BRIGHTNESS_PCT 30

static const uint8_t enter_pct[] = {100, BAT_WARNING_PCT, BAT_LOW_PCT, BAT_CRITICAL_PCT, BAT_SHUTDOWN_PCT};

static uint8_t         pct             = 100;
static bool            charging        = false;
static battery_level_t level           = BATTERY_NORMAL;
static bool            shutdown_active = false;

static bool charge_pin_active(void) { return gpio_read_pin(CHARGE_STATUS_PIN) == 0; }

static uint8_t percent_from_adc(uint16_t raw10) {
    int32_t raw12 = (int32_t)raw10 * 4; // analogReadPin() is 10-bit here; the stock constants are 12-bit
    int32_t p     = (raw12 - BAT_RAW_EMPTY) * 100 / (BAT_RAW_FULL - BAT_RAW_EMPTY);
    return p < 0 ? 0 : (p > 100 ? 100 : (uint8_t)p);
}

static battery_level_t compute_level(battery_level_t cur, uint8_t p) {
    battery_level_t target = BATTERY_NORMAL;
    for (uint8_t l = BATTERY_WARNING; l <= BATTERY_SHUTDOWN; l++) {
        if (p <= enter_pct[l]) target = (battery_level_t)l;
    }
    if (target < cur && p <= enter_pct[cur] + BAT_HYSTERESIS) return cur; // not recovered enough yet
    return target;
}

static void apply_brightness_cap(bool active) {
    static uint8_t saved = 0; // the user's brightness while it is capped
    uint8_t        cap   = (RGB_MATRIX_MAXIMUM_BRIGHTNESS * BAT_LOW_BRIGHTNESS_PCT) / 100;
    uint8_t        v     = rgb_matrix_get_val();
    if (active) {
        if (v > cap) { // slider, keys or VIA asked for more than the cap
            saved = v;
            rgb_matrix_sethsv_noeeprom(rgb_matrix_get_hue(), rgb_matrix_get_sat(), cap);
        }
    } else if (saved) {
        if (v == cap) rgb_matrix_sethsv_noeeprom(rgb_matrix_get_hue(), rgb_matrix_get_sat(), saved); // restore unless the user changed it
        saved = 0;
    }
}

static void apply_lights_off(bool off) {
    static bool disabled_by_us = false;
    if (off && !disabled_by_us && rgb_matrix_is_enabled()) {
        rgb_matrix_disable_noeeprom();
        disabled_by_us = true;
    } else if (!off && disabled_by_us) {
        rgb_matrix_enable_noeeprom();
        disabled_by_us = false;
    }
}

static void do_shutdown(void) {
    wireless_shutdown();
#ifdef AW20216S_PW_EN_PIN
    gpio_write_pin_low(AW20216S_PW_EN_PIN); // LED driver power off
#endif
    shutdown_active = true;
}

void    battery_init(void) { gpio_set_pin_input_high(CHARGE_STATUS_PIN); } // pull-up in case the status pin is open-drain
uint8_t battery_percent(void) { return pct; }
bool    battery_charging(void) { return charging; }
battery_level_t battery_level(void) { return level; }

bool battery_warning_blink(void) {
    return (level == BATTERY_WARNING || level == BATTERY_LOW) && (timer_read32() % 5000) < 300;
}

void battery_task(void) {
    static uint32_t t_sample = 0, t_charge = 0, acc = 0;
    static uint8_t  n     = 0;
    static bool     first = true;

    if (shutdown_active) { // wake only when the charger or USB shows up
        if (charge_pin_active() || wireless_usb_present()) soft_reset_keyboard();
        return;
    }

    if (timer_elapsed32(t_sample) >= BAT_SAMPLE_MS) {
        t_sample = timer_read32();
        acc += analogReadPin(BATTERY_PIN);
        n++;
    }
    if (n >= BAT_SAMPLES) {
        uint8_t target = percent_from_adc(acc / n);
        acc            = 0;
        n              = 0;
        charging       = charge_pin_active();
        if (first) {
            pct   = target;
            first = false;
        } else if (charging) { // the voltage reads high while charging: only creep upwards
            if (target > pct && timer_elapsed32(t_charge) > 60000) {
                pct++;
                t_charge = timer_read32();
            }
        } else if (target > pct) {
            pct++; // one percent at a time, like the stock firmware
        } else if (target < pct) {
            pct--;
        }
        // while charging or on USB power the reading is unreliable: stay at normal
        level = (charging || wireless_usb_present()) ? BATTERY_NORMAL : compute_level(level, pct);
        wireless_set_battery(pct);
    }

    apply_brightness_cap(level >= BATTERY_LOW);
    apply_lights_off(level >= BATTERY_CRITICAL);
    if (level == BATTERY_SHUTDOWN) do_shutdown();
}
