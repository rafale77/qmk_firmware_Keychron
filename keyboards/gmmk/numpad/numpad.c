/* Copyright 2021 Glorious, LLC <salman@pcgamingrace.com>
 * Modified 2022 by rustedaperture for qmk_firmware
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "quantum.h"
#include "wireless.h"
#include "analog.h"
#include "atomic_util.h"
#ifdef MIDI_ENABLE
#    include "qmk_midi.h"
#endif
#ifdef VIA_ENABLE
#    include "via.h"
#endif
#include "physical_chords.h"

// ---- Key matrix: QMK's stock column scan, plus the knob's push switch ----
// Based on the matrix code by Cameron Varley (@RustedAperture). The keys are scanned as in QMK's matrix.c; the
// only addition is the knob's switch (CALC, matrix [2,3]), read directly from B8 while column 3 is scanned.
// This definition overrides QMK's weak matrix_read_rows_on_col().
static const pin_t row_pins[MATRIX_ROWS] = MATRIX_ROW_PINS;
static const pin_t col_pins[MATRIX_COLS] = MATRIX_COL_PINS;

static void select_col(uint8_t col) {
    ATOMIC_BLOCK_FORCEON {
        gpio_set_pin_output(col_pins[col]);
        gpio_write_pin_low(col_pins[col]);
    }
}

static void unselect_col(uint8_t col) {
    ATOMIC_BLOCK_FORCEON {
#ifdef MATRIX_UNSELECT_DRIVE_HIGH
        gpio_set_pin_output(col_pins[col]);
        gpio_write_pin_high(col_pins[col]);
#else
        gpio_set_pin_input_high(col_pins[col]);
#endif
    }
}

void matrix_read_rows_on_col(matrix_row_t current_matrix[], uint8_t current_col, matrix_row_t row_shifter) {
    bool key_pressed = false;

    select_col(current_col);
    matrix_output_select_delay();

    for (uint8_t row_index = 0; row_index < MATRIX_ROWS; row_index++) {
        if (current_col == 3 && row_index == 2 && gpio_read_pin(B8)) { // the knob's switch: high = pressed
            current_matrix[row_index] |= row_shifter;
        } else if (gpio_read_pin(row_pins[row_index]) == 0) { // row pin low: the key in this column is pressed
            current_matrix[row_index] |= row_shifter;
            key_pressed = true;
        } else {
            current_matrix[row_index] &= ~row_shifter;
        }
    }

    unselect_col(current_col);
    matrix_output_unselect_delay(current_col, key_pressed); // wait for all row signals to go high
}

#ifdef RGB_MATRIX_ENABLE

const aw20216s_led_t PROGMEM g_aw20216s_leds[AW20216S_LED_COUNT] = {
/* Refer to AW20216S manual for these locations
 *   driver
 *   |     R location
 *   |     |          G location
 *   |     |          |          B location
 *   |     |          |          | */
    {0, SW1_CS4,  SW1_CS5,  SW1_CS6  },  //  0  NUM
    {0, SW2_CS4,  SW2_CS5,  SW2_CS6  },  //  1  /
    {0, SW1_CS7,  SW1_CS8,  SW1_CS9  },  //  2  *
    {0, SW2_CS7,  SW2_CS8,  SW2_CS9  },  //  3  -
    {0, SW3_CS4,  SW3_CS5,  SW3_CS6  },  //  4  7
    {0, SW4_CS4,  SW4_CS5,  SW4_CS6  },  //  5  8
    {0, SW3_CS7,  SW3_CS8,  SW3_CS9  },  //  6  9
    {0, SW4_CS7,  SW4_CS8,  SW4_CS9  },  //  7  +
    {0, SW5_CS4,  SW5_CS5,  SW5_CS6  },  //  8  4
    {0, SW6_CS4,  SW6_CS5,  SW6_CS6  },  //  9  5
    {0, SW5_CS7,  SW5_CS8,  SW5_CS9  },  //  10 6
    {0, SW7_CS4,  SW7_CS5,  SW7_CS6  },  //  11 1
    {0, SW8_CS4,  SW8_CS5,  SW8_CS6  },  //  12 2
    {0, SW7_CS7,  SW7_CS8,  SW7_CS9  },  //  13 3
    {0, SW8_CS7,  SW8_CS8,  SW8_CS9  },  //  14 ENTER
    {0, SW9_CS4,  SW9_CS5,  SW9_CS6  },  //  15 0
    {0, SW9_CS7,  SW9_CS8,  SW9_CS9  },  //  16 .
    {0, SW1_CS1,  SW1_CS2,  SW1_CS3  },  //  17 LED18
    {0, SW2_CS1,  SW2_CS2,  SW2_CS3  },  //  18 LED19
    {0, SW3_CS1,  SW3_CS2,  SW3_CS3  },  //  19 LED20
    {0, SW4_CS1,  SW4_CS2,  SW4_CS3  },  //  20 LED21
    {0, SW5_CS1,  SW5_CS2,  SW5_CS3  },  //  21 LED22
    {0, SW6_CS1,  SW6_CS2,  SW6_CS3  },  //  22 LED23
    {0, SW7_CS1,  SW7_CS2,  SW7_CS3  },  //  23 LED24
    {0, SW1_CS10, SW1_CS11, SW1_CS12 },  //  24 LED27
    {0, SW2_CS10, SW2_CS11, SW2_CS12 },  //  25 LED28
    {0, SW3_CS10, SW3_CS11, SW3_CS12 },  //  26 LED29
    {0, SW4_CS10, SW4_CS11, SW4_CS12 },  //  27 LED30
    {0, SW5_CS10, SW5_CS11, SW5_CS12 },  //  28 LED31
    {0, SW6_CS10, SW6_CS11, SW6_CS12 },  //  29 LED32
    {0, SW7_CS10, SW7_CS11, SW7_CS12 },  //  30 LED33
};

