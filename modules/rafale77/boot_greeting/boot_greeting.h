// Copyright 2026 rafale77
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Boot greeting: a short show at power-up on a dark board, then the normal RGB
// effect fades in. Two styles:
//   BOOT_GREETING_HI      a pattern of keys in one color (the keyboard's key list),
//                         fading out while the effect fades in;
//   BOOT_GREETING_RAINBOW a rainbow band sweeping left to right, then the effect fades in.
// Plays even when the lighting is switched off (it is switched off again
// afterwards). Nothing is saved to EEPROM.
#pragma once

#include <stdint.h>

// ---- Optional, keyboard config.h ----
#ifndef BOOT_GREETING_ENABLE
#    define BOOT_GREETING_ENABLE 1 // 0 = no greeting: the module compiles to nothing
#endif
#define BOOT_GREETING_HI 1
#define BOOT_GREETING_RAINBOW 2
#ifndef BOOT_GREETING_STYLE
#    define BOOT_GREETING_STYLE BOOT_GREETING_HI
#endif
#ifndef BOOT_GREETING_SHOW_MS
#    if BOOT_GREETING_STYLE == BOOT_GREETING_RAINBOW
#        define BOOT_GREETING_SHOW_MS 1500 // rainbow sweep across the board
#    else
#        define BOOT_GREETING_SHOW_MS 1000 // pattern alone
#    endif
#endif
#ifndef BOOT_GREETING_RAINBOW_WIDTH
#    define BOOT_GREETING_RAINBOW_WIDTH 112 // band width in LED units (the board is 224 wide)
#endif
#ifndef BOOT_GREETING_FADE_MS
#    define BOOT_GREETING_FADE_MS 500 // pattern out, normal effect in
#endif
#ifndef BOOT_GREETING_COLOR
#    define BOOT_GREETING_COLOR RGB_WHITE // "Hi!" style: r, g, b; scaled to RGB_MATRIX_MAXIMUM_BRIGHTNESS
#endif

typedef struct {
    uint8_t row;
    uint8_t col;
} boot_greeting_key_t;

// ---- "Hi!" style, provided by the keyboard: matrix positions of the keys that form the pattern ----
extern const boot_greeting_key_t boot_greeting_keys[];
extern const uint8_t             boot_greeting_keys_count;
