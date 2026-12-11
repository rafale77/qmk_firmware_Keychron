// SPDX-License-Identifier: GPL-2.0-or-later
#include QMK_KEYBOARD_H
#include "slider.h"
#include "analog.h"
#ifdef MIDI_ENABLE
#    include "qmk_midi.h"
#endif
#ifdef VIA_ENABLE
#    include "via.h"
#endif

#define SLIDER_MIN_READING 8   // reading with the slider at the bottom stop
#define SLIDER_MAX_READING 950 // the value you settled on
#define SLIDER_HYSTERESIS 5
#define SLIDER_MIDI_MIN_MOVE 4 // raw counts the slider must move before another MIDI message is sent

#define SLIDER_VIA_MODE 10
#define SLIDER_VIA_CC 11
#define SLIDER_VIA_CHANNEL 12

slider_config_t slider_cfg = {SLIDER_BRIGHTNESS, SLIDER_DEFAULT_CC, SLIDER_DEFAULT_CHANNEL};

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

    if (last_val < 0 || slider_resync) { // first read after boot or after switching back: remember the position, keep the saved brightness
        slider_resync = false;
        last_val      = val;
        return;
    }
    bool at_end = (val == 0 || val == RGB_MATRIX_MAXIMUM_BRIGHTNESS);
    if (abs((int16_t)val - last_val) >= SLIDER_HYSTERESIS || (at_end && val != last_val)) {
        last_val  = val;
        hsv_t hsv = rgb_matrix_get_hsv();
        rgb_matrix_sethsv(hsv.h, hsv.s, val);
    }
}

bool slider_via_command(uint8_t *data, uint8_t length) {
#ifdef VIA_ENABLE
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
#endif
    return false;
}
