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
 * Host tests for modules/rafale77/boot_greeting ("Hi!" style).
 *
 * RGB Matrix is not compiled on the host, so this test provides stand-in
 * definitions (declared in config.h) that record what the module asked the
 * lighting to do. Time is driven by the test platform's fake timer
 * (set_time()/advance_time()).
 */

#include <gtest/gtest.h>

#include <tuple>
#include <vector>

extern "C" {
#include "quantum.h"
// The module's own header (not on the test include path).
#include "../../modules/rafale77/boot_greeting/boot_greeting.h"

void set_time(uint32_t t);
void advance_time(uint32_t ms);

void keyboard_post_init_boot_greeting(void);
void housekeeping_task_boot_greeting(void);
bool rgb_matrix_indicators_advanced_boot_greeting(uint8_t led_min, uint8_t led_max);
}

namespace {

// ---- RGB Matrix stand-in state ----
bool     stub_enabled = false;
uint8_t  stub_hue     = 80;
uint8_t  stub_sat     = 255;
uint8_t  stub_val     = 128; // the "saved" brightness
int      enable_calls;
int      disable_calls;
int      sethsv_calls;

// Every rgb_matrix_set_color() call: (led, r, g, b).
using LedWrite = std::tuple<uint8_t, uint8_t, uint8_t, uint8_t>;
std::vector<LedWrite> color_writes;

// The last color written for a LED, or an all-zero tuple if never written.
LedWrite last_write_for(uint8_t led) {
    for (auto it = color_writes.rbegin(); it != color_writes.rend(); ++it) {
        if (std::get<0>(*it) == led) return *it;
    }
    return {};
}

class BootGreetingTest : public ::testing::Test {
   protected:
    void SetUp() override {
        set_time(0);
        stub_enabled  = false;
        stub_hue      = 80;
        stub_sat      = 255;
        stub_val      = 128;
        enable_calls  = 0;
        disable_calls = 0;
        sethsv_calls  = 0;
        color_writes.clear();
    }
};

TEST_F(BootGreetingTest, DarkBoardStartsDarkAndEnabled) {
    keyboard_post_init_boot_greeting();
    EXPECT_EQ(enable_calls, 1); // switched on for the greeting
    EXPECT_TRUE(stub_enabled);
    EXPECT_EQ(stub_val, 0); // the normal effect starts dark
    EXPECT_EQ(sethsv_calls, 1);
}

TEST_F(BootGreetingTest, PatternShownThenEffectFadesIn) {
    stub_enabled = true; // lighting was already on
    keyboard_post_init_boot_greeting();
    EXPECT_EQ(enable_calls, 0); // untouched
    EXPECT_EQ(stub_val, 0);

    // During the show the pattern keys are drawn in full white.
    advance_time(500);
    color_writes.clear();
    rgb_matrix_indicators_advanced_boot_greeting(0, 110);
    auto w = last_write_for(100);
    ASSERT_NE(w, LedWrite{});
    EXPECT_EQ(std::get<1>(w), 255);
    EXPECT_EQ(std::get<2>(w), 255);
    EXPECT_EQ(std::get<3>(w), 255);

    // Mid-fade (t = 1250): brightness ramps toward the saved value.
    advance_time(750);
    housekeeping_task_boot_greeting();
    EXPECT_EQ(stub_val, 64); // 128 * 250 / 500

    // End of the fade (t = 1500): back to the saved brightness, still on.
    advance_time(250);
    housekeeping_task_boot_greeting();
    EXPECT_EQ(stub_val, 128);
    EXPECT_EQ(disable_calls, 0);

    // The show is over: the indicator no longer draws anything.
    color_writes.clear();
    rgb_matrix_indicators_advanced_boot_greeting(0, 110);
    EXPECT_TRUE(color_writes.empty());
}

TEST_F(BootGreetingTest, DarkBoardIsSwitchedOffAgain) {
    keyboard_post_init_boot_greeting(); // lighting was off
    ASSERT_EQ(enable_calls, 1);

    advance_time(BOOT_GREETING_SHOW_MS + BOOT_GREETING_FADE_MS);
    housekeeping_task_boot_greeting();
    EXPECT_EQ(disable_calls, 1); // switched off again afterwards
    EXPECT_FALSE(stub_enabled);

    color_writes.clear();
    rgb_matrix_indicators_advanced_boot_greeting(0, 110);
    EXPECT_TRUE(color_writes.empty());
}

TEST_F(BootGreetingTest, UserBrightnessChangeStopsTheRamp) {
    stub_enabled = true;
    keyboard_post_init_boot_greeting();
    ASSERT_EQ(stub_val, 0);

    advance_time(600);
    rgb_matrix_sethsv_noeeprom(stub_hue, stub_sat, 200); // the user changes brightness

    advance_time(650); // t = 1250: mid-fade
    housekeeping_task_boot_greeting();
    EXPECT_EQ(stub_val, 200); // the module leaves it alone

    advance_time(250); // t = 1500: end of the greeting
    housekeeping_task_boot_greeting();
    EXPECT_EQ(stub_val, 200); // ...and does not restore the saved value
}

} // namespace

// ---- What the keyboard would provide ----

extern "C" const boot_greeting_key_t boot_greeting_keys[] = {
    {0, 0}, {0, 1}, {0, 2}, // the keys that form the pattern
};
extern "C" const uint8_t boot_greeting_keys_count = 3;

static led_config_t make_led_config() {
    led_config_t c    = {};
    c.matrix_co[0][0] = 100; // distinct LED indices for the pattern keys
    c.matrix_co[0][1] = 101;
    c.matrix_co[0][2] = 102;
    return c;
}
extern "C" const led_config_t g_led_config = make_led_config();

// ---- RGB Matrix stand-ins ----

extern "C" uint8_t rgb_matrix_is_enabled(void) { return stub_enabled; }
extern "C" void    rgb_matrix_enable_noeeprom(void) {
    stub_enabled = true;
    enable_calls++;
}
extern "C" void rgb_matrix_disable_noeeprom(void) {
    stub_enabled = false;
    disable_calls++;
}
extern "C" uint8_t rgb_matrix_get_hue(void) { return stub_hue; }
extern "C" uint8_t rgb_matrix_get_sat(void) { return stub_sat; }
extern "C" uint8_t rgb_matrix_get_val(void) { return stub_val; }
extern "C" void    rgb_matrix_sethsv_noeeprom(uint16_t hue, uint8_t sat, uint8_t val) {
    stub_hue = hue;
    stub_sat = sat;
    stub_val = val;
    sethsv_calls++;
}
extern "C" void rgb_matrix_set_color(int index, uint8_t r, uint8_t g, uint8_t b) {
    color_writes.emplace_back((uint8_t)index, r, g, b);
}