#    ifdef AW20216S_PW_EN_PIN

static void numpad_early_init(void);

// Runs from ChibiOS boardInit(), i.e. BEFORE QMK's keyboard_setup() and so before the first access to the external flash
// (the SPI EEPROM is initialised first thing in keyboard_setup()). The stock firmware powers the LED driver and the radio
// before it touches the flash; the LED driver shares the SPI bus, and unpowered it can disturb the bus.
void board_init(void) {
    gpio_set_pin_output(AW20216S_PW_EN_PIN);
    gpio_set_pin_output(RADIO_ENABLE_PIN);
    gpio_write_pin_high(AW20216S_PW_EN_PIN);
    gpio_write_pin_high(RADIO_ENABLE_PIN);
    gpio_set_pin_output(NUMPAD_EXT_FLASH_CS_PIN); // flash deselected
    gpio_write_pin_high(NUMPAD_EXT_FLASH_CS_PIN);
}

void keyboard_pre_init_kb(void) {
    // The rails are already up (board_init); repeated here so the pin state is certain.
    gpio_set_pin_output(AW20216S_PW_EN_PIN);
    gpio_set_pin_output(RADIO_ENABLE_PIN);
    gpio_write_pin_high(AW20216S_PW_EN_PIN);
    gpio_write_pin_high(RADIO_ENABLE_PIN);
    gpio_set_pin_output(NUMPAD_EXT_FLASH_CS_PIN); // external flash (stock settings) stays deselected: it shares the SPI bus with the LED driver
    gpio_write_pin_high(NUMPAD_EXT_FLASH_CS_PIN);

    numpad_early_init();
    keyboard_pre_init_user();
}
#    endif

// Host switching and pairing (physical_chords module): hold Num Lock, then hold
// 1 / 2 / 3 / + for 1.5 s. Matrix positions, so VIA changes cannot affect them.
const physical_chord_t physical_chords[] = {
    {3, 0, HK_HOST_1}, // Num Lock + 1: host 1
    {3, 1, HK_HOST_2}, // Num Lock + 2: host 2
    {3, 2, HK_HOST_3}, // Num Lock + 3: host 3
    {1, 3, HK_PAIR},   // Num Lock + +: pair the current host slot
};
const uint8_t physical_chords_count = ARRAY_SIZE(physical_chords);

