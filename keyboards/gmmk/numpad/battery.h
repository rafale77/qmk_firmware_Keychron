#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef enum { BATTERY_NORMAL = 0, BATTERY_WARNING, BATTERY_LOW, BATTERY_CRITICAL, BATTERY_SHUTDOWN } battery_level_t;

void            battery_init(void);
void            battery_task(void);
uint8_t         battery_percent(void);
bool            battery_charging(void);
battery_level_t battery_level(void);
bool            battery_warning_blink(void); // true during the red blink window
