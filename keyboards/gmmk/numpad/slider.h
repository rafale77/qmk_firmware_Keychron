#pragma once
#include <stdint.h>
#include <stdbool.h>

// What the slider controls. Set in VIA ("Slider" menu), saved in the keyboard EEPROM block.
typedef enum { SLIDER_BRIGHTNESS = 0, SLIDER_MIDI_CC = 1 } slider_mode_t;

typedef struct {
    uint8_t mode;    // slider_mode_t
    uint8_t cc;      // MIDI controller number, 0-127
    uint8_t channel; // MIDI channel, 1-16
} slider_config_t;

extern slider_config_t slider_cfg;

#define SLIDER_DEFAULT_CC 7 // channel volume
#define SLIDER_DEFAULT_CHANNEL 1

void slider_task(void);

// VIA custom channel 0, value ids 10 = function, 11 = MIDI CC number, 12 = MIDI channel.
// Returns true when the message was one of these (they are not saved here: see numpad.c).
bool slider_via_command(uint8_t *data, uint8_t length);
