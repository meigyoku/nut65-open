// SPDX-License-Identifier: GPL-2.0-or-later
// Included in the board translation unit to reuse its configuration and music GPIOs.
#include "nut.h"

nut_settings_t nut_settings = NUT_DEFAULTS;
static nut_sleep_t nut_sleep = NUT_SLEEP_DEFAULTS;
_Static_assert(sizeof(nut_sleep_t) == 4, "Reserved bytes before the RGB presets");
_Static_assert(sizeof(nut_settings_t) == 4, "Revisit EEPROM layout");
_Static_assert(RGB_MATRIX_CUSTOM_NUT_DARK == 46, "Revisit VIA effect numbers");
static nut_axis_t axes[2];
static const uint8_t directions[] = {KC_W, KC_S, KC_A, KC_D};
static uint8_t music_ms;
static uint32_t music_start;
static bool nut_led_power_on(void);

#ifdef ENCODER_ENABLE
// B6/B7 belong to the microphone board. Keep the OEM VIA encoder storage layout
// but never interpret these output pulses as knob motion (volume key events).
void encoder_driver_task(void) {}
#endif

void nut_reset_keys(void) {
    // Do not dispatch a new report from inside a radio disconnect callback.
    for (uint8_t i = 0; i < 2; ++i) {
        if (axes[i].held[0]) del_key(directions[2 * i]);
        if (axes[i].held[1]) del_key(directions[2 * i + 1]);
        axes[i] = (nut_axis_t){0};
    }
}

static bool nut_direction(uint16_t keycode, bool pressed) {
    for (uint8_t i = 0; i < sizeof(directions); ++i) {
        if (keycode != directions[i]) continue;
        nut_axis_t *axis = &axes[i / 2];
        uint8_t before = axis->active;
        nut_axis_event(axis, i % 2, pressed);
        if (!nut_settings.socd) return false;
        if (axis->active != before) {
            uint8_t base = i & 2;
            // Publish the axis change atomically, without a neutral report in between.
            if (before) del_key(directions[base + before - 1]);
            if (axis->active) add_key(directions[base + axis->active - 1]);
            send_keyboard_report();
        }
        return true;
    }
    return false;
}

static void nut_save(void) {
    eeprom_update_block(&nut_settings, NUT_SETTINGS_ADDR, sizeof(nut_settings));
    // OEM RGB history starts at CONFINFO_EECONFIG_ADDR + 4 bytes.
    eeprom_update_block(&nut_sleep, CONFINFO_EECONFIG_ADDR, sizeof(nut_sleep));
}

void via_init_kb(void) {
    // The new block may contain plausible bytes left by the previous VIA layout.
    if (!via_eeprom_is_valid()) {
        nut_settings = NUT_DEFAULTS;
        nut_sleep = NUT_SLEEP_DEFAULTS;
        nut_save();
        eeprom_update_byte(NUT_FN_ADDR, NUT_FN_V5);
    }
}

static void nut_load(void) {
    nut_reset_keys();
    eeprom_read_block(&nut_settings, NUT_SETTINGS_ADDR, sizeof(nut_settings));
    eeprom_read_block(&nut_sleep, CONFINFO_EECONFIG_ADDR, sizeof(nut_sleep));
    if (!nut_valid(nut_settings) || !nut_sleep_valid(nut_sleep)) {
        if (!nut_valid(nut_settings)) nut_settings = NUT_DEFAULTS;
        if (!nut_sleep_valid(nut_sleep)) nut_sleep = NUT_SLEEP_DEFAULTS;
        nut_save();
    }
    if (confinfo.rl_val > 4) confinfo.rl_val = 4;
    if (confinfo.rgb_light_mode > 12) confinfo.rgb_light_mode = 0;
}

// The microphone board owns the strip while B6 is high. Do not overlap B7 pulses.
static void nut_music_task(void) {
    if (music_ms && timer_elapsed32(music_start) >= music_ms) {
        gpio_write_pin_low(HS_MUSIC_MODE_PIN);
        music_ms = 0;
    }
}

