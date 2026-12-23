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

// A held shortcut belongs to its physical position. 0xF0..0xFC are
// private row-state tags outside the normal row and media usage ranges.
enum { NUT_CHORD_BASE = 0xF0 };
extern uint16_t nut_chord_mask;
void nut_chords_clear(void) {
    if (!nut_chord_mask) return;
    nut_chord_mask = 0;
    for (unsigned r = 0; r < MATRIX_ROWS; ++r)
        for (unsigned c = 0; c < MATRIX_COLS; ++c)
            if (nut_row_down[r][c] >= NUT_CHORD_BASE) nut_row_down[r][c] = 0;
}

static bool nut_chord_press(uint16_t code, keyrecord_t *record) {
    keypos_t pos = record->event.key;
    if (pos.row >= MATRIX_ROWS || pos.col >= MATRIX_COLS) return false;
    uint8_t index;
    if (code >= KC_CUT && code <= KC_FIND) {
        index = (code - KC_CUT) + (keymap_is_mac_system() ? 4 : 0);
    } else if (code >= HS_RWCK && code <= HS_DESK) {
        index = 8 + code - HS_RWCK;
    } else if (code == QK_GESC) {
        // Latch Esc or grave independently even if two positions overlap.
        index = (get_mods() & (MOD_MASK_SHIFT | MOD_MASK_GUI)) ? 12 : 11;
    } else return false;
    // A switch may have cleared the owner before the physical key came up.
    // Its late release must not reach QMK's own grave/escape handler.
    if (!record->event.pressed) return true;
    nut_row_down[pos.row][pos.col] = NUT_CHORD_BASE + index;
    nut_chord_mask |= 1u << index;
    send_keyboard_report();
    return true;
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
    if (code >= NUT_CHORD_BASE) {
        if (!memchr(nut_row_down, code, sizeof(nut_row_down))) {
            nut_chord_mask &= ~(1u << (code - NUT_CHORD_BASE));
            send_keyboard_report();
        }
    } else nut_row_emit(code, false, pos);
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
        if (!confinfo.hs_cut_f_layer || pos.row || pos.col < 1 || pos.col > 12) return false;
        uint8_t row_layer = read_source_layers_cache(pos);
        if ((row_layer != _BL && row_layer != _FL) ||
            code != keycode_at_keymap_location_raw(row_layer, 0, pos.col)) return false;
        target = row_layer == _FL ? win_actions[pos.col - 1] : KC_F1 + pos.col - 1;
    }
    // Release exactly what was sent even if Fn, the system or the lock changed.
    nut_row_down[pos.row][pos.col] = target;
    nut_row_emit(target, true, pos);
    return true;
}
