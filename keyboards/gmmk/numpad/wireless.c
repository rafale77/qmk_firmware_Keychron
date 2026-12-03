// SPDX-License-Identifier: GPL-2.0-or-later
#include QMK_KEYBOARD_H
#include "wireless.h"
#include "uart.h"
#include "host.h"
#include "action_util.h"

#define RADIO_BOOT_MS 1500
#define RADIO_BAUD 115200
#define RADIO_POLL_MS 1000
#define RADIO_BATTERY_MS 5000
#define RADIO_RECONNECT_MS 30000
#define RADIO_DISCOVER_STEP 6 // polls without a connection before becoming discoverable
#define INPUT_DEBOUNCE_MS 100

#ifdef WIRELESS_DEBUG
#    define wl_dbg(...) uprintf(__VA_ARGS__)
#else
#    define wl_dbg(...) \
        do {            \
        } while (0)
#endif

typedef enum { CONN_UNKNOWN, CONN_DISCONNECTED, CONN_DISCOVER, CONN_CONNECTED } conn_state_t;

extern host_driver_t chibios_driver;

static bool         radio_ready          = false;
static bool         radio_off            = false;
static bool         bt_active            = false;
static conn_state_t conn_state           = CONN_UNKNOWN;
static uint8_t      host_leds            = 0; // bit 0 = Num Lock
static uint8_t      battery_pct          = 100;
static bool         pair_requested       = false;
static bool         disconnect_requested = false;
static uint32_t     boot_timer           = 0;

typedef struct {
    bool     state;
    bool     last_raw;
    uint32_t t;
} debounced_t;
static debounced_t bt_switch, usb_det;

static void debounce(debounced_t *d, bool raw) {
    if (raw != d->last_raw) {
        d->last_raw = raw;
        d->t        = timer_read32();
    } else if (raw != d->state && timer_elapsed32(d->t) >= INPUT_DEBOUNCE_MS) {
        d->state = raw;
    }
}

static bool connected(void) { return conn_state == CONN_CONNECTED; }

static void radio_send(const uint8_t *buf, uint16_t len) {
    gpio_write_pin_high(RADIO_WAKE_PIN);
    wait_us(100);
    uart_transmit(buf, len);
    wait_us((uint32_t)len * 100 + 300); // let the last byte leave the shifter
    gpio_write_pin_low(RADIO_WAKE_PIN);
}
#define RADIO_CMD(s) radio_send((const uint8_t *)(s), sizeof(s) - 1)

/* ---- Bluetooth host driver ---- */
static uint8_t bt_keyboard_leds(void) { return host_leds; }

static void bt_send_keyboard(report_keyboard_t *report) {
    if (!radio_ready || !connected()) return;
    uint8_t buf[17] = {'A', 'T', '+', 'H', 'I', 'D', '=', 0x01};
    buf[8]          = report->mods; // payload: modifiers, then six keycodes
    for (uint8_t i = 0; i < 6; i++) buf[9 + i] = report->keys[i];
    buf[15] = '\r';
    buf[16] = '\n';
    radio_send(buf, sizeof(buf));
}

static void bt_send_extra(report_extra_t *report) {
    if (!radio_ready || !connected() || report->report_id != REPORT_ID_CONSUMER) return;
    uint8_t buf[17] = {'A', 'T', '+', 'H', 'I', 'D', '=', 0x02};
    buf[8]          = report->usage & 0xFF; // little-endian (unverified)
    buf[9]          = report->usage >> 8;
    buf[15]         = '\r';
    buf[16]         = '\n';
    radio_send(buf, sizeof(buf));
}

static void bt_send_nkro(report_nkro_t *report) { (void)report; } // 6KRO only on this path
static void bt_send_mouse(report_mouse_t *report) { (void)report; }

static host_driver_t bt_driver = {.keyboard_leds = bt_keyboard_leds, .send_keyboard = bt_send_keyboard, .send_nkro = bt_send_nkro, .send_mouse = bt_send_mouse, .send_extra = bt_send_extra};

/* ---- radio replies ---- */
static void handle_line(const char *line) {
    if (strncmp(line, "+CONN:", 6) == 0) {
        if (strncmp(line + 6, "Connected", 9) == 0) conn_state = CONN_CONNECTED;
        else if (strncmp(line + 6, "Discover", 8) == 0) conn_state = CONN_DISCOVER;
        else if (strncmp(line + 6, "Disc", 4) == 0) conn_state = CONN_DISCONNECTED;
    } else if (strcmp(line, "+EVENT:0004") == 0) {
        conn_state = CONN_CONNECTED;
    } else if (strcmp(line, "+EVENT:0002") == 0) {
        conn_state = CONN_DISCOVER;
    } else if (strcmp(line, "+EVENT:0001") == 0) {
        conn_state = CONN_DISCONNECTED; // inferred
    } else if (strncmp(line, "+LEDPAGE:", 9) == 0) {
        uint8_t leds = line[9] & 1;
        if (leds != host_leds) {
            host_leds = leds;
            if (bt_active) led_set(host_leds);
        }
    }
}

