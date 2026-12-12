// SPDX-License-Identifier: GPL-2.0-or-later
//
// Bluetooth driver for the GMMK Numpad's on-board radio module (text AT commands over UART1).
//
// - three host slots (AT+KEYBOARD=n), pairing, reconnecting, deep sleep
// - key reports over Bluetooth with acknowledgment and retry
// - battery level reports
// - battery monitor (level thresholds, brightness cap, shutdown) and the host-key feedback LEDs, further down
// - automatic recovery: filler frame, wake pulse, hardware reset of the radio

#include QMK_KEYBOARD_H
#include "wireless.h"
#include "uart.h"
#include "host.h"
#include "action_util.h"
#include "analog.h"

/* ---- timing ---- */
#define RADIO_BAUD 115200
#define RADIO_BOOT_MS 1500         // after power-up or reset, on USB
#define RADIO_BOOT_BATTERY_MS 3000 // on battery: give the module more time
#define RADIO_POLL_MS 1000         // AT+CONN? / AT+LEDPAGE? every second
#define RADIO_BATTERY_MS 5000      // battery report interval
#define INPUT_DEBOUNCE_MS 100
#define CONNECT_WINDOW_MS 15000    // connect / stay discoverable this long, then deep sleep
#define CONNECT_FIRST_MS 6000      // slot of unknown state (nothing saved): reconnect this long, then start pairing
#define STEP_SETTLE_MS 300
#ifndef SLOT_REPLY_TIMEOUT_MS
#    define SLOT_REPLY_TIMEOUT_MS 1200 // after AT+KEYBOARD=n the module restarts: send nothing for this long
#endif
#define SLOT_PING_TIMEOUT_MS (SLOT_REPLY_TIMEOUT_MS + 1500) // then a wake pulse and pings, then a radio reset
#define DISCONN_EVENT_TIMEOUT_MS 2000                       // wait this long for +EVENT:0008 after AT+DISCONN
#define POST_CONNECT_QUIET_MS 1000                          // send nothing right after a connection is made
#ifndef POST_PAIR_QUIET_MS
#    define POST_PAIR_QUIET_MS 10000 // a freshly paired host is busy bonding and reading services
#endif
#define LOST_HOST_MS 3000 // connection gone this long = start reconnecting
#ifndef HOST_SWITCH_DISCONNECT
#    define HOST_SWITCH_DISCONNECT 1 // 0 = no AT+DISCONN before switching slots
#endif

/* ---- reliability ---- */
#define ACK_TIMEOUT_MS 24       // the stock firmware waits about this long for the module's OK
#define ACK_ATTEMPTS 4          // first send, then (filler + resend) three times
#define RADIO_RESET_LOW_MS 1000 // PB14 low for 1 s resets the radio
#define RADIO_SILENCE_MS 10000  // no line from the radio for this long = stuck
#define RADIO_MAX_RESETS 5      // give up after this many resets without any reply

#define KEYQ_SIZE 8
#define KEYQ_MAX_AGE_MS 5000

#ifdef WIRELESS_DEBUG
#    define wl_dbg(...) uprintf(__VA_ARGS__)
static void dbg_cmd(const char *what, const uint8_t *buf, uint16_t len) {
    char    s[17];
    uint8_t n = len < 16 ? len : 16;
    for (uint8_t i = 0; i < n; i++) s[i] = (buf[i] >= 32 && buf[i] < 127) ? buf[i] : '.';
    s[n] = 0;
    uprintf("%s '%s'\n", what, s);
}
#else
#    define wl_dbg(...) \
        do {            \
        } while (0)
#endif

typedef enum { CONN_UNKNOWN, CONN_DISCONNECTED, CONN_DISCOVER, CONN_CONNECTED } conn_state_t;
typedef enum { MODE_STARTUP, MODE_SELECT, MODE_CONNECTING, MODE_PAIRING, MODE_ONLINE, MODE_SLEEPING } wl_mode_t;

extern host_driver_t chibios_driver;

// Defaults when numpad.c does not provide persistence
__attribute__((weak)) uint8_t numpad_saved_host(void) { return 1; }
__attribute__((weak)) uint8_t numpad_saved_paired(void) { return 0; }
__attribute__((weak)) void numpad_save_wireless(uint8_t host, uint8_t paired_mask) {
    (void)host;
    (void)paired_mask;
}

