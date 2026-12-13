# Physical chords

Built-in functions bound to **physical key positions**, so they keep working
whatever VIA assigns to the keys: hold the trigger key, then hold a chord key
for 1.5 seconds, and that chord's function runs.

Nothing is typed while a chord is still possible:

* While the trigger is held, a chord key is swallowed. Held for the hold time,
  it runs its function (press, then release when the key is let go). Released
  earlier, it does nothing.
* The trigger key passes through at once when VIA gives it a key that only acts
  while held: layer keys (`MO`, `LT`, `LM`, `TT`, `OSL`), modifiers, mod-taps
  and one-shot mods. Any other key on the trigger is held back and sent as a tap
  when the trigger is released, only if no chord key was pressed meanwhile.
* Releasing the trigger before the hold time cancels a chord.
* Keys that are not in the table are never affected, and a chord key pressed
  before the trigger types normally.

## Enable

`keyboard.json`:

```json
"modules": ["rafale77/physical_chords"]
```

`config.h`:

```c
#define PHYSICAL_CHORDS_TRIGGER_ROW 5   // matrix position of the trigger key
#define PHYSICAL_CHORDS_TRIGGER_COL 10
#define PHYSICAL_CHORDS_HOLD_MS 1500    // optional, default 1500
```

Keyboard code (at most 32 entries):

```c
#include "physical_chords.h"

const physical_chord_t physical_chords[] = {
    {2, 1, MD_BLE1}, // trigger + Q: Bluetooth channel 1
    {1, 13, EE_CLR}, // trigger + Backspace: settings reset
};
const uint8_t physical_chords_count = ARRAY_SIZE(physical_chords);
```

Each function is a keycode. By default it is passed to the other modules'
`process_record` hooks and then to `process_record_kb()`, so keyboard, library
and module keycodes work directly (for example `EE_CLR` with the `eeprom_reset`
module); for anything else, define
custom keycodes and handle them there. To run functions some other way,
override:

```c
void physical_chords_fire(uint16_t keycode, keyrecord_t *record);
```

Keys the module swallows never reach `process_record_kb()`. Code that must see
every key press (for example waking a radio) belongs in `pre_process_record_kb()`.