// Runs before the chord module, so keys it swallows still wake the radio
bool pre_process_record_kb(uint16_t keycode, keyrecord_t *record) {
    if (record->event.pressed) wireless_wake(); // any key wakes a sleeping radio
    return pre_process_record_user(keycode, record);
}

bool process_record_kb(uint16_t keycode, keyrecord_t *record) {
    if (!hostkeys_process(keycode, record)) return false;
    return process_record_user(keycode, record);
}

// ---- Slider: backlight brightness or MIDI control change, chosen in VIA ----
// Set in the VIA "Slider" menu and saved in the keyboard EEPROM block (see below).
typedef enum { SLIDER_BRIGHTNESS = 0, SLIDER_MIDI_CC = 1 } slider_mode_t;

typedef struct {
    uint8_t mode;    // slider_mode_t
    uint8_t cc;      // MIDI controller number, 0-127
    uint8_t channel; // MIDI channel, 1-16
} slider_config_t;

#define SLIDER_DEFAULT_CC 7 // channel volume
#define SLIDER_DEFAULT_CHANNEL 1

#define SLIDER_MIN_READING 8   // reading with the slider at the bottom stop
#define SLIDER_MAX_READING 950 // the value you settled on
#define SLIDER_HYSTERESIS 5
#define SLIDER_MIDI_MIN_MOVE 4 // raw counts the slider must move before another MIDI message is sent

// VIA custom channel 0, value ids 10 = function, 11 = MIDI CC number, 12 = MIDI channel (saved by numpad_eeprom_save)
#define SLIDER_VIA_MODE 10
#define SLIDER_VIA_CC 11
#define SLIDER_VIA_CHANNEL 12

static slider_config_t slider_cfg = {SLIDER_BRIGHTNESS, SLIDER_DEFAULT_CC, SLIDER_DEFAULT_CHANNEL};

static bool slider_resync = true; // after boot or a function change: take the slider position without acting on it

void slider_task(void) {
    static uint8_t divisor  = 0;
    static int16_t last_val = -1;  // brightness the slider last applied; -1 = not synced yet
#ifdef MIDI_ENABLE
    static int16_t last_raw = -1;  // reading behind the last MIDI message
    static int16_t last_cc  = -1;  // MIDI value last sent
#endif
    if (divisor++) return;         // run once every 256 passes

    uint16_t reading = analogReadPin(SLIDER_PIN);
    if (reading < SLIDER_MIN_READING) reading = SLIDER_MIN_READING;
    if (reading > SLIDER_MAX_READING) reading = SLIDER_MAX_READING;

    if (slider_cfg.mode == SLIDER_MIDI_CC) {
#ifdef MIDI_ENABLE
        uint8_t val = ((uint32_t)(reading - SLIDER_MIN_READING) * 127) / (SLIDER_MAX_READING - SLIDER_MIN_READING);
        if (slider_resync) { // just switched to MIDI (or booted): remember where the slider is, send nothing yet
            slider_resync = false;
            last_raw      = reading;
            last_cc       = val;
            last_val      = -1;
            return;
        }
        if (val != last_cc && abs((int16_t)reading - last_raw) >= SLIDER_MIDI_MIN_MOVE) {
            last_raw = reading;
            last_cc  = val;
            midi_send_cc(&midi_device, (uint8_t)(slider_cfg.channel - 1) & 0x0F, slider_cfg.cc & 0x7F, val);
        }
#endif
        return;
    }

    uint8_t val = ((uint32_t)(reading - SLIDER_MIN_READING) * RGB_MATRIX_MAXIMUM_BRIGHTNESS) / (SLIDER_MAX_READING - SLIDER_MIN_READING);

    // The slider position is the brightness while the knob is moved, and it is never saved (no EEPROM writes).
    // At boot, and after switching back from MIDI, the lights keep their brightness until the knob moves.
    if (last_val < 0 || slider_resync) {
        slider_resync = false;
        last_val      = val;
        return;
    }
    bool at_end = (val == 0 || val == RGB_MATRIX_MAXIMUM_BRIGHTNESS);
    if (abs((int16_t)val - last_val) >= SLIDER_HYSTERESIS || (at_end && val != last_val)) {
        last_val  = val;
        hsv_t hsv = rgb_matrix_get_hsv();
        rgb_matrix_sethsv_noeeprom(hsv.h, hsv.s, val);
    }
}

