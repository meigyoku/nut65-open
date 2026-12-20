
// SPDX-License-Identifier: GPL-2.0-or-later
// Keep QMK's indicator/strip passes alive when only the key backlight is off.
RGB_MATRIX_EFFECT(NUT_DARK)
#ifdef RGB_MATRIX_CUSTOM_EFFECT_IMPLS
bool NUT_DARK(effect_params_t *params) {
    (void)params;
    rgb_matrix_set_color_all(0, 0, 0);
    return false;
}
#endif
