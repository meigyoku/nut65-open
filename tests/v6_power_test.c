// SPDX-License-Identifier: GPL-2.0-or-later
// Run through v6_power_test.py. The board and core paths come from build/qmk.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "transport.h"

enum { DEVS_USB, DEVS_BT1, DEVS_BT2, DEVS_BT3, DEVS_2G4=6, MD_STATE_DISCONNECTED=3 };
static transport_t transport;
static uint8_t wls_devs, link, indicator;
static bool keyboard_protocol;
static int wireless_driver, chibios_driver, *driver=&chibios_driver, *selected;
static int *host_get_driver(void) { return selected; }
static void host_set_driver(int *next) { selected=next; }
void usb_transport_enable(bool enable) { if (enable) host_set_driver(&chibios_driver); }

static struct { uint8_t devs; } confinfo;
static uint32_t ms, post_init_timer;
static unsigned clears, commands;
#define timer_read32() ms
#define timer_elapsed32(t) (ms - (t))
#define md_getp_state() (&link)
#define md_getp_indicator() (&indicator)
#define nut_apple_release() ((void)0)
void nut_macro_cancel(void) {}
#define clear_keyboard() (++clears)
#define nut_radio_prepare_cutoff() ((void)0)
#define last_matrix_activity_trigger() ((void)0)
#define md_devs_change(dev, reset) (assert((dev)==confinfo.devs && !(reset)), ++commands)
#define wireless_devs_change_kb(old, next, reset) ((void)(old))
#define wireless_devs_change_user(old, next, reset) ((void)0)
#define md_send_devctrl(cmd) ((void)0)
#define wireless_init() ((void)0)
#define hs_mode_scan(...) ((void)0)
// Synthetic boot re-selection must never run manual channel recovery.
#define nut_forget_history() assert(false)
static bool synced,was_online,repairing,probe_sent,verifying,attempted,retry_requested;
enum { AUX_MOUSE=4, AUX_SYSTEM=1, AUX_CONSUMER=2 };
static uint8_t pending_releases;
#include "startup.inc"

static void startup_test(uint8_t slot) {
    wls_devs=DEVS_USB;
    transport=TRANSPORT_USB;
    selected=NULL;
    confinfo.devs=slot;
    ms=UINT32_MAX-50;
    clears=commands=0;
    start_slot();
    protocol_post_init();
    assert(commands==1);
    unsigned initial_clears=clears;
    for (unsigned elapsed=0; elapsed<=100; ++elapsed, ++ms) {
        wireless_post_task();
        assert(wireless_get_current_devs()==slot);
        assert(get_transport()==(slot==DEVS_USB ? TRANSPORT_USB : TRANSPORT_WLS));
        assert(host_get_driver()==(slot==DEVS_USB ? &chibios_driver : &wireless_driver));
        assert(clears==initial_clears && commands==1+(elapsed==100));
    }
}

enum { HS_BAT_CABLE_PIN=4 };
static bool pins[27], charging_state, partial_rx, busy, nut_keys_busy, nut_debouncing;
#define smsg_is_busy() busy
#define nut_radio_pending() false
#define gpio_write_pin_low(p) (pins[p]=false)
#define readPin(p) pins[p]
#define wait_us(t) assert((t)==30)
#include "wait_test.inc"

typedef uint16_t matrix_row_t;
static matrix_row_t matrix_previous[MATRIX_ROWS], physical[MATRIX_ROWS];
static unsigned ticks, scans, presses, releases;
static void generate_tick_event(void) { ++ticks; }
static void matrix_scan(void) { ++scans; }
#define matrix_get_row(r) physical[r]
#define matrix_scan_perf_task() ((void)0)
static struct {bool matrix;} debug_config;
#define matrix_print() ((void)0)
#define should_process_keypress() true
#define has_ghost_in_row(r, bits) false
#define MAKE_KEYEVENT(r, c, pressed) (pressed)
#define action_exec(pressed) ((pressed) ? ++presses : ++releases)
#define switch_events(r, c, pressed) ((void)0)
#include "matrix_task.inc"

static void scan_test(void) {
    wait_test();
    for (unsigned i=0; i<1000; ++i) {
        nut_wait_input(i%2 ? 20 : 2);
        assert(!matrix_task());
    }
    assert(ticks==1000 && scans==0);
    for (unsigned row=0; row<5; ++row) {
        requested=0;
        row_pin=5+row;
        wake_at=row%2 ? IN_WAIT : MISSED_ROW_IRQ;
        nut_wait_input(20);
        physical[row]=1u<<14;
        assert(matrix_task() && matrix_previous[row]==physical[row]);
        // Even a stale skip hint must not suppress a held key's release.
        nut_keys_busy=empty_timeout=true;
        physical[row]=0;
        assert(matrix_task() && !matrix_previous[row]);
        nut_keys_busy=false;
    }
    assert(scans==10 && presses==5 && releases==5);
}

int main(void) {
    for (unsigned slot=DEVS_USB; slot<=DEVS_BT3; ++slot) startup_test(slot);
    startup_test(DEVS_2G4);
    scan_test();
    printf("Model %d: startup 0..100 ms, 1000 empty waits, 1000 QMK ticks, 0 empty scans, 5 presses and releases OK\n", NUT_MODEL);
}
