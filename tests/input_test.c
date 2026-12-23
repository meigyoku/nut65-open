// SPDX-License-Identifier: GPL-2.0-or-later
// Deterministic board tests. The real UART, GPIO, clock and STOP are stubbed.
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "../firmware/nut.h"
#include "smsg.h"

enum { DEVS_USB, DEVS_BT1, DEVS_BT2, DEVS_BT3, DEVS_2G4=6 };
enum { MD_STATE_NONE, MD_STATE_PAIRING, MD_STATE_CONNECTED, MD_STATE_DISCONNECTED, MD_STATE_REJECT };
enum { LPWR_NORMAL, LPWR_PRESLEEP, LPWR_STOP, LPWR_WAKEUP };
enum { MD_SND_CMD_NKRO_LEN=14, MD_SND_CMD_KB_LEN=8, NKRO_REPORT_BITS=30, KEYBOARD_REPORT_KEYS=6 };
enum { MD_SND_CMD_DEVCTRL_USB=17, MD_SND_CMD_DEVCTRL_INQVOL=83,
       MD_SND_CMD_DEVCTRL_SLEEP_BT_DIS=0x56, MD_SND_CMD_DEVCTRL_SLEEP_2G4_DIS=0x58 };
enum { HS_MUSIC_CUT_PIN, HS_MUSIC_MODE_PIN, LED_POWER_EN_PIN, HS_LED_BOOSTING_PIN, HS_BAT_CABLE_PIN };
enum { BATTERY_CAPACITY_STOP=0, BATTERY_CAPACITY_LOW=15 };
typedef struct { uint8_t mods, reserved, keys[6]; } report_keyboard_t;
typedef struct { uint8_t mods, bits[NKRO_REPORT_BITS]; } report_nkro_t;
static uint8_t wls_devs, link_state, power_state, bat, music_ms;
static bool busy, probing, recording, lower_sleep, charging_state, pins[27], uart_wake;
static uint32_t ms, activity, blink, post_init_timer, yield_us, delay_us;
static unsigned setup, stops, reconnects, polls, parks, releases;
static bool feedback;
static bool macro_active, nut_mac_lock, bat_full_flag;
bool nut_macro_active(void) { return macro_active; }
void nut_macro_cancel(void) { macro_active = false; }
#define keymap_is_mac_system() false
static bool partial_rx;
static bool md_rx_pending(void);
static bool nut_pair_feedback(void) { return feedback; }
static struct { uint16_t key_dropped, aux_dropped, disconnects, queue_full; } md_diag;
#define md_select_pending() false
#define md_select_unanswered() false
// Battery cutoff re-arms the cycle counter used by the per-key debounce.
static struct { unsigned DEMCR; } core_debug;
static struct { unsigned CTRL; } dwt;
#define CoreDebug (&core_debug)
void nut_storage_idle(void) {}
#define DWT (&dwt)
#define CoreDebug_DEMCR_TRCENA_Msk (1u<<24)
#define DWT_CTRL_CYCCNTENA_Msk 1u
#define md_tx_guarded() false
#define smsg_hid_ready() (!busy)
#define smsg_hid_commit() ((void)0)
static struct { bool hs_music_cut, hs_cut_f_layer, hs_led_tog_flag; uint8_t rgb_light_mode; } confinfo;
static nut_sleep_t nut_sleep = NUT_SLEEP_DEFAULTS;
static report_keyboard_t log_base[256];
static uint8_t log_extra[256][14];
static unsigned bases, extras;
#ifndef NUT_TEST_REAL_CLOCK
uint32_t nut_timer_ticks(void) { return ms * 20u; }
#endif
#define timer_read32() ms
#define timer_elapsed32(t) (ms - (t))
#define md_getp_state() (&link_state)
#define md_getp_bat() (&bat)
#define smsg_is_busy() busy
#define lpwr_get_state() power_state
static void md_devs_change(uint8_t dev, bool reset);
static void md_send_kb(uint8_t *p) {
    assert(bases < 256);
    memcpy(log_base + bases++,p,8);
    busy = true;
}
static void md_send_nkro(uint8_t *p) {
    assert(extras < 256);
    memcpy(log_extra[extras++],p,14);
    busy = true;
}
#include "../firmware/nut_radio.inc"
void nut_radio_prepare_cutoff(void) { nut_radio_leave(); }
static uint32_t last_bat_at;
#define md_battery_time() last_bat_at
#define wireless_get_current_devs() wls_devs
#define last_input_activity_elapsed() (ms-activity)
#define usb_auto_pending() probing
#define rgbrec_is_started() recording
#define lpwr_set_state(x) (power_state = (x))
#define lpwr_set_timeout_manual(x) assert(!(x))
#define readPin(p) pins[p]
static unsigned gpio_writes;
static bool rgb_on=true,battery_view,link_view,spi_fault;
enum { RGB_MATRIX_BLINK_COUNT=10, RGB_MATRIX_BLINK_INDEX_BAT=250, RGB_MATRIX_BLINK_INDEX_IND=251 };
static struct { unsigned index, remain_time, time, flip; } blink_rgbs[RGB_MATRIX_BLINK_COUNT];
#define rgb_matrix_is_enabled() rgb_on
static uint8_t brightness=96, effect=13, ind_status;
enum { ind_state_none=0, RGB_MATRIX_CUSTOM_NUT_DARK=46 };
static struct { bool no_gui; } keymap_config;
static struct { bool caps_lock; } host_led;
#define host_keyboard_led_state() host_led
#define rgb_matrix_get_val() brightness
#define rgb_matrix_get_mode() effect
static bool nut_led_status_requested(void) { return battery_view || link_view; }
static unsigned resets_rgb;
void nut_led_reset_renderer(void) { ++resets_rgb; }
static bool nut_music_muted(void) { return battery_view && !music_ms; }
static void write_led_pin(unsigned pin,bool value) {
    if (pin==LED_POWER_EN_PIN && value) assert(pins[HS_LED_BOOSTING_PIN]);
    if (pin==HS_LED_BOOSTING_PIN && !value) assert(!pins[LED_POWER_EN_PIN]);
    if (pin==HS_MUSIC_CUT_PIN && value) assert(pins[LED_POWER_EN_PIN]);
    ++gpio_writes;
    pins[pin]=value;
}
#define gpio_write_pin_low(p) write_led_pin(p,false)
#define gpio_write_pin_high(p) write_led_pin(p,true)
#define gpio_set_pin_output(p) ((void)0)
#define clear_keyboard() (assert(!macro_active), ++releases)
#define wait_us(t) (delay_us += (t))
#define TIME_US2I(x) (x)
#define chThdSleep(t) (yield_us += (t))
uint32_t hs_rgb_blink_get_timer(void) { return blink; }
void lpwr_stop_cb(void) { ++stops; if (!uart_wake) power_state = LPWR_WAKEUP; }
void last_matrix_activity_trigger(void) { activity = ms; }
static void md_devs_change(uint8_t dev, bool reset) {
    assert(!reset && dev == wls_devs && dev != DEVS_USB);
    ++reconnects;
    busy = true;
}
static void md_send_devctrl(uint8_t cmd) {
    if (cmd == MD_SND_CMD_DEVCTRL_USB) ++parks;
    else if (cmd == MD_SND_CMD_DEVCTRL_INQVOL) ++polls;
    else if (cmd == 0xFF || cmd == 0x56 || cmd == 0x58) setup = (setup << 8) | cmd;
    else assert(cmd == 0x65);
    busy = true;
}
#include "wait_test.inc"
typedef uint16_t matrix_row_t;
static uint32_t cycles;
#define REALTIME_COUNTER_CLOCK 96000000u
#define US2RTC(f,us) ((f)/1000000u*(us))
#define chSysGetRealtimeCounterX() cycles
nut_settings_t nut_settings = NUT_DEFAULTS;
#include "../firmware/nut_debounce.c"
typedef unsigned SPIConfig;
typedef struct { unsigned state; const SPIConfig *config; } SPIDriver;
enum { SPI_ACTIVE, SPI_READY, SPI_STOP, HAL_RET_SUCCESS=0 };
static const SPIConfig rgb_config=32;
static SPIDriver WS2812_SPI_DRIVER={SPI_READY,&rgb_config};
static unsigned led_stops, led_starts;
static void spiStop(SPIDriver *spi) {
    assert(spi==&WS2812_SPI_DRIVER && spi->state==SPI_READY && spi->config==&rgb_config);
    spi->state=SPI_STOP; spi->config=NULL; ++led_stops;
}
static int spiStart(SPIDriver *spi, const SPIConfig *c) {
    assert(spi==&WS2812_SPI_DRIVER && spi->state==SPI_STOP && c==&rgb_config);
    if (spi_fault) return -1;
    spi->state=SPI_READY; spi->config=c; ++led_starts;
    return HAL_RET_SUCCESS;
}
static void spiSelect(SPIDriver *spi) { assert(spi->state==SPI_READY); }
#include "../firmware/nut_power.inc"
#include "../firmware/nut_battery.inc"

