// SPDX-License-Identifier: GPL-2.0-or-later
// The one spare byte after V4's 25 colour indices holds both the migration
// marker and the Mac-only lock. Windows keeps its existing config bit.
static bool nut_mac_lock;
static uint8_t nut_row_down[MATRIX_ROWS][MATRIX_COLS];

static void nut_row_init(void) {
    uint8_t state = eeprom_read_byte(NUT_FN_ADDR);
    if ((state & 0xfe) != NUT_FN_V5) {
        // Apply only once and only to the V4 factory F-key at each location.
        // The sentinel is committed last, so interruption is recoverable.
        for (uint8_t col = 1; col <= 12; ++col) {
            uint16_t old = dynamic_keymap_get_keycode(_MFL, 0, col);
            if (old == KC_F1 + col - 1)
                dynamic_keymap_set_keycode(_MFL, 0, col, keycode_at_keymap_location_raw(_MFL, 0, col));
        }
        state = NUT_FN_V5;
        eeprom_update_byte(NUT_FN_ADDR, state);
    }
    nut_mac_lock = (state & 1) != 0;
}

static void nut_toggle_fn_lock(void) {
    if (keymap_is_mac_system()) {
        nut_mac_lock = !nut_mac_lock;
        eeprom_update_byte(NUT_FN_ADDR, NUT_FN_V5 | nut_mac_lock);
    } else {
        confinfo.hs_cut_f_layer = !confinfo.hs_cut_f_layer;
        eeconfig_confinfo_update();
    }
}

static void nut_row_emit(uint8_t code, bool down, keypos_t pos) {
    if (nut_media_key(code, down, pos)) return;
    if (down) register_code(code);
    else unregister_code(code);
}

static bool nut_row_release(keyrecord_t *record) {
    const keypos_t pos = record->event.key;
    if (record->event.pressed || pos.row >= MATRIX_ROWS || pos.col >= MATRIX_COLS) return false;
    const uint8_t code = nut_row_down[pos.row][pos.col];
    if (!code) return false;
    nut_row_down[pos.row][pos.col] = 0;
    nut_row_emit(code, false, pos);
    return true;
}

static bool nut_row_press(uint16_t code, keyrecord_t *record) {
    const keypos_t pos = record->event.key;
    if (!record->event.pressed || pos.row >= MATRIX_ROWS || pos.col >= MATRIX_COLS) return false;
    uint8_t target;
    if (keymap_is_mac_system()) {
        // Ordinary number keys always reach QMK. A VIA reassignment, even a
        // transparent key falling through to another layer, wins on Mac.
        if (pos.row || pos.col < 1 || pos.col > 12 ||
            read_source_layers_cache(pos) != _MFL ||
            code != keycode_at_keymap_location_raw(_MFL, 0, pos.col)) return false;
        if (!nut_mac_lock && !(code == MAC_FOCUS && wireless_get_current_devs() != DEVS_USB)) return false;
        target = KC_F1 + pos.col - 1;
    } else {
        static const uint8_t win_actions[] = {
            KC_MYCM, KC_WHOM, KC_MAIL, KC_CALC, KC_MSEL, KC_MSTP,
            KC_MPRV, KC_MPLY, KC_MNXT, KC_MUTE, KC_VOLD, KC_VOLU
        };
        if (!confinfo.hs_cut_f_layer) return false;
        if (code >= KC_F1 && code <= KC_F12) {
            target = win_actions[code-KC_F1];
        } else if ((code >= KC_1 && code <= KC_0) || code == KC_MINS || code == KC_EQL) {
            target = code == KC_MINS ? KC_F11 : code == KC_EQL ? KC_F12 : KC_F1 + code - KC_1;
        } else return false;
    }
    // Release exactly what was sent even if Fn, the system or the lock changed.
    nut_row_down[pos.row][pos.col] = target;
    nut_row_emit(target, true, pos);
    return true;
}
