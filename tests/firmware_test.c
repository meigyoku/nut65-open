// SPDX-License-Identifier: GPL-2.0-or-later
// The hardware boundary is stubbed. Include the exact debounce and control modules.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define MATRIX_ROWS 6
#define MATRIX_COLS 15
#define REALTIME_COUNTER_CLOCK 96000000u
#define US2RTC(f, us) ((f)/1000000u * (us))
typedef uint16_t matrix_row_t;
static uint32_t cycles, ms;
static uint32_t chSysGetRealtimeCounterX(void) { return cycles; }
#include "../firmware/nut_debounce.c"

enum {KC_W = 26, KC_S = 22, KC_A = 4, KC_D = 7};
static bool keys[32];
static unsigned reports;
static void add_key(uint8_t k) { assert(!keys[k]); keys[k] = true; }
static void send_keyboard_report(void) { ++reports; }
static void del_key(uint8_t k) { keys[k] = false; }

#define HS_MUSIC_CUT_PIN 0
#define HS_MUSIC_MODE_PIN 1
#define HS_MUSIC_DEFAULT_TIMER 80
#define HS_MUSIC_CALIBRATION_TIMER 200
#define RGB_MATRIX_LED_COUNT (NUT_MODEL == 1 ? 151 : 88)
#define RGB_MATRIX_CUSTOM_NUT_DARK 46
#define RGB_MATRIX_MAXIMUM_BRIGHTNESS 160
#define RGBLED_NUM 80
#define RGBLIGHT_LIMIT_VAL 55
#define NUT_SETTINGS_ADDR nv
static unsigned char nv[4];
static unsigned char lock_nv;
#define NUT_FN_ADDR (&lock_nv)
#define eeprom_update_byte(addr,v) (*(addr)=(v))
#define CONFINFO_EECONFIG_ADDR sleep_nv
static unsigned char sleep_nv[4];
static bool valid, pin[2], enabled;
static uint8_t mode, battery, speed, rl_rgb_brightness_val = 55;
static struct { uint8_t hs_music_cut, rgb_light_mode, rl_val, hs_cut_f_layer; } confinfo;
typedef struct {uint8_t r,g,b;} RGB;
typedef struct {uint8_t h,s,v;} HSV;
static HSV hsv, start_hsv;
RGB rgb_matrix_ws2812_array[RGB_MATRIX_LED_COUNT];

#define eeprom_update_block(s,d,n) memcpy((d),(s),(n))
#define eeprom_read_block(d,s,n) memcpy((d),(s),(n))
#define via_eeprom_is_valid() valid
#define gpio_write_pin_high(p) (pin[p] = true)
#define gpio_write_pin_low(p) (pin[p] = false)
#define rgb_matrix_blink_set_color(...) ((void)0)
#define rgb_matrix_blink_set_interval_times(...) ((void)0)
#define rgb_matrix_blink_set(...) ((void)0)
#define timer_read32() ms
#define timer_elapsed32(t) (ms - (t))
#define eeconfig_confinfo_update() ((void)0)
#define eeconfig_update_rgb_matrix() ((void)0)
#define rgb_matrix_is_enabled() enabled
#define rgb_matrix_enable() (enabled = true)
#define rgb_matrix_enable_noeeprom() (enabled = true)
#define rgb_matrix_disable_noeeprom() (enabled = false)
#define rgb_matrix_mode(x) (mode = (x))
#define rgb_matrix_get_mode() mode
#define rgb_matrix_sethsv(h,s,v) (hsv = (HSV){h,s,v})
#define rgb_matrix_get_hsv() hsv
#define rgb_matrix_get_hue() hsv.h
#define rgb_matrix_get_sat() hsv.s
#define rgb_matrix_get_val() hsv.v
#define rgb_matrix_get_speed() speed
#define rgb_matrix_set_speed(v) (speed = (v))
#define hs_rgblight_increase(...) ((void)0)
#define hs_rl_brightness_switch() ((void)0)
#define md_getp_bat() (&battery)
#define rgbrec_is_started() false
static void rgb_matrix_set_color(int i, uint8_t r, uint8_t g, uint8_t b) {
    assert(i >= 0 && i < RGB_MATRIX_LED_COUNT);
    rgb_matrix_ws2812_array[i] = (RGB){r,g,b};
}
static void nut_boot_cancel(void) {}
static bool nut_led_power_on(void) { return true; }
static bool nut_boot_active(void) { return false; }
static void nut_report_power(uint8_t *p);
void nut_radio_diagnostics(uint8_t *p) { memset(p+10,0x5a,22); }
#include "../firmware/nut_controls.inc"

