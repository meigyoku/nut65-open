// SPDX-License-Identifier: GPL-2.0-or-later
// Run the generated wireless driver, UART packet encoder/parser and queue
// together. Simulate QMK, the millisecond clock and module acknowledgements.
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "wireless.h"

// The board overrides the fallback poll with its own power scheduler.
#define WLS_INQUIRY_BAT_TIME UINT32_MAX
#define VENDOR_ID 0x342d
#define PRODUCT_ID 0xe51a
#define PRODUCT "NUT65"
#define MANUFACTURER "Weikav"
#define MD_DONGLE_PRODUCT "NUT65"
enum { NKRO_REPORT_BITS=30, KEYBOARD_REPORT_KEYS=6, REPORT_ID_SYSTEM=3, REPORT_ID_CONSUMER=4 };
typedef struct { uint8_t mods, reserved, keys[6]; } report_keyboard_t;
typedef struct { uint8_t mods, bits[NKRO_REPORT_BITS]; } report_nkro_t;
typedef struct { uint8_t buttons; int8_t x, y, h, v; } report_mouse_t;
typedef struct { uint8_t report_id; uint16_t usage; } report_extra_t;
typedef struct {
    uint8_t (*keyboard_leds)(void);
    void (*send_keyboard)(report_keyboard_t *);
    void (*send_nkro)(report_nkro_t *);
    void (*send_mouse)(report_mouse_t *);
    void (*send_extra)(report_extra_t *);
} host_driver_t;

static uint32_t ms;
uint32_t nut_timer_ticks(void) { return ms * 20u; }
#define timer_read32() ms
#define timer_elapsed32(t) (ms-(t))
#define sync_timer_read32 timer_read32
#define sync_timer_elapsed32 timer_elapsed32
static lpwr_state_t power = LPWR_NORMAL;
static transport_t transport = TRANSPORT_WLS;
static unsigned clears, apple_releases, macro_cancels;
bool nut_debouncing, nut_keys_busy;
void lpwr_task(void) {}
lpwr_state_t lpwr_get_state(void) { return power; }
void set_transport(transport_t mode) { transport=mode; }
transport_t get_transport(void) { return transport; }
void last_matrix_activity_trigger(void) {}
void host_mouse_send(report_mouse_t *r) { assert(false); }
void usb_remote_wakeup(void) {}
void nut_macro_cancel(void) { ++macro_cancels; }
void nut_apple_release(void) { ++apple_releases; }
static void clear_keyboard(void) { ++clears; }

static uint8_t log_tx[64][50];
static unsigned tx, ack;
static void uart_init(unsigned baud) { assert(baud==115200); }
static bool uart_available(void) { return ack!=0; }
static uint8_t uart_read(void) {
    assert(ack);
    const uint8_t reply[] = {0x0a,0x0d,0x61};
    return reply[--ack];
}
static void uart_transmit(const uint8_t *data, unsigned len) {
    assert(tx<64 && len>1 && len<=sizeof log_tx[0]);
    uint8_t sum=0;
    for (unsigned i=0;i<len-1;i++) sum+=data[i];
    assert(sum==data[len-1]);
    memcpy(log_tx[tx++],data,len);
}
#include "module.c"
#include "wireless.c"

static void tick(void) {
    if (smsg_get_state()==smsg_state_busy) ack=3;
    wireless_task();
}
static void drain(void) {
    static unsigned batch; ++batch;
    for (unsigned n=0;n<80;n++) {
        if (md_tx_guarded()) ++ms;
        tick();
        if (!smsg_is_busy() && !count && !aux_count && !aux_inflight && (!pending_releases || *md_getp_state()!=MD_STATE_CONNECTED)) return;
    }
    fprintf(stderr,"stuck batch %u tx=%u state=%u busy=%u aux=%u hold=%u key=%u sel=%u link=%u\n",batch,tx,smsg_get_state(),smsg_is_busy(),aux_count,pending_releases,count,md_select_pending(),*md_getp_state());
    assert(false);
}
static void extra(uint8_t page, uint16_t usage) {
    wireless_send_extra(&(report_extra_t){.report_id=page,.usage=usage});
}
static void releases(unsigned at) {
    const uint8_t ops[]={0xa1,0xa2,0xa8,0xa4,0xa3};
    const uint8_t sizes[]={8,14,5,1,2};
    assert(at+5<=tx);
    for (unsigned n=0;n<5;n++) {
        assert(log_tx[at+n][0]==ops[n]);
        for (unsigned i=1;i<=sizes[n];i++) assert(!log_tx[at+n][i]);
    }
}