static bool         radio_ready          = false; // UART is up
static bool         radio_off            = false; // shut down for good (critical battery)
static bool         radio_gave_up        = false; // too many failed resets; a key press retries
static bool         resetting            = false;
static bool         radio_stuck          = false; // a command could not be acknowledged
static bool         bt_active            = false;
static conn_state_t conn_state           = CONN_UNKNOWN;
static wl_mode_t    mode                 = MODE_STARTUP;
static wl_event_t   pending_event        = WL_EVENT_NONE;
static uint8_t      host_leds            = 0; // bit 0 = Num Lock
static uint8_t      battery_pct          = 100;
static uint8_t      host                 = 1; // current slot, 1..3
static uint8_t      paired_mask          = 0; // bit n-1 = slot n has been paired
static uint8_t      unknown_mask         = 0; // bit n-1 = nothing saved for slot n: try reconnecting before pairing
static bool         request_pending      = false;
static uint8_t      request_host         = 1;
static bool         request_pair         = false;
static bool         request_force        = false; // explicit pairing: forget the "paired" flag first
static bool         disconnect_requested = false;
static uint8_t      sel_step             = 0;
static bool         sel_pair             = false;
static bool         sel_disconnect       = false;
static uint16_t     sel_wait_ms          = 0;
static uint32_t     sel_t0               = 0;
static uint8_t      reply_before         = 0;
static uint8_t      ping_stage           = 0;
static uint8_t      evt8_before          = 0;
static uint32_t     mode_t0              = 0;
static uint32_t     lost_t0              = 0;
static uint32_t     online_t0            = 0;
static uint16_t     quiet_ms             = POST_CONNECT_QUIET_MS;
static uint8_t      reply_count          = 0; // counts OK and ERROR replies
static uint8_t      evt8_count           = 0; // counts +EVENT:0008
static uint8_t      resets               = 0;
static uint32_t     radio_up_at          = 0;
static uint32_t     reset_timer          = 0;
static uint32_t     last_rx              = 0;
static uint32_t     req_t0               = 0; // start of the current host request (debug timestamps)
static char         rx_line[64];
static uint8_t      rx_n = 0;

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

static bool     connected(void) { return conn_state == CONN_CONNECTED; }
static uint16_t radio_boot_ms(void) { return usb_det.state ? RADIO_BOOT_MS : RADIO_BOOT_BATTERY_MS; }

/* ---- radio replies ---- */

// Matches "OK" or one stray byte followed by "OK" (the module sends one after a restart)
static bool line_is(const char *line, const char *word) {
    size_t n = strlen(word), l = strlen(line);
    if (l == n) return strcmp(line, word) == 0;
    return l == n + 1 && strcmp(line + 1, word) == 0;
}

