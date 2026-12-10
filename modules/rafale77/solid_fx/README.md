# Solid FX

Reactive RGB matrix effects that splash one fixed color over a background that
follows the normal hue, saturation and brightness keys. Each animation holds the
Solid FX color, then fades back to the background over the last part of its life
without passing through white. The color, its brightness and the fade length can
be changed in VIA and are saved across power cycles.

Effects (in this order, after all of QMK's built-in effects):

| Effect | Shape |
|---|---|
| `SOLID_FX_SPLASH` / `SOLID_FX_MULTISPLASH` | Expanding ring from the last key / every recent key |
| `SOLID_FX_WIDE` / `SOLID_FX_MULTIWIDE` | Disc around the key |
| `SOLID_FX_CROSS` / `SOLID_FX_MULTICROSS` | Row and column through the key |
| `SOLID_FX_NEXUS` / `SOLID_FX_MULTINEXUS` | Short cross-shaped wave |

Requires community modules API 1.1.3 (module EEPROM storage).

## Enable

In `keyboard.json` (or a keymap's `keymap.json`):

```json
"modules": ["rafale77/solid_fx"]
```

To boot into one of the effects after a settings reset:

```c
#define RGB_MATRIX_DEFAULT_MODE RGB_MATRIX_COMMUNITY_MODULE_SOLID_FX_MULTIWIDE
```

or in `keyboard.json`: `"default": {"animation": "community_module_solid_fx_multiwide"}`.

## Options (`config.h`)

| Define | Default | Meaning |
|---|---|---|
| `SOLID_FX_HUE_DEG` | 60 | Color hue, 0-360 |
| `SOLID_FX_SAT_PCT` | 100 | Saturation, 0-100 |
| `SOLID_FX_VAL_PCT` | 100 | Brightness, 0-100 |
| `SOLID_FX_FADE_PCT` | 20 | Share of the animation spent fading out |
| `SOLID_FX_LENGTH` | 255 | Animation lifetime in ticks |
| `SOLID_SPLASH_RING_WIDTH` | 130 | Splash ring thickness |
| `SOLID_SPLASH_MAX_RADIUS` | 250 | Splash ring reach (a key is about 12) |
| `SOLID_FX_X_SCALE_PCT` | – | Scale horizontal distances (percent) for Wide, Cross and Nexus, for layouts whose key spacing differs in x and y |
| `SOLID_FX_NO_<NAME>` | – | Leave an effect out, e.g. `SOLID_FX_NO_NEXUS` |
| `SOLID_FX_NO_VIA_HANDLER` | – | Keyboard has its own VIA handler (see below) |

The hue/saturation/brightness/fade defaults apply until the settings are first
saved, and again after an EEPROM reset.

## VIA

The module answers VIA's custom channel 0: value 1 = color (hue, sat),
2 = brightness, 3 = fade %. Add to the keyboard's VIA JSON menu:

```json
{ "label": "Solid FX Color",      "type": "color", "content": ["id_solid_fx_color", 0, 1] },
{ "label": "Solid FX Brightness", "type": "range", "options": [0, 255], "content": ["id_solid_fx_brightness", 0, 2] },
{ "label": "Solid FX Fade",       "type": "range", "options": [0, 100], "content": ["id_solid_fx_fade", 0, 3] }
```

and list the effects in the effect dropdown after the last built-in effect the
keyboard enables (before any keyboard or user custom effects).

The module provides `via_custom_value_command_kb()`. A keyboard with VIA
controls of its own defines `SOLID_FX_NO_VIA_HANDLER` and calls
`solid_fx_via_command(data, length)` first; it returns `true` when the message
was handled.