#ifdef VIA_ENABLE
static bool slider_via_command(uint8_t *data, uint8_t length) {
    // data = [ command_id, channel_id, value_id, value_data... ]
    if (data[1] != id_custom_channel || data[2] < SLIDER_VIA_MODE || data[2] > SLIDER_VIA_CHANNEL) return false;
    uint8_t *v = &data[3];
    if (data[0] == id_custom_set_value) {
        if (data[2] == SLIDER_VIA_MODE) {
            uint8_t m = v[0] == SLIDER_MIDI_CC ? SLIDER_MIDI_CC : SLIDER_BRIGHTNESS;
#    ifndef MIDI_ENABLE
            m = SLIDER_BRIGHTNESS;
#    endif
            if (m != slider_cfg.mode) slider_resync = true;
            slider_cfg.mode = m;
        } else if (data[2] == SLIDER_VIA_CC) {
            slider_cfg.cc = v[0] & 0x7F;
        } else {
            slider_cfg.channel = (v[0] < 1) ? 1 : (v[0] > 16 ? 16 : v[0]);
        }
        return true;
    }
    if (data[0] == id_custom_get_value) {
        v[0] = data[2] == SLIDER_VIA_MODE ? slider_cfg.mode : (data[2] == SLIDER_VIA_CC ? slider_cfg.cc : slider_cfg.channel);
        return true;
    }
    return false;
}
#endif // VIA_ENABLE

// ---- Saved wireless host/paired state (keyboard EEPROM block) ----
// Bytes 0-4 held the Solid FX settings before they moved to the solid_fx module;
// the host data keeps its old position so existing pairings survive the update.
typedef struct {
    uint8_t slider_mode, slider_cc, slider_channel, slider_magic; // slider function (see "Slider" above), valid when slider_magic matches
    uint8_t unused;
    uint8_t host, paired, magic, reserved;
} numpad_eeprom_t;

_Static_assert((EECONFIG_KB_DATA_SIZE) >= sizeof(numpad_eeprom_t), "Define EECONFIG_KB_DATA_SIZE 9 in config.h");

#define HOST_DATA_MAGIC 0x5A
#define SLIDER_DATA_MAGIC 0xA7 // above any old Solid FX fade byte (fade + 1 <= 101), so old data is never mistaken for slider data
static uint8_t saved_host   = 1;
static uint8_t saved_paired = 0x00; // nothing saved yet: no host is paired
static bool    saved_valid  = false; // false when nothing was saved yet (first start, or the EEPROM was wiped)

static void numpad_eeprom_save(void) {
    numpad_eeprom_t d = {slider_cfg.mode, slider_cfg.cc, slider_cfg.channel, SLIDER_DATA_MAGIC, 0, saved_host, saved_paired, HOST_DATA_MAGIC, 0};
    eeconfig_update_kb_datablock(&d, 0, sizeof(d));
}

static void numpad_eeprom_load(void) {
    numpad_eeprom_t d;
    eeconfig_read_kb_datablock(&d, 0, sizeof(d));
    if (d.magic == HOST_DATA_MAGIC) {
        saved_host   = (d.host >= 1 && d.host <= 3) ? d.host : 1;
        saved_paired = d.paired & 0x07;
        saved_valid  = true;
    }
    if (d.slider_magic == SLIDER_DATA_MAGIC) {
        slider_cfg.mode    = d.slider_mode == SLIDER_MIDI_CC ? SLIDER_MIDI_CC : SLIDER_BRIGHTNESS;
        slider_cfg.cc      = d.slider_cc & 0x7F;
        slider_cfg.channel = (d.slider_channel >= 1 && d.slider_channel <= 16) ? d.slider_channel : SLIDER_DEFAULT_CHANNEL;
    }
}

