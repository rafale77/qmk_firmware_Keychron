// Copyright 2026 rafale77
// SPDX-License-Identifier: GPL-2.0-or-later
#include QMK_KEYBOARD_H
#include "physical_chords.h"

ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(1, 0, 0);

#if !defined(PHYSICAL_CHORDS_TRIGGER_ROW) || !defined(PHYSICAL_CHORDS_TRIGGER_COL)
#    error "physical_chords: define PHYSICAL_CHORDS_TRIGGER_ROW and PHYSICAL_CHORDS_TRIGGER_COL in config.h"
#endif

static bool        trigger_down;      // physical trigger key is held
static bool        trigger_held_back; // its key was not sent on press
static bool        trigger_used;      // a chord key was pressed while it was held
static bool        replay_trigger;    // send the held-back trigger key as a tap (from the task)
static bool        replaying;
static uint32_t    swallowed; // chord keys whose release must be swallowed (bit = table index)
static int8_t      pending = -1;
static bool        fired;
static uint16_t    pending_timer;
static keyrecord_t pending_record;

__attribute__((weak)) void physical_chords_fire(uint16_t keycode, keyrecord_t *record) {
    // Like a key press: the other modules see it first (for example eeprom_reset handles EE_CLR), then the keyboard.
    // This module's own hook is switched off meanwhile, the record carries the chord key's position.
    replaying   = true;
    bool handle = process_record_modules(keycode, record);
    replaying   = false;
    if (handle) process_record_kb(keycode, record);
}

// Keys that do nothing until held: sending them on press cannot type anything.
static bool acts_while_held(uint16_t keycode) {
    return IS_MODIFIER_KEYCODE(keycode) || IS_QK_MOMENTARY(keycode) || IS_QK_LAYER_MOD(keycode) || IS_QK_LAYER_TAP(keycode) || IS_QK_MOD_TAP(keycode) || IS_QK_LAYER_TAP_TOGGLE(keycode) || IS_QK_ONE_SHOT_LAYER(keycode) || IS_QK_ONE_SHOT_MOD(keycode);
}

static int8_t chord_index(uint8_t row, uint8_t col) {
    uint8_t n = physical_chords_count < 32 ? physical_chords_count : 32;
    for (uint8_t i = 0; i < n; i++) {
        if (physical_chords[i].row == row && physical_chords[i].col == col) return (int8_t)i;
    }
    return -1;
}

static void fire(bool pressed) {
    keyrecord_t rec    = pending_record;
    rec.event.pressed  = pressed;
    rec.event.time     = timer_read() | 1;
    physical_chords_fire(physical_chords[pending].keycode, &rec);
}

bool process_record_physical_chords(uint16_t keycode, keyrecord_t *record) {
    if (replaying) return true;
    uint8_t row     = record->event.key.row;
    uint8_t col     = record->event.key.col;
    bool    pressed = record->event.pressed;
    if (row >= MATRIX_ROWS || col >= MATRIX_COLS) return true; // encoder and combo events

    if (row == PHYSICAL_CHORDS_TRIGGER_ROW && col == PHYSICAL_CHORDS_TRIGGER_COL) {
        if (pressed) {
            trigger_down      = true;
            trigger_used      = false;
            trigger_held_back = !acts_while_held(keycode);
            return !trigger_held_back;
        }
        trigger_down = false;
        if (pending >= 0 && !fired) pending = -1; // chord not confirmed yet: cancel
        if (trigger_held_back) {
            trigger_held_back = false;
            if (!trigger_used) replay_trigger = true; // plain tap
            return false;
        }
        return true;
    }

    int8_t idx = chord_index(row, col);
    if (idx < 0) return true;
    uint32_t bit = 1UL << idx;
    if (pressed) {
        if (!trigger_down) return true;
        swallowed |= bit;
        trigger_used = true;
        if (!(pending >= 0 && fired)) { // one chord at a time; a newer key restarts the wait
            pending        = idx;
            fired          = false;
            pending_timer  = timer_read();
            pending_record = *record;
        }
        return false;
    }
    if (swallowed & bit) {
        swallowed &= ~bit;
        if (pending == idx) {
            if (fired) fire(false);
            pending = -1;
            fired   = false;
        }
        return false;
    }
    return true;
}

void housekeeping_task_physical_chords(void) {
    if (replay_trigger) {
        replay_trigger = false;
        replaying      = true;
        action_exec(MAKE_KEYEVENT(PHYSICAL_CHORDS_TRIGGER_ROW, PHYSICAL_CHORDS_TRIGGER_COL, true));
        action_exec(MAKE_KEYEVENT(PHYSICAL_CHORDS_TRIGGER_ROW, PHYSICAL_CHORDS_TRIGGER_COL, false));
        replaying = false;
    }
    if (pending >= 0 && !fired && trigger_down && timer_elapsed(pending_timer) >= PHYSICAL_CHORDS_HOLD_MS) {
        fired = true;
        fire(true);
    }
}
