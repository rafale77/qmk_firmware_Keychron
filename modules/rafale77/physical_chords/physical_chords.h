// Copyright 2026 rafale77
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Physical chords: built-in functions bound to PHYSICAL key positions, so they
// keep working whatever VIA assigns to the keys.
//
// Hold the trigger key, then hold a chord key for PHYSICAL_CHORDS_HOLD_MS: the
// chord's function runs. Nothing is typed while a chord is possible:
//   - a chord key pressed while the trigger is held is swallowed; released early,
//     it does nothing (and cancels the trigger's own key, see below);
//   - the trigger key passes through at once when VIA gives it a key that only
//     acts while held (layer keys such as MO/LT, modifiers, mod-taps). Any other
//     key on the trigger is held back and sent as a tap on release, only if no
//     chord key was pressed meanwhile.
// Keys that are not in the chord table are never affected.
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "action.h"

// ---- Keyboard config.h ----
// Required: matrix position of the trigger key.
//   #define PHYSICAL_CHORDS_TRIGGER_ROW 5
//   #define PHYSICAL_CHORDS_TRIGGER_COL 10
#ifndef PHYSICAL_CHORDS_HOLD_MS
#    define PHYSICAL_CHORDS_HOLD_MS 1500 // how long the chord key must be held
#endif

typedef struct {
    uint8_t  row;
    uint8_t  col;
    uint16_t keycode; // function to run, processed like a key press of that keycode
} physical_chord_t;

// ---- Provided by the keyboard (at most 32 entries) ----
extern const physical_chord_t physical_chords[];
extern const uint8_t          physical_chords_count;

// Runs a chord's function: called with a press when the hold time is reached and
// with a release when the chord key is let go. The default passes the keycode to
// process_record_kb(), where keyboard and library keycodes are handled.
void physical_chords_fire(uint16_t keycode, keyrecord_t *record);
