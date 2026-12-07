// Cross / Multicross on the Solid FX scheme
#ifdef RGB_MATRIX_KEYREACTIVE_ENABLED
#    ifdef ENABLE_RGB_MATRIX_SOLID_REACTIVE_CROSS
RGB_MATRIX_EFFECT(SOLID_REACTIVE_CROSS)
#    endif
#    ifdef ENABLE_RGB_MATRIX_SOLID_REACTIVE_MULTICROSS
RGB_MATRIX_EFFECT(SOLID_REACTIVE_MULTICROSS)
#    endif

#    ifdef RGB_MATRIX_CUSTOM_EFFECT_IMPLS
#        if defined(ENABLE_RGB_MATRIX_SOLID_REACTIVE_CROSS) || defined(ENABLE_RGB_MATRIX_SOLID_REACTIVE_MULTICROSS)

// ---- Shared helpers: keep this block identical in every file that contains it ----
#        ifndef SOLID_FX_HELPERS_DEFINED
#            define SOLID_FX_HELPERS_DEFINED

// Power-on defaults (VIA can change them at runtime). Override in config.h.
#            ifndef SOLID_FX_HUE_DEG
#                define SOLID_FX_HUE_DEG 60 // 0-360
#            endif
#            ifndef SOLID_FX_SAT_PCT
#                define SOLID_FX_SAT_PCT 100 // 0-100
#            endif
#            ifndef SOLID_FX_VAL_PCT
#                define SOLID_FX_VAL_PCT 100 // 0-100
#            endif
#            ifndef SOLID_FX_FADE_PCT
#                define SOLID_FX_FADE_PCT 20 // share of the animation spent fading out
#            endif
#            ifndef SOLID_FX_LENGTH
#                define SOLID_FX_LENGTH 255 // animation lifetime in ticks (stock = 255)
#            endif

// Runtime values. Hue/sat/val use QMK's 0-255 scale, fade is 0-100.
// Not static: keyboard code (VIA handler, EEPROM) accesses them with extern.
uint8_t solid_fx_hue      = (uint8_t)((((uint32_t)(SOLID_FX_HUE_DEG % 360) * 255UL) + 180UL) / 360UL);
uint8_t solid_fx_sat      = (uint8_t)((((uint32_t)(SOLID_FX_SAT_PCT) * 255UL) + 50UL) / 100UL);
uint8_t solid_fx_val      = (uint8_t)((((uint32_t)(SOLID_FX_VAL_PCT) * 255UL) + 50UL) / 100UL);
uint8_t solid_fx_fade_pct = SOLID_FX_FADE_PCT;

// age: ticks since the animation reached this LED. 255 during the hold, ramps to 0 over the
// last solid_fx_fade_pct percent of the lifetime, then 0.
static inline uint8_t solid_fx_amount(uint32_t age) {
    if (age >= SOLID_FX_LENGTH) return 0;
    uint32_t fade_len = ((uint32_t)SOLID_FX_LENGTH * solid_fx_fade_pct) / 100UL;
    if (fade_len == 0 || age < (uint32_t)SOLID_FX_LENGTH - fade_len) return 255;
    return (uint8_t)((((uint32_t)SOLID_FX_LENGTH - age) * 255UL) / fade_len);
}

// Blend from the live background color to the animation color in HSV, shortest hue path.
// amount: 0 = background, 255 = animation color.
static inline rgb_t solid_fx_blend(uint8_t amount, hsv_t bg) {
    int8_t dh = (int8_t)(solid_fx_hue - bg.h);
    hsv_t  out;
    out.h = (uint8_t)(bg.h + ((int32_t)dh * amount) / 255);
    out.s = (uint8_t)(bg.s + (((int32_t)solid_fx_sat - bg.s) * amount) / 255);
    out.v = (uint8_t)(bg.v + (((int32_t)solid_fx_val - bg.v) * amount) / 255);
    return rgb_matrix_hsv_to_rgb(out);
}
#        endif // SOLID_FX_HELPERS_DEFINED
// ---- end shared helpers ----

// start = first hit that is drawn: count-1 -> only the most recent press, 0 -> all presses (strongest wins)
static bool solid_reactive_cross_runner(uint8_t start, effect_params_t* params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    const hsv_t   bg_hsv = rgb_matrix_config.hsv;            // live background: follows hue/sat/brightness keys
    const rgb_t   bg_rgb = rgb_matrix_hsv_to_rgb(bg_hsv);
    const uint8_t speed  = qadd8(rgb_matrix_config.speed, 1);
    const uint8_t count = g_last_hit_tracker.count;
    for (uint8_t i = led_min; i < led_max; i++) {
        RGB_MATRIX_TEST_LED_FLAGS();
        uint8_t amount = 0;
        for (uint8_t j = start; j < count; j++) {
            int16_t  dx   = (int16_t)g_led_config.point[i].x - g_last_hit_tracker.x[j];
            int16_t  dy   = (int16_t)g_led_config.point[i].y - g_last_hit_tracker.y[j];
            uint8_t  dist = sqrt16(dx * dx + dy * dy);
            uint32_t tick = scale16by8(g_last_hit_tracker.tick[j], speed);
            int16_t adx = dx < 0 ? -dx : dx;
            int16_t ady = dy < 0 ? -dy : dy;
            adx = adx * 16 > 255 ? 255 : adx * 16;
            ady = ady * 16 > 255 ? 255 : ady * 16;
            // small distance from the hit row/column = the arms of the cross
            uint32_t age = tick + dist + (adx > ady ? ady : adx);
            uint8_t a = solid_fx_amount(age);
            if (a > amount) amount = a;
        }
        rgb_t c = amount ? solid_fx_blend(amount, bg_hsv) : bg_rgb;
        rgb_matrix_set_color(i, c.r, c.g, c.b);
    }
    return rgb_matrix_check_finished_leds(led_max);
}
#        endif

#        ifdef ENABLE_RGB_MATRIX_SOLID_REACTIVE_CROSS
bool SOLID_REACTIVE_CROSS(effect_params_t* params) {
    return solid_reactive_cross_runner(qsub8(g_last_hit_tracker.count, 1), params);
}
#        endif
#        ifdef ENABLE_RGB_MATRIX_SOLID_REACTIVE_MULTICROSS
bool SOLID_REACTIVE_MULTICROSS(effect_params_t* params) {
    return solid_reactive_cross_runner(0, params);
}
#        endif
#    endif // RGB_MATRIX_CUSTOM_EFFECT_IMPLS
#endif
