#pragma once
#include "quantum.h"

bool hostkeys_process(keyrecord_t *record);                   // from process_record_kb
void hostkeys_task(void);                                     // every pass
void hostkeys_indicators(uint8_t led_min, uint8_t led_max);   // from the RGB indicator callback
