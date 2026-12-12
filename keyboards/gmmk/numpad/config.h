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

#pragma once

#define EECONFIG_KB_DATA_SIZE 9

/* Host switching chords (physical_chords module): trigger = Num Lock position.
 * Table in numpad.c. */
#define PHYSICAL_CHORDS_TRIGGER_ROW 0
#define PHYSICAL_CHORDS_TRIGGER_COL 0
#define PHYSICAL_CHORDS_HOLD_MS 1500
#define SLIDER_PIN B0
#define MIDI_ADVANCED

#define SPI_DRIVER SPIDQ
#define SPI_SCK_PIN B3
#define SPI_MOSI_PIN B5
#define SPI_MISO_PIN B4

#define AW20216S_CS_PIN_1 B12
#define AW20216S_EN_PIN A15
#define AW20216S_PW_EN_PIN B13

// The external SPI flash (chip select B6) is no longer used for the EEPROM, see the readme ("EEPROM").
// #define EXTERNAL_FLASH_SPI_SLAVE_SELECT_PIN B6
// Its chip select is still held high at start-up so the chip ignores the LED driver on the shared SPI bus.
#define NUMPAD_EXT_FLASH_CS_PIN B6

#define ENCODER_RESOLUTION 4
#define TAP_CODE_DELAY 10 // ms between press and release of taps QMK sends itself; sets the encoder's volume key taps (ENCODER_MAP_KEY_DELAY)

#define SOLID_SPLASH_RING_WIDTH  80
#define SOLID_SPLASH_MAX_RADIUS  150

#define NO_USB_STARTUP_CHECK
//#define WIRELESS_DEBUG        // uncomment (with CONSOLE_ENABLE = yes, MIDI_ENABLE = no) to log radio traffic
#define RADIO_WAKE_PIN A8
#define BT_SWITCH_PIN C14
#define BATTERY_PIN A0
#define CHARGE_STATUS_PIN C13 // low = charging (inferred from the stock firmware)
#define CHARGE_STATUS_PIN C13           // low = charging (inferred from the stock firmware)
#define RADIO_ENABLE_PIN B14 // powers/enables the radio (high at boot, as the stock firmware does)
#define USB_DETECT_PIN B9 // high = USB cable present (inferred from the stock firmware)

// Solid FX Wide, Cross and Nexus: this layout's key pitch is 45 units across but only 16 down, so shrink
// horizontal distances (16/45 = 36%) to make them spread evenly in all directions.
#define SOLID_FX_X_SCALE_PCT 36

// The numpad has its own VIA custom values (slider function) next to Solid FX's: numpad.c routes both.
#define SOLID_FX_NO_VIA_HANDLER
