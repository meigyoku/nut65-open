// SPDX-License-Identifier: GPL-2.0-or-later
// Only a valid UART battery frame updates md_battery_time(). Query submission
// and WebHID reads are not evidence of another sample.
static uint32_t nut_bat_age_ms(void) {
    return timer_elapsed32(md_battery_time());
}
static bool nut_bat_fresh(void) {
    uint8_t percent = *md_getp_bat();
    if (percent > 100) return false;
    return nut_bat_age_ms() <= ((charging_state || percent <= BATTERY_CAPACITY_LOW) ? 5000u : 70000u);
}
static void nut_report_power(uint8_t *p) {
    p[27] = (charging_state ? 1 : 0) | ((charging_state && bat_full_flag) ? 2 : 0) |
            (nut_bat_fresh() ? 4 : 0) | (nut_mac_lock ? 8 : 0) |
            (confinfo.hs_cut_f_layer ? 16 : 0) | (keymap_is_mac_system() ? 32 : 0);
    uint32_t seconds = nut_bat_age_ms() / 1000u;
    p[28] = *md_getp_bat() > 100 ? 255 : (seconds >= 254 ? 254 : seconds);
}
