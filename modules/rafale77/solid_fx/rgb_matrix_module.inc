// Copyright 2026 rafale77
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Solid FX effects. Each one can be left out with SOLID_FX_NO_<NAME> in config.h,
// e.g. #define SOLID_FX_NO_NEXUS. Effect ids follow QMK's built-in effects, so in
// VIA's effect list these come after the last built-in effect the keyboard enables.

#ifndef SOLID_FX_NO_SPLASH
RGB_MATRIX_EFFECT(SOLID_FX_SPLASH)
#endif
#ifndef SOLID_FX_NO_MULTISPLASH
RGB_MATRIX_EFFECT(SOLID_FX_MULTISPLASH)
#endif
#ifndef SOLID_FX_NO_WIDE
RGB_MATRIX_EFFECT(SOLID_FX_WIDE)
#endif
#ifndef SOLID_FX_NO_MULTIWIDE
RGB_MATRIX_EFFECT(SOLID_FX_MULTIWIDE)
#endif
#ifndef SOLID_FX_NO_CROSS
RGB_MATRIX_EFFECT(SOLID_FX_CROSS)
#endif
#ifndef SOLID_FX_NO_MULTICROSS
RGB_MATRIX_EFFECT(SOLID_FX_MULTICROSS)
#endif
#ifndef SOLID_FX_NO_NEXUS
RGB_MATRIX_EFFECT(SOLID_FX_NEXUS)
#endif
#ifndef SOLID_FX_NO_MULTINEXUS
RGB_MATRIX_EFFECT(SOLID_FX_MULTINEXUS)
#endif

#ifdef RGB_MATRIX_CUSTOM_EFFECT_IMPLS
#    include "solid_fx.h"

// age: ticks since the animation reached this LED. 255 during the hold, ramps to 0 over the
// last solid_fx.fade_pct percent of the lifetime, then 0.
static inline uint8_t solid_fx_amount(uint32_t age) {
    if (age >= SOLID_FX_LENGTH) return 0;
    uint32_t fade_len = ((uint32_t)SOLID_FX_LENGTH * solid_fx.fade_pct) / 100UL;
    if (fade_len == 0 || age < (uint32_t)SOLID_FX_LENGTH - fade_len) return 255;
    return (uint8_t)((((uint32_t)SOLID_FX_LENGTH - age) * 255UL) / fade_len);
}

// Blend from the live background color to the Solid FX color in HSV, shortest hue path.
// amount: 0 = background, 255 = Solid FX color.
static inline rgb_t solid_fx_blend(uint8_t amount, hsv_t bg) {
    int8_t dh = (int8_t)(solid_fx.hue - bg.h);
    hsv_t  out;
    out.h = (uint8_t)(bg.h + ((int32_t)dh * amount) / 255);
    out.s = (uint8_t)(bg.s + (((int32_t)solid_fx.sat - bg.s) * amount) / 255);
    out.v = (uint8_t)(bg.v + (((int32_t)solid_fx.val - bg.v) * amount) / 255);
    return rgb_matrix_hsv_to_rgb(out);
}

// Optional, set in a keyboard's config.h: scale horizontal distances (percent) for Wide, Cross and Nexus on
// layouts whose key pitch differs in x and y. Not defined = no change.
static inline void solid_fx_apply_x_scale(int16_t *dx, int16_t dy, uint8_t *dist) {
#    ifdef SOLID_FX_X_SCALE_PCT
    *dx   = (int16_t)(((int32_t)*dx * SOLID_FX_X_SCALE_PCT) / 100);
    *dist = sqrt16((uint16_t)((int32_t)*dx * *dx + (int32_t)dy * dy));
#    else
    (void)dx;
    (void)dy;
    (void)dist;
#    endif
}

// Shape of each effect: how far along its animation an LED is, for one key press.
// Returns an age for solid_fx_amount(), or UINT32_MAX when the LED is outside the shape.
typedef uint32_t (*solid_fx_shape_f)(int16_t dx, int16_t dy, uint8_t dist, uint16_t tick);

#    if !defined(SOLID_FX_NO_SPLASH) || !defined(SOLID_FX_NO_MULTISPLASH)
static uint32_t solid_fx_shape_splash(int16_t dx, int16_t dy, uint8_t dist, uint16_t tick) {
    if (dist > SOLID_SPLASH_MAX_RADIUS) return UINT32_MAX;
    uint16_t behind = tick - dist; // wraps to a huge value until the wave arrives
    // Stretch the short ring lifetime onto the shared hold/fade curve
    return ((uint32_t)behind * SOLID_FX_LENGTH) / SOLID_SPLASH_RING_WIDTH;
}
#    endif

#    if !defined(SOLID_FX_NO_WIDE) || !defined(SOLID_FX_NO_MULTIWIDE)
static uint32_t solid_fx_shape_wide(int16_t dx, int16_t dy, uint8_t dist, uint16_t tick) {
    solid_fx_apply_x_scale(&dx, dy, &dist);
    return (uint32_t)tick + (uint32_t)dist * 5;
}
#    endif