enum { KEYBOARD_REPORT_KEYS = 6, NKRO_REPORT_BITS = 30, MD_SND_CMD_NKRO_LEN = 14 };
typedef struct { uint8_t mods, bits[NKRO_REPORT_BITS]; } report_nkro_t;
typedef struct { uint8_t mods, reserved, keys[KEYBOARD_REPORT_KEYS]; } report_keyboard_t;
#include "../firmware/nut_nkro.h"

static void wireless_test(void) {
    report_keyboard_t base = {.keys = {KC_W, KC_A}};
    report_nkro_t in = {.mods = 2, .bits = {1u << KC_A}};
    uint8_t extra[MD_SND_CMD_NKRO_LEN] = {0};
    nut_split_report(&in, &base, extra);
    assert(base.mods == 2 && !base.keys[0] && base.keys[1] == KC_A);
    in.bits[1] = 255;
    nut_split_report(&in, &base, extra);
    assert(base.keys[1] == KC_A && extra[1] == 0xe0);
    memset(in.bits, 0, sizeof(in.bits));
    nut_split_report(&in, &base, extra);
    for (int i = 0; i < 6; ++i) assert(!base.keys[i]);
    // A high usage cannot live in the 14-byte radio bitmap.
    in.bits[1] = 0x3f;
    memset(extra, 0, sizeof extra);
    nut_split_report(&in, &base, extra);
    in.bits[14] = 1;
    nut_split_report(&in, &base, extra);
    assert(base.keys[5] == 112 && extra[1] == 0x20);
    in.bits[14] = 0x7f;
    memset(extra, 0, sizeof extra);
    nut_split_report(&in, &base, extra);
    assert(extra[1] == 0x3f);
}

static void debounce_test(void) {
    matrix_row_t raw[6] = {0}, cooked[6] = {0};
    for (unsigned n=0; n<=80; ++n) {
        nut_settings.down = n;
        nut_settings.up = 80 - n;
        debounce_init(6);
        cycles = UINT32_MAX - 3000;
        for (int press=1; press>=0; --press) {
            uint32_t duration = (press ? n : 80-n)*9600u;
            raw[1] = press << 14;
            assert(debounce(raw,cooked,6,true) == (duration == 0));
            if (duration) {
                cycles += duration - 1;
                assert(!debounce(raw,cooked,6,false));
                ++cycles;
                assert(debounce(raw,cooked,6,false));
            }
            assert(cooked[1] == raw[1]);
        }
    }
    nut_settings = NUT_DEFAULTS;
    cycles = 0;
    raw[0] = 1;
    assert(!debounce(raw,cooked,6,true));
    cycles += 192000;
    raw[0] = 2;
    assert(!debounce(raw,cooked,6,true));
    cycles += 96000;
    raw[0] = 3;
    assert(!debounce(raw,cooked,6,true));
    cycles += 288000;
    assert(debounce(raw,cooked,6,false) && cooked[0] == 2);
    cycles += 96000;
    assert(debounce(raw,cooked,6,false) && cooked[0] == 3);
    debounce_free();
}

