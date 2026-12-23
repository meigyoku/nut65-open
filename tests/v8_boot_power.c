// SPDX-License-Identifier: GPL-2.0-or-later
// Run through v8_boot_power.py. Only the hardware and unrelated services are mocked.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "config.h"
#include "lowpower.h"
#include "nut.h"

enum { A8, A9, B6, B7, A7, A15, B1, PIN_COUNT };
static bool output[PIN_COUNT], level[PIN_COUNT], raised[PIN_COUNT];
static bool enabled, lower_sleep;
static unsigned failures, stops, resumes;
static const char *phase;
#define CHECK(test) do { if (!(test)) { ++failures; \
    fprintf(stderr, "Model %d, %s (RGB %d, music %d): %s failed\n", \
            NUT_MODEL, phase, enabled, confinfo.hs_music_cut, #test); } } while (0)

// Remember even a transient high drive, independently of the final level.
static void gpio_write_pin(unsigned pin, bool high) {
    if (high && (pin==B6 || pin==B7) && !(level[A8] && level[A9])) ++failures;
    level[pin] = high;
    raised[pin] |= output[pin] && high;
}
static void gpio_set_pin_output(unsigned pin) {
    output[pin] = true;
    raised[pin] |= level[pin];
}
#define gpio_write_pin_low(pin) gpio_write_pin(pin, false)
#define gpio_write_pin_high(pin) gpio_write_pin(pin, true)
#define gpio_read_pin(pin) level[pin]
#define readPin(pin) gpio_read_pin(pin)
#define setPinInput(pin) (output[pin] = false)
#define setPinInputHigh(pin) setPinInput(pin)

enum { SPI_ACTIVE, SPI_READY, SPI_STOP, HAL_RET_SUCCESS = 0 };
typedef unsigned SPIConfig;
static const SPIConfig config = WS2812_SPI_DIVISOR;
static struct { unsigned state; const SPIConfig *config; } SPIDM2 = {SPI_READY, &config};
#define spiStop(spi) ((spi)->state = SPI_STOP, (spi)->config = NULL)
#define spiStart(spi, cfg) ((spi)->state = SPI_READY, (spi)->config = (cfg), HAL_RET_SUCCESS)
#define spiSelect(spi) CHECK((spi)->state == SPI_READY)

static uint32_t ms = 1, post_init_timer, music_start;
static uint8_t music_ms;
static struct { bool hs_music_cut, hs_led_tog_flag; uint8_t rgb_light_mode; } confinfo;
static struct { bool no_gui; } keymap_config;
static bool charging_state;
static uint8_t voltage=75;
nut_settings_t nut_settings = NUT_DEFAULTS;
enum { ind_status=0, ind_state_none=0 };
#define md_getp_bat() (&voltage)
#define keymap_is_mac_system() false
#define host_keyboard_led_state() ((struct {bool caps_lock;}){false})
enum { RGB_MATRIX_CUSTOM_NUT_DARK = 46 };
static uint8_t brightness = 96, effect = 13;
static uint8_t rgb_matrix_get_val(void) { return brightness; }
#define rgb_matrix_get_mode() effect
#define rgbrec_is_started() false
static lpwr_state_t state;
static lpwr_wakeupcd_t event;
#define timer_read32() ms
#define timer_elapsed32(at) (ms - (at))
#define wait_us(us) ((void)0)
#define lpwr_set_state(next) (state = (next))
#define lpwr_get_state() state
#define lpwr_set_sleep_wakeupcd(next) (event = (next))
#define lpwr_get_sleep_wakeupcd() event
static void lpwr_enter_stop(void) {
    ++stops;
    CHECK(!level[A8] && !level[A9]);
    level[A7] = true;
    event = LPWR_WAKEUP_CABLE;
}
#define WIRELESS_ENABLE
#define DEVS_USB 0
#define wireless_get_current_devs() DEVS_USB
#define wireless_init() ((void)0)
#define wireless_devs_change(...) ((void)0)
#define usb_auto_init() ((void)0)
#define smsg_is_busy() false
#define md_send_devctrl(cmd) ((void)0)
#define md_devs_change(...) ((void)0)
#define last_matrix_activity_trigger() ((void)0)
#define nut_radio_prepare_cutoff() ((void)0)
#define nut_clear_stop_events() ((void)0)
#define nut_reset_keys() ((void)0)
#define nut_load() ((void)0)
#define nut_row_init() ((void)0)
#define eeconfig_confinfo_init() ((void)0)
static struct { unsigned index, remain_time, time, flip; } blink_rgbs[RGB_MATRIX_BLINK_COUNT];
static bool rgb_matrix_is_enabled(void) { return enabled; }
static bool nut_led_status_requested(void) { return false; }
static bool nut_music_muted(void) { return false; }
void nut_led_reset_renderer(void) {}
#define rgb_matrix_blink_set_interval_times(...) ((void)0)
#define rgb_matrix_blink_set_color(...) ((void)0)
#define eeconfig_confinfo_update() ((void)0)
#define rgb_matrix_blink_set(...) ((void)0)
#define rgbrec_init(channel) ((void)0)
#define hs_rl_brightness_switch() ((void)0)
#define hs_rgb_blink_set_timer(t) ((void)0)
#define keyboard_post_init_user() ((void)0)
#define suspend_wakeup_init_user() (++resumes)
#define nut_boot_start() CHECK(!enabled || (level[A8] && level[A9] && rgb_matrix_power_enabled()))
static struct { unsigned DEMCR; } core_debug;
static struct { unsigned CTRL; } dwt;
#define CoreDebug (&core_debug)
void nut_storage_idle(void) {}
#define DWT (&dwt)
#define CoreDebug_DEMCR_TRCENA_Msk (1u<<24)
#define DWT_CTRL_CYCCNTENA_Msk 1u
#include "board.inc"

static void check_pins(void) {
    bool powered = enabled || confinfo.hs_music_cut;
    CHECK(output[A8] && output[A9] && output[B6] && output[B7]);
    CHECK(level[A8] == powered && level[A9] == powered);
    CHECK(level[B6] == confinfo.hs_music_cut && !level[B7]);
    CHECK(rgb_matrix_power_enabled() == powered);
    if (!powered) CHECK(!raised[A8] && !raised[A9]);
    CHECK(!raised[B7] && (!raised[B6] || confinfo.hs_music_cut));
    for (unsigned i = A8; i <= B7; ++i) raised[i] = false;
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    enabled = !strcmp(argv[1], "rgb");
    confinfo.hs_music_cut = !strcmp(argv[1], "music");
    phase = "cold boot";
    // Stress direction changes with stale high latches on undriven pins.
    for (unsigned i = A8; i <= B7; ++i) level[i] = true;
    keyboard_post_init_kb();
    check_pins();

    if (enabled) {
        phase = "dark main with synchronized or off strip";
        effect = RGB_MATRIX_CUSTOM_NUT_DARK;
        nut_settings.mode = NUT_SYNC;
        nut_lights_sleep(false);
        CHECK(!level[A8] && !level[A9]);
        nut_settings.mode = NUT_STRIP;
        for (unsigned n = 0; n <= 12; ++n) {
            confinfo.rgb_light_mode = n;
            nut_lights_sleep(false);
            CHECK(level[A8] == (n != 12) && level[A9] == (n != 12));
        }
        effect = 13;
        nut_lights_sleep(false);
        CHECK(level[A8] == (NUT_MODEL == 1) && level[A9] == (NUT_MODEL == 1));
        brightness = 0;
        nut_lights_sleep(false);
        CHECK(!level[A8] && !level[A9]);
        nut_settings.mode = NUT_BATTERY;
        nut_lights_sleep(false);
        CHECK(level[A8] && level[A9]);
        brightness = 96;
        confinfo.rgb_light_mode = 0;
        nut_settings.mode = NUT_SYNC;
        nut_lights_sleep(false);
        check_pins();
    }
    phase = "USB resume";
    suspend_wakeup_init_kb();
    CHECK(resumes == 1);
    check_pins();

    if (!enabled && !confinfo.hs_music_cut) {
        phase = "music started with RGB off";
        ms = UINT32_MAX - 40;
        CHECK(nut_music(NUT_NEXT) && level[B6] && !level[B7]);
        CHECK(nut_music(NUT_NEXT) && level[B7]);
        suspend_wakeup_init_kb();
        ms+=79; nut_music_task(); CHECK(level[B7]);
        ++ms; nut_music_task(); CHECK(!level[B7]);
        CHECK(nut_music(NUT_OFF)); nut_lights_sleep(false);
        CHECK(!level[A8] && !level[A9] && !level[B6]);
        CHECK(nut_music(NUT_CALIBRATE) && level[B6] && level[B7]);
        ms+=199; nut_music_task(); CHECK(level[B7]);
        ++ms; nut_music_task(); CHECK(!level[B7]);
        CHECK(nut_music(NUT_OFF)); nut_lights_sleep(false);
        CHECK(!level[A8] && !level[A9] && !level[B6] && !level[B7]);
        memset(raised,0,sizeof raised);
    }

    phase = "battery STOP cable wake";
    SPIDM2.state = SPI_ACTIVE; // emergency cutoff may not depend on SPI completion
    lower_sleep = true;
    nut_cutoff(DEVS_USB);
    CHECK(state == LPWR_PRESLEEP);
    // Neither a late physical key nor a pending host command may repower
    // the strip during the wait for the radio to finish parking.
    CHECK(!nut_music(NUT_NEXT));
    CHECK(!nut_music(NUT_CALIBRATE));
    CHECK(!level[A8] && !level[A9] && !level[B6] && !level[B7]);
    SPIDM2.state = SPI_READY;
    ms += 15;
    nut_cutoff(DEVS_USB);
    CHECK(stops == 1 && !lower_sleep && state == LPWR_NORMAL);
    check_pins();

    if (confinfo.hs_music_cut) {
        // Reset can re-enter post_init while the microphone still owns the
        // strip. Mimic the newly loaded defaults during a calibration pulse.
        phase = "EEPROM reset during music";
        music_ms = HS_MUSIC_CALIBRATION_TIMER;
        level[B7] = true;
        SPIDM2.state = SPI_ACTIVE;
        enabled = true;
        confinfo.hs_music_cut = false;
        keyboard_post_init_kb();
        CHECK(!music_ms);
        check_pins();
    }
    if (failures) return 1;
    printf("Model %d (%s): startup, USB resume and battery STOP GPIO checks passed\n", NUT_MODEL, argv[1]);
}
