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
 * Host tests for modules/rafale77/physical_chords.
 *
 * The test stands in for the keyboard: it provides the chord table and a
 * strong override of the module's weak physical_chords_fire(), which records
 * what fired instead of routing it through the keymap. Time is driven by the
 * test platform's fake timer (set_time()/advance_time()).
 */

#include <gtest/gtest.h>

#include <cstring>
#include <utility>
#include <vector>

#include "test_driver.hpp"
#include "test_fixture.hpp"

extern "C" {
#include "quantum.h"
#include "keycodes.h"
// The module's own header (not on the test include path).
#include "../../modules/rafale77/physical_chords/physical_chords.h"

void set_time(uint32_t t);
void advance_time(uint32_t ms);

bool process_record_physical_chords(uint16_t keycode, keyrecord_t *record);
void housekeeping_task_physical_chords(void);
}

namespace {

// What physical_chords_fire() was called with: (keycode, pressed).
std::vector<std::pair<uint16_t, bool>> g_fired;

bool send(uint8_t row, uint8_t col, uint16_t keycode, bool pressed) {
    keyrecord_t rec   = {};
    rec.event.key.row = row;
    rec.event.key.col = col;
    rec.event.pressed = pressed;
    rec.event.time    = timer_read();
    return process_record_physical_chords(keycode, &rec);
}

// Inherits the standard TestFixture: the replayed tap goes through
// action_exec(), which dispatches keymap lookups to the active fixture.
class PhysicalChordsTest : public TestFixture {
   protected:
    // The replayed tap reaches send_keyboard_report(), which dispatches to the
    // most recently constructed driver. Keep one alive for the whole fixture;
    // NiceMock keeps the (expected here) replays from producing warnings.
    testing::NiceMock<TestDriver> driver;

