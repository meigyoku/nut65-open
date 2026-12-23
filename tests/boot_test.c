// SPDX-License-Identifier: GPL-2.0-or-later
// Compile separately for each board. No QMK checkout or USB device is needed.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../firmware/nut.h"

#define RGB_MATRIX_LED_COUNT (NUT_MODEL == 1 ? 151 : 88)
#define NUT_FIRST (RGB_MATRIX_LED_COUNT - NUT_LED_COUNT)
#define RGB_MATRIX_MAXIMUM_BRIGHTNESS 160
#define RGB_MATRIX_CUSTOM_NUT_DARK 46
#define RGBLIGHT_LIMIT_VAL 55
typedef struct { uint8_t h, s, v; } HSV;
typedef struct { uint8_t r, g, b; } RGB;
static uint32_t ms;
static bool enabled, powered, suspended, recording, lower_sleep, parking;
static uint8_t mode, brightness, music_ms;
bool nut_keys_busy, rk_bat_req_flag;
static struct { bool hs_music_cut; uint8_t rgb_light_mode; } confinfo;
#if NUT_MODEL == 2
static uint8_t rl_rgb_brightness_val;
#endif
nut_settings_t nut_settings = NUT_DEFAULTS;
#define timer_read32() ms
#define timer_elapsed32(t) (ms - (t))
#define rgb_matrix_is_enabled() enabled
#define rgb_matrix_get_suspend_state() suspended
#define rgb_matrix_get_mode() mode
#define rgb_matrix_get_val() brightness
#define rgbrec_is_started() recording

// Keep HSV intact through the fake conversion to check each hue and the limit.
static RGB rgb_matrix_ws2812_array[RGB_MATRIX_LED_COUNT];
static unsigned writes;
static RGB hsv_to_rgb(HSV c) { return (RGB){c.h, c.s, c.v}; }
static void rgb_matrix_set_color(int led, uint8_t r, uint8_t g, uint8_t b) {
    assert(led >= 0 && led < RGB_MATRIX_LED_COUNT);
    rgb_matrix_ws2812_array[led] = (RGB){r, g, b};
    ++writes;
}

// Reuse the radio/USB adapter and the actual board status renderer.
enum { KC_A = 4, HS_MUSIC_CUT_PIN = 0 };
static bool pin[1];
static uint8_t battery;
#define gpio_write_pin_high(p) (pin[p] = true)
#define gpio_write_pin_low(p) (pin[p] = false)
#define eeconfig_confinfo_update() ((void)0)
#define nut_music(cmd) (assert(0), false)
#define nut_draw_bar(temp) assert(0)
#include "status_test.inc"
#undef rgb_matrix_power_enabled
#define rgb_matrix_power_enabled() powered
#include "../firmware/nut_boot.inc"

static void cold_start(void) {
    memset(&nut_boot, 0, sizeof nut_boot);
    enabled = powered = true;
    brightness = 255; // A stale configuration must never defeat the board limit.
    mode = 1;
    ms = UINT32_MAX - 73;
    writes = 0;
}

static unsigned position(unsigned i) {
#if NUT_MODEL == 1
    // Generate the physical row order independently of the firmware map.
    if (i < 15) return 56 + i;
    if (i < 21) return 20 - i;
    if (i < 30) return 76 - i;
    if (i == 30) return 6;
    if (i < 44) return i + 3;
    if (i < 58) return 77 - i;
    if (i < 61) return i - 51;
    if (i == 61) return 12;
    return i - 47;
#else
    return 8 + i;
#endif
}

static void check_frame(unsigned first, unsigned brightness) {
    // QMK's temporary NUT_DARK pass supplies a fresh black base each frame.
    memset(rgb_matrix_ws2812_array, 0, sizeof rgb_matrix_ws2812_array);
    writes = 0;
    nut_boot_frame();
    assert(writes == 5);
    for (unsigned i = first; i < first + 5; ++i) {
        RGB c = rgb_matrix_ws2812_array[position(i)];
        assert(c.r == (uint8_t)(i * 10) && c.g == 255 && c.b == brightness);
    }
}