static void drain(void) {
    unsigned guard = 800;
    do {
        assert(guard--);
        ++ms;
        busy = false;
        nut_radio_task();
    } while (count || busy);
}
static void init(uint8_t target) {
    wls_devs = target; link_state = MD_STATE_CONNECTED; power_state = LPWR_NORMAL;
    nut_radio_reset();
    nut_led_pins_init();
    nut_lights_sleep(false);
    led_stops=led_starts=0;
    partial_rx=false;
    bat = 80;
    nut_sleep = NUT_SLEEP_DEFAULTS;
    lower_sleep = charging_state = probing = recording = nut_keys_busy = nut_debouncing = false;
    radio_setup_pending = deep_idle = feedback = macro_active = empty_timeout = false;
    setup = requested = 0;
    parking = uart_wake = busy = battery_known = false;
    pins[HS_BAT_CABLE_PIN] = false;
    charge_sent = music_ms = 0;
    confinfo.hs_music_cut = true;
    ms = blink = activity = last_bat_at = UINT32_MAX - 1000;
    delay_us = yield_us = stops = parks = reconnects = releases = polls = 0;
    drain();
    bases = extras = 0;
}
static void key(uint8_t mods, uint8_t k) {
    report_keyboard_t r = {.mods = mods, .keys = {k}};
    wireless_send_keyboard(&r);
    nut_radio_task(); // post-poll phase of the same scan
}
#ifdef NUT_TEST_REAL_CLOCK
#include "v7_clock.inc"
#else
static void radio_test(uint8_t target) {
    init(target);
    report_nkro_t r = {.mods=2, .bits={1u<<4}};
    wireless_send_nkro(&r); nut_radio_task();
    assert(bases == 1 && extras == 0 && log_base[0].mods == 2 && log_base[0].keys[0] == 4);
    r.bits[1] = 255;
    wireless_send_nkro(&r); nut_radio_task();
    memset(&r,0,sizeof r);
    wireless_send_nkro(&r); nut_radio_task();
    assert(bases == 1 && count == 2); // no waiting in the scan path
    drain();
    assert(bases == 3 && extras == 2 && log_extra[0][1] == 0xe0 && !log_extra[1][1]);
    assert(!log_base[2].keys[0] && !log_base[2].mods);

    busy = true;
    uint16_t full_before = md_diag.queue_full;
    for (unsigned i=0; i<220; ++i) key(0,4+i%10);
    key(0,0);
    assert(count == 200 && (uint16_t)(md_diag.queue_full - full_before) == 21);
    drain();
    assert(!log_base[bases-1].keys[0]);
    key(1,0);
    link_state = MD_STATE_DISCONNECTED;
    key(0,0);
    key(0,7); key(0,0);
    assert(!count);
    link_state = MD_STATE_CONNECTED;
    unsigned before = bases;
    drain();
    assert(bases==before+1 && !log_base[before].mods && !log_base[before].keys[0]);
    ++md_diag.key_dropped;
    drain();
    assert(bases==before+2 && !log_base[bases-1].mods);
    nut_radio_resting(true); link_state = MD_STATE_DISCONNECTED;
    key(0,5); key(0,0);
    nut_radio_leave();
    wls_devs = target == DEVS_2G4 ? DEVS_BT1 : DEVS_2G4;
    link_state = MD_STATE_CONNECTED;
    drain();
    assert(bases == before+3 && !log_base[bases-1].keys[0]);
    for (unsigned fail=0; fail<3; ++fail) {
        nut_radio_resting(true); link_state = MD_STATE_DISCONNECTED;
        key(0,4); key(0,0);
        if (!fail) ms += NUT_RECONNECT_MS;
        else link_state = fail == 1 ? MD_STATE_PAIRING : MD_STATE_REJECT;
        nut_radio_task();
        assert(!nut_radio_pending());
        before = bases;
        link_state = MD_STATE_CONNECTED;
        drain();
        assert(bases == before+1 && !log_base[before].keys[0]);
    }
    init(target);
    key(0,7);
    ++md_diag.key_dropped;
    busy = false;
    nut_radio_task();
    assert(busy && repairing && reconnects==1);
    // Mock a completed selection, then lose the first resync. The next
    // retry must respect backoff even when further input arrives.
    busy = false; nut_radio_task();
    assert(!repairing && busy && log_base[bases-1].keys[0]==7);
    ++md_diag.key_dropped;
    busy = false; nut_radio_task();
    key(0,0);
    assert(!busy && repairing && reconnects==1);
    ms+=2000; nut_radio_task();
    assert(reconnects==2 && busy);
    drain();
    assert(!log_base[bases-1].keys[0] && !repairing);
}
static void sleep_test(uint8_t target) {
    init(target);
    uint32_t light = target == DEVS_2G4 ? 30000 : 15000;
    uint32_t deep = target == DEVS_2G4 ? 600000 : 900000;
    radio_setup_pending = true;
    post_init_timer = ms;
    nut_poll_battery(0x65);
    assert(!setup);
    post_init_timer = 0; busy = false;
    nut_poll_battery(0x65);
    assert(setup == 0xff && radio_setup_pending && busy);
    nut_poll_battery(0x65); // No second setup packet before the first completes.
    assert(setup == 0xff);
    busy=false; nut_debouncing=true;
    nut_poll_battery(0x65); assert(setup == 0xff);
    nut_debouncing=false;
    nut_poll_battery(0x65);
    assert(setup == 0xff56 && radio_setup_pending && busy);
    busy=false;
    nut_poll_battery(0x65);
    assert(setup == 0xff5658 && !radio_setup_pending);
    busy = false;
    ms = activity+light-1;
    lpwr_task(); assert(rgb_matrix_power_enabled());
    nut_idle(); assert(yield_us == (target == DEVS_2G4 ? 400 : 600));
    ++ms;
    lpwr_task(); assert(lights_asleep && !deep_idle && !pins[LED_POWER_EN_PIN] &&
                        !pins[HS_LED_BOOSTING_PIN] && !pins[HS_MUSIC_CUT_PIN]);
    feedback = true; lpwr_task(); assert(rgb_matrix_power_enabled() && sleep_target==target);
    feedback = false; lpwr_task(); assert(!rgb_matrix_power_enabled());
    nut_idle(); assert(requested==40);
    nut_keys_busy = nut_debouncing = true;
    lpwr_task(); assert(rgb_matrix_power_enabled() && pins[LED_POWER_EN_PIN] && pins[HS_MUSIC_CUT_PIN]);
    yield_us = requested = 0;
    nut_idle(); assert(!yield_us && !requested);
    ms = activity+deep;
    lpwr_task(); assert(!lights_asleep);
    nut_keys_busy = nut_debouncing = false;
    probing = true; lpwr_task(); assert(!lights_asleep); probing = false;
    recording = true; lpwr_task(); assert(!lights_asleep); recording = false;
    macro_active = true;
    lpwr_task(); nut_idle();
    assert(!lights_asleep && !yield_us && !requested);
    macro_active = false;
    --ms; lpwr_task(); assert(lights_asleep && !deep_idle);
    ++ms; lpwr_task(); assert(lights_asleep && deep_idle);
    busy = true; nut_idle(); assert(!requested); busy = false;
    rx_byte = true; nut_idle(); assert(!requested); rx_byte = false;
    last_bat_at=ms;
    nut_idle(); assert(requested==400 && !matrix_can_read());
    assert(led_stops==1 && !led_starts && WS2812_SPI_DRIVER.state==SPI_STOP);
    // Firmware-time simulation in 1-second steps, including a 32-bit wrap.
    for (unsigned i=0; i<16*3600; ++i) {
        ms += 1000;
        lpwr_task(); nut_radio_task();
        requested=0; nut_idle(); assert(requested==400 && !matrix_can_read());
        nut_poll_battery(0x65);
        if (busy) last_bat_at=ms; // Successful module reply.
        busy=false;
        assert(deep_idle && !parking && !parks && !stops && !reconnects && !wake_target);
        assert(power_state==LPWR_NORMAL && link_state==MD_STATE_CONNECTED && setup==0xff5658);
    }
    assert(polls==960);
    // Zero debounce: report can precede the first housekeeping call after wake.
    assert(!bases);
    key(2,0); key(2,4); key(2,0); key(0,0); key(0,5); key(0,0);
    assert(bases==1 && !reconnects && !parks && !sleep_target);
    last_matrix_activity_trigger(); lpwr_task();
    assert(!deep_idle && rgb_matrix_power_enabled() && led_stops==1 && led_starts==1);
    drain();
    assert(bases==6 && log_base[0].mods==2 && log_base[1].keys[0]==4 &&
           log_base[2].mods==2 && !log_base[3].mods && log_base[4].keys[0]==5 && !log_base[5].keys[0]);
    printf("Slot %u, simulated 16h, 960 polls, 0 disconnect/STOP/reselect, first report on submit, Shift+A b OK\n", target);

    init(target);
    nut_sleep = (nut_sleep_t){{0,30},{0,30}};
    ms=activity+300000; lpwr_task(); assert(!lights_asleep);
    ms=activity+1800000; lpwr_task(); assert(deep_idle && lights_asleep);
    nut_sleep=(nut_sleep_t){{30,254},{15,254}};
    ms=activity+86400000; lpwr_task(); assert(!deep_idle && lights_asleep);
    nut_sleep=(nut_sleep_t){{0,254},{0,254}};
    lpwr_task(); assert(!deep_idle && !lights_asleep);
    link_state=MD_STATE_DISCONNECTED;
    lpwr_task(); assert(!parking && !parks && !reconnects);
}

