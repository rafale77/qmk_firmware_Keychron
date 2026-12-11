// Copyright 2026 rafale77
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Solid FX: reactive RGB matrix effects that splash one fixed color (set in VIA)
// over a background that follows the normal hue/saturation/brightness keys,
// with a short fade-out that never passes through white.
#pragma once

#include <stdint.h>
#include <stdbool.h>

// ---- Power-on defaults, used until the settings are first saved. Override in config.h. ----
#ifndef SOLID_FX_HUE_DEG
#    define SOLID_FX_HUE_DEG 60 // 0-360
#endif
#ifndef SOLID_FX_SAT_PCT
#    define SOLID_FX_SAT_PCT 100 // 0-100
#endif
#ifndef SOLID_FX_VAL_PCT
#    define SOLID_FX_VAL_PCT 100 // 0-100
#endif
#ifndef SOLID_FX_FADE_PCT
#    define SOLID_FX_FADE_PCT 20 // share of the animation spent fading out
#endif
#ifndef SOLID_FX_HUE_TRAVEL
#    define SOLID_FX_HUE_TRAVEL 0 // hue change over an animation's life, 0-255 (255 = a full rainbow, like stock Splash)
#endif
#ifndef SOLID_FX_NEXUS_ROW_TINT
#    define SOLID_FX_NEXUS_ROW_TINT 0 // 1 = Nexus tints each row slightly differently, like stock Nexus
#endif
#ifndef SOLID_FX_LENGTH
#    define SOLID_FX_LENGTH 255 // animation lifetime in ticks (stock = 255)
#endif

// Splash ring size. Width: how long each LED stays lit after the wave passes it.
// Radius: the ring stops expanding at this distance (a key is about 12 units).
#ifndef SOLID_SPLASH_RING_WIDTH
#    define SOLID_SPLASH_RING_WIDTH 130
#endif
#ifndef SOLID_SPLASH_MAX_RADIUS
#    define SOLID_SPLASH_MAX_RADIUS 250
#endif

// Heatmap: same tuning names and defaults as QMK's Typing Heatmap.
#ifndef RGB_MATRIX_TYPING_HEATMAP_INCREASE_STEP
#    define RGB_MATRIX_TYPING_HEATMAP_INCREASE_STEP 32 // heat added to the pressed key
#endif
#ifndef RGB_MATRIX_TYPING_HEATMAP_DECREASE_DELAY_MS
#    define RGB_MATRIX_TYPING_HEATMAP_DECREASE_DELAY_MS 25 // all heat drops by 1 this often
#endif
#ifndef RGB_MATRIX_TYPING_HEATMAP_SPREAD
#    define RGB_MATRIX_TYPING_HEATMAP_SPREAD 40 // neighbours this close also warm up
#endif
#ifndef RGB_MATRIX_TYPING_HEATMAP_AREA_LIMIT
#    define RGB_MATRIX_TYPING_HEATMAP_AREA_LIMIT 16 // most heat a neighbour gets per press
#endif

// VIA: custom channel 0, value ids 1 = color (hue, sat), 2 = brightness, 3 = fade %,
// 4 = hue travel (0-255), 5 = Nexus row tint (0/1).
// The module provides via_custom_value_command_kb(). A keyboard with VIA controls of
// its own defines SOLID_FX_NO_VIA_HANDLER and calls solid_fx_via_command() from its handler.
#ifndef SOLID_FX_VIA_CHANNEL
#    define SOLID_FX_VIA_CHANNEL 0 // id_custom_channel
#endif

// Runtime settings. Hue/sat/val use QMK's 0-255 scale, fade is 0-100.
#define SOLID_FX_FLAG_NEXUS_ROW_TINT 0x01

typedef struct {
    uint8_t hue, sat, val, fade_pct;
    uint8_t hue_travel; // hue change over the animation, 0-255
    uint8_t flags;      // SOLID_FX_FLAG_*
} solid_fx_config_t;

extern solid_fx_config_t solid_fx;

void solid_fx_save(void);
bool solid_fx_via_command(uint8_t *data, uint8_t length); // true if the message was a Solid FX one
