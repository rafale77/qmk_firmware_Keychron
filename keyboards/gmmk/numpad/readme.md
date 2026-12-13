# GMMK NUMPAD

![GMMK NUMPAD](https://i.imgur.com/JV4C5os.png)

A 17 Key macropad made and sold by Glorious LLC, equipped with a WB32 microcontroller, with support for a rotary encoder.

* Keyboard Maintainer: [Rafale77](https://github.com/rafale77)
* Hardware Supported: GMMK Numpad
* Hardware Availability: [GloriousPCGaming.com](https://www.gloriousgaming.com/products/gmmk-numpad)
# GMMK Numpad: Bluetooth for QMK

Bluetooth support for the Glorious GMMK Numpad running QMK. The numpad has a radio module on board, but the stock QMK port marks Bluetooth as broken. This code drives that module directly.

- Three Bluetooth host slots, switched from the keypad itself
- Pairing and reconnecting without any VIA setup
- Keys go over USB when a cable is plugged in, over Bluetooth when running on battery
- Battery level shown on the host (for example in the macOS Bluetooth menu)
- Low-battery warnings, brightness limiting and a safe shutdown
- Automatic recovery when the radio stops answering

The radio module identifies itself as `ITON Bluetooth HID Adapter A01`. The firmware talks to it with text AT commands over UART1. The protocol was worked out from the stock Glorious firmware, for interoperability with your own device.

## Quick start

| What you want | What to do |
|---|---|
| Switch to host 1, 2 or 3 | Hold **Num Lock**, then hold **1**, **2** or **3** for 1.5 seconds |
| Pair a new device on the current host slot | Hold **Num Lock**, then hold **+** for 1.5 seconds |
| Erase all settings (keymap, lighting, slider, host and pairing) and restart | Hold **Num Lock**, then hold **0** for 1.5 seconds, then keep holding **0** for 3 more seconds while its LED blinks red |
| Use Bluetooth | Unplug USB and slide the Off/BT switch to **BT** |
| Wake the numpad after it went to sleep | Press any key |

These key combinations are fixed in the firmware (`rafale77/physical_chords` module). They use matrix positions, not keycodes, so reassigning those keys in VIA does not affect them.

* While Num Lock is held, 1, 2, 3, + and 0 type nothing. Letting go before 1.5 seconds cancels without doing anything.
* A plain tap of Num Lock still works. It is sent when the key is released, because the firmware has to wait and see whether you are starting a combination. If VIA puts a layer key or a modifier on that position (the default keymap has `MO(1)`), it works as usual while held.

## Where do key presses go?

| Situation | Keys go to |
|---|---|
| USB cable plugged in (any switch position) | USB |
| Battery, BT switch on, host connected | Bluetooth |
| Battery, BT switch on, host not connected yet | Queued, then sent once the host connects (up to 8 reports, up to 5 seconds old) |
| Anything else | USB (nothing receives them without a cable) |

On Bluetooth the keyboard uses 6-key rollover. NKRO is switched off at start-up because the radio carries 6-key reports only.

## Pairing and switching in detail

Each host slot (1, 2, 3) is a separate pairing inside the radio module. The module keeps the pairing information itself. The firmware remembers two things in EEPROM: which slot was last used, and which slots have ever connected ("paired" flags).

### At power-up

1. The radio is switched on (PB14) and given 1.5 s to start (3 s on battery).
2. The firmware connects to the slot that was last used:
   - If that slot has been paired before, it asks the module to reconnect to that host.
   - If it was never paired, the numpad becomes discoverable.
   - If nothing is saved (first start, or the EEPROM was cleared by a flash), it first tries to reconnect, and becomes discoverable after 6 seconds without a connection.

### Switching host (Num Lock + 1, 2 or 3 held for 1.5 s)

1. The host's number key flashes white for 1 second.
2. If a host is connected, it is disconnected, and the firmware waits for the module to confirm.
3. The module is told to use the new slot. It restarts its Bluetooth side, so the firmware stays completely silent for 1.2 seconds and then pings it until it answers.
4. Then:
   - **Slot already paired:** the module reconnects to that host. The key blinks blue slowly while this is going on.
   - **Slot never paired:** the module becomes discoverable. The key blinks green.
5. The firmware waits **15 seconds** for a connection:
   - Connected: the key flashes green for 1 second. The slot is recorded as paired. Normal operation resumes.
   - Not connected after 15 s: the key flashes red for 1 second and the radio goes into deep sleep to save the battery.

### Pairing (Num Lock + + held for 1.5 s)

Works on whichever slot is current, paired or not, and is the way to pair a new device or re-pair a slot.

1. The slot's "paired" flag is cleared, any connected host is disconnected, and the module becomes discoverable.
2. The slot's number key blinks green (half a second on, half a second off) for up to 15 seconds.
3. When a device connects, the flag is set again and the key flashes green for 1 second. Otherwise the radio goes to deep sleep (red flash).
4. After a new pairing the firmware stays quiet for **10 seconds**. A freshly paired host is busy bonding and reading the module's services, and the module can misbehave if it is polled during that time.

### When the connection drops

If the host disappears (it went to sleep, moved out of range, Bluetooth was turned off), the firmware waits 3 seconds, then tries to reconnect for 15 seconds, then goes to deep sleep. The slot's number key blinks blue during the attempt.

### Deep sleep

After a failed 15-second attempt the radio is put to sleep. **Any key press wakes it**: the firmware pulses the wake line, sends a ping, and repeats the connect or pair sequence for the current slot. Keys you press while it reconnects are queued and delivered once the host is back (if that takes longer than 5 seconds they are discarded).

### Remembered state

| What | Where | Notes |
|---|---|---|
| Last used slot | EEPROM (keyboard block) | Restored at boot |
| Paired flags (3 bits) | EEPROM | Set when a connection succeeds on that slot; cleared by Num Lock + + before re-pairing |
| The actual bonds | Inside the radio module | The firmware cannot read them |

If the module loses a bond (for example after it was reset) while the flag still says "paired", the firmware only reconnects and never pairs. Fix it with Num Lock + +.

## LED feedback

The host indicator uses the number key (1, 2 or 3) of the current slot. It is drawn on top of the normal effect and disappears afterwards. It is not shown when the front effect is "None" or the lights are off.

| Situation | Host key LED |
|---|---|
| Host selected (the combination was held for 1.5 s) | White, 1 s |
| Discoverable / pairing | Green blinking, 0.5 s on, 0.5 s off |
| Reconnecting to a paired host | Blue blinking, 1 s on, 1 s off |
| Connected | Green, 1 s |
| Connection attempt failed, going to sleep | Red, 1 s |

The sidelights are RGB Light effects, painted by the firmware onto the sidelight LEDs. They can be changed from VIA and are separate from the key effects.

## Battery

### Measurement

The battery voltage is read on PA0 through the ADC every 100 ms. The firmware averages 20 samples (about 2 seconds) and converts the result to a percentage with the same calibration as the stock firmware:

| ADC reading (12-bit counts) | Battery |
|---|---|
| 2091 | 0 % |
| 2568 | 100 % |

The shown percentage moves toward the measured one by 1 % per update, so it never jumps.

### Charging

PC13 is the charger status input (low = charging). While charging, or while USB is present, the voltage reads high and the percentage is not reliable, so:

- the displayed percentage may only rise, by 1 % per minute, and
- all low-battery behaviours are switched off.

### Low-battery behaviour

| Battery | Behaviour |
|---|---|
| 20 % or less | The sidelights blink red for 0.3 s every 5 s |
| 10 % or less | Maximum brightness is limited to 30 %. The brightness you had chosen is restored when the battery recovers |
| 5 % or less | All lights off |
| 2 % or less | Radio put into deep sleep and switched off, LED driver power off. The numpad restarts when USB or the charger is connected |

Recovery has 3 points of hysteresis: a level is only left once the battery is more than 3 % above the threshold that triggered it, so the numpad does not flap between states.

The brightness limit works on the live brightness, whether it was set by the slider, the keys or VIA. If you raise the brightness while the limit is active it is clamped again, and the brightness you asked for is restored when the limit ends. The restore is held in memory only, so a reboot while limited keeps the limited value.

## Reliability

Wireless links lose bytes now and then, so the driver does not simply fire and forget:

- **Key reports** wait for the module's `OK`. If none arrives within 24 ms, a filler frame as long as the real report is sent to re-synchronise the module's parser, and the report is sent again. A report is a complete state, so repeating it is harmless. After 4 attempts the radio is considered stuck.
- **Stuck radio:** PB14 is pulled low for 1 second to reset it, then everything starts again from the saved slot. Keys fall back to USB while the radio is down.
- **Silence watchdog:** if the radio sends nothing at all for 10 seconds (outside deep sleep and the deliberate quiet periods) it is reset as well.
- **Giving up:** after 5 resets in a row without any reply from the radio, the driver stops. Pressing a key tries again.
- **Commands that matter** (`AT+CONN`, `AT+DISCOVER`, `AT+DISCONN`) wait for an answer too. Battery reports, consumer keys and status polling are sent once.

## Known limitations

- Bluetooth carries 6-key rollover and basic keys only. There is no mouse support. Consumer keys (volume and so on) are sent but not acknowledged, and I have not tested their byte order.
- The module has no command to list or delete pairings, so the "paired" flags are the firmware's best knowledge.
- A freshly paired host may take several seconds to start accepting keys.
- With USB present or while charging the percentage is only an estimate, and low-battery handling is switched off.
- The MCU never enters a low-power state. Deep sleep and the 2 % shutdown switch off the radio and the LEDs, but the microcontroller keeps running.
- The stock firmware's battery-level animation and its Num Lock + `+`/`-` pairing keys are not implemented. The host keys above replace them.

## License

GPL-2.0-or-later, like QMK.

## EEPROM

The settings (VIA, Solid FX, slider, host and pairing) are stored in the external SPI flash chip (chip select B6) through QMK's `wear_leveling` driver (`spi_flash`, 2 KB backing store at the start of the chip). The stock firmware keeps its own settings on the same chip. QMK only uses the first sector, where the stock firmware keeps its header, so the stock profile data further up is left alone and the stock firmware recreates its header with defaults if you flash it back.

### Start-up order matters

The LED driver shares the SPI bus with that flash chip. If the chip is read while the LED driver is still unpowered, one numpad (WB32 ROM bootloader 0.4) does not start at all: no lights, no USB, no way into DFU except the PCB button. The stock firmware powers the LED driver (PW_EN, B13) and the radio (B14) first and reads its settings later, so `board_init()` in `numpad.c` does the same. It runs before QMK's `keyboard_setup()`, which is where the EEPROM is first read. No delay is needed, the order is enough.

### Using the MCU flash instead

Removing the `eeprom` block from `keyboard.json` and the `EXTERNAL_FLASH_SPI_SLAVE_SELECT_PIN` line from `config.h` makes QMK use the default `embedded_flash` driver for the WB32F3G71 (2 KB at the end of the MCU flash, outside the 96 KB the firmware uses). The firmware still builds and boots that way, and the external chip is then left completely alone (its chip select is held high at start-up). The build is about 1 KB larger.

### Erasing the settings (Num Lock + 0)

Hold **Num Lock**, then hold **0** for 1.5 seconds. The 0 key's LED starts blinking red. If you keep holding **0** for 3 more seconds, the LED turns solid red for a second, then the settings area is invalidated and the numpad restarts, and on the next start the defaults are written (the keymap, lighting, slider, host and pairing flags). Letting go of **0** at any point cancels, including once the LED is solid red. This is the `rafale77/eeprom_reset` module. The combination is fixed in the firmware like the others, so it works whatever VIA assigns to those keys. The QMK `EE_CLR` keycode does the same, with the same hold, if you put it on a key.

### Bootmagic keeps the settings

Holding **Num Lock** while plugging the numpad in (bootmagic) only enters the bootloader. QMK's default also erases the EEPROM at that moment, and this firmware overrides that, so using it to get into DFU for a flash does not lose the settings. The PCB button enters DFU as well and never touched them. To start from clean defaults after a flash, use Num Lock + 0.

### After flashing

A different VIA build date resets the VIA keymap, macros and layout options. If the whole EEPROM is cleared as well (Num Lock + 0), the host and pairing flags are lost. With nothing saved, the firmware does not assume the slot is unpaired: it tries to reconnect to a host the radio module may still remember, and only starts pairing if nothing connects within 6 seconds.
