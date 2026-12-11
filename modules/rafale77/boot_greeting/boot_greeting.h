// Copyright 2026 rafale77
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Boot greeting: at power-up, shows a pattern of keys in one color on a dark
// board, then fades it out while the normal RGB effect fades in. Plays even
// when the lighting is switched off (it is switched off again afterwards).
// Nothing is saved to EEPROM.
#pragma once

#include <stdint.h>

// ---- Optional, keyboard config.h ----
#ifndef BOOT_GREETING_ENABLE
#    define BOOT_GREETING_ENABLE 1 // 0 = no greeting: the module compiles to nothing
#endif
#ifndef BOOT_GREETING_SHOW_MS
#    define BOOT_GREETING_SHOW_MS 1000 // pattern alone
#endif
#ifndef BOOT_GREETING_FADE_MS
#    define BOOT_GREETING_FADE_MS 500 // pattern out, normal effect in
#endif
#ifndef BOOT_GREETING_COLOR
#    define BOOT_GREETING_COLOR RGB_WHITE // r, g, b; scaled to RGB_MATRIX_MAXIMUM_BRIGHTNESS
#endif

typedef struct {
    uint8_t row;
    uint8_t col;
} boot_greeting_key_t;

// ---- Provided by the keyboard: matrix positions of the keys that form the pattern ----
extern const boot_greeting_key_t boot_greeting_keys[];
extern const uint8_t             boot_greeting_keys_count;
