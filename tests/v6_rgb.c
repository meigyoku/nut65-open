// SPDX-License-Identifier: GPL-2.0-or-later
// Host simulation. No USB connection, real time measurements or EEPROM writes.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "config.h"
#include "nut.h"

#define MATRIX_ROWS 6
#define MATRIX_COLS 15
#define PACKED __attribute__((packed))
#define PROGMEM
#define pgm_read_byte(p) (*(p))
#define USE_CIE1931_CURVE
#define RGB_MATRIX_WS2812
#define RGB_MATRIX_CUSTOM_USER
#define ENABLE_RGB_MATRIX_CYCLE_LEFT_RIGHT
#define ARRAY_SIZE(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define scale16by8(x, y) (((uint16_t)(x) * (y)) >> 8)
#define qadd8(x, y) ((x) + (y)) // speed / 4 + 1 never saturates
#include "types.inc"

enum { RGB_MATRIX_NONE, RGB_MATRIX_SOLID_COLOR, RGB_MATRIX_CYCLE_LEFT_RIGHT = 13,
       RGB_MATRIX_CUSTOM_RGBR_PLAY = 45, RGB_MATRIX_CUSTOM_NUT_DARK = 46 };
enum { NUT_FIRST = RGB_MATRIX_LED_COUNT - RGBLED_NUM, SPI_READY, SPI_ACTIVE, SPI_STOP };
enum { DEVS_BT1, DEVS_BT2, DEVS_BT3, DEVS_2G4, DEVS_USB };
enum { SIGNAL_IDLE, SIGNAL_WAIT, SIGNAL_PAIR, SIGNAL_OK, SIGNAL_FAIL };
enum { ind_state_none, USB_ACTIVE, MD_STATE_CONNECTED };
static struct { unsigned state; } SPIDM2, USB_DRIVER;
static struct { uint8_t signal; uint32_t signal_at; bool showing; } panel;
static struct { uint8_t rgb_light_mode, rl_val; bool hs_music_cut, hs_led_tog_flag; } confinfo;
static struct { bool no_gui; } keymap_config;
static struct { uint8_t value; } rgbrec_info;
static uint16_t recording[MATRIX_ROWS][MATRIX_COLS], (*p_rgbrec_effects)[MATRIX_COLS] = recording;
static uint8_t rl_rgb_brightness_val = 55, bat = 80, link, ind_status;
static bool charging_state, bat_full_flag, hs_charing_filp;
static bool power_on = true, A8 = true, B6;
static unsigned now_us, busy_until, sends, frames;
bool rk_bat_req_flag;
nut_settings_t nut_settings = NUT_DEFAULTS;
#define gpio_read_pin(pin) (pin)
static uint8_t *md_getp_bat(void) { return &bat; }
#define md_getp_state() (&link)
#define wireless_get_current_devs() DEVS_2G4
#define keymap_is_mac_system() true
#define NUT_MAC_LED (NUT_MODEL == 2 ? HS_RGB_INDEX_WIN_LOCK : 26)
#define host_keyboard_led_state() ((struct {bool caps_lock;}){false})
#define rgbrec_is_started() false
#define rgb_matrix_is_enabled() rgb_matrix_config.enable
#define rgb_matrix_get_mode() rgb_matrix_config.mode
#define rgb_matrix_get_val() rgb_matrix_config.hsv.v
#define rgb_matrix_power_enabled() power_on
#define timer_read32() (now_us / 1000u)
#define timer_elapsed32(t) (timer_read32() - (t))
#define sync_timer_read32() timer_read32()
#define sync_timer_elapsed32(t) timer_elapsed32(t)
#define eeconfig_flush_rgb_matrix(force) ((void)0)
#define rgb_matrix_indicators_advanced(p) ((void)0)
#define rgb_matrix_indicators() (frames++, rgb_matrix_indicators_kb())
#include "rgb_matrix_blink.h"
#define NUM_BLINK_RGBS RGB_MATRIX_BLINK_COUNT
#define bat_indicators_hook NULL
#define ind_indicators_hook NULL
#define nkr_indicators_hook NULL
bool rgb_matrix_blink_user(blink_rgb_t *blink) { (void)blink; return true; }
#define nut_boot_active() false
#define nut_boot_frame() ((void)0)
#define hs_color_test() ((void)0)
#define HS_GET_H(value) ((uint8_t)((value) >> 8))
#define HS_GET_S(value) ((uint8_t)(value))
#define ws2812_init() ((void)0)
static void spiStartSend(void *driver, size_t len, uint8_t *data);
#include "renderer.inc"

static uint8_t in_flight[sizeof(txbuf)];

