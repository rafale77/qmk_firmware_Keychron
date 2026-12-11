# Solid FX

Reactive RGB matrix effects that splash one fixed color over a background that
follows the normal hue, saturation and brightness keys. Each animation holds the
Solid FX color, then fades back to the background over the last part of its life
without passing through white. The color, its brightness and the fade length can
be changed in VIA and are saved across power cycles.

Effects (in this order, after all of QMK's built-in effects):

| Effect | Shape |
|---|---|
| `SOLID_FX_SIMPLE` | Only the pressed keys, each fading on its own |
| `SOLID_FX_SPLASH` / `SOLID_FX_MULTISPLASH` | Expanding ring from the last key / every recent key |
| `SOLID_FX_WIDE` / `SOLID_FX_MULTIWIDE` | Disc around the key |
| `SOLID_FX_CROSS` / `SOLID_FX_MULTICROSS` | Row and column through the key |
| `SOLID_FX_NEXUS` / `SOLID_FX_MULTINEXUS` | Short cross-shaped wave |
| `SOLID_FX_HEATMAP` | Keys warm up as you type and cool down over time (Fade does not apply) |

Requires community modules API 1.1.3 (module EEPROM storage). The Heatmap uses QMK's RGB frame buffer
(`RGB_MATRIX_FRAMEBUFFER_EFFECTS`, one byte per matrix position), which the module switches on.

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
| `SOLID_FX_HUE_TRAVEL` | 0 | Hue change over an animation's life, 0-255 (255 = a full rainbow, like stock Splash) |
| `SOLID_FX_NEXUS_ROW_TINT` | 0 | 1 = Nexus tints each row slightly differently, like stock Nexus |
| `SOLID_FX_LENGTH` | 255 | Animation lifetime in ticks |
| `SOLID_SPLASH_RING_WIDTH` | 130 | Splash ring thickness |
| `SOLID_SPLASH_MAX_RADIUS` | 250 | Splash ring reach (a key is about 12) |
| `SOLID_FX_X_SCALE_PCT` | – | Scale horizontal distances (percent) for Wide, Cross and Nexus, for layouts whose key spacing differs in x and y |
| `SOLID_FX_NO_<NAME>` | – | Leave an effect out, e.g. `SOLID_FX_NO_NEXUS` |
| `RGB_MATRIX_TYPING_HEATMAP_*` | QMK defaults | Heatmap tuning: `INCREASE_STEP`, `DECREASE_DELAY_MS`, `SPREAD`, `AREA_LIMIT` (same as QMK's Typing Heatmap) |
| `SOLID_FX_NO_VIA_HANDLER` | – | Keyboard has its own VIA handler (see below) |

The hue/saturation/brightness/fade/hue travel/row tint defaults apply until the
settings are first saved, and again after an EEPROM reset.

### Matching the stock reactive effects

The background is the normal RGB color (hue/saturation/brightness keys). With the
background brightness at 0 the flash keeps its own hue as it fades, and:

| Stock effect | Solid FX settings |
|---|---|
| Reactive Simple, Wide, Cross, Solid Splash | Same effect, Fade 100%, Hue Travel 0 |
| Splash / MultiSplash (rainbow) | Splash / MultiSplash, Fade 100%, Hue Travel 255 |
| Nexus | Nexus, Fade 100%, Row Tint on |
| Typing Heatmap | Heatmap, Solid FX color red, Hue Travel 170 |
| Reactive (hue shift on a lit board) | Simple, background at normal brightness, Solid FX color 64 hue steps (90°) ahead, same saturation and brightness, Fade 100% |

Single animations match; where several overlap, stock effects add their brightness
together while Solid FX shows the strongest one.

## VIA

The module answers VIA's custom channel 0: value 1 = color (hue, sat),
2 = brightness, 3 = fade %, 4 = hue travel, 5 = Nexus row tint. Add to the keyboard's VIA JSON menu:

```json
{ "label": "Solid FX Color",      "type": "color", "content": ["id_solid_fx_color", 0, 1] },
{ "label": "Solid FX Brightness", "type": "range", "options": [0, 255], "content": ["id_solid_fx_brightness", 0, 2] },
{ "label": "Solid FX Fade",       "type": "range", "options": [0, 100], "content": ["id_solid_fx_fade", 0, 3] },
{ "label": "Solid FX Hue Travel", "type": "range", "options": [0, 255], "content": ["id_solid_fx_hue_travel", 0, 4] },
{ "label": "Solid FX Nexus Row Tint", "type": "toggle",             "content": ["id_solid_fx_nexus_tint", 0, 5] }
```

and list the effects in the effect dropdown after the last built-in effect the
keyboard enables (before any keyboard or user custom effects).

The module provides `via_custom_value_command_kb()`. A keyboard with VIA
controls of its own defines `SOLID_FX_NO_VIA_HANDLER` and calls
`solid_fx_via_command(data, length)` first; it returns `true` when the message
was handled.