static void radio_poll(void) {
    static char    line[64];
    static uint8_t n = 0;
    while (uart_available()) {
        uint8_t c = uart_read();
        if (c == '\n') {
            line[n] = 0;
            wl_dbg("RX: '%s'\n", line);
            handle_line(line);
            n = 0;
        } else if (c != '\r') {
            if (n < sizeof(line) - 1) line[n++] = (c >= 32 && c < 127) ? c : '.';
            else n = 0;
        }
    }
}

/* ---- USB / Bluetooth selection ---- */
static void transport_task(void) {
    bool want_bt = connected() && bt_switch.state && !usb_det.state;
    if (want_bt == bt_active) return;
    bt_active = want_bt;
    clear_keyboard(); // release anything held on the old path
    host_set_driver(want_bt ? &bt_driver : &chibios_driver);
    if (want_bt) led_set(host_leds);
    clear_keyboard();
}

/* ---- public API ---- */
bool wireless_connected(void) { return connected(); }
bool wireless_bt_switch_on(void) { return bt_switch.state; }
bool wireless_usb_present(void) { return usb_det.state; }
void wireless_start_pairing(void) { pair_requested = true; }
void wireless_disconnect(void) { disconnect_requested = true; }
void wireless_set_battery(uint8_t percent) { battery_pct = percent; }

void wireless_init(void) {
    gpio_set_pin_input(BT_SWITCH_PIN);
    gpio_set_pin_input(USB_DETECT_PIN);
    gpio_set_pin_output(RADIO_WAKE_PIN);
    gpio_write_pin_low(RADIO_WAKE_PIN);
    gpio_set_pin_output(RADIO_ENABLE_PIN);
    gpio_write_pin_high(RADIO_ENABLE_PIN); // radio on, as the stock firmware does at boot

    bool sw  = gpio_read_pin(BT_SWITCH_PIN) != 0;
    bool usb = gpio_read_pin(USB_DETECT_PIN) != 0;
    bt_switch = (debounced_t){sw, sw, timer_read32()};
    usb_det   = (debounced_t){usb, usb, timer_read32()};

    keymap_config.nkro = false; // the Bluetooth path carries 6KRO reports only
    boot_timer         = timer_read32();
}

void wireless_shutdown(void) {
    if (radio_ready) RADIO_CMD("AT+DEEPSLEEP\r\n");
    gpio_write_pin_low(RADIO_ENABLE_PIN);
    radio_off   = true;
    radio_ready = false;
    conn_state  = CONN_UNKNOWN;
    transport_task();
}

void wireless_task(void) {
    static uint32_t t_poll = 0, t_batt = 0, t_reconnect = 0;
    static uint8_t  step      = 0;
    static bool     led_phase = false;

    debounce(&bt_switch, gpio_read_pin(BT_SWITCH_PIN) != 0);
    debounce(&usb_det, gpio_read_pin(USB_DETECT_PIN) != 0);
    if (radio_off) return;

    if (!radio_ready) {
        if (timer_elapsed32(boot_timer) < RADIO_BOOT_MS) return; // give the radio time to boot
        uart_init(RADIO_BAUD);
        radio_ready = true;
        t_poll = t_batt = t_reconnect = timer_read32();
        return;
    }
    radio_poll();

    if (pair_requested) {
        pair_requested = false;
        RADIO_CMD("AT+DISCOVER\r\n");
    } else if (disconnect_requested) {
        disconnect_requested = false;
        RADIO_CMD("AT+DISCONN\r\n");
    } else if (timer_elapsed32(t_poll) >= RADIO_POLL_MS) {
        t_poll = timer_read32();
        if (step == 0) {
            RADIO_CMD("AT\r\n");
            step++;
        } else if (step == 1) {
            RADIO_CMD("AT+CONN\r\n"); // reconnect to the last paired host
            step++;
        } else if (!connected() && step == RADIO_DISCOVER_STEP) {
            RADIO_CMD("AT+DISCOVER\r\n"); // nobody came back: become discoverable (temporary behaviour)
            step++;
        } else {
            if (step < 250) step++;
            if (led_phase && connected()) RADIO_CMD("AT+LEDPAGE?\r\n"); // host lock-LED state
            else RADIO_CMD("AT+CONN?\r\n");
            led_phase = !led_phase;
        }
    } else if (conn_state == CONN_DISCONNECTED && step > RADIO_DISCOVER_STEP && timer_elapsed32(t_reconnect) >= RADIO_RECONNECT_MS) {
        t_reconnect = timer_read32();
        RADIO_CMD("AT+CONN\r\n"); // lost the host (unverified that this helps)
    } else if (connected() && timer_elapsed32(t_batt) >= RADIO_BATTERY_MS) {
        t_batt    = timer_read32();
        uint8_t b = battery_pct;
        if (b == 10 || b == 13) b++; // precaution: no raw LF or CR byte inside the command
        uint8_t buf[14] = {'A', 'T', '+', 'B', 'A', 'T', 'T', 'E', 'R', 'Y', '=', 0, '\r', '\n'};
        buf[11]         = b;
        radio_send(buf, sizeof(buf));
    }

    transport_task();
}
