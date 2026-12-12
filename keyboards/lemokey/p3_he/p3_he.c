/* Copyright 2025 ~ 2026 @ Keychron (https://www.keychron.com)
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "keychron.h"

// Bootmagic (holding the bootmagic key at power-up) only enters the bootloader here. QMK's default also clears the
// EEPROM, which wiped the settings every time the key was used to get into DFU. Settings are cleared on purpose
// instead (the EE_CLR keycode, or the board's own reset combination).
void bootmagic_reset_eeprom(void) {}

void keyboard_post_init_kb(void) {
    keychron_common_init();
    keyboard_post_init_user();
}

#ifdef LK_WIRELESS_ENABLE
bool lpm_is_kb_idle(void) {
    return !backlight_indicator_is_active();
}
#endif