static bool nut_music(uint8_t command) {
    if (command == NUT_OFF) {
        music_ms = 0;
        gpio_write_pin_low(HS_MUSIC_MODE_PIN);
        gpio_write_pin_low(HS_MUSIC_CUT_PIN);
        confinfo.hs_music_cut = false;
    } else {
        if (music_ms || !nut_led_power_on()) return false;
        bool was_on = confinfo.hs_music_cut;
        gpio_write_pin_high(HS_MUSIC_CUT_PIN);
        confinfo.hs_music_cut = true;
        if (command == NUT_CALIBRATE || was_on) {
            music_ms = command == NUT_CALIBRATE ? HS_MUSIC_CALIBRATION_TIMER : HS_MUSIC_DEFAULT_TIMER;
            music_start = timer_read32();
            gpio_write_pin_high(HS_MUSIC_MODE_PIN);
        }
        if (command == NUT_CALIBRATE) {
            rgb_matrix_blink_set_color(HS_RGB_BLINK_INDEX_MUSIC, RGB_WHITE);
            rgb_matrix_blink_set_interval_times(HS_RGB_BLINK_INDEX_MUSIC, 250, 3);
            rgb_matrix_blink_set(HS_RGB_BLINK_INDEX_MUSIC);
        }
    }
    eeconfig_confinfo_update();
    return true;
}

static void nut_next_mode(void) {
    if (confinfo.hs_music_cut) {
        nut_music(NUT_OFF);
    } else {
        nut_settings.mode = (nut_settings.mode + 1) % NUT_MODES;
        nut_save();
    }
    if (!rgb_matrix_is_enabled()) {
        rgb_matrix_enable();
        rgb_matrix_mode(RGB_MATRIX_CUSTOM_NUT_DARK);
    }
}

#define NUT_FIRST (RGB_MATRIX_LED_COUNT - NUT_LED_COUNT)
_Static_assert(RGBLED_NUM == NUT_LED_COUNT, "Unexpected bar size");

static void nut_draw_bar(bool temporary_battery) {
    if (confinfo.hs_music_cut && !temporary_battery) return;
    if (temporary_battery || nut_settings.mode == NUT_BATTERY) {
        uint8_t bat = *md_getp_bat();
        uint8_t n = nut_pixels(bat);
        for (uint8_t i = 0; i < NUT_LED_COUNT; ++i) {
            uint8_t on = i < n ? rl_rgb_brightness_val : 0;
            rgb_matrix_set_color(NUT_FIRST + i, bat < 25 ? on : 0, bat < 25 ? 0 : on, 0);
        }
    } else if (nut_settings.mode == NUT_STRIP) {
        hs_rgblight_increase(confinfo.rgb_light_mode, rl_rgb_brightness_val, confinfo.rl_val);
    }
}

// Clamp the final composition, including calibration, recording and test overlays.
static inline void nut_limit_bar(void) {
    extern RGB rgb_matrix_ws2812_array[RGB_MATRIX_LED_COUNT];
    for (uint8_t i = NUT_FIRST; i < RGB_MATRIX_LED_COUNT; ++i) {
        RGB c = rgb_matrix_ws2812_array[i];
        uint8_t peak = c.r > c.g ? c.r : c.g;
        if (c.b > peak) peak = c.b;
        if (peak > RGBLIGHT_LIMIT_VAL) {
            rgb_matrix_set_color(i, c.r * RGBLIGHT_LIMIT_VAL / peak,
                                 c.g * RGBLIGHT_LIMIT_VAL / peak, c.b * RGBLIGHT_LIMIT_VAL / peak);
        }
    }
}

