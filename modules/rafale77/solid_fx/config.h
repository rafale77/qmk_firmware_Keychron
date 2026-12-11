// Copyright 2026 rafale77
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Solid FX community module. Only settings that must exist before the keyboard's
// config.h belong here; the color/fade/ring defaults are in solid_fx.h so a
// keyboard's config.h can override them without redefinition warnings.
#pragma once

// The effects react to key presses (enables QMK's last-hit tracker). A keyboard
// that wants reactions on release instead defines RGB_MATRIX_KEYRELEASES.
#if !defined(RGB_MATRIX_KEYPRESSES) && !defined(RGB_MATRIX_KEYRELEASES)
#    define RGB_MATRIX_KEYPRESSES
#endif

// Heatmap keeps its heat per key in QMK's RGB frame buffer (MATRIX_ROWS x MATRIX_COLS bytes).
#ifndef RGB_MATRIX_FRAMEBUFFER_EFFECTS
#    define RGB_MATRIX_FRAMEBUFFER_EFFECTS
#endif

// Saved settings: hue, sat, val, fade %, hue travel, flags (module datablock, API 1.1.3).
#define EECONFIG_MODULE_SOLID_FX_DATA_SIZE 6
