// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef enum { WL_EVENT_NONE = 0, WL_EVENT_CONNECTED, WL_EVENT_TIMEOUT } wl_event_t;

void wireless_init(void);                    // once, from keyboard_post_init_kb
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
