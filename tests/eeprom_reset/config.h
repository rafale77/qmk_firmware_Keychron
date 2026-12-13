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