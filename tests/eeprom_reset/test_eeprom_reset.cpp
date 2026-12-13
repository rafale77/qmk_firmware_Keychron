/* Copyright 2026 rafale77
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 * Host tests for modules/rafale77/eeprom_reset.
 *
 * The test platform gives us a fake, manually advanced timer and an emulated
 * EEPROM, so the hold-to-erase state machine can be driven end to end:
 *   - time is controlled with set_time()/advance_time()
 *   - "settings are saved" is observable with eeconfig_enable()/eeconfig_is_enabled()
 *   - soft_reset_keyboard() is harmless here (mcu_reset() is empty, wait_ms()
 *     only advances the fake clock)
 */

#include <gtest/gtest.h>

#include <cstring>

extern "C" {
#include "quantum.h"
#include "keycodes.h"
#include "eeconfig.h"
// The module's own header (not on the test include path): hold/solid timings.
#include "../../modules/rafale77/eeprom_reset/eeprom_reset.h"

void set_time(uint32_t t);
void advance_time(uint32_t ms);

bool process_record_eeprom_reset(uint16_t keycode, keyrecord_t *record);
void housekeeping_task_eeprom_reset(void);
void bootmagic_reset_eeprom(void);
}

namespace {

keyrecord_t make_record(uint8_t row, uint8_t col, bool pressed) {
    keyrecord_t rec   = {};
    rec.event.key.row = row;
    rec.event.key.col = col;
    rec.event.pressed = pressed;
    rec.event.time    = timer_read();
    return rec;
}

// Press or release EE_CLR at (row, col); returns what the module decided.
// EE_CLR is always swallowed (the module handles it), so this is false either way.
bool send_eeprom_key(uint8_t row, uint8_t col, bool pressed) {
    keyrecord_t rec = make_record(row, col, pressed);
    return process_record_eeprom_reset(QK_CLEAR_EEPROM, &rec);
}

class EepromResetTest : public ::testing::Test {
   protected:
    void SetUp() override {
        set_time(0);
        eeconfig_enable(); // known starting point: settings are saved
    }
    void TearDown() override {
        send_eeprom_key(0, 0, false); // a release returns the module to IDLE
    }
};

TEST_F(EepromResetTest, ShortHoldDoesNotErase) {
    EXPECT_FALSE(send_eeprom_key(2, 3, true)); // EE_CLR down: swallowed
    advance_time(1000);
    housekeeping_task_eeprom_reset();
    advance_time(1999); // 2999 ms held: one millisecond short
    housekeeping_task_eeprom_reset();
    EXPECT_TRUE(eeconfig_is_enabled());

    send_eeprom_key(2, 3, false); // let go: cancels
    advance_time(10000);
    housekeeping_task_eeprom_reset();
    EXPECT_TRUE(eeconfig_is_enabled());
}

TEST_F(EepromResetTest, FullHoldErasesAndRestarts) {
    EXPECT_FALSE(send_eeprom_key(2, 3, true));
    advance_time(EEPROM_RESET_HOLD_MS);
    housekeeping_task_eeprom_reset(); // HOLDING -> CONFIRMED (solid red)
    EXPECT_TRUE(eeconfig_is_enabled()); // not erased yet

    advance_time(EEPROM_RESET_SOLID_MS - 1);
    housekeeping_task_eeprom_reset();
    EXPECT_TRUE(eeconfig_is_enabled()); // one millisecond short of the erase

    advance_time(1);
    housekeeping_task_eeprom_reset(); // erase + soft reset
    EXPECT_FALSE(eeconfig_is_enabled());
}

TEST_F(EepromResetTest, ReleaseDuringSolidRedCancels) {
    send_eeprom_key(1, 1, true);
    advance_time(EEPROM_RESET_HOLD_MS);
    housekeeping_task_eeprom_reset(); // CONFIRMED, blinking done
    send_eeprom_key(1, 1, false); // let go during the solid red
    advance_time(5000);
    housekeeping_task_eeprom_reset();
    EXPECT_TRUE(eeconfig_is_enabled());
}

TEST_F(EepromResetTest, RePressRestartsTheHold) {
    send_eeprom_key(0, 0, true);
    advance_time(2500);
    housekeeping_task_eeprom_reset(); // still HOLDING
    send_eeprom_key(0, 0, false); // cancel
    send_eeprom_key(0, 0, true); // a new press restarts the blink

    advance_time(2999);
    housekeeping_task_eeprom_reset(); // 2999 ms from the new press: not yet
    EXPECT_TRUE(eeconfig_is_enabled());
    advance_time(1);
    housekeeping_task_eeprom_reset(); // now CONFIRMED, still not erased
    EXPECT_TRUE(eeconfig_is_enabled());
}

TEST_F(EepromResetTest, OtherKeycodesPassThrough) {
    keyrecord_t rec = make_record(0, 0, true);
    EXPECT_TRUE(process_record_eeprom_reset(KC_A, &rec));
    rec.event.pressed = false;
    EXPECT_TRUE(process_record_eeprom_reset(KC_A, &rec));
    EXPECT_TRUE(eeconfig_is_enabled());
}

TEST_F(EepromResetTest, BootmagicOnlyEntersBootloader) {
    // The module replaces QMK's weak bootmagic_reset_eeprom(), which also
    // erases the EEPROM: holding the bootmagic key must not wipe settings.
    bootmagic_reset_eeprom();
    EXPECT_TRUE(eeconfig_is_enabled());
}

} // namespace