uint8_t numpad_saved_host(void) { return saved_host; }
uint8_t numpad_saved_paired(void) { return saved_paired; }
void    numpad_save_wireless(uint8_t host, uint8_t paired_mask) {
    if (host == saved_host && paired_mask == saved_paired) return;
    saved_host   = host;
    saved_paired = paired_mask;
    numpad_eeprom_save();
}

// ---- VIA custom values: the slider's function, then Solid FX (module) ----
// config.h defines SOLID_FX_NO_VIA_HANDLER so this handler runs first and passes the rest on.
#ifdef VIA_ENABLE
#    include "via.h"
#    include "solid_fx.h"
void via_custom_value_command_kb(uint8_t *data, uint8_t length) {
    if (data[0] == id_custom_save && data[1] == id_custom_channel) numpad_eeprom_save(); // the slider settings go with Solid FX's save
    if (slider_via_command(data, length)) return;
    if (!solid_fx_via_command(data, length)) data[0] = id_unhandled; // not ours: let VIA's built-in channels handle it
}
#endif

// ---- Sidelights: QMK RGB Light effects shown on the sidelight LEDs ----
#if defined(RGB_MATRIX_ENABLE) && defined(RGBLIGHT_ENABLE)
#    define NUMPAD_SIDELIGHTS

static rgb_t side_leds[RGBLIGHT_LED_COUNT];

// RGB Light "driver" with no hardware: it only remembers the colors RGB Light computes
static void side_init(void) {}
static void side_set_color(int index, uint8_t red, uint8_t green, uint8_t blue) {
    if (index >= 0 && index < RGBLIGHT_LED_COUNT) side_leds[index] = (rgb_t){red, green, blue};
}
static void side_set_color_all(uint8_t red, uint8_t green, uint8_t blue) {
    for (int i = 0; i < RGBLIGHT_LED_COUNT; i++) side_set_color(i, red, green, blue);
}
static void side_flush(void) {}

const rgblight_driver_t rgblight_driver = {
    .init          = side_init,
    .set_color     = side_set_color,
    .set_color_all = side_set_color_all,
    .flush         = side_flush,
};




// Paint the remembered colors onto the sidelight LEDs every frame
bool rgb_matrix_indicators_advanced_kb(uint8_t led_min, uint8_t led_max) {
    if (!rgb_matrix_indicators_advanced_user(led_min, led_max)) {
        return false;
    }
    bool blink = battery_warning_blink();
    uint8_t k = 0; // position among the sidelight LEDs, counted from LED 0
    for (uint8_t i = 0; i < RGB_MATRIX_LED_COUNT; i++) {
        if (!HAS_FLAGS(g_led_config.flags[i], LED_FLAG_UNDERGLOW)) continue;
        if (i >= led_min && i < led_max) {
            rgb_t c = blink ? (rgb_t){160, 0, 0} : ((k < RGBLIGHT_LED_COUNT) ? side_leds[k] : (rgb_t){0, 0, 0});
            rgb_matrix_set_color(i, c.r, c.g, c.b);
        }
        k++;
    }
      hostkeys_indicators(led_min, led_max);
    return true;
}
#endif

// ---- Early init: radio and battery are brought up in keyboard_pre_init_kb, i.e. BEFORE QMK's keyboard_init() ----
// keyboard_init() is what starts RGBLight (and so any saved animated sidelight mode), so the wireless side is
// now ready first. Its saved host/paired state is loaded first.
static void numpad_early_init(void) {
    wireless_init(); // first, right after the PW_EN rail: this unit only boots reliably in this order
    battery_init();
    numpad_eeprom_load();
    wireless_restore(saved_host, saved_paired, saved_valid);
}

void keyboard_post_init_kb(void) {
    wireless_rebase_timers(); // wireless_init() ran in pre-init, before QMK's timer restarted
  #ifdef NUMPAD_SIDELIGHTS
      rgb_matrix_set_flags_noeeprom(LED_FLAG_KEYLIGHT | LED_FLAG_MODIFIER); // effects run on the keys only
  #endif
    keyboard_post_init_user();
}
#endif


void housekeeping_task_kb(void) {
    battery_task();
    hostkeys_task();
    wireless_task();
    slider_task();
}