#    if !defined(SOLID_FX_NO_CROSS) || !defined(SOLID_FX_NO_MULTICROSS)
static uint32_t solid_fx_shape_cross(int16_t dx, int16_t dy, uint8_t dist, uint16_t tick) {
    solid_fx_apply_x_scale(&dx, dy, &dist);
    int16_t adx = dx < 0 ? -dx : dx;
    int16_t ady = dy < 0 ? -dy : dy;
    adx         = adx * 16 > 255 ? 255 : adx * 16;
    ady         = ady * 16 > 255 ? 255 : ady * 16;
    // small distance from the hit row/column = the arms of the cross
    return (uint32_t)tick + dist + (adx > ady ? ady : adx);
}
#    endif

#    if !defined(SOLID_FX_NO_NEXUS) || !defined(SOLID_FX_NO_MULTINEXUS)
static uint32_t solid_fx_shape_nexus(int16_t dx, int16_t dy, uint8_t dist, uint16_t tick) {
    solid_fx_apply_x_scale(&dx, dy, &dist);
    if (dist > 72 || tick < dist) return UINT32_MAX;                       // limited reach, wave not here yet
    if ((dx > 8 || dx < -8) && (dy > 8 || dy < -8)) return UINT32_MAX;     // only the cross-shaped arms
    return (uint32_t)tick - dist;
}
#    endif

// Shared runner. multi = false: only the most recent press; true: every tracked press, strongest wins.
static bool solid_fx_runner(effect_params_t *params, solid_fx_shape_f shape, bool multi) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);

    const hsv_t   bg_hsv = rgb_matrix_config.hsv; // background follows hue/sat/brightness keys
    const rgb_t   bg_rgb = rgb_matrix_hsv_to_rgb(bg_hsv);
    const uint8_t speed  = qadd8(rgb_matrix_config.speed, 1);
    const uint8_t count  = g_last_hit_tracker.count;
    const uint8_t start  = multi ? 0 : qsub8(count, 1);

    for (uint8_t i = led_min; i < led_max; i++) {
        RGB_MATRIX_TEST_LED_FLAGS();
        uint8_t amount = 0;
        for (uint8_t j = start; j < count; j++) {
            int16_t  dx   = (int16_t)g_led_config.point[i].x - g_last_hit_tracker.x[j];
            int16_t  dy   = (int16_t)g_led_config.point[i].y - g_last_hit_tracker.y[j];
            uint8_t  dist = sqrt16(dx * dx + dy * dy);
            uint16_t tick = scale16by8(g_last_hit_tracker.tick[j], speed);
            uint32_t age  = shape(dx, dy, dist, tick);
            if (age == UINT32_MAX) continue;
            uint8_t a = solid_fx_amount(age);
            if (a > amount) amount = a;
        }
        rgb_t c = amount ? solid_fx_blend(amount, bg_hsv) : bg_rgb;
        rgb_matrix_set_color(i, c.r, c.g, c.b);
    }
    return rgb_matrix_check_finished_leds(led_max);
}

#    ifndef SOLID_FX_NO_SPLASH
static bool SOLID_FX_SPLASH(effect_params_t *params) { return solid_fx_runner(params, solid_fx_shape_splash, false); }
#    endif
#    ifndef SOLID_FX_NO_MULTISPLASH
static bool SOLID_FX_MULTISPLASH(effect_params_t *params) { return solid_fx_runner(params, solid_fx_shape_splash, true); }
#    endif
#    ifndef SOLID_FX_NO_WIDE
static bool SOLID_FX_WIDE(effect_params_t *params) { return solid_fx_runner(params, solid_fx_shape_wide, false); }
#    endif
#    ifndef SOLID_FX_NO_MULTIWIDE
static bool SOLID_FX_MULTIWIDE(effect_params_t *params) { return solid_fx_runner(params, solid_fx_shape_wide, true); }
#    endif
#    ifndef SOLID_FX_NO_CROSS
static bool SOLID_FX_CROSS(effect_params_t *params) { return solid_fx_runner(params, solid_fx_shape_cross, false); }
#    endif
#    ifndef SOLID_FX_NO_MULTICROSS
static bool SOLID_FX_MULTICROSS(effect_params_t *params) { return solid_fx_runner(params, solid_fx_shape_cross, true); }
#    endif
#    ifndef SOLID_FX_NO_NEXUS
static bool SOLID_FX_NEXUS(effect_params_t *params) { return solid_fx_runner(params, solid_fx_shape_nexus, false); }
#    endif
#    ifndef SOLID_FX_NO_MULTINEXUS
static bool SOLID_FX_MULTINEXUS(effect_params_t *params) { return solid_fx_runner(params, solid_fx_shape_nexus, true); }
#    endif

#endif // RGB_MATRIX_CUSTOM_EFFECT_IMPLS