#include "v6_radio.inc"

int main(void) {
    wireless_init();
    wls_devs=DEVS_2G4;
    *md_getp_state()=MD_STATE_CONNECTED;
    nut_radio_reset(); drain(); tx=0;

    for (unsigned n=0;n<3;n++) {
        extra(REPORT_ID_SYSTEM,0x81+n); extra(REPORT_ID_SYSTEM,0);
        extra(REPORT_ID_CONSUMER,0x81+n); extra(REPORT_ID_CONSUMER,0);
        extra(REPORT_ID_SYSTEM,0x9b); // unsupported Focus cannot become a Consumer key
        drain();
        assert(tx==4 && log_tx[0][0]==0xa4 && log_tx[0][1]==(1u<<n));
        assert(log_tx[1][0]==0xa4 && !log_tx[1][1]);
        assert(log_tx[2][0]==0xa3 && log_tx[2][1]==0x81+n && !log_tx[2][2]);
        assert(log_tx[3][0]==0xa3 && !log_tx[3][1] && !log_tx[3][2]);
        tx=0;
    }
    extra(REPORT_ID_CONSUMER,0x221);
    extra(REPORT_ID_SYSTEM,0x82);
    wireless_send_mouse(&(report_mouse_t){.buttons=3,.x=2,.h=-1,.v=5});
    drain();
    assert(tx==3 && log_tx[0][1]==0x21 && log_tx[0][2]==2);
    assert(!memcmp(log_tx[2],(uint8_t[]){0xa8,3,2,0,255,5},6));
    tx=0;
    for (unsigned n=0;n<39;n++) md_send_devctrl(MD_SND_CMD_DEVCTRL_INQVOL);
    assert(!smsg_can_push());
    extra(REPORT_ID_CONSUMER,0); extra(REPORT_ID_SYSTEM,0);
    wireless_send_mouse(&(report_mouse_t){.buttons=1,.x=8});
    drain();
    assert(tx==42 && md_diag.queue_full==3); // two releases and one mouse report met a full TX queue
    assert(log_tx[39][0]==0xa4 && !log_tx[39][1]);
    assert(log_tx[40][0]==0xa3 && !log_tx[40][1] && !log_tx[40][2]);
    assert(!memcmp(log_tx[41],(uint8_t[]){0xa8,1,0,0,0,0},6));
    tx=0;

    // ACKs can make room just before the next press in the main loop.
    // The deferred release must precede a repeat of the same usage.
    extra(REPORT_ID_CONSUMER,0xe9);
    for (unsigned n=0;n<38;n++) md_send_devctrl(MD_SND_CMD_DEVCTRL_INQVOL);
    extra(REPORT_ID_CONSUMER,0);
    md_main_task();
    ack=3; md_main_task();
    ack=3; md_main_task();
    extra(REPORT_ID_CONSUMER,0xe9);
    drain();
    assert(tx==41 && log_tx[39][0]==0xa3 && !log_tx[39][1]);
    assert(log_tx[40][0]==0xa3 && log_tx[40][1]==0xe9);
    tx=0;

    nut_radio_resting(true);
    *md_getp_state()=MD_STATE_DISCONNECTED;
    wireless_send_mouse(NULL); extra(REPORT_ID_CONSUMER,0); tick();
    assert(!tx); // releases alone never start reconnection
    for (unsigned n=0;n<40;n++) {
        wireless_send_mouse(&(report_mouse_t){.x=1});
        extra(REPORT_ID_CONSUMER,0xe9); extra(REPORT_ID_CONSUMER,0);
        ms+=10; tick();
    }
    assert(tx==1 && log_tx[0][0]==0xa6 && log_tx[0][1]==0x30);
    wireless_send_keyboard(&(report_keyboard_t){.keys={4}});
    wireless_send_keyboard(NULL);
    ms=2009; tick(); assert(tx==1 && count==2);
    ms=2010; tick(); assert(tx==2 && log_tx[1][1]==0x30);
    md_link_event(MD_STATE_CONNECTED); drain();
    // The second slot ACK is still pending. Only releases may be queued
    // behind it before the keyboard FIFO takes over an empty UART.
    assert(tx==7 && log_tx[2][0]==0xa3 && !log_tx[2][1]);
    assert(!memcmp(log_tx[3],(uint8_t[]){0xa8,0,0,0,0,0},6));
    assert(log_tx[4][0]==0xa1 && log_tx[4][3]==4 && log_tx[5][0]==0xa2);
    assert(log_tx[6][0]==0xa1 && !log_tx[6][3]);
    tx=0;
    for (unsigned n=0;n<2;n++) {
        *md_getp_state()=n ? MD_STATE_REJECT : MD_STATE_PAIRING;
        wireless_send_mouse(&(report_mouse_t){.buttons=1});
        extra(REPORT_ID_SYSTEM,0x82); tick();
        assert(!tx && !retry_requested);
    }
    md_link_event(MD_STATE_CONNECTED); drain(); tx=0;

    // Cutoff can happen between the last ACK and draining the keyboard FIFO.
    wireless_send_keyboard(&(report_keyboard_t){.keys={4}}); tick();
    wireless_send_keyboard(NULL);
    ack=3; md_main_task();
    assert(!smsg_is_busy() && count==1);
    nut_radio_prepare_cutoff();
    power=LPWR_PRESLEEP;
    md_send_devctrl(MD_SND_CMD_DEVCTRL_USB);
    drain();
    assert(tx==7 && log_tx[6][0]==0xa6 && log_tx[6][1]==0x11);
    releases(1);
    tx=0; power=LPWR_NORMAL;
    // The cutoff explicitly selected USB. Boot the radio again and complete
    // a real SELECT before exercising the pairing-while-online sequence.
    wireless_init(); nut_radio_reset(); md_devs_change(DEVS_2G4,false);
    tick(); md_link_event(MD_STATE_CONNECTED); drain();
    assert(*md_getp_state()==MD_STATE_CONNECTED); tx=0;
    // With 29 slots occupied only 10 are free. Preserve the in-flight
    // packet, five release reports and all six 2.4 GHz pairing packets.
    for (unsigned n=0;n<29;n++) md_send_devctrl(MD_SND_CMD_DEVCTRL_INQVOL);
    md_main_task();
    wireless_devs_change(DEVS_2G4,DEVS_2G4,true); drain();
    assert(tx==12 && md_diag.queue_full==3 && log_tx[0][1]==0x53);
    releases(1);
    assert(log_tx[6][1]==0x30 && log_tx[11][1]==0x51);
    tx=0;
    md_link_event(MD_STATE_CONNECTED);
    wireless_devs_change(DEVS_2G4,DEVS_USB,false); drain();
    assert(tx==6 && log_tx[5][1]==0x11 && transport==TRANSPORT_USB);
    releases(0);
    assert(clears==2 && apple_releases==2 && macro_cancels==2);
    tx=0;
    md_send_vpid(0x342d,0xe51a);
    md_send_vpid(0x342d,0xe545);
    drain();
    assert(tx==2);
    assert(!memcmp(log_tx[0]+1,(uint8_t[]){0x2d,0x34,0x1a,0xe5},4));
    assert(!memcmp(log_tx[1]+1,(uint8_t[]){0x2d,0x34,0x45,0xe5},4));
    radio_v6_test(DEVS_2G4);
    radio_v6_test(DEVS_BT1);
    radio_v6_test(DEVS_BT2);
    radio_v6_test(DEVS_BT3);
    puts("Radio V6: four slots, mixed HID order, poll timeout, late ACK, held keys and release recovery OK");
    puts("Radio: HID pages, saturated queue, shared retry timer, cutoff, pairing and USB releases OK");
}