static void handle_line(const char *line) {
    last_rx = timer_read32();
    resets  = 0;
    if (line_is(line, "OK") || line_is(line, "ERROR")) {
        reply_count++;
    } else if (strcmp(line, "+EVENT:0008") == 0) {
        evt8_count++; // the module finished tearing down a link / changing slot
    } else if (strncmp(line, "+CONN:", 6) == 0) {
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
    if (!radio_ready) return;
    while (uart_available()) {
        uint8_t c = uart_read();
        if (c == '\n') {
            rx_line[rx_n] = 0;
            wl_dbg("RX +%lu: '%s'\n", (unsigned long)timer_elapsed32(req_t0), rx_line);
            handle_line(rx_line);
            rx_n = 0;
        } else if (c != '\r') {
            if (rx_n < sizeof(rx_line) - 1) rx_line[rx_n++] = (c >= 32 && c < 127) ? c : '.';
            else rx_n = 0;
        }
    }
}

static void radio_flush_rx(void) {
    while (radio_ready && uart_available()) uart_read();
    rx_n = 0;
}

/* ---- sending ---- */
static void radio_send(const uint8_t *buf, uint16_t len) {
    gpio_write_pin_high(RADIO_WAKE_PIN);
    wait_us(100);
    uart_transmit(buf, len);
    wait_us((uint32_t)len * 100 + 300); // let the last byte leave the shifter
    gpio_write_pin_low(RADIO_WAKE_PIN);
}
#define RADIO_CMD(s) radio_send((const uint8_t *)(s), sizeof(s) - 1)

static void radio_wake_pulse(uint16_t ms) {
    gpio_write_pin_high(RADIO_WAKE_PIN);
    wait_ms(ms);
    gpio_write_pin_low(RADIO_WAKE_PIN);
}

// Zero bytes as long as the real frame, then CR LF: completes any half-received frame
static void radio_send_filler(uint8_t frame_len) {
    uint8_t buf[34] = {0};
    if (frame_len > 32) frame_len = 32;
    buf[frame_len]     = '\r';
    buf[frame_len + 1] = '\n';
    radio_send(buf, frame_len + 2);
}

static bool wait_reply(uint8_t before) {
    uint32_t t = timer_read32();
    while (timer_elapsed32(t) < ACK_TIMEOUT_MS) {
        radio_poll();
        if (reply_count != before) return true;
    }
    return false;
}

// Stop-and-wait like the stock firmware: any reply (OK or ERROR) counts as an answer
static bool radio_send_acked(const uint8_t *buf, uint16_t len, uint8_t filler_len) {
    if (!radio_ready || radio_off || resetting) return false;
    radio_poll();
    for (uint8_t attempt = 0; attempt < ACK_ATTEMPTS; attempt++) {
        if (attempt > 0 && filler_len) radio_send_filler(filler_len);
        uint8_t before = reply_count;
        radio_send(buf, len);
        if (wait_reply(before)) return true;
    }
#ifdef WIRELESS_DEBUG
    dbg_cmd("no reply to", buf, len);
#endif
    radio_stuck = true; // wireless_task will reset the radio
    return false;
}
#define RADIO_CMD_ACKED(s) radio_send_acked((const uint8_t *)(s), sizeof(s) - 1, 0)

/* ---- key report queue: keys typed while a host is being reached are delivered afterwards ---- */
typedef struct {
    uint8_t  mods;
    uint8_t  keys[6];
    uint32_t t;
} keyq_t;
static keyq_t  keyq[KEYQ_SIZE];
static uint8_t keyq_head  = 0;
static uint8_t keyq_count = 0;
static bool    last_empty = true; // the host currently sees no keys pressed

static bool report_empty(const report_keyboard_t *r) {
    if (r->mods) return false;
    for (uint8_t i = 0; i < 6; i++) {
        if (r->keys[i]) return false;
    }
    return true;
}

static void keyq_clear(void) {
    keyq_head = keyq_count = 0;
    last_empty             = true;
}

static void keyq_push(const report_keyboard_t *r) {
    if (report_empty(r) && keyq_count == 0 && last_empty) return; // nothing to release
    if (keyq_count == KEYQ_SIZE) {                                 // full: drop the oldest
        keyq_head = (keyq_head + 1) % KEYQ_SIZE;
        keyq_count--;
    }
    keyq_t *e = &keyq[(keyq_head + keyq_count) % KEYQ_SIZE];
    e->mods   = r->mods;
    for (uint8_t i = 0; i < 6; i++) e->keys[i] = r->keys[i];
    e->t = timer_read32();
    keyq_count++;
}

static void send_frame(uint8_t mods, const uint8_t *keys) {
    uint8_t buf[17] = {'A', 'T', '+', 'H', 'I', 'D', '=', 0x01};
    buf[8]          = mods; // payload: modifiers, then six keycodes
    last_empty      = (mods == 0);
    for (uint8_t i = 0; i < 6; i++) {
        buf[9 + i] = keys[i];
        if (keys[i]) last_empty = false;
    }
    buf[15] = '\r';
    buf[16] = '\n';
    radio_send_acked(buf, sizeof(buf), sizeof(buf)); // a report is a full state, so resending is safe
}

static void keyq_flush(void) {
    static const uint8_t none[6] = {0};
    if (!connected() || !keyq_count) return;
    if (timer_elapsed32(online_t0) < quiet_ms) return; // the host is still settling
    if (timer_elapsed32(keyq[keyq_head].t) > KEYQ_MAX_AGE_MS) { // too old: typing it now would surprise the user
        keyq_clear();
        send_frame(0, none); // make sure nothing is left pressed
        return;
    }
    while (keyq_count && connected()) {
        keyq_t e  = keyq[keyq_head];
        keyq_head = (keyq_head + 1) % KEYQ_SIZE;
        keyq_count--;
        send_frame(e.mods, e.keys);
    }
}

/* ---- Bluetooth host driver ---- */
static uint8_t bt_keyboard_leds(void) { return host_leds; }

static void bt_send_keyboard(report_keyboard_t *report) {
    if (!radio_ready) return;
    keyq_push(report);
    keyq_flush(); // sends now if connected, otherwise it waits in the queue
}

static void bt_send_extra(report_extra_t *report) {
    if (!radio_ready || !connected() || report->report_id != REPORT_ID_CONSUMER) return;
    uint8_t buf[17] = {'A', 'T', '+', 'H', 'I', 'D', '=', 0x02};
    buf[8]          = report->usage & 0xFF; // little-endian
    buf[9]          = report->usage >> 8;
    buf[15]         = '\r';
    buf[16]         = '\n';
    radio_send(buf, sizeof(buf)); // the stock firmware does not wait for an OK here
}

static void bt_send_nkro(report_nkro_t *report) { (void)report; } // 6KRO only on this path
static void bt_send_mouse(report_mouse_t *report) { (void)report; }

static host_driver_t bt_driver = {.keyboard_leds = bt_keyboard_leds, .send_keyboard = bt_send_keyboard, .send_nkro = bt_send_nkro, .send_mouse = bt_send_mouse, .send_extra = bt_send_extra};

// Bluetooth carries the keys when running on battery with the switch on. While a host is being
// reached they are queued, so that the first key presses are not lost.
static bool bt_wanted(void) {
    if (!bt_switch.state || usb_det.state || radio_off || radio_gave_up) return false;
    return connected() || mode == MODE_STARTUP || mode == MODE_CONNECTING || mode == MODE_SLEEPING || (mode == MODE_SELECT && !sel_pair);
}

static void transport_task(void) {
    bool want_bt = bt_wanted();
    if (want_bt == bt_active) return;
    bt_active = want_bt;
    clear_keyboard(); // release anything held on the old path
    if (!want_bt) keyq_clear();
    // The Bluetooth path carries 6KRO reports only: switch NKRO off while it is in use and give it back on USB.
    // keymap_config is changed in RAM only, so the NKRO setting stored in EEPROM is not touched.
    static bool nkro_before_bt = false;
    if (want_bt) {
        nkro_before_bt     = keymap_config.nkro;
        keymap_config.nkro = false;
    } else {
        keymap_config.nkro = nkro_before_bt;
    }
    host_set_driver(want_bt ? &bt_driver : &chibios_driver);
    if (want_bt) led_set(host_leds);
    clear_keyboard();
}

/* ---- radio reset: PB14 low for 1 s, then high ---- */
static void radio_reset_begin(void) {
    wl_dbg("radio reset %u (battery %u%%)\n", (unsigned)(resets + 1), (unsigned)battery_pct);
    gpio_write_pin_low(RADIO_ENABLE_PIN);
    conn_state = CONN_UNKNOWN;
    if (++resets > RADIO_MAX_RESETS) { // nothing answers: stop until a key is pressed
        radio_gave_up = true;
        transport_task();
        return;
    }
    reset_timer = timer_read32();
    resetting   = true;
    radio_stuck = false;
    transport_task(); // fall back to USB while the radio is down
}

/* ---- host management ---- */
// A slot needs pairing when it is known not to be paired. With nothing saved (first start, or the EEPROM was wiped by
// a flash) the radio module may still hold the host, so reconnecting is tried first.
static bool needs_pairing(uint8_t h) {
    uint8_t bit = 1 << (h - 1);
    return !(paired_mask & bit) && !(unknown_mask & bit);
}

static void mark_paired(void) {
    unknown_mask &= ~(1 << (host - 1));
    uint8_t m = paired_mask | (1 << (host - 1));
    if (m != paired_mask) {
        paired_mask = m;
        numpad_save_wireless(host, paired_mask);
    }
}

static void begin_request(void) {
    host = request_host;
    if (request_pair && request_force) paired_mask &= ~(1 << (host - 1)); // set again only when a connection is made
    request_force   = false;
    sel_pair        = request_pair;
    sel_disconnect  = connected();
    request_pending = false;
    sel_step        = 0;
    sel_wait_ms     = 0;
    mode            = MODE_SELECT;
    mode_t0         = timer_read32();
    req_t0          = timer_read32();
    last_rx         = timer_read32();
    conn_state      = CONN_UNKNOWN;
    numpad_save_wireless(host, paired_mask);
    wl_dbg("host %u: %s\n", (unsigned)host, sel_pair ? "pairing" : "connecting");
}

static void go_sleep(void) {
    wl_dbg("deep sleep\n");
    RADIO_CMD("AT+DEEPSLEEP\r\n");
    mode          = MODE_SLEEPING;
    conn_state    = CONN_UNKNOWN;
    pending_event = WL_EVENT_TIMEOUT;
}

static bool wake_radio(void) {
    radio_wake_pulse(20);                         // longer wake pulse before the first command
    if (!RADIO_CMD_ACKED("AT\r\n")) return false; // radio_stuck is set: the reset path restarts it
    last_rx = timer_read32();
    return true;
}

// Switches the module to the requested slot and starts connecting or pairing
static void select_task(void) {
    if (timer_elapsed32(mode_t0) < sel_wait_ms) return;
    mode_t0     = timer_read32();
    sel_wait_ms = 0;
    switch (sel_step) {
        case 0: // leave the previous host
#if HOST_SWITCH_DISCONNECT
            if (sel_disconnect) {
                evt8_before = evt8_count;
                wl_dbg("+%lu: AT+DISCONN\n", (unsigned long)timer_elapsed32(req_t0));
                RADIO_CMD_ACKED("AT+DISCONN\r\n");
                sel_t0   = timer_read32();
                sel_step = 1;
                break;
            }
#endif
            sel_step = 2;
            break;
        case 1: // the module reports the disconnect with +EVENT:0008: do not touch it again before that
            if (evt8_count != evt8_before) {
                wl_dbg("+%lu: disconnect done\n", (unsigned long)timer_elapsed32(req_t0));
                sel_step    = 2;
                sel_wait_ms = STEP_SETTLE_MS;
            } else if (timer_elapsed32(sel_t0) >= DISCONN_EVENT_TIMEOUT_MS) {
                wl_dbg("no +EVENT:0008 after AT+DISCONN (battery %u%%)\n", (unsigned)battery_pct);
                radio_stuck = true; // the module has already stopped answering
            }
            break;
        case 2: { // select the slot, then only listen: the module restarts its Bluetooth side
            uint8_t buf[] = {'A', 'T', '+', 'K', 'E', 'Y', 'B', 'O', 'A', 'R', 'D', '=', (uint8_t)('0' + host), '\r', '\n'};
            wl_dbg("+%lu: AT+KEYBOARD=%u\n", (unsigned long)timer_elapsed32(req_t0), (unsigned)host);
            radio_send(buf, sizeof(buf));
            reply_before = reply_count;
            sel_t0       = timer_read32();
            ping_stage   = 0;
            sel_step     = 3;
            break;
        }
        case 3:
            if (reply_count != reply_before) {
                wl_dbg("module answered after %u ms\n", (unsigned)timer_elapsed32(sel_t0));
                sel_step    = 4;
                sel_wait_ms = STEP_SETTLE_MS;
            } else {
                uint32_t e = timer_elapsed32(sel_t0);
                if (e >= SLOT_PING_TIMEOUT_MS) {
                    wl_dbg("module silent after AT+KEYBOARD (battery %u%%)\n", (unsigned)battery_pct);
                    radio_stuck = true;
                } else if (ping_stage == 0 && e >= SLOT_REPLY_TIMEOUT_MS) {
                    radio_wake_pulse(20);
                    RADIO_CMD("AT\r\n");
                    ping_stage = 1;
                } else if (ping_stage == 1 && e >= SLOT_REPLY_TIMEOUT_MS + 750) {
                    RADIO_CMD("AT\r\n");
                    ping_stage = 2;
                }
            }
            break;
        case 4:
            radio_flush_rx(); // drop stale lines (an old "Connected" would mark this host as paired)
            conn_state = CONN_UNKNOWN;
            if (sel_pair) {
                RADIO_CMD_ACKED("AT+DISCOVER\r\n");
                mode = MODE_PAIRING;
            } else {
                RADIO_CMD_ACKED("AT+CONN\r\n");
                mode = MODE_CONNECTING;
            }
            mode_t0 = timer_read32();
            break;
    }
}

/* ---- public API ---- */
bool       wireless_connected(void) { return connected(); }
bool       wireless_bt_switch_on(void) { return bt_switch.state; }
bool       wireless_usb_present(void) { return usb_det.state; }
void       wireless_set_battery(uint8_t percent) { battery_pct = percent; }
void       wireless_disconnect(void) { disconnect_requested = true; }
uint8_t    wireless_host(void) { return host; }
bool       wireless_pairing(void) { return mode == MODE_PAIRING || (mode == MODE_SELECT && sel_pair); }
bool       wireless_connecting(void) { return mode == MODE_CONNECTING || (mode == MODE_SELECT && !sel_pair); }
wl_event_t wireless_pop_event(void) {
    wl_event_t e  = pending_event;
    pending_event = WL_EVENT_NONE;
    return e;
}

void wireless_select_host(uint8_t h) {
    if (h < 1 || h > 3) return;
    if (h == host && mode == MODE_ONLINE) return; // already there
    request_host    = h;
    request_pair    = needs_pairing(h);
    request_force   = false;
    request_pending = true;
}

void wireless_start_pairing(void) {
    request_host    = host;
    request_pair    = true;
    request_force   = true;
    request_pending = true;
}

void wireless_wake(void) {
    if (radio_off) return;
    if (radio_gave_up) { // a key press retries after the radio stopped answering
        radio_gave_up = false;
        radio_stuck   = false;
        resets        = 0;
        resetting     = true;
        reset_timer   = timer_read32();
        gpio_write_pin_low(RADIO_ENABLE_PIN);
        return;
    }
    if (mode == MODE_SLEEPING && !request_pending) {
        request_host    = host;
        request_pair    = needs_pairing(host);
        request_force   = false;
        request_pending = true;
    }
}

void wireless_init(void) {
    gpio_set_pin_output(RADIO_ENABLE_PIN);
    gpio_write_pin_high(RADIO_ENABLE_PIN); // radio on, as the stock firmware does at boot
    gpio_set_pin_input(BT_SWITCH_PIN);
    gpio_set_pin_input(USB_DETECT_PIN);
    gpio_set_pin_output(RADIO_WAKE_PIN);
    gpio_write_pin_low(RADIO_WAKE_PIN);
    bool sw   = gpio_read_pin(BT_SWITCH_PIN) != 0;
    bool usb  = gpio_read_pin(USB_DETECT_PIN) != 0;
    bt_switch = (debounced_t){sw, sw, timer_read32()};
    usb_det   = (debounced_t){usb, usb, timer_read32()};

    host        = 1; // the saved host and paired state are applied afterwards by wireless_restore()
    paired_mask = 0;  // nothing paired until restored or a connection is made

    radio_up_at        = timer_read32() + radio_boot_ms();
    last_rx            = timer_read32();
}

// Applies the saved host and paired state. Called right after wireless_init(), before the first wireless_task().
void wireless_restore(uint8_t saved_host, uint8_t saved_paired, bool saved_valid) {
    host         = (saved_host >= 1 && saved_host <= 3) ? saved_host : 1;
    paired_mask  = saved_paired & 0x07;
    unknown_mask = saved_valid ? 0 : (0x07 & ~paired_mask); // nothing was saved: the state of every slot is unknown
}

// QMK restarts its millisecond timer in keyboard_init(), after wireless_init() has run in keyboard_pre_init_kb().
// Stamps taken before that point would lie in the future, so they are taken again once the timer is running.
void wireless_rebase_timers(void) {
    uint32_t now = timer_read32();
    bt_switch.t  = now;
    usb_det.t    = now;
    radio_up_at  = now + radio_boot_ms();
    last_rx      = now;
}

void wireless_shutdown(void) {
    if (radio_ready && !resetting) RADIO_CMD("AT+DEEPSLEEP\r\n");
    gpio_write_pin_low(RADIO_ENABLE_PIN);
    radio_off  = true;
    conn_state = CONN_UNKNOWN;
    transport_task();
}

void wireless_task(void) {
    static uint32_t t_poll = 0, t_batt = 0;
    static bool     led_phase = false;
    static bool     was_conn  = false;

    debounce(&bt_switch, gpio_read_pin(BT_SWITCH_PIN) != 0);
    debounce(&usb_det, gpio_read_pin(USB_DETECT_PIN) != 0);
    if (radio_off || radio_gave_up) return;

    if (resetting) {
        if (timer_elapsed32(reset_timer) < RADIO_RESET_LOW_MS) return;
        gpio_write_pin_high(RADIO_ENABLE_PIN);
        resetting   = false;
        radio_up_at = timer_read32() + radio_boot_ms();
        last_rx     = timer_read32();
        mode        = MODE_STARTUP;
        return;
    }
    if ((int32_t)(radio_up_at - timer_read32()) > 0) return; // radio still booting
    if (!radio_ready) {
        uart_init(RADIO_BAUD);
        radio_ready = true;
        t_poll = t_batt = timer_read32();
        return;
    }
    radio_poll();

    if (connected() && !was_conn) { // just connected: stay quiet while the host settles
        online_t0 = timer_read32();
        quiet_ms  = (mode == MODE_PAIRING) ? POST_PAIR_QUIET_MS : POST_CONNECT_QUIET_MS;
    }
    was_conn   = connected();
    bool quiet = connected() && timer_elapsed32(online_t0) < quiet_ms;
    if (quiet) last_rx = timer_read32(); // silent on purpose: no answer is expected, so the watchdog must not fire

    if (radio_stuck || (mode != MODE_SLEEPING && timer_elapsed32(last_rx) >= RADIO_SILENCE_MS)) {
        radio_reset_begin();
        return;
    }

    if (disconnect_requested) {
        disconnect_requested = false;
        RADIO_CMD_ACKED("AT+DISCONN\r\n");
    }
    if (request_pending && mode != MODE_SELECT) {
        if (mode != MODE_SLEEPING || wake_radio()) begin_request();
    }

    switch (mode) {
        case MODE_STARTUP: // radio is up: bring up the saved host
            if (!request_pending) {
                request_host    = host;
                request_pair    = needs_pairing(host);
                request_force   = false;
                request_pending = true;
            }
            break;
        case MODE_SELECT: select_task(); break;
        case MODE_CONNECTING:
        case MODE_PAIRING:
            if (connected()) {
                mode          = MODE_ONLINE;
                lost_t0       = timer_read32();
                pending_event = WL_EVENT_CONNECTED;
                mark_paired();
                wl_dbg("host %u connected\n", (unsigned)host);
            } else if (mode == MODE_CONNECTING && (unknown_mask & (1 << (host - 1))) && timer_elapsed32(mode_t0) >= CONNECT_FIRST_MS && !request_pending) {
                // nobody answered: this slot was not paired after all, so start pairing it
                unknown_mask &= ~(1 << (host - 1));
                wl_dbg("host %u: no reconnect, pairing\n", (unsigned)host);
                request_host    = host;
                request_pair    = true;
                request_force   = false;
                request_pending = true;
            } else if (timer_elapsed32(mode_t0) >= CONNECT_WINDOW_MS) {
                go_sleep();
            }
            break;
        case MODE_ONLINE:
            if (connected()) {
                lost_t0 = timer_read32();
            } else if (timer_elapsed32(lost_t0) >= LOST_HOST_MS) { // host gone: try to get it back
                RADIO_CMD_ACKED("AT+CONN\r\n");
                mode    = MODE_CONNECTING;
                mode_t0 = timer_read32();
            }
            break;
        case MODE_SLEEPING: break;
    }

    bool polling = !quiet && (mode == MODE_CONNECTING || mode == MODE_PAIRING || mode == MODE_ONLINE);
    if (polling && timer_elapsed32(t_poll) >= RADIO_POLL_MS) {
        t_poll = timer_read32();
        if (led_phase && connected()) RADIO_CMD("AT+LEDPAGE?\r\n"); // host lock-LED state
        else RADIO_CMD("AT+CONN?\r\n");
        led_phase = !led_phase;
    } else if (!quiet && mode == MODE_ONLINE && connected() && timer_elapsed32(t_batt) >= RADIO_BATTERY_MS) {
        t_batt    = timer_read32();
        uint8_t b = battery_pct;
        if (b == 10 || b == 13 || b == 63) b++; // keep raw LF, CR and '?' out of the command
        uint8_t buf[14] = {'A', 'T', '+', 'B', 'A', 'T', 'T', 'E', 'R', 'Y', '=', 0, '\r', '\n'};
        buf[11]         = b;
        radio_send(buf, sizeof(buf)); // fire-and-forget, as in the stock firmware
    }

    keyq_flush(); // deliver keys that were typed while the host was being reached
    transport_task();
}

/* ==== Battery monitor (was battery.c) ==== */

// Calibration taken from the stock firmware (12-bit ADC counts)
#define BAT_RAW_EMPTY 2091
#define BAT_RAW_FULL 2568
#define BAT_SAMPLE_MS 100
#define BAT_SAMPLES 20 // average of 20 samples, about 2 s

// Level thresholds (percent) and behaviour
#define BAT_WARNING_PCT 20 // blink the sidelights red
#define BAT_LOW_PCT 10     // cap brightness
#define BAT_CRITICAL_PCT 5 // lights off
#define BAT_SHUTDOWN_PCT 2 // radio and LED power off, wait for the charger
#define BAT_HYSTERESIS 3
#define BAT_LOW_BRIGHTNESS_PCT 30

static const uint8_t enter_pct[] = {100, BAT_WARNING_PCT, BAT_LOW_PCT, BAT_CRITICAL_PCT, BAT_SHUTDOWN_PCT};

static uint8_t         pct             = 100;
static bool            charging        = false;
static battery_level_t level           = BATTERY_NORMAL;
static bool            shutdown_active = false;

static bool charge_pin_active(void) { return gpio_read_pin(CHARGE_STATUS_PIN) == 0; }

static uint8_t percent_from_adc(uint16_t raw10) {
    int32_t raw12 = (int32_t)raw10 * 4; // analogReadPin() is 10-bit here; the stock constants are 12-bit
    int32_t p     = (raw12 - BAT_RAW_EMPTY) * 100 / (BAT_RAW_FULL - BAT_RAW_EMPTY);
    return p < 0 ? 0 : (p > 100 ? 100 : (uint8_t)p);
}

static battery_level_t compute_level(battery_level_t cur, uint8_t p) {
    battery_level_t target = BATTERY_NORMAL;
    for (uint8_t l = BATTERY_WARNING; l <= BATTERY_SHUTDOWN; l++) {
        if (p <= enter_pct[l]) target = (battery_level_t)l;
    }
    if (target < cur && p <= enter_pct[cur] + BAT_HYSTERESIS) return cur; // not recovered enough yet
    return target;
}

static void apply_brightness_cap(bool active) {
    static uint8_t saved = 0; // the user's brightness while it is capped
    uint8_t        cap   = (RGB_MATRIX_MAXIMUM_BRIGHTNESS * BAT_LOW_BRIGHTNESS_PCT) / 100;
    uint8_t        v     = rgb_matrix_get_val();
    if (active) {
        if (v > cap) { // slider, keys or VIA asked for more than the cap
            saved = v;
            rgb_matrix_sethsv_noeeprom(rgb_matrix_get_hue(), rgb_matrix_get_sat(), cap);
        }
    } else if (saved) {
        if (v == cap) rgb_matrix_sethsv_noeeprom(rgb_matrix_get_hue(), rgb_matrix_get_sat(), saved); // restore unless the user changed it
        saved = 0;
    }
}

static void apply_lights_off(bool off) {
    static bool disabled_by_us = false;
    if (off && !disabled_by_us && rgb_matrix_is_enabled()) {
        rgb_matrix_disable_noeeprom();
        disabled_by_us = true;
    } else if (!off && disabled_by_us) {
        rgb_matrix_enable_noeeprom();
        disabled_by_us = false;
    }
}

static void do_shutdown(void) {
    wireless_shutdown();
#ifdef AW20216S_PW_EN_PIN
    gpio_write_pin_low(AW20216S_PW_EN_PIN); // LED driver power off
#endif
    shutdown_active = true;
}

void    battery_init(void) { gpio_set_pin_input_high(CHARGE_STATUS_PIN); } // pull-up in case the status pin is open-drain
uint8_t battery_percent(void) { return pct; }
bool    battery_charging(void) { return charging; }
battery_level_t battery_level(void) { return level; }

bool battery_warning_blink(void) {
    return (level == BATTERY_WARNING || level == BATTERY_LOW) && (timer_read32() % 5000) < 300;
}

void battery_task(void) {
    static uint32_t t_sample = 0, t_charge = 0, acc = 0;
    static uint8_t  n     = 0;
    static bool     first = true;

    if (shutdown_active) { // wake only when the charger or USB shows up
        if (charge_pin_active() || wireless_usb_present()) soft_reset_keyboard();
        return;
    }

    if (timer_elapsed32(t_sample) >= BAT_SAMPLE_MS) {
        t_sample = timer_read32();
        acc += analogReadPin(BATTERY_PIN);
        n++;
    }
    if (n >= BAT_SAMPLES) {
        uint8_t target = percent_from_adc(acc / n);
        acc            = 0;
        n              = 0;
        charging       = charge_pin_active();
        if (first) {
            pct   = target;
            first = false;
        } else if (charging) { // the voltage reads high while charging: only creep upwards
            if (target > pct && timer_elapsed32(t_charge) > 60000) {
                pct++;
                t_charge = timer_read32();
            }
        } else if (target > pct) {
            pct++; // one percent at a time, like the stock firmware
        } else if (target < pct) {
            pct--;
        }
        // while charging or on USB power the reading is unreliable: stay at normal
        level = (charging || wireless_usb_present()) ? BATTERY_NORMAL : compute_level(level, pct);
        wireless_set_battery(pct);
    }

    apply_brightness_cap(level >= BATTERY_LOW);
    apply_lights_off(level >= BATTERY_CRITICAL);
    if (level == BATTERY_SHUTDOWN) do_shutdown();
}

/* ==== Host keys: chord functions and the host-slot LED feedback (was hostkeys.c) ==== */

#define HK_FLASH_MS 1000
#define HK_BLINK_MS 500
#define HK_SLOW_BLINK_MS 1000

typedef struct {
    uint8_t row, col;
} hk_pos_t;

// Host keys 1, 2, 3 (matrix positions): their LEDs show the host state
static const hk_pos_t hk_keys[3] = {{3, 0}, {3, 1}, {3, 2}};

typedef enum { FLASH_NONE, FLASH_WHITE, FLASH_GREEN, FLASH_RED } flash_t;

static flash_t  flash_kind = FLASH_NONE;
static uint32_t flash_until;
static uint8_t  flash_host = 1;

static void start_flash(flash_t kind, uint8_t slot) {
    flash_kind  = kind;
    flash_host  = slot;
    flash_until = timer_read32() + HK_FLASH_MS;
}

bool hostkeys_process(uint16_t keycode, keyrecord_t *record) {
    if (keycode < HK_HOST_1 || keycode > HK_PAIR) return true;
    if (record->event.pressed) {
        if (keycode == HK_PAIR) {
            wireless_start_pairing();
        } else {
            uint8_t slot = keycode - HK_HOST_1 + 1;
            start_flash(FLASH_WHITE, slot);
            wireless_select_host(slot);
        }
    }
    return false;
}

void hostkeys_task(void) {
    switch (wireless_pop_event()) { // result of a connection attempt
        case WL_EVENT_CONNECTED: start_flash(FLASH_GREEN, wireless_host()); break;
        case WL_EVENT_TIMEOUT: start_flash(FLASH_RED, wireless_host()); break;
        default: break;
    }
}

void hostkeys_indicators(uint8_t led_min, uint8_t led_max) {
    bool    flashing = flash_kind != FLASH_NONE && (int32_t)(flash_until - timer_read32()) > 0;
    uint8_t slot     = flashing ? flash_host : wireless_host();
    uint8_t led;
    if (slot < 1 || slot > 3 || !rgb_matrix_map_row_column_to_led(hk_keys[slot - 1].row, hk_keys[slot - 1].col, &led)) return;
    if (led < led_min || led >= led_max) return;

    uint8_t v = RGB_MATRIX_MAXIMUM_BRIGHTNESS;
    if (flashing) {
        switch (flash_kind) {
            case FLASH_WHITE: rgb_matrix_set_color(led, v, v, v); break; // host selected
            case FLASH_GREEN: rgb_matrix_set_color(led, 0, v, 0); break; // connected
            case FLASH_RED: rgb_matrix_set_color(led, v, 0, 0); break;   // gave up, going to sleep
            default: break;
        }
    } else if (wireless_pairing()) {
        if ((timer_read32() / HK_BLINK_MS) & 1) rgb_matrix_set_color(led, 0, v, 0); // green blink: discoverable
        else rgb_matrix_set_color(led, 0, 0, 0);
    } else if (wireless_connecting()) {
        if ((timer_read32() / HK_SLOW_BLINK_MS) & 1) rgb_matrix_set_color(led, 0, 0, v); // slow blue blink: reconnecting
        else rgb_matrix_set_color(led, 0, 0, 0);
    }
}
