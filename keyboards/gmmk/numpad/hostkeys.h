#pragma once
#include "quantum.h"

// Host keycodes, run by the physical_chords module (Num Lock + 1 / 2 / 3 / +, see numpad.c)
enum hostkeys_keycodes {
    HK_HOST_1 = QK_KB_0,
    HK_HOST_2,
    HK_HOST_3,
    HK_PAIR,
};

bool hostkeys_process(uint16_t keycode, keyrecord_t *record); // from process_record_kb
void hostkeys_task(void);                                     // every pass
void hostkeys_indicators(uint8_t led_min, uint8_t led_max);   // from the RGB indicator callback
