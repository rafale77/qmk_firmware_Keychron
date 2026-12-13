/* Copyright 2026 rafale77
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include "test_common.h"

// Community modules are written for keyboard builds. Two things a host test
// build does not have:
//   QMK_KEYBOARD_H  - the keyboard's own header; quantum.h is enough here
//   ASSERT_COMMUNITY_MODULES_MIN_API_VERSION - generated into community_modules.h
#define QMK_KEYBOARD_H "quantum.h"
#define ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(a, b, c)

// Keyboard builds get the module plumbing declared in the generated
// community_modules.h; host builds do not have it. Declare the hook the
// module's default physical_chords_fire() calls (the weak definitions live
// in quantum.c / keyboard.c).
#include "action.h"

#ifdef __cplusplus
extern "C" {
#endif

bool process_record_modules(uint16_t keycode, keyrecord_t *record);

#ifdef __cplusplus
}
#endif

// The module requires the trigger key position (the test matrix is 4x10).
#define PHYSICAL_CHORDS_TRIGGER_ROW 3
#define PHYSICAL_CHORDS_TRIGGER_COL 9