// Protocol v5. Bytes 0..7 identify request, version, model, operation and sequence.
// Response marker 0xAC at 8 prevents a host from accepting a request echo as an ACK.
bool nut_command(uint8_t *p, uint8_t length) {
    if (length != 32 || p[0] != 0xDA || p[1] != 'N' || p[2] != '6' || p[3] != '5' ||
        p[4] != NUT_VERSION || p[5] != NUT_MODEL || p[8] != 0) return false;
    uint8_t status = NUT_OK;
    switch (p[6]) {
        case NUT_DIAG:
            p[8] = 0xAC;
            p[9] = NUT_OK;
            nut_radio_diagnostics(p);
            return true;
        case NUT_READ: break;
        case NUT_WRITE: {
            nut_settings_t next = {p[10], p[11], p[12], p[13]};
            nut_sleep_t timers = {{p[23], p[24]}, {p[25], p[26]}};
            if (!nut_valid(next) || !nut_sleep_valid(timers) || p[14] > 12 || p[15] > 4 ||
                p[16] >= RGB_MATRIX_CUSTOM_NUT_DARK || p[19] > RGB_MATRIX_MAXIMUM_BRIGHTNESS) {
                status = NUT_INVALID;
                break;
            }
            // The host sees only debounced keys. Recheck the live scan here,
            // before changing any field or shortening an edge already in flight.
            bool input_changed = next.down != nut_settings.down || next.up != nut_settings.up ||
                                 next.socd != nut_settings.socd;
            if ((input_changed && (nut_keys_busy || nut_debouncing || axes[0].active || axes[1].active)) ||
                rgbrec_is_started()) {
                status = NUT_BUSY;
                break;
            }
            bool bar_changed = next.mode != nut_settings.mode || p[14] != confinfo.rgb_light_mode;
            nut_boot_cancel();
            bool strip_changed = bar_changed || p[15] != confinfo.rl_val;
            uint8_t shown = rgb_matrix_is_enabled() && rgb_matrix_get_mode() != RGB_MATRIX_CUSTOM_NUT_DARK
                                ? rgb_matrix_get_mode() : 0;
            if (bar_changed) nut_music(NUT_OFF);
            nut_settings = next;
            nut_sleep = timers;
            nut_save();
            if (!strip_changed && p[16] == shown && p[17] == rgb_matrix_get_hue() &&
                p[18] == rgb_matrix_get_sat() && p[19] == rgb_matrix_get_val() &&
                p[20] == rgb_matrix_get_speed()) break;
            confinfo.rgb_light_mode = p[14];
            confinfo.rl_val = p[15];
            hs_rl_brightness_switch();
            eeconfig_confinfo_update();
            // QMK's HSV setters expect an enabled matrix. Restore the global
            // off bit before saving or yielding to the renderer/power task.
            bool keep_off = !rgb_matrix_is_enabled() && !p[16];
            rgb_matrix_enable_noeeprom();
            if (!keep_off) rgb_matrix_mode(p[16] ? p[16] : RGB_MATRIX_CUSTOM_NUT_DARK);
            rgb_matrix_sethsv(p[17], p[18], p[19]);
            rgb_matrix_set_speed(p[20]);
            if (keep_off) rgb_matrix_disable_noeeprom();
            start_hsv = rgb_matrix_get_hsv();
            eeconfig_update_rgb_matrix();
            break;
        }
        case NUT_NEXT: case NUT_CALIBRATE: case NUT_OFF:
            nut_boot_cancel();
            if (!nut_music(p[6])) status = NUT_BUSY;
            break;
        default: status = NUT_INVALID; break;
    }
    p[8] = 0xAC;
    p[9] = status;
    p[10] = nut_settings.down;
    p[11] = nut_settings.up;
    p[12] = nut_settings.socd;
    p[13] = nut_settings.mode;
    p[14] = confinfo.rgb_light_mode;
    p[15] = confinfo.rl_val;
    p[16] = rgb_matrix_is_enabled() && rgb_matrix_get_mode() != RGB_MATRIX_CUSTOM_NUT_DARK
                ? rgb_matrix_get_mode() : 0;
    p[17] = rgb_matrix_get_hue();
    p[18] = rgb_matrix_get_sat();
    p[19] = rgb_matrix_get_val();
    p[20] = rgb_matrix_get_speed();
    p[21] = *md_getp_bat();
    p[22] = confinfo.hs_music_cut;
    p[23] = nut_sleep.dongle.light_s;
    p[24] = nut_sleep.dongle.deep_min;
    p[25] = nut_sleep.bt.light_s;
    p[26] = nut_sleep.bt.deep_min;
    nut_report_power(p);
    return true;
}
