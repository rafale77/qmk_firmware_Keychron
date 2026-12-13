# EEPROM reset

Erasing the saved settings is always deliberate.

* **Bootmagic keeps the settings.** Holding the bootmagic key at power-up only
  enters the bootloader. QMK's default also erases the EEPROM, which wipes the
  settings every time the key is used to get into DFU for a flash. Define
  `EEPROM_RESET_KEEP_BOOTMAGIC` to keep QMK's default instead.
* **`EE_CLR` must be held.** The `EE_CLR` keycode (`QK_CLEAR_EEPROM`) does not
  erase at once. Held for `EEPROM_RESET_HOLD_MS` (3 s) the key's LED blinks red,
  then it stays solid red for `EEPROM_RESET_SOLID_MS` (1 s), and then the
  settings are erased and the keyboard restarts (the defaults are written on the
  next start). Letting go cancels at any point, including during the solid red;
  pressing `EE_CLR` again restarts the blink. (The same rules as the R100's
  built-in reset.)

It works for `EE_CLR` on a normal key and for `EE_CLR` fired by a
[`physical_chords`](../physical_chords/README.md) chord, which passes its
keycodes through the module hooks.

## Enable

`keyboard.json`:

```json
"modules": ["rafale77/physical_chords", "rafale77/eeprom_reset"]
```

`config.h`, all optional:

```c
#define EEPROM_RESET_HOLD_MS 3000   // blink time while EE_CLR is held
#define EEPROM_RESET_SOLID_MS 1000  // solid red time right before the erase
#define EEPROM_RESET_KEEP_BOOTMAGIC // optional: keep QMK's default bootmagic, which also erases
```

Keyboard code, for example a chord on Fn + Backspace:

```c
const physical_chord_t physical_chords[] = {
    {1, 13, EE_CLR}, // Fn + Backspace: settings reset
};
```

## Notes

* The module replaces `bootmagic_reset_eeprom()` unless
  `EEPROM_RESET_KEEP_BOOTMAGIC` is defined: a keyboard that adds the module must
  not define that function itself (duplicate symbol), unless it sets the define.
* A keyboard that handles `EE_CLR` in its own code (for example with its own
  progress display) should not use this module: it takes the keycode before the
  keyboard code sees it.
* The blink needs RGB Matrix to be enabled and the lights to be on.