static void first_press_test(uint8_t target) {
    for (unsigned interval=0; interval<=8; interval+=4) {
        init(target);
        debounce_init(MATRIX_ROWS);
        nut_settings.down = interval * 10;
        matrix_row_t raw[MATRIX_ROWS] = {0}, cooked[MATRIX_ROWS] = {0};
        ms=last_bat_at=activity+16u*3600000; lpwr_task();
        wake_at=IN_WAIT; row_pin=7; nut_idle();
        assert(deep_idle && requested==400 && matrix_can_read());
        requested=0; wake_at=TIMEOUT;
        raw[2]=1;
        cycles=UINT32_MAX-100;
        for (unsigned i=0; i<=interval; ++i) {
            bool change=debounce(raw,cooked,MATRIX_ROWS,!i);
            assert(change==(i==interval));
            if (change) {
                assert(cooked[2]==1);
                key(0,4);
                last_matrix_activity_trigger();
            }
            lpwr_task(); nut_poll_battery(0x65); nut_idle();
            assert(!deep_idle && !lights_asleep && !requested && !yield_us);
            assert(!polls && !charge_sent && !parks && !reconnects);
            if (!change) assert(!busy && !bases && nut_debouncing);
            ++ms; cycles+=96000;
        }
        assert(bases==1 && log_base[0].keys[0]==4 && busy);
        raw[2]=0;
        assert(!debounce(raw,cooked,MATRIX_ROWS,true));
        cycles+=4*96000;
        assert(debounce(raw,cooked,MATRIX_ROWS,false) && !cooked[2]);
        key(0,0);
        assert(count==1);
        drain();
        assert(bases==2 && !log_base[1].keys[0]);
    }
    nut_settings=NUT_DEFAULTS;
    printf("Slot %u, row IRQ, 0/4/8 ms debounce, first key before battery traffic, queued release OK\n",target);
}