static void controls_test(void) {
    debounce_init(MATRIX_ROWS);
    via_init_kb();
    nut_load();
    assert(nut_settings.down == 40 && nut_settings.up == 40 && !nut_settings.socd);
    assert(!nut_direction(KC_W,true));
    assert(!nut_direction(KC_W,false));
    assert(nut_sleep.dongle.light_s == 30 && nut_sleep.dongle.deep_min == 10);
    assert(nut_sleep.bt.light_s == 15 && nut_sleep.bt.deep_min == 15);
    assert(lock_nv==NUT_FN_V5);
    uint8_t diag[32]={0xda,'N','6','5',NUT_VERSION,NUT_MODEL,NUT_DIAG,99};
    assert(nut_command(diag,32) && diag[7]==99 && diag[8]==0xac && diag[9]==0);
    for (unsigned i=10;i<32;++i) assert(diag[i]==0x5a);
    uint8_t req[32] = {0xda,'N','6','5',NUT_VERSION,NUT_MODEL,NUT_WRITE,77,0,0,0,80,1,2,1,4,13,3,255,96,135,
                       0,0,90,2,0,30};
    uint8_t p[32];
    memcpy(p,req,32);
    p[5] = 3 - NUT_MODEL;
    assert(!nut_command(p,32));
    assert(!nut_command(req,31));
    memcpy(p,req,32);
    for (p[4] = 1; p[4] < NUT_VERSION; p[4]++) assert(!nut_command(p,32));
    for (unsigned i=23; i<=26; ++i) {
        memcpy(p,req,32);
        p[i] = i==23 ? 120 : i==24 ? 1 : i==25 ? 255 : 0;
        assert(nut_command(p,32) && p[9] == NUT_INVALID && nv[0] == 40 && sleep_nv[0] == 30);
    }
    const uint8_t invalid[] = {81,81,2,3,13,5,46};
    for (unsigned i=0; i<sizeof(invalid); ++i) {
        memcpy(p,req,32);
        p[10+i] = invalid[i];
        assert(nut_command(p,32) && p[9] == NUT_INVALID && nv[0] == 40);
    }
    assert(nut_command(req,32) && req[8] == 0xac && !req[9]);
    assert(req[23] == 90 && req[24] == 2 && req[25] == 0 && req[26] == 30);
    assert(nut_settings.down == 0 && nut_settings.up == 80 && speed == 135);
    valid = true;
    nut_settings = NUT_DEFAULTS;
    nut_sleep = NUT_SLEEP_DEFAULTS;
    via_init_kb();
    nut_load();
    assert(nut_sleep.dongle.light_s == 90 && nut_sleep.bt.deep_min == 30);
    memcpy(sleep_nv, (uint8_t[]){30,5,15,3}, 4);
    nut_load();
    assert(nut_sleep.dongle.deep_min == 5 && nut_sleep.bt.deep_min == 3); // V2 preserved
    memcpy(p,req,32); p[8] = 0;
    p[24] = p[26] = 254;
    assert(nut_command(p,32) && !p[9]);
    nut_load();
    assert(nut_sleep.dongle.deep_min == 254 && nut_sleep.bt.deep_min == 254);
    memset(sleep_nv,0,4);
    nut_load();
    assert(nut_sleep.bt.deep_min == 15);
    memset(sleep_nv,0xff,4); // Migration from v1 leaves only timers invalid.
    nut_load();
    assert(nut_sleep.dongle.light_s == 30 && nut_sleep.bt.deep_min == 15);
    assert(nut_settings.socd && nut_settings.mode == NUT_BATTERY && nut_settings.up == 80);
    assert(nut_direction(KC_W,true) && keys[KC_W]);
    assert(nut_direction(KC_S,true) && !keys[KC_W] && keys[KC_S]);
    assert(reports == 2);
    assert(nut_direction(KC_A,true) && nut_direction(KC_D,true) && !keys[KC_A] && keys[KC_D]);
    assert(nut_direction(KC_A,false) && keys[KC_D]);
    assert(nut_direction(KC_S,false) && keys[KC_W] && !keys[KC_S]);
    assert(reports == 5);
    assert(!nut_direction(12,true));
    req[8] = 0; req[12] = 0;
    assert(nut_command(req,32) && req[9] == NUT_BUSY && nut_settings.socd);
    nut_reset_keys();
    assert(!keys[KC_W] && !keys[KC_D] && !axes[0].active);
    assert(nut_direction(KC_A,true) && nut_direction(KC_A,true));
    assert(nut_direction(KC_A,false) && keys[KC_A]);
    assert(nut_direction(KC_A,false) && !keys[KC_A]);
    req[8] = 0; req[12] = 0; req[16] = 0;
    assert(nut_command(req,32) && !req[9] && req[16] == 0 && mode == 46 && enabled);
    enabled = false;
    req[8] = 0;
    req[25] = 120;
    assert(nut_command(req,32) && !req[9] && !enabled && nut_sleep.bt.light_s == 120);
    // A strip preference edit while the global switch is off must not
    // energise the lights between the NUT_SETTINGS and VIA packets.
    mode=21;
    req[8]=0;
    req[15]=2;
    assert(nut_command(req,32) && !req[9] && !enabled && mode==21 && confinfo.rl_val==2);
    assert(!nut_direction(KC_D,true) && !nut_direction(KC_D,false));
    for (int i=0; i<=100; ++i) {
        battery = i;
        nut_draw_bar(false);
        for (int j=0; j<80; ++j) {
            RGB c = rgb_matrix_ws2812_array[NUT_FIRST+j];
            bool lit = j < (i*4+2)/5;
            assert(c.r == (lit && i < 25 ? 55 : 0) && c.g == (lit && i >= 25 ? 55 : 0) && !c.b);
        }
    }
    assert(nut_pixels(255) == 0);
    nut_next_mode();
    assert(nut_settings.mode == NUT_SYNC && nut_settings.up == 80 && !nut_settings.down);
    nut_next_mode();
    assert(nut_settings.mode == NUT_STRIP);
    nut_next_mode();
    assert(nut_settings.mode == NUT_BATTERY);
    assert(nut_music(NUT_NEXT) && pin[0] && !pin[1]);
    assert(nut_music(NUT_NEXT) && pin[1]);
    assert(!nut_music(NUT_CALIBRATE));
    ms += 79; nut_music_task(); assert(pin[1]);
    ms++; nut_music_task(); assert(!pin[1]);
    assert(nut_music(NUT_CALIBRATE));
    ms += 199; nut_music_task(); assert(pin[1]);
    ms++; nut_music_task(); assert(!pin[1]);
    nut_next_mode();
    assert(!pin[0] && nut_settings.mode == NUT_BATTERY);
    assert(nut_settings.down == 0 && nut_settings.up == 80);
    // Simulate a valid, customized V4 EEPROM. No reset or field drift.
    const uint8_t v4_values[] = {6,5,0,0}, v4_timers[] = {30,10,15,15};
    memcpy(nv,v4_values,4);
    memcpy(sleep_nv,v4_timers,4);
    lock_nv=0xff;
    via_init_kb();
    nut_load();
    assert(lock_nv==0xff && !memcmp(nv,v4_values,4) && !memcmp(sleep_nv,v4_timers,4));
    assert(nut_settings.down==6 && nut_settings.up==5);
    // A valid V6 record uses the same slots and migration marker in V7.
    const uint8_t v6_values[]={5,5,0,NUT_STRIP}, v6_timers[]={60,20,60,20};
    memcpy(nv,v6_values,4);
    memcpy(sleep_nv,v6_timers,4);
    lock_nv=NUT_FN_V5;
    via_init_kb();
    nut_load();
    assert(lock_nv==NUT_FN_V5 && !memcmp(&nut_settings,v6_values,4) && !memcmp(&nut_sleep,v6_timers,4));
    assert(!memcmp(nv,v6_values,4) && !memcmp(sleep_nv,v6_timers,4));
}

