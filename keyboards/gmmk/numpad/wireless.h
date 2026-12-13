// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "quantum.h"

// ---- Radio, battery monitor and host keys (wireless.c) ----
void wireless_init(void);                                                          // keyboard_pre_init_kb, first: radio pins, battery status pin
void wireless_restore(uint8_t saved_host, uint8_t saved_paired, bool saved_valid); // right after: saved host / paired state (saved_valid = something was saved)
void wireless_rebase_timers(void);                                                 // keyboard_post_init_kb: QMK's timer restarts after pre-init
void wireless_task(void);                                                          // every pass: battery, radio, transport
void wireless_wake(void);                                                          // key activity: wakes the radio from deep sleep

// Called whenever the host slot or the paired mask changes. The default does nothing (nothing is remembered);
// the keyboard overrides it to persist them (numpad.c) and passes them back through wireless_restore() at start-up.
void wireless_save_state(uint8_t host, uint8_t paired_mask);

bool battery_warning_blink(void); // true during the red sidelight blink window

// Host keys: keycodes run by the physical_chords module (Num Lock + 1 / 2 / 3 / +, see numpad.c)
enum hostkeys_keycodes {
    HK_HOST_1 = QK_KB_0,
    HK_HOST_2,
    HK_HOST_3,
    HK_PAIR,
};

bool hostkeys_process(uint16_t keycode, keyrecord_t *record); // from process_record_kb
void hostkeys_indicators(uint8_t led_min, uint8_t led_max);   // from the RGB indicator callback
