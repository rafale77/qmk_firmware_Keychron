// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "quantum.h"

typedef enum { WL_EVENT_NONE = 0, WL_EVENT_CONNECTED, WL_EVENT_TIMEOUT } wl_event_t;

void wireless_init(void);                    // once, from keyboard_pre_init_kb, right after the radio rail comes up
void wireless_rebase_timers(void);                               // from keyboard_post_init_kb: QMK's timer restarts after pre-init
void wireless_restore(uint8_t saved_host, uint8_t saved_paired, bool saved_valid); // saved host / paired state (saved_valid = something was saved), applied after wireless_init
void wireless_task(void);                    // every pass, from housekeeping_task_kb
bool wireless_connected(void);               // the radio reports a connected host
bool wireless_bt_switch_on(void);            // Off/BT slide switch
bool wireless_usb_present(void);             // USB cable present
void wireless_set_battery(uint8_t percent);  // reported to the host every few seconds
void wireless_shutdown(void);                // radio off for good (critical battery)
void wireless_disconnect(void);              // drop the current host

uint8_t    wireless_host(void);                 // current host slot, 1..3
void       wireless_select_host(uint8_t host);  // paired: connect for 15 s; otherwise pair for 15 s; then deep sleep
void       wireless_start_pairing(void);        // discoverable on the current slot for 15 s
bool       wireless_pairing(void);              // the discoverable window is open
bool       wireless_connecting(void);           // trying to reach a paired host
void       wireless_wake(void);                 // key activity: wakes the radio from deep sleep
wl_event_t wireless_pop_event(void);            // CONNECTED / TIMEOUT, reported once each

// Persistence, implemented in numpad.c (weak defaults live in wireless.c)
uint8_t numpad_saved_host(void);
uint8_t numpad_saved_paired(void);
void    numpad_save_wireless(uint8_t host, uint8_t paired_mask);

// ---- Battery monitor (wireless.c) ----
typedef enum { BATTERY_NORMAL = 0, BATTERY_WARNING, BATTERY_LOW, BATTERY_CRITICAL, BATTERY_SHUTDOWN } battery_level_t;

void            battery_init(void);
void            battery_task(void);
uint8_t         battery_percent(void);
bool            battery_charging(void);
battery_level_t battery_level(void);
bool            battery_warning_blink(void); // true during the red blink window

// ---- Host keys (wireless.c): keycodes run by the physical_chords module (Num Lock + 1 / 2 / 3 / +, see numpad.c) ----
enum hostkeys_keycodes {
    HK_HOST_1 = QK_KB_0,
    HK_HOST_2,
    HK_HOST_3,
    HK_PAIR,
};

bool hostkeys_process(uint16_t keycode, keyrecord_t *record); // from process_record_kb
void hostkeys_task(void);                                     // every pass
void hostkeys_indicators(uint8_t led_min, uint8_t led_max);   // from the RGB indicator callback
