#pragma once
#include <stdint.h>
#include <stdbool.h>

void wireless_init(void);                       // once, from keyboard_post_init_kb
void wireless_task(void);                       // every pass, from housekeeping_task_kb
bool wireless_connected(void);                  // radio reports a connected host
bool wireless_bt_switch_on(void);               // Off/BT slide switch
bool wireless_usb_present(void);                // USB cable present
void wireless_start_pairing(void);              // AT+DISCOVER
void wireless_disconnect(void);                 // AT+DISCONN
void wireless_set_battery(uint8_t percent);     // reported to the host every few seconds
void wireless_shutdown(void);                   // radio off (critical battery)