// Independent bit-by-bit oracle for the original WS2812 wire format.
static void check_grb(const RGB *leds) {
    size_t pos = 0;
    while (pos < PREAMBLE_SIZE) assert(txbuf[pos++] == 0);
    for (unsigned i = 0; i < RGB_MATRIX_LED_COUNT; ++i) {
        const uint8_t grb[] = {leds[i].g, leds[i].r, leds[i].b};
        for (unsigned j = 0; j < 3; ++j) {
            for (int b = 7; b >= 1; b -= 2) {
                unsigned high = (grb[j] & (1u << b)) ? 0xe0 : 0x80;
                unsigned low = (grb[j] & (1u << (b-1))) ? 0x0e : 0x08;
                assert(txbuf[pos++] == (high | low));
            }
        }
    }
    assert(pos + RESET_SIZE == sizeof(txbuf));
    while (pos < sizeof(txbuf)) assert(txbuf[pos++] == 0);
}

static void spiStartSend(void *driver, size_t len, uint8_t *data) {
    assert(driver == &SPIDM2 && SPIDM2.state == SPI_READY && power_on && A8);
    assert(len == sizeof(txbuf) && data == txbuf);
    check_grb(rgb_matrix_ws2812_array);
    memcpy(in_flight, txbuf, len);
    busy_until = now_us + (len * 8 + 2) / 3;
    SPIDM2.state = SPI_ACTIVE;
    ++sends;
}

static void run(unsigned scans) {
    while (scans--) {
        now_us += 250;
        if (SPIDM2.state == SPI_ACTIVE && now_us >= busy_until) SPIDM2.state = SPI_READY;
        rgb_matrix_task();
        if (SPIDM2.state == SPI_ACTIVE) assert(!memcmp(in_flight, txbuf, sizeof(txbuf)));
    }
}

static void next_send(void) {
    unsigned before = sends;
    for (unsigned i = 0; i < 100 && before == sends; ++i) run(1);
    assert(sends == before + 1);
}

static void test_encoding(void) {
    _Static_assert(sizeof(ws2812_symbols) == 32, "Unexpected WS2812 table size");
    _Static_assert(sizeof(txbuf) == (NUT_MODEL == 1 ? 1928 : 1172), "Unexpected frame length");
    for (unsigned v = 0; v < 256; ++v) {
        SPIDM2.state = SPI_READY;
        setled_all(v, (uint8_t)(v + 1), (uint8_t)(v + 2));
        ws2812_setleds(rgb_matrix_ws2812_array, WS2812_LED_COUNT);
        now_us = busy_until;
    }
    SPIDM2.state = SPI_READY;
    rgb_matrix_driver.init();
}

static void test_static(void) {
    for (unsigned v = 96; v <= 160; v += 64) {
        rgb_matrix_config.hsv.v = v;
        sends = frames = 0;
        run(4000);
        assert(frames >= 61 && frames <= 63 && sends == 1);
        printf("V=%u, %u static renders, %u send. ", v, frames, sends);
        power_on = false;
        run(40);
        SPIDM2.state = SPI_STOP;
        run(40);
        power_on = true;
        run(40);
        assert(sends == 1);
        SPIDM2.state = SPI_READY;
        run(200);
        assert(sends == 2);
        A8 = false;
        run(40);
        A8 = true;
        run(200);
        assert(sends == 3);
        B6 = confinfo.hs_music_cut = true;
        run(200);
        unsigned before = sends;
        B6 = confinfo.hs_music_cut = false;
        run(200);
        assert(sends == before + 1);
        // Reapplying the same frame after a rail cycle must bypass dedup,
        // including if RGB never got a task call while the rail was off.
        before = sends;
        nut_led_reset_renderer();
        assert(!frame_valid && rgb_task_state == STARTING);
        run(200);
        assert(sends == before + 1);
    }
}

static void test_animation(void) {
    rgb_matrix_config.mode = RGB_MATRIX_CYCLE_LEFT_RIGHT;
    confinfo.rgb_light_mode = 4; // independent solid red
    for (unsigned m = 0; m < NUT_MODES; ++m) {
        nut_settings.mode = m;
        run(120);
        sends = frames = 0;
        run(4000);
        assert(frames >= 61 && frames <= 63);
        assert(sends == (NUT_MODEL == 2 && m != NUT_SYNC ? 0 : frames));
        printf("Strip %u, %u rainbow renders, %u sends. ", m, frames, sends);
    }
    nut_settings.mode = NUT_SYNC;
    next_send();
    unsigned before = sends;
    panel.showing = true;
    run(3);
    assert(rgb_task_state == FLUSHING && sends == before);
    next_send();
    assert(last_frame[NUT_FIRST].g == rl_rgb_brightness_val);
    assert(last_frame[HS_RGB_BLINK_INDEX_2G4].g == 0);
    // A quick release with VIA all-off must still send the final black frame.
    rgb_matrix_config.enable = 0;
    panel.showing = false;
    run(3);
    assert(rgb_task_state == FLUSHING && sends == before + 1);
    next_send();
    run(400);
    assert(sends == before + 2);
    for (unsigned i = 0; i < RGB_MATRIX_LED_COUNT; ++i) {
        assert(!last_frame[i].r && !last_frame[i].g && !last_frame[i].b);
    }
}