// A newly sampled edge may be invisible to Studio's cooked-matrix preflight.
static void save_guard_test(void) {
    matrix_row_t raw[MATRIX_ROWS]={0}, cooked[MATRIX_ROWS]={0};
    for (uint8_t socd=0;socd<2;++socd) {
        debounce_init(MATRIX_ROWS);
        nut_reset_keys();
        nut_settings=(nut_settings_t){6,5,socd,NUT_SYNC};
        nut_sleep=NUT_SLEEP_DEFAULTS;
        nut_save();
        uint8_t request[32]={0xda,'N','6','5',NUT_VERSION,NUT_MODEL,NUT_READ};
        assert(nut_command(request,32) && request[9]==NUT_OK);
        request[6]=NUT_WRITE;
        for (unsigned phase=0;phase<3;++phase) {
            if (phase==0 || phase==2) {
                raw[2]=phase==0 ? 2 : 0;
                assert(!debounce(raw,cooked,MATRIX_ROWS,true) && nut_debouncing);
                cycles+=19200; // change settings 0.2 ms into the candidate
            }
            assert(nut_keys_busy);
            for (unsigned field=10;field<=12;++field) {
                uint8_t p[32]; memcpy(p,request,sizeof p);
                p[8]=0; p[field]=field==12 ? !socd : phase==0 ? 0 : 80;
                p[17]=44; p[23]=45; // must not commit any other field on busy
                uint8_t before=hsv.h;
                assert(nut_command(p,32) && p[9]==NUT_BUSY);
                assert(nut_settings.down==6 && nut_settings.up==5 && nut_settings.socd==socd);
                assert(nv[0]==6 && nv[1]==5 && nv[2]==socd && sleep_nv[0]==30 && hsv.h==before);
            }
            request[8]=0; request[17]=60+phase;
            assert(nut_command(request,32) && request[9]==NUT_OK && hsv.h==60+phase);
            if (phase!=1) {
                cycles+=(phase==0 ? 4u : 3u)*9600u-1;
                assert(!debounce(raw,cooked,MATRIX_ROWS,false));
                ++cycles;
                assert(debounce(raw,cooked,MATRIX_ROWS,false) && cooked[2]==raw[2]);
            }
        }
        assert(!nut_debouncing && !nut_keys_busy);
        request[8]=0; request[10]=4; request[11]=3; request[12]=!socd;
        assert(nut_command(request,32) && request[9]==NUT_OK && nv[0]==4 && nv[1]==3 && nv[2]==!socd);
    }
    puts("Input save: pending down/up and held keys rejected, no partial fields, independent RGB and released retry OK");
}

