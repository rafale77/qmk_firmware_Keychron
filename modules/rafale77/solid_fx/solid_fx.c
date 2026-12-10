// Copyright 2026 rafale77
// SPDX-License-Identifier: GPL-2.0-or-later
#include QMK_KEYBOARD_H
#include "solid_fx.h"
#include "eeconfig.h"
#ifdef VIA_ENABLE
#    include "via.h"
#endif

ASSERT_COMMUNITY_MODULES_MIN_API_VERSION(1, 1, 3);

#define SOLID_FX_DEG_TO_255(d) ((uint8_t)((((uint32_t)((d) % 360) * 255UL) + 180UL) / 360UL))
#define SOLID_FX_PCT_TO_255(p) ((uint8_t)((((uint32_t)(p) * 255UL) + 50UL) / 100UL))

#define SOLID_FX_DEFAULTS                                  \
    {                                                      \
        .hue      = SOLID_FX_DEG_TO_255(SOLID_FX_HUE_DEG), \
        .sat      = SOLID_FX_PCT_TO_255(SOLID_FX_SAT_PCT), \
        .val      = SOLID_FX_PCT_TO_255(SOLID_FX_VAL_PCT), \
        .fade_pct = SOLID_FX_FADE_PCT,                     \
    }

static const solid_fx_config_t solid_fx_defaults = SOLID_FX_DEFAULTS;

solid_fx_config_t solid_fx = SOLID_FX_DEFAULTS;

_Static_assert(sizeof(solid_fx_config_t) == (EECONFIG_MODULE_SOLID_FX_DATA_SIZE), "Solid FX datablock size mismatch");

// Called by QMK when the module's saved block is blank or from an older layout
// (first boot, EEPROM reset): store the compile-time defaults.
void eeconfig_init_solid_fx_datablock(void) {
    solid_fx = solid_fx_defaults;
    eeconfig_update_solid_fx_datablock(&solid_fx, 0, sizeof(solid_fx));
}

void solid_fx_save(void) {
    eeconfig_update_solid_fx_datablock(&solid_fx, 0, sizeof(solid_fx));
}

void keyboard_post_init_solid_fx(void) {
    eeconfig_read_solid_fx_datablock(&solid_fx, 0, sizeof(solid_fx));
    if (solid_fx.fade_pct > 100) solid_fx.fade_pct = 100;
}

bool solid_fx_via_command(uint8_t *data, uint8_t length) {
#ifdef VIA_ENABLE
    // data = [ command_id, channel_id, value_id, value_data... ]
    if (data[1] != SOLID_FX_VIA_CHANNEL) return false;
    uint8_t *v = &data[3];
    if (data[0] == id_custom_save) {
        solid_fx_save();
        return true;
    }
    if (data[2] < 1 || data[2] > 3) return false; // 1 = color, 2 = brightness, 3 = fade
    if (data[0] == id_custom_set_value) {
        if (data[2] == 1) {
            solid_fx.hue = v[0];
            solid_fx.sat = v[1];
        } else if (data[2] == 2) {
            solid_fx.val = v[0];
        } else {
            solid_fx.fade_pct = v[0] > 100 ? 100 : v[0];
        }
        return true;
    }
    if (data[0] == id_custom_get_value) {
        if (data[2] == 1) {
            v[0] = solid_fx.hue;
            v[1] = solid_fx.sat;
        } else if (data[2] == 2) {
            v[0] = solid_fx.val;
        } else {
            v[0] = solid_fx.fade_pct;
        }
        return true;
    }
#endif
    return false;
}

#if defined(VIA_ENABLE) && !defined(SOLID_FX_NO_VIA_HANDLER)
void via_custom_value_command_kb(uint8_t *data, uint8_t length) {
    if (!solid_fx_via_command(data, length)) {
        data[0] = id_unhandled; // not ours: let VIA's built-in channels handle it
    }
}
#endif
