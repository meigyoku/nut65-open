// SPDX-License-Identifier: GPL-2.0-or-later
// Include the generated module and the production queue. Only the wire is fake.
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#define VENDOR_ID 0x342d
#define PRODUCT_ID 0xe51a
#define PRODUCT "NUT65"
#define MANUFACTURER "Weikav"
#include "module.h"
static uint32_t ms=UINT32_MAX-5;
uint32_t nut_timer_ticks(void) { return ms * 20u; }
#define timer_read32() ms
#define timer_elapsed32(t) (ms-(t))
#define sync_timer_read32 timer_read32
#define sync_timer_elapsed32 timer_elapsed32
static uint8_t rx[64], reports[10];
static unsigned in, out, sent_count, slots;
static bool uart_available(void) { return out<in; }
static uint8_t uart_read(void) { assert(out<in); return rx[out++]; }
static void uart_init(unsigned baud) { assert(baud==115200); }
static void uart_transmit(const uint8_t *frame, unsigned len) {
    if (frame[0]==MD_SND_CMD_SEND_KB) {
        assert(len==10 && sent_count<sizeof reports);
        reports[sent_count++]=frame[3];
    } else if (frame[0]==MD_SND_CMD_DEVCTRL) {
        assert(frame[1]==MD_SND_CMD_DEVCTRL_2G4);
        slots++;
    } else assert(frame[0]==0x61 || frame[0]==MD_SND_CMD_SEND_NKRO);
}
#include "module.c"
enum { NKRO_REPORT_BITS=30, KEYBOARD_REPORT_KEYS=6, LPWR_NORMAL=0 };
#define lpwr_get_state() LPWR_NORMAL
typedef struct { uint8_t mods, reserved, keys[6]; } report_keyboard_t;
typedef struct { uint8_t mods, bits[NKRO_REPORT_BITS]; } report_nkro_t;
static uint8_t wls_devs=DEVS_2G4;
bool nut_debouncing, nut_keys_busy;
#include "../firmware/nut_radio.inc"
// The input callback only captures snapshots. Match wireless_task's order
// when the test expects a key to have reached the UART in this scan.
static void post_scan(void) {
    md_poll();
    nut_radio_task();
    md_start_tx();
}
static void feed(const uint8_t *data, unsigned len) {
    assert(!uart_available() && len<=sizeof rx);
    in=len; out=0; memcpy(rx,data,len);
    md_main_task();
}
static void flush(void) {
    for (unsigned n=0; n<20; ++n) {
        post_scan();
        if (smsg_is_busy()) feed((uint8_t[]){0x61,0x0d,0x0a},3);
        if (!smsg_is_busy() && !count) return;
    }
    assert(false);
}
int main(void) {
    md_init(); nut_radio_reset();
    const uint8_t online[]={0x5b,0x32,0x8d};
    feed(online,3); flush();
    assert(sent_count==1 && !reports[0]);
    nut_radio_resting(true);
    // An ACK, part of DISCONNECTED and a down/up pair arrive together.
    feed((uint8_t[]){0x61,0x0d,0x0a,0x5b},4);
    assert(md_rx_pending() && !uart_available());
    wireless_send_keyboard(&(report_keyboard_t){.keys={4}});
    md_main_task();
    assert(!uart_available() && md_rx_pending());
    wireless_send_keyboard(NULL);
    assert(count==2 && sent_count==1 && !slots);
    feed((uint8_t[]){0x33,0x8e},2);
    assert(!md_rx_pending() && *md_getp_state()==MD_STATE_DISCONNECTED);
    nut_radio_task(); md_main_task();
    assert(slots==1 && wake_target==wls_devs && count==2);
    feed((uint8_t[]){0x61,0x0d,0x0a},3);
    feed(online,3); flush();
    assert(sent_count==3 && reports[1]==4 && reports[2]==0 && slots==1);
    // Abandoned raw frames cannot indefinitely hold the first key.
    nut_radio_resting(true);
    feed((uint8_t[]){0xaf,0x60,32,1,2},5);
    wireless_send_keyboard(&(report_keyboard_t){.keys={7}});
    ms+=9; md_main_task(); nut_radio_task(); assert(md_rx_pending() && count==1);
    ++ms; md_main_task(); assert(!md_rx_pending());
    flush();
    assert(sent_count==4 && reports[3]==7 && slots==1);
    wireless_send_keyboard(NULL); flush();
    // A layer key produces no keyboard report. Keep the wake marker until
    // the first key in the chord, and disarm on a lone Fn tap.
    ms+=30000;
    nut_radio_resting(true);
    nut_keys_busy=true; nut_radio_resting(false);
    nut_keys_busy=false; nut_radio_resting(false);
    assert(!sleep_target);
    nut_radio_resting(true);
    feed((uint8_t[]){0x5b,0x33,0x8e},3);
    nut_keys_busy=nut_debouncing=true; nut_radio_resting(false);
    ms+=4; nut_debouncing=false; nut_radio_resting(false);
    assert(sleep_target==wls_devs && !wake_target && !count);
    wireless_send_keyboard(&(report_keyboard_t){.keys={58}});
    wireless_send_keyboard(NULL);
    nut_keys_busy=false; nut_radio_resting(false);
    assert(wake_target==wls_devs && count==2);
    post_scan(); feed((uint8_t[]){0x61,0x0d,0x0a},3);
    feed(online,3); flush();
    assert(sent_count==7 && reports[5]==58 && reports[6]==0 && slots==2);
    feed((uint8_t[]){0x5c,0,0x5c},3);
    uint32_t sample=ms;
    assert(*md_getp_bat()==0 && md_battery_time()==sample);
    ms+=5001;
    feed((uint8_t[]){0x5c,80,0},3); // a bad checksum cannot refresh an old zero
    assert(*md_getp_bat()==0 && md_battery_time()==sample);
    feed((uint8_t[]){0x5c,80,0xac},3);
    assert(*md_getp_bat()==80 && md_battery_time()==ms);

    // A fragmented late ACK may still retire the original packet. A second
    // partial ACK must not be interpreted as confirming the next report.
    wireless_send_keyboard(&(report_keyboard_t){.keys={5}});
    post_scan();
    ms+=11; md_main_task();
    feed((uint8_t[]){0x61,0x0d},2);
    assert(smsg_get_state()==smsg_state_retry && sent_count==8);
    feed((uint8_t[]){0x0a,0x61,0x0d},3);
    assert(!smsg_is_busy() && md_rx_pending() && !md_diag.tx_retries);
    wireless_send_keyboard(NULL);
    post_scan();
    assert(sent_count==8);
    feed((uint8_t[]){0x0a},1);
    post_scan();
    assert(sent_count==9 && !reports[8] && smsg_get_state()==smsg_state_busy);
    flush();
    nut_radio_leave();
    puts("Real UART parser + FIFO: split / late ACK, duplicate ACK, split disconnect, Fn chord replay, 10ms stale frame timeout, battery OK");
}
