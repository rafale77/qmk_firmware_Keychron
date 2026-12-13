// Copyright 2026 rafale77
// SPDX-License-Identifier: GPL-2.0-or-later
//
// EEPROM reset: erasing the settings is always deliberate.
//
//   * Bootmagic (holding the bootmagic key at power-up) only enters the bootloader. QMK's default also erases the
//     EEPROM, which wipes the saved settings every time the key is used to get into DFU for a flash. Define
//     EEPROM_RESET_KEEP_BOOTMAGIC to keep QMK's default instead.
//   * The EE_CLR keycode (QK_CLEAR_EEPROM) does not erase at once: it must be held EEPROM_RESET_HOLD_MS, with the
//     key's LED blinking red, then stays solid red for EEPROM_RESET_SOLID_MS and the settings are erased and the
//     keyboard restarts. Letting go cancels at any point, including during the solid red (the same as on the R100).
//
// It works for EE_CLR on a normal key and for EE_CLR fired by a physical_chords chord (the chord module passes its
// keycodes through the module hooks).
//
// The LED that blinks is the one under the key that was pressed (for a chord, the chord's key); RGB Matrix only.
//
// ---- Keyboard config.h (all optional) ----
//   #define EEPROM_RESET_HOLD_MS 3000   // blink time while EE_CLR is held, before the erase
//   #define EEPROM_RESET_SOLID_MS 1000  // solid red time right before the erase
//   #define EEPROM_RESET_KEEP_BOOTMAGIC // optional: keep QMK's default bootmagic, which also erases the EEPROM
#pragma once

#ifndef EEPROM_RESET_HOLD_MS
#    define EEPROM_RESET_HOLD_MS 3000
#endif
#ifndef EEPROM_RESET_SOLID_MS
#    define EEPROM_RESET_SOLID_MS 1000
#endif
