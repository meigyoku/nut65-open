// SPDX-License-Identifier: GPL-2.0-or-later
// The OEM window advances one physical key every 50 ms. Its original 71-entry
// table had just 67 keys; the four spacebar fill LEDs are not extra steps.
#if NUT_MODEL == 1
static const uint8_t nut_boot_path[] = {
    56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70,
     5,  4,  3,  2,  1,  0, 55, 54, 53, 52, 51, 50, 49, 48, 47,
     6, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44,     45, 46,
    33,     32, 31, 30, 29, 28, 27, 26, 25, 24, 23, 22, 21, 20,
     7,  8,  9,         12,                 15, 16, 17, 18, 19
};
enum { NUT_BOOT_COUNT = sizeof(nut_boot_path) };
_Static_assert(NUT_FIRST == 71 && NUT_BOOT_COUNT == 67, "Check the NUT65 boot path");
#else
enum { NUT_BOOT_COUNT = NUT_LED_COUNT };
_Static_assert(NUT_FIRST == 8 && NUT_BOOT_COUNT == 80, "Check the CU boot strip");
#endif
enum { NUT_BOOT_WIDTH = 5, NUT_BOOT_STEP_MS = 50 };

static struct {
    bool started, running;
    uint8_t first, value;
    uint32_t at;
} nut_boot;

static void nut_boot_cancel(void) {
    nut_boot.running = false;
}

static uint8_t nut_boot_value(void) {
#if NUT_MODEL == 2
    if (confinfo.hs_music_cut || nut_settings.mode == NUT_BATTERY) return 0;
    if (nut_settings.mode == NUT_STRIP) {
        if (confinfo.rgb_light_mode == 12) return 0;
        return rl_rgb_brightness_val > RGBLIGHT_LIMIT_VAL ? RGBLIGHT_LIMIT_VAL : rl_rgb_brightness_val;
    }
#endif
    if (rgb_matrix_get_mode() == RGB_MATRIX_CUSTOM_NUT_DARK) return 0;
    uint8_t value = rgb_matrix_get_val();
#if NUT_MODEL == 2
    if (value > RGBLIGHT_LIMIT_VAL) value = RGBLIGHT_LIMIT_VAL;
#endif
    return value > RGB_MATRIX_MAXIMUM_BRIGHTNESS ? RGB_MATRIX_MAXIMUM_BRIGHTNESS : value;
}

// nut_status_frame asks QMK for a temporary NUT_DARK base while this runs.
// Connection feedback is drawn on top, including automatic USB selection.
static bool nut_boot_active(void) {
    if (!nut_boot.running) return false;
    extern bool rk_bat_req_flag;
    uint32_t step = timer_elapsed32(nut_boot.at) / NUT_BOOT_STEP_MS;
    nut_boot.value = nut_boot_value();
    if (step > NUT_BOOT_COUNT - NUT_BOOT_WIDTH || !nut_boot.value ||
        !rgb_matrix_is_enabled() || !rgb_matrix_power_enabled() || rgb_matrix_get_suspend_state() ||
        lower_sleep || parking || nut_keys_busy || panel.showing || rk_bat_req_flag ||
        music_ms || rgbrec_is_started()) {
        nut_boot_cancel();
        return false;
    }
    nut_boot.first = step;
    return true;
}

static void nut_boot_start(void) {
    // Resetting EEPROM also calls keyboard_post_init_kb. Never replay on reset.
    if (nut_boot.started) return;
    nut_boot.started = true;
    nut_boot.at = timer_read32();
    nut_boot.running = true;
    nut_boot_active();
}

static void nut_boot_frame(void) {
    if (!nut_boot_active()) return;
    for (uint8_t i = nut_boot.first; i < nut_boot.first + NUT_BOOT_WIDTH; ++i) {
#if NUT_MODEL == 1
        uint8_t led = nut_boot_path[i];
#else
        uint8_t led = NUT_FIRST + i;
#endif
        RGB c = hsv_to_rgb((HSV){.h = (uint8_t)(i * 10), .s = 255, .v = nut_boot.value});
        rgb_matrix_set_color(led, c.r, c.g, c.b);
    }
}