static void stopped(void) {
    writes = 0;
    nut_boot_frame();
    assert(!writes && !nut_boot_active());
    nut_boot_start(); // An EEPROM reset re-enters keyboard_post_init_kb.
    assert(!nut_boot_active());
}

static void auto_usb_test(void) {
    cold_start();
    brightness = 32;
    channel = DEVS_BT1;
    link = MD_STATE_DISCONNECTED;
    nut_link_start(channel, false);
    nut_boot_start();
    assert(panel.signal == SIGNAL_WAIT && nut_status_frame());
    check_frame(0, 32);
    // At 800 ms the standard model's five-key window reaches the USB key.
    // Simulate the event emitted by usb_auto_task after SET_CONFIGURATION.
    ms += 800;
    wireless_devs_change(channel, DEVS_USB, false);
    assert(panel.signal == SIGNAL_OK && nut_status_frame());
    for (unsigned pulse = 0; pulse < 4; ++pulse) {
        check_frame((800 + pulse * 120) / 50, 32);
        nut_draw_status();
        RGB c = rgb_matrix_ws2812_array[HS_RGB_BLINK_INDEX_USB];
        assert(c.r == (pulse % 2 ? 0 : 160) && c.r == c.g && c.g == c.b);
        ms += 120;
        nut_status_task();
    }
    ms += 240;
    nut_status_task();
    assert(panel.signal == SIGNAL_IDLE && nut_status_frame());
    check_frame(30, 32);
    nut_boot_cancel();
    assert(!nut_status_frame());
}

int main(void) {
    (void)panel_test;
    (void)apple_test;
    const unsigned frames = NUT_MODEL == 1 ? 63 : 76;
    const unsigned peak = NUT_MODEL == 1 ? 160 : 55;
    cold_start();
    uint32_t start = ms;
    nut_boot_start();
    for (unsigned step = 0; step < frames; ++step) {
        ms = start + 50 * step;
        check_frame(step, peak);
        ms += 49;
        check_frame(step, peak);
    }
    ++ms;
    stopped();
    assert(brightness == 255 && mode == 1 && enabled && powered);

    cold_start();
    brightness = 17;
    nut_boot_start();
    ms += 777;
    check_frame(15, 17);
    nut_boot_cancel();
    stopped();

    bool *interrupts[] = {&enabled, &powered, &suspended, &recording, &lower_sleep,
                          &parking, &nut_keys_busy, &panel.showing, &rk_bat_req_flag};
    for (unsigned i = 0; i < sizeof interrupts / sizeof *interrupts; ++i) {
        cold_start();
        nut_boot_start();
        assert(nut_boot_active());
        *interrupts[i] = !*interrupts[i];
        stopped();
        *interrupts[i] = !*interrupts[i];
        stopped();
    }
    cold_start();
    enabled = false;
    nut_boot_start();
    enabled = true;
    stopped();
    cold_start();
    mode = RGB_MATRIX_CUSTOM_NUT_DARK;
    nut_boot_start();
    stopped();
    cold_start();
    brightness = 0;
    nut_boot_start();
    stopped();
    cold_start();
    nut_boot_start();
    music_ms = 200;
    stopped();
    music_ms = 0;
    stopped();
    auto_usb_test();
#if NUT_MODEL == 2
    cold_start();
    confinfo.hs_music_cut = true;
    nut_boot_start();
    stopped();
    confinfo.hs_music_cut = false;
    cold_start();
    nut_settings.mode = NUT_BATTERY;
    nut_boot_start();
    stopped();
    cold_start();
    nut_settings.mode = NUT_STRIP;
    mode = RGB_MATRIX_CUSTOM_NUT_DARK;
    rl_rgb_brightness_val = 8;
    confinfo.rgb_light_mode = 12;
    nut_boot_start();
    stopped();
    cold_start();
    mode = RGB_MATRIX_CUSTOM_NUT_DARK;
    confinfo.rgb_light_mode = 11;
    nut_boot_start();
    check_frame(0, 8);
    rl_rgb_brightness_val = 255;
    check_frame(0, 55);
#endif
    printf("NUT65 model %d boot: %u frames, limits and cancellation OK\n", NUT_MODEL, frames);
}