#include "status_test.inc"

static bool charging_state, bat_full_flag, nut_mac_lock;
static uint32_t sample_time;
#define md_battery_time() sample_time
#define BATTERY_CAPACITY_LOW 15
#include "../firmware/nut_battery.inc"
static void power_status_test(void) {
    uint8_t p[32]={0xda,'N','6','5',NUT_VERSION,NUT_MODEL,NUT_READ};
    battery=0; charging_state=true; bat_full_flag=false;
    default_layer=_MBL; nut_mac_lock=true; confinfo.hs_cut_f_layer=false;
    sample_time=UINT32_MAX-2000; ms=sample_time+3000;
    assert(nut_command(p,32) && p[21]==0 && p[27]==(1|4|8|32) && p[28]==3);
    p[8]=0; ms+=4000; bat_full_flag=true;
    assert(nut_command(p,32) && p[27]==(1|2|8|32) && p[28]==7);
    p[8]=0; battery=255; charging_state=false; confinfo.hs_cut_f_layer=true;
    assert(nut_command(p,32) && p[27]==(8|16|32) && p[28]==255);
    p[8]=0; ms+=260000; battery=80;
    assert(nut_command(p,32) && p[28]==254 && !(p[27]&4));
}

int main(void) {
    wireless_test();
    debounce_test();
    controls_test();
    panel_test();
    apple_test();
    power_status_test();
    save_guard_test();
    printf("Board %d: timing, SOCD, settings, HID, battery and music tests passed\n", NUT_MODEL);
}