static void test_charge_indicator(void) {
    rgb_matrix_config.enable = 1;
    confinfo.hs_led_tog_flag = true;
    for (unsigned mode = 29; mode <= 32; mode += 3) {
        rgb_matrix_config.mode = mode;
        for (unsigned state = 0; state < 4; ++state) {
            setled_all(RGB_WHITE);
            charging_state = state < 2;
            bat_full_flag = state == 1;
            bat = 10;
            hs_charing_filp = state == 2;
            rgb_matrix_indicators_kb();
            RGB c = rgb_matrix_ws2812_array[HS_MATRIX_BLINK_INDEX_BAT];
            assert(c.r == ((state == 0 || state == 2) ? 255 : 0));
            assert(c.g == (state == 1 ? 255 : 0) && !c.b);
        }
    }
}

static void test_playback(void) {
    RGB expected[RGB_MATRIX_LED_COUNT];
    memset(expected, 7, sizeof expected);
    setled_all(7, 7, 7);
    for (unsigned r = 0; r < MATRIX_ROWS; ++r)
        for (unsigned c = 0; c < MATRIX_COLS; ++c)
            recording[r][c] = (r * MATRIX_COLS + c) * 731u;
    // Compare each batch with the old per-LED first-match reverse lookup.
    for (unsigned iter = 0;; ++iter) {
        struct rgb_matrix_limits_t bounds = rgb_matrix_get_limits(iter);
        rgbrec_play(bounds.led_min_index, bounds.led_max_index);
        for (unsigned i = bounds.led_min_index; i < bounds.led_max_index; ++i) {
            for (unsigned j = 0; j < MATRIX_ROWS * MATRIX_COLS; ++j) {
                unsigned r = j / MATRIX_COLS, c = j % MATRIX_COLS;
                if (g_led_config.matrix_co[r][c] != i) continue;
                uint16_t hs = recording[r][c];
                expected[i] = hs_to_rgb(HS_GET_H(hs), HS_GET_S(hs));
                break;
            }
        }
        assert(!memcmp(expected, rgb_matrix_ws2812_array, sizeof expected));
        if (bounds.led_max_index == RGB_MATRIX_LED_COUNT) break;
    }
}

static void test_overlay(void) {
    // Legacy blink output occurs after the base effect and independent strip.
    const uint8_t indices[] = {HS_RGB_BLINK_INDEX_VAI, HS_RGB_BLINK_INDEX_VAD,
        HS_RGB_BLINK_INDEX_SPI, HS_RGB_BLINK_INDEX_SPD, HS_RGB_BLINK_INDEX_MUSIC,
        HS_RGB_BLINK_INDEX_SYS_TEM, HS_RGB_BLINK_INDEX_DEB, RGB_MATRIX_BLINK_INDEX_ALL};
    rgb_matrix_config.enable = true;
    rgb_matrix_config.mode = RGB_MATRIX_CUSTOM_NUT_DARK;
    nut_settings.mode = NUT_STRIP;
    confinfo.rgb_light_mode = 12;
    // Index-based lookup stops at the first match. CU uses a single shared
    // timer, so overlapping white hints restart it instead of racing.
    for (unsigned i = 0; i < NUM_BLINK_RGBS; ++i)
        for (unsigned j = 0; j < i; ++j) assert(blink_rgbs[i].index != blink_rgbs[j].index);
    for (unsigned n = 0; n < sizeof indices; ++n) {
        uint8_t index = indices[n];
        setled_all(0, 0, 0);
        assert(rgb_matrix_blink_set_color(index, RGB_WHITE));
        assert(rgb_matrix_blink_set_interval_times(index, 250, 3));
        assert(rgb_matrix_blink_set(index));
        rgb_matrix_indicators_kb();
        bool all = index == RGB_MATRIX_BLINK_INDEX_ALL;
        if (!all) {
            assert(index < NUT_FIRST);
            assert(NUT_MODEL == 1 || index == HS_RGB_BLINK_INDEX_USB);
            assert(rgb_matrix_ws2812_array[index].r == 255);
        }
        for (unsigned i = NUT_FIRST; i < RGB_MATRIX_LED_COUNT; ++i) {
            RGB c = rgb_matrix_ws2812_array[i];
            assert(c.r == (all ? RGBLIGHT_LIMIT_VAL : 0) && c.g == c.r && c.b == c.r);
        }
        for (unsigned j = 0; j < 6; ++j) {
            now_us += 250000;
            rgb_matrix_indicators_kb();
        }
        for (unsigned i = 0; i < NUM_BLINK_RGBS; ++i) assert(!blink_rgbs[i].remain_time);
    }
}

int main(void) {
    printf("NUT65 model %d. ", NUT_MODEL);
    rgb_matrix_config.enable = true;
    rgb_matrix_config.mode = RGB_MATRIX_SOLID_COLOR;
    rgb_matrix_config.flags = LED_FLAG_ALL;
    rgb_matrix_config.hsv.s = 255;
    rgb_matrix_config.speed = 135;
    test_encoding();
    test_static();
    test_animation();
    test_charge_indicator();
    test_playback();
    test_overlay();
    puts("GRB, wake, music, SPI busy, explicit battery view, charge and playback OK");
}