static void external_loss_test(uint8_t target) {
    // RX was split immediately before a zero-debounce report.
    init(target);
    ms=activity+16u*3600000; lpwr_task();
    partial_rx=true; nut_idle(); assert(!requested);
    key(0,4); last_matrix_activity_trigger(); lpwr_task();
    assert(count==1 && !busy && !bases);
    partial_rx=false;
    link_state=MD_STATE_DISCONNECTED;
    nut_radio_task(); assert(!bases && count==1 && reconnects==1);
    key(0,0);
    link_state=MD_STATE_CONNECTED; drain();
    assert(bases==2 && log_base[0].keys[0]==4 && !log_base[1].keys[0]);
    // First report is still in the MCU FIFO when a disconnect arrives.
    init(target);
    ms=activity+16u*3600000; lpwr_task();
    busy=true; key(0,4); last_matrix_activity_trigger(); lpwr_task();
    link_state=MD_STATE_DISCONNECTED;
    key(0,0); busy=false; nut_radio_task();
    assert(wake_target==target && count==2 && reconnects==1 && !bases);
    link_state=MD_STATE_CONNECTED; drain();
    assert(bases==2 && log_base[0].keys[0]==4 && !log_base[1].keys[0]);
    init(target);
    ms=activity+16u*3600000; lpwr_task();
    link_state=MD_STATE_DISCONNECTED;
    ms += 60000; lpwr_task(); nut_radio_task();
    assert(!reconnects && !parks && !stops && !count);
    nut_keys_busy=nut_debouncing=true;
    lpwr_task(); // raw wake precedes first debounced report
    ms+=4; nut_debouncing=false;
    for (unsigned i=0; i<40; ++i) {
        key(0,4+i%26);
        if (!i) assert(reconnects==1 && count==1);
        busy=false; ms+=50;
        key(0,0); busy=false; ms+=50;
    }
    assert(!bases && count==80 && wake_target==target);
    link_state=MD_STATE_CONNECTED;
    nut_radio_task(); busy=false; nut_radio_task();
    assert(bases==(target==DEVS_2G4?2:1));
    drain();
    assert(bases==80 && !count && !parks);
    for (unsigned i=0; i<40; ++i)
        assert(log_base[2*i].keys[0]==4+i%26 && !log_base[2*i+1].keys[0]);
    printf("Slot %u, simulated external loss, 40/40 taps queued over 4 s, ordered press/release OK\n",target);
}

