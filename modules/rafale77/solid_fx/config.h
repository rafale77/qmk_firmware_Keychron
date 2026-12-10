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

// Saved settings: hue, sat, val, fade % (module datablock, API 1.1.3).
#define EECONFIG_MODULE_SOLID_FX_DATA_SIZE 4