    void SetUp() override {
        set_time(0);
        g_fired.clear();
        set_keymap({KeymapKey(0, PHYSICAL_CHORDS_TRIGGER_COL, PHYSICAL_CHORDS_TRIGGER_ROW, KC_A)});
    }
    void TearDown() override {
        // Let every key go so the module's statics return to their initial
        // state for the next test (chord keys first, then the trigger).
        send(2, 4, KC_NO, false);
        send(2, 5, KC_NO, false);
        send(PHYSICAL_CHORDS_TRIGGER_ROW, PHYSICAL_CHORDS_TRIGGER_COL, KC_NO, false);
    }
};

TEST_F(PhysicalChordsTest, ChordFiresAfterHoldTime) {
    EXPECT_FALSE(send(3, 9, KC_A, true)); // trigger: held back, not typed
    EXPECT_FALSE(send(2, 4, KC_NO, true)); // chord key: swallowed

    advance_time(PHYSICAL_CHORDS_HOLD_MS - 1);
    housekeeping_task_physical_chords();
    EXPECT_TRUE(g_fired.empty()); // one millisecond short

    advance_time(1);
    housekeeping_task_physical_chords();
    ASSERT_EQ(g_fired.size(), 1u);
    EXPECT_EQ(g_fired[0].first, QK_CLEAR_EEPROM); // the table's keycode
    EXPECT_TRUE(g_fired[0].second); // fired as a press

    EXPECT_FALSE(send(2, 4, KC_NO, false)); // release: swallowed
    ASSERT_EQ(g_fired.size(), 2u);
    EXPECT_FALSE(g_fired[1].second); // ...and fired as a release

    // Trigger release is swallowed too; a chord was used, so no replay.
    EXPECT_FALSE(send(3, 9, KC_A, false));
}

TEST_F(PhysicalChordsTest, EarlyReleaseCancelsTheChord) {
    send(3, 9, KC_A, true);
    send(2, 4, KC_NO, true);
    advance_time(1000);
    EXPECT_FALSE(send(2, 4, KC_NO, false)); // let go before 1500 ms

    advance_time(2000);
    housekeeping_task_physical_chords(); // the wait is over: nothing may fire
    EXPECT_TRUE(g_fired.empty());
    send(3, 9, KC_A, false);
}

TEST_F(PhysicalChordsTest, ChordKeyAlonePassesThrough) {
    EXPECT_TRUE(send(2, 4, KC_A, true)); // no trigger held: untouched
    EXPECT_TRUE(send(2, 4, KC_A, false));
    EXPECT_TRUE(g_fired.empty());
}

TEST_F(PhysicalChordsTest, LayerTriggerKeyIsNotHeldBack) {
    // A key that only acts while held (MO/LT, modifiers, mod-taps) is sent on
    // press; the chord still works around it.
    EXPECT_TRUE(send(3, 9, MO(1), true));
    EXPECT_FALSE(send(2, 5, KC_NO, true));

    advance_time(PHYSICAL_CHORDS_HOLD_MS);
    housekeeping_task_physical_chords();
    ASSERT_EQ(g_fired.size(), 1u);
    EXPECT_EQ(g_fired[0].first, KC_A); // the second table entry
    EXPECT_TRUE(g_fired[0].second);

    send(2, 5, KC_NO, false);
    ASSERT_EQ(g_fired.size(), 2u);
    EXPECT_FALSE(g_fired[1].second);
    EXPECT_TRUE(send(3, 9, MO(1), false)); // passes through on release
}

TEST_F(PhysicalChordsTest, PlainTapIsReplayedOnRelease) {
    EXPECT_FALSE(send(3, 9, KC_A, true)); // held back
    EXPECT_FALSE(send(3, 9, KC_A, false)); // queued as a plain tap

    // The housekeeping task replays it through action_exec(): the replayed KC_A
    // is pressed and released through the driver (the fixture's keymap maps it).
    // What matters here is that it does not fire a chord and does not disturb
    // the module.
    housekeeping_task_physical_chords();
    EXPECT_TRUE(g_fired.empty());

    // A second plain tap still replays (the module is reusable).
    EXPECT_FALSE(send(3, 9, KC_A, true));
    EXPECT_FALSE(send(3, 9, KC_A, false));
    housekeeping_task_physical_chords();
    EXPECT_TRUE(g_fired.empty());
}

TEST_F(PhysicalChordsTest, NewerKeyRestartsTheWait) {
    send(3, 9, KC_A, true);
    send(2, 4, KC_NO, true); // pending: chord 0
    advance_time(1000);
    send(2, 5, KC_NO, true); // a newer key restarts the wait

    advance_time(PHYSICAL_CHORDS_HOLD_MS - 1);
    housekeeping_task_physical_chords();
    EXPECT_TRUE(g_fired.empty()); // 1499 ms from the second press

    advance_time(1);
    housekeeping_task_physical_chords();
    ASSERT_EQ(g_fired.size(), 1u);
    EXPECT_EQ(g_fired[0].first, KC_A); // chord 1 fired, not chord 0

    send(2, 5, KC_NO, false); // release the fired chord
    ASSERT_EQ(g_fired.size(), 2u);
    send(2, 4, KC_NO, false); // release the older, never-fired key: nothing more
    EXPECT_EQ(g_fired.size(), 2u);
    send(3, 9, KC_A, false);
}

TEST_F(PhysicalChordsTest, OffMatrixPositionsPassThrough) {
    // Encoder and combo events carry positions outside the matrix.
    EXPECT_TRUE(send(9, 9, KC_A, true));
    EXPECT_TRUE(send(1, 1, KC_A, true)); // inside the matrix, not in the table
    EXPECT_TRUE(g_fired.empty());
}

} // namespace

// ---- What the keyboard would provide ----

extern "C" const physical_chord_t physical_chords[] = {
    {2, 4, QK_CLEAR_EEPROM}, // like the boards: a held chord erases the settings
    {2, 5, KC_A},
};
extern "C" const uint8_t physical_chords_count = 2;

// Strong override of the module's weak default: record instead of routing.
extern "C" void physical_chords_fire(uint16_t keycode, keyrecord_t *record) {
    g_fired.emplace_back(keycode, record->event.pressed);
}