static void battery_test(void) {
    init(DEVS_BT1);
    ms=last_bat_at=activity+16u*3600000;
    WS2812_SPI_DRIVER.state=SPI_ACTIVE;
    lpwr_task(); lpwr_task(); assert(!led_stops);
    WS2812_SPI_DRIVER.state=SPI_READY;
    lpwr_task(); lpwr_task(); assert(led_stops==1);
    bat=16; requested=0; nut_idle(); assert(requested==400);
    radio_setup_pending=true; requested=0; nut_idle(); assert(requested==40);
    radio_setup_pending=false;
    // The sample, not the act of submitting a query, governs freshness.
    charge_sent=0x65;
    nut_poll_battery(0x65); busy=false;
    ms+=60000; nut_poll_battery(0x65); busy=false;
    assert(polls==2);
    ms+=10000; nut_poll_battery(0x65); requested=0; nut_idle();
    assert(polls==2 && requested==400);
    ++ms; nut_poll_battery(0x65); busy=false; requested=0; nut_idle();
    uint8_t report[32]={0};
    nut_report_power(report);
    assert(bat==16 && !(report[27]&4) && report[28]==70 && polls==3 && requested==40);
    ms+=4999; nut_poll_battery(0x65); assert(polls==3);
    ++ms; nut_poll_battery(0x65); busy=false; assert(polls==4);
    last_bat_at=ms; requested=0; nut_idle();
    assert(requested==400);
    ms+=5000; nut_poll_battery(0x65); assert(polls==4);
    puts("Deep idle: stale sample retained for diagnostics, 5 s retries until a fresh UART frame");
    polls=0; battery_known=false;
    bat=15; requested=0; nut_idle(); assert(requested==40);
    bat=255; requested=0; nut_idle(); assert(requested==40);
    charge_sent=0x65; nut_poll_battery(0x65); busy=false;
    ms+=4999; nut_poll_battery(0x65); assert(polls==1);
    ++ms; nut_poll_battery(0x65); assert(polls==2); busy=false;
    bat=0; last_bat_at=ms; nut_check_battery();
    for (int i=0;i<25;i++) { ms+=1000; last_bat_at=ms; nut_check_battery(); }
    ms+=999; nut_check_battery();
    assert(!lower_sleep && !releases);
    charging_state=pins[HS_BAT_CABLE_PIN]=true; ++ms;
    nut_check_battery(); lpwr_task(); requested=0; nut_idle();
    assert(!lower_sleep && !stops && !parks && requested==40);
    bat=0; last_bat_at=ms; nut_check_battery();
    charging_state=pins[HS_BAT_CABLE_PIN]=false;
    nut_check_battery();
    assert(bat==255 && !lower_sleep);
    for (int i=0; i<32; ++i) {
        ms+=1000; busy=false; nut_check_battery(); lpwr_task(); nut_poll_battery(0x65);
    }
    assert(!lower_sleep && !releases && !parking && !parks);
    bat=0; last_bat_at=ms; nut_check_battery();
    ms+=27000; nut_check_battery();
    assert(!lower_sleep && !releases);
    puts("Battery: unplugged 0% without new replies and stale single zero do not force STOP");
    bat=1; nut_check_battery();
    last_matrix_activity_trigger(); lpwr_task(); assert(led_starts==1 && !led_spi_config);
    init(DEVS_2G4);
    assert(!wireless_battery_poll_enabled());
    for (unsigned i=0; i<60000; ++i) {
        ms++; busy = false; lpwr_task(); nut_poll_battery(0x65);
    }
    assert(polls == 8 && lights_asleep);
    printf("Simulated 60 s on battery, 2.4 GHz: %u voltage queries, %u charge change, light off at 30 s\n",
           polls,charge_sent==0x65);
    bat = 0; last_bat_at=ms; nut_check_battery();
    macro_active=true;
    for (int i=0;i<26;i++) {
        assert(!lower_sleep && macro_active);
        ms+=1000; last_bat_at=ms; nut_check_battery();
    }
    assert(lower_sleep && !macro_active && releases == 1);
    busy = false; lpwr_task(); assert(parking && parks==1 && !stops);
    busy = false; ms+=14; lpwr_task(); assert(!stops);
    ++ms; uart_wake=true; lpwr_task(); assert(stops==1 && parking);
    assert((core_debug.DEMCR>>24&1) && (dwt.CTRL&1));
    pins[HS_BAT_CABLE_PIN]=charging_state=true;
    nut_check_battery(); lpwr_task();
    assert(!lower_sleep && !parking && reconnects==1 && radio_setup_pending);

}

static void queue_test(void) {
    uint8_t packet[49] = {0}, check[49];
    smsg_init();
    // Saturate the real transport, including wrap. The in-flight packet must
    // survive the switch reservation, even after the new packets are written.
    for (unsigned i=0; i<100; ++i) {
        for (unsigned n=0; n<39; ++n) {
            memset(packet, n+1, sizeof packet);
            assert(smsg_push(packet,sizeof packet));
        }
        assert(!smsg_push(packet,sizeof packet));
        smsg_set_state(smsg_state_busy);
        smsg_reserve_switch();
        for (unsigned n=0; n<10; ++n) assert(smsg_push(packet,sizeof packet));
        assert(smsg_peek(check) == sizeof check && check[0] == 1 && check[48] == 1);
        smsg_set_state(smsg_state_free);
        for (unsigned n=0; n<11; ++n) smsg_pop();
        assert(!smsg_peek(check));
    }
}

#include "v8_led.inc"
int main(void) {
    queue_test(); wait_test();
    led_gate_test(DEVS_USB); led_gate_test(DEVS_2G4);
    for (uint8_t d=DEVS_BT1;d<=DEVS_BT3;d++) led_gate_test(d);
    init(DEVS_USB);
    charging_state=pins[HS_BAT_CABLE_PIN]=true;
    ms += 24u*60*60*1000;
    lpwr_task(); nut_idle();
    assert(!parking && !stops && !yield_us && rgb_matrix_power_enabled());
    charging_state=pins[HS_BAT_CABLE_PIN]=false;
    lpwr_task(); nut_idle(); assert(lights_asleep && !parks && requested==40);
    delay_us=0;
    for (int i=0; i<15; ++i) matrix_output_unselect_delay(i,false);
    assert(delay_us == 150);
    matrix_output_unselect_delay(0,true); assert(delay_us == 180);
    for (unsigned i=DEVS_BT1; i<=DEVS_2G4; ++i) {
        if (i == 4 || i == 5) continue;
        radio_test(i);
        sleep_test(i);
        first_press_test(i);
        external_loss_test(i);
    }
    battery_test();
    puts("USB, 2.4 GHz, BT1/2/3: connected idle, GPIO/UART wake, cutoff, ordered replay, link changes and queue overload passed");
}
#endif
