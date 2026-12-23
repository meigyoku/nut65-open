// SPDX-License-Identifier: GPL-2.0-or-later
// Actual ChibiOS queues and QMK USB callbacks; replace only the RTOS, bus,
// host ACKs and the two-key switch fixture. Input is already debounced.
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "transport.h"
#include "../firmware/nut.h"

#define TRUE 1
#define FALSE 0
#define USB_USE_WAIT FALSE
#define HAL_USE_USB TRUE
#define USB_ENDPOINTS_ARE_REORDERABLE
#define USB_MAX_ENDPOINTS 3
#define TOTAL_INTERFACES 3
#define SHARED_EP_ENABLE
#define RAW_ENABLE
#define NKRO_ENABLE
#define MOUSE_ENABLE
#define MOUSE_SHARED_EP
#define EXTRAKEY_ENABLE
#define RAW_EPSIZE 32
#define TIME_IMMEDIATE 0U
#define TIME_INFINITE UINT32_MAX
#define TIME_MS2I(x) ((x)*20U)
#define MSG_OK 0
#define MSG_RESET -2
#define MSG_TIMEOUT -1
typedef unsigned sysinterval_t, usbep_t, time_msecs_t, systime_t;
typedef int msg_t, threads_queue_t;
#define osalDbgAssert(condition,...) assert(condition)
#define osalDbgCheck(condition) assert(condition)
#define osalDbgCheckClassI()
#define osalDbgCheckClassS()
#define osalThreadQueueObjectInit(q)
#define osalThreadDequeueAllI(q,m)
#define osalThreadDequeueNextI(q,m)
#define osalOsRescheduleS()
static bool locked;
#define osalSysLock() do { assert(!locked); locked=true; } while(0)
#define osalSysUnlock() do { assert(locked); locked=false; } while(0)
#define osalSysLockFromISR osalSysLock
#define osalSysUnlockFromISR osalSysUnlock
#define chSysLockFromISR osalSysLock
#define chSysUnlockFromISR osalSysUnlock
static msg_t osalThreadEnqueueTimeoutS(threads_queue_t *q, sysinterval_t timeout) {
    assert(timeout == TIME_IMMEDIATE); // No scanning thread wait, even when full.
    return MSG_TIMEOUT;
}
#include "hal_buffers.h"
#include "hal_buffers.c"

enum { USB_STOP, USB_READY, USB_ACTIVE=4, USB_SUSPENDED, USB_EP_MODE_TYPE_BULK=2 };
typedef enum { USB_EVENT_ADDRESS, USB_EVENT_SUSPEND, USB_EVENT_WAKEUP, USB_EVENT_CONFIGURED,
               USB_EVENT_UNCONFIGURED, USB_EVENT_RESET, USB_EVENT_STALLED } usbevent_t;
enum { REPORT_ID_MOUSE=2, REPORT_ID_SYSTEM, REPORT_ID_CONSUMER, REPORT_ID_NKRO=6, REPORT_ID_COUNT=8 };
typedef struct { uint8_t mods, reserved, keys[6]; } report_keyboard_t;
typedef struct { uint8_t report_id, mods, bits[30]; } report_nkro_t;
typedef struct { uint8_t report_id, buttons; int8_t x, y, v, h; } report_mouse_t;
typedef struct __attribute__((packed)) { uint8_t report_id; uint16_t usage; } report_extra_t;
typedef struct { const uint8_t *txbuf; size_t txsize, txcnt; } USBInEndpointState;
typedef struct { unsigned unused; } USBOutEndpointState;
typedef struct {
    USBInEndpointState *in_state;
    USBOutEndpointState *out_state;
    unsigned ep_mode, in_maxsize;
} USBEndpointConfig;
typedef struct {
    unsigned state, status, configuration, transmitting, receiving;
    USBEndpointConfig *epc[4];
    void *in_params[3], *out_params[3];
    uint8_t setup[8], *rx;
} USBDriver;
typedef void *usbreqhandler_t;
static USBDriver bus;
#define USB_DRIVER bus
#define usbGetDriverStateI(d) ((d)->state)
#define usbGetTransmitStatusI(d,e) ((d)->transmitting & (1U<<(e)))
#define usbGetReceiveStatusI(d,e) ((d)->receiving & (1U<<(e)))
#define usbGetReceiveTransactionSizeX(d,e) RAW_EPSIZE
#define usbInitEndpointI(d,e,p) ((d)->epc[e]=(p))
static void usbStartReceiveI(USBDriver *driver, unsigned ep, uint8_t *buf, size_t n) {
    assert(ep==2 && n==RAW_EPSIZE && !driver->receiving);
    driver->rx=buf;
    driver->receiving=1U<<ep;
}
typedef struct { uint8_t bytes[32]; size_t size; } packet_t;
static packet_t fifo[4], wire[4][256];
static unsigned count[4];
static void usb_lld_start_in(USBDriver *driver, usbep_t ep) {
    // WB32 hal_usb_lld.c loads the physical FIFO before the host ACK.
    USBInEndpointState *tx=driver->epc[ep]->in_state;
    assert(locked && tx->txsize<=driver->epc[ep]->in_maxsize);
    memcpy(fifo[ep].bytes,tx->txbuf,tx->txsize);
    fifo[ep].size=tx->txsize;
}
#include "hal_tx.inc"
#include "usb_main.h"
#include "usb_driver.c"
static usb_endpoint_in_t usb_endpoints_in[USB_ENDPOINT_IN_COUNT];
static usb_endpoint_out_t usb_endpoints_out[USB_ENDPOINT_OUT_COUNT];
static transport_t transport=TRANSPORT_USB;
transport_t get_transport(void) { return transport; }
static unsigned restores, remote_wake, raw_requests;
#define suspend_wakeup_init_quantum() (++restores)
#define usb_device_state_set_suspend(a,b) ((void)0)
#define usb_device_state_set_resume(a,b) ((void)0)
#define usb_device_state_set_configuration(a,b) ((void)0)
#define usb_device_state_set_reset() ((void)0)
#define chVTGetSystemTimeX() 1
static void raw_hid_receive(uint8_t *data, uint8_t length) {
    ++raw_requests;
    assert(send_report(USB_ENDPOINT_IN_RAW,data,length));
}
#define KEYBOARD_REPORT_KEYS 6
#define NKRO_REPORT_BITS 30
static report_keyboard_t boot_report, *keyboard_report=&boot_report;
static report_nkro_t report={.report_id=REPORT_ID_NKRO}, *nkro_report=&report, wireless;
static uint8_t keyboard_protocol=1;
static struct {bool nkro;} keymap_config={true};
void nut_fill_boot_keys(void);
void send_keyboard_report(void);
void clear_keys_from_report(void);
uint8_t get_mods(void),get_weak_mods(void);
void set_mods(uint8_t),set_weak_mods(uint8_t),clear_mods(void),clear_weak_mods(void);
#define get_oneshot_mods() 0
#define set_oneshot_mods(m) ((void)(m))
#define clear_oneshot_mods()
#include "usb_paths.inc"

enum {HID_REQ_GetProtocol=3,HID_REQ_SetProtocol=11,KEYBOARD_INTERFACE=0};
static uint8_t control_reply;
static void usbSetupTransfer(USBDriver *usbp, uint8_t *data, size_t n, void *cb) {
    if(n) { assert(n==1); control_reply=*data; }
}
static bool control_request(unsigned request, uint16_t value) {
    USBDriver *usbp=&bus;
    struct request {unsigned wIndex; struct {uint16_t word;} wValue;} input={KEYBOARD_INTERFACE,{value}}, *setup=&input;
    switch(request) {
#include "protocol_requests.inc"
    }
    return false;
}

#define MATRIX_ROWS 6
#define MATRIX_COLS 15
#define NO_ACTION_ONESHOT
bool nut_macro_active(void);
void nut_macro_merge_nkro(report_nkro_t *report);
#define usbWakeupHost(driver) (++remote_wake)
#define pre_process_record_user(k,r) true
#define generate_tick_event()
#define matrix_scan_perf_task()
#define matrix_can_read() true
#define matrix_scan()
#define matrix_get_row(r) simulated[r]
#define matrix_print()
#define should_process_keypress() true
#define has_ghost_in_row(r,v) false
#define MAKE_KEYEVENT(r,c,p) c,p
#define switch_events(r,c,p)
void nut_macro_merge6(report_keyboard_t *);
#define dprintf(...) ((void)0)
static void host_keyboard_send(report_keyboard_t *p) {
    assert(transport==TRANSPORT_USB);
    send_keyboard(p);
}
typedef struct { struct { bool pressed; } event; } keyrecord_t;
typedef uint16_t matrix_row_t;
static struct {bool matrix;} debug_config;
static matrix_row_t simulated[6],matrix_previous[6];
static uint8_t real_mods,weak_mods;
static void host_nkro_send(report_nkro_t *p) {
    if(transport==TRANSPORT_USB) send_nkro(p);
    else wireless=*p;
}
static void action_exec(unsigned col,bool pressed);
enum { KC_NO=0, KC_A=4, KC_D=7, KC_G=10, KC_S=22, KC_W=26, KC_EXSEL=0xa4, KC_LEFT_CTRL=0xe0, KC_RIGHT_GUI=0xe7 };
static uint8_t mouse_physical, mouse_macro;
#define host_system_send(k) assert(!(k))
#define host_consumer_send(k) assert(!(k))
#define clear_keys clear_keys_from_report
#define add_key add_key_to_report
#define del_key del_key_from_report
enum { KC_C=6, KC_F=9, KC_H=11, KC_V=25, KC_X=27, KC_TAB=43, KC_ESCAPE=41, KC_GRAVE=53, KC_LEFT_ALT=0xe2, KC_LEFT_GUI=0xe3 };
#include "keys.inc"
void nut_chords_clear(void) { nut_chord_mask=0; }
nut_settings_t nut_settings=NUT_DEFAULTS;
#include "socd.inc"
#define IS_BASIC_KEYCODE(k) ((k)>=KC_A && (k)<=KC_EXSEL)
#define IS_MODIFIER_KEYCODE(k) ((k)>=KC_LEFT_CTRL && (k)<=KC_RIGHT_GUI)
#define IS_MOUSE_KEYCODE(k) ((void)(k),false)
#define IS_SYSTEM_KEYCODE(k) false
#define IS_CONSUMER_KEYCODE(k) false
#define nut_macro_media(k,d) assert(false)
#define nut_macro_mouse(k,d) assert(false)
#include "macro.inc"
static void action_exec(unsigned col,bool pressed) {
    keyrecord_t rec={{pressed}};
    pre_process_record_kb(0,&rec);
    if(!col) {
        if(pressed) register_mods(2);
        else unregister_mods(2);
    } else {
        if(pressed) add_key_to_report(KC_A);
        else del_key_from_report(KC_A);
        send_keyboard_report();
    }
}
static void scan(uint16_t row) { simulated[0]=row; matrix_task(); }
static usb_fs_report_t cache[REPORT_ID_COUNT+1];
static usb_fs_report_t *pages[REPORT_ID_COUNT+1];
// This QMK branch qualifies the callback's void return type with const.
static const void save_report(usb_fs_report_t **pages,const uint8_t *data,size_t len) {
    usb_shared_set_report(pages,data,len);
}
static const void reset_report(usb_fs_report_t **pages) {
    usb_shared_reset_report(pages);
}
static void setup(void) {
    static usb_report_storage_t shared;
    static _Alignas(size_t) uint8_t in[3][BQ_BUFFER_SIZE(8,32)], out[BQ_BUFFER_SIZE(4,32)];
    const unsigned num[]={3,1,2}, size[]={32,8,32}, depth[]={SHARED_IN_CAPACITY,KEYBOARD_IN_CAPACITY,RAW_IN_CAPACITY};
    usb_event_queue_init();
    for(unsigned i=0;i<3;i++){
        usb_endpoint_in_t *ep=&usb_endpoints_in[i];
        assert(depth[i]<=8);
        ep->config=(usb_endpoint_config_t){&bus,num[i],depth[i],size[i],in[i]};
        ep->ep_config.in_maxsize=size[i];
        ep->is_shared=(num[i]==2);
        usb_endpoint_in_init(ep);
        usb_endpoint_in_start(ep);
    }
    for(unsigned i=0;i<=REPORT_ID_COUNT;i++) pages[i]=&cache[i];
    shared.reports=pages;
    shared.set_report=save_report;
    shared.reset_report=reset_report;
    usb_endpoints_in[USB_ENDPOINT_IN_SHARED].report_storage=&shared;
    usb_endpoint_out_t *raw=&usb_endpoints_out[USB_ENDPOINT_OUT_RAW];
    raw->config=(usb_endpoint_config_t){&bus,2,4,32,out};
    usb_endpoint_out_init(raw);
    usb_endpoint_out_start(raw);
    bus.configuration=1;
    bus.state=USB_ACTIVE;
    bus.status=2;
    usb_event_cb(&bus, USB_EVENT_CONFIGURED);
    usb_event_queue_task();
    assert(nut_usb_report_ready());
}
static void ack(unsigned ep) {
    assert(usbGetTransmitStatusI(&bus,ep) && count[ep]<256);
    wire[ep][count[ep]++]=fifo[ep];
    bus.transmitting &= ~(1U<<ep);
    usb_endpoint_in_tx_complete_cb(&bus,ep);
}
static void drain(void) {
    usb_event_queue_task();
    while(bus.transmitting){
        for(unsigned ep=1;ep<=3;ep++) if(usbGetTransmitStatusI(&bus,ep)) ack(ep);
        usb_event_queue_task();
    }
    assert(!locked && !nut_usb.pending);
}
static void suspend_bus(void) {
    bus.state=USB_SUSPENDED;
    usb_event_cb(&bus,USB_EVENT_SUSPEND);
    bus.transmitting=bus.receiving=0;
    usb_event_queue_task();
    assert(!nut_usb_report_ready());
}
static void resume_bus(void) {
    bus.state=USB_ACTIVE;
    usb_event_cb(&bus,USB_EVENT_WAKEUP);
    usb_event_queue_task();
    assert(bus.receiving);
    drain();
}
static void test_burst(void) {
    for(unsigned i=0;i<8;i++) {
        scan((i&1)?0:2);
        assert(nut_usb_report_ready()==(i<6));
    }
    assert(bus.transmitting==(1U<<3) && !nut_usb.pending);
    drain();
    assert(count[3]==8);
    for(unsigned i=0;i<8;i++) {
        assert(wire[3][i].size==32 && wire[3][i].bytes[0]==REPORT_ID_NKRO);
        assert(wire[3][i].bytes[2]==((i&1)?0:0x10));
    }
    puts("8 immediate NKRO reports, four complete taps in order, macro headroom OK");
}
static void test_pressure(void) {
    unsigned k=count[3], b=count[1];
    report_keyboard_t boot={.mods=2};
    report_nkro_t nk={.report_id=REPORT_ID_NKRO, .bits={0x50}};
    report_extra_t system={REPORT_ID_SYSTEM,0x9b}, consumer={REPORT_ID_CONSUMER,0x29d};
    report_mouse_t mouse={.report_id=REPORT_ID_MOUSE,.buttons=1,.x=9,.h=-2};
    send_nkro(&nk); send_extra(&system); send_extra(&consumer); send_mouse(&mouse);
    for(unsigned i=0;i<4;i++) { nk.bits[0]=0x10+i; send_nkro(&nk); }
    for(unsigned i=0;i<8;i++) { boot.keys[0]=4+i; send_keyboard(&boot); }
    assert(nut_usb_active() && !nut_usb_report_ready() && !nut_usb.pending);
    // Host stays ACTIVE while not polling. No ACK and no RTOS sleep allowed.
    for(unsigned i=0;i<1000;i++) { nk.bits[0]=(uint8_t)i; send_nkro(&nk); usb_event_queue_task(); }
    boot=(report_keyboard_t){0}; send_keyboard(&boot);
    nk.bits[0]=0; send_nkro(&nk);
    system.usage=consumer.usage=0; send_extra(&system); send_extra(&consumer);
    mouse.buttons=0; send_mouse(&mouse);
    assert(nut_usb.pending && fifo[3].bytes[2]==0x50);
    drain();
    assert(nut_usb_report_ready() && count[3]==k+12 && count[1]==b+9);
    assert(wire[3][k].bytes[2]==0x50);
    assert(!memcmp(wire[1][b+8].bytes,&boot,sizeof(boot)));
    assert(!memcmp(wire[3][k+8].bytes,&nk,sizeof(nk)));
    assert(!memcmp(wire[3][k+9].bytes,&system,sizeof(system)));
    assert(!memcmp(wire[3][k+10].bytes,&consumer,sizeof(consumer)));
    assert(wire[3][k+11].bytes[0]==REPORT_ID_MOUSE && !wire[3][k+11].bytes[1]);
    assert(!wire[3][k+11].bytes[2] && !wire[3][k+11].bytes[5]);
    assert(!memcmp(cache[REPORT_ID_NKRO].data,&nk,sizeof(nk)));
    send_mouse(&mouse); drain();
    assert(wire[3][count[3]-1].bytes[2]==9 && !cache[REPORT_ID_MOUSE].data[2]);
    puts("1,000 stalled writes, original FIFO head intact, all five HID pages released, no wheel replay");
}
static void test_fairness(void) {
    // EP3 returns a single slot each frame. A sustained NKRO stream must
    // not keep an earlier media release waiting forever, or vice versa.
    report_nkro_t nk={.report_id=REPORT_ID_NKRO};
    report_extra_t consumer={REPORT_ID_CONSUMER,0xE9};
    send_extra(&consumer);
    for(unsigned i=0;i<7;i++) { nk.bits[0]=i+1; send_nkro(&nk); }
    consumer.usage=0;
    send_extra(&consumer);
    for(unsigned i=0;i<16;i++) {
        nk.bits[0]=i+8;
        send_nkro(&nk);
        ack(3);
        usb_event_queue_task();
    }
    assert(cache[REPORT_ID_CONSUMER].data[1]==0);
    nk.bits[0]=0; send_nkro(&nk); drain();
    puts("Shared HID releases make progress under a continuous NKRO backlog");
}
static void test_resume(void) {
    suspend_bus();
    assert(!nut_usb_active());
    scan(1);
    assert(remote_wake==1 && get_mods()==2 && !bus.transmitting);
    resume_bus();
    assert(restores==1 && cache[REPORT_ID_NKRO].data[1]==2);
    scan(3); drain();
    assert(cache[REPORT_ID_NKRO].data[1]==2 && cache[REPORT_ID_NKRO].data[2]==0x10);
    suspend_bus(); scan(0); scan(2); scan(0);
    report_extra_t power={REPORT_ID_SYSTEM,0x81};
    send_extra(&power);
    report_mouse_t mouse={.report_id=REPORT_ID_MOUSE,.buttons=1,.x=99};
    send_mouse(&mouse);
    unsigned start=count[3];
    resume_bus();
    for(unsigned i=start;i<count[3];i++) {
        assert(wire[3][i].bytes[0]);
        for(unsigned b=1;b<wire[3][i].size;b++) assert(!wire[3][i].bytes[b]);
    }
    // A pending wired key must not cross into wireless, or leak back later.
    suspend_bus(); scan(1);
    transport=TRANSPORT_WLS;
    unsigned old_restores=restores;
    resume_bus();
    assert(!nut_usb_report_ready());
    suspend_bus(); resume_bus();
    scan(3);
    assert(wireless.mods==2 && wireless.bits[0]==0x10);
    assert(restores==old_restores);
    scan(0); transport=TRANSPORT_USB;
    start=count[3];
    suspend_bus(); resume_bus();
    assert(start==count[3]);
    puts("Held Shift synchronized before A, short taps and Power suppressed, wireless Shift and macros preserved");
}
static void test_macro_disconnect(void) {
    const usbevent_t drops[]={USB_EVENT_SUSPEND,USB_EVENT_RESET,USB_EVENT_UNCONFIGURED};
    for(unsigned i=0;i<3;i++) {
        scan(1);
        playback.active=true;
        macro_edge(KC_LEFT_CTRL,true);
        drain();
        assert(nut_usb_active() && cache[REPORT_ID_NKRO].data[1]==3);
        if(drops[i]==USB_EVENT_SUSPEND) suspend_bus();
        else {
            bus.state=USB_READY; bus.configuration=0;
            bus.receiving=bus.transmitting=0;
            usb_event_cb(&bus,drops[i]);
            assert(nut_macro_active()); // no cancellation inside an IRQ
            usb_event_queue_task();
        }
        assert(!nut_usb_active() && !nut_macro_active() && get_mods()==2);
        if(drops[i]==USB_EVENT_SUSPEND) resume_bus();
        else {
            bus.state=USB_ACTIVE;
            assert(!nut_usb_active() && !nut_usb_report_ready());
            bus.configuration=1;
            usb_event_cb(&bus,USB_EVENT_CONFIGURED);
            drain();
        }
        assert(nut_usb_active() && cache[REPORT_ID_NKRO].data[1]==2);
        scan(0); drain();
    }
    transport=TRANSPORT_WLS;
    scan(1);
    playback.active=true;
    macro_edge(KC_LEFT_CTRL,true);
    suspend_bus(); resume_bus();
    assert(!nut_usb_active() && nut_macro_active() && wireless.mods==3);
    nut_macro_cancel();
    assert(wireless.mods==2);
    scan(0); transport=TRANSPORT_USB;
    puts("Suspend/reset/unconfigure cancel wired macro Ctrl only, real Shift and background wireless playback survive");
}
static void raw_request(uint8_t id) {
    assert(bus.receiving);
    bus.receiving=0; memset(bus.rx,id,RAW_EPSIZE);
    usb_endpoint_out_rx_complete_cb(&bus,2);
}
static void test_raw(void) {
    for(unsigned i=0;i<4;i++) raw_request(i+1);
    for(unsigned i=0;i<4;i++) { raw_hid_task(); assert(raw_requests==i+1); }
    raw_request(5); raw_hid_task();
    assert(raw_requests==4 && nut_usb_report_ready());
    ack(2); raw_hid_task(); drain();
    assert(raw_requests==5 && count[2]==5);
    for(unsigned i=0;i<5;i++) assert(wire[2][i].bytes[0]==i+1);
    puts("Raw HID backpressure, one request per scan and ordered replies after resume OK");
}
static void set_protocol(uint8_t protocol) {
    assert(control_request(HID_REQ_SetProtocol,protocol));
    drain();
    assert(keyboard_protocol==protocol);
}
static void test_boot_subsets(void) {
    for(unsigned mask=0;mask<128;mask++) {
        memset(count,0,sizeof(count)); // simulated host history, after drain
        for(unsigned k=KC_A;k<=KC_G;k++) add_key(k);
        send_keyboard_report(); drain();
        set_protocol(0);
        assert(!memcmp(wire[1][0].bytes,(uint8_t[]){0,0,4,5,6,7,8,9},8));
        assert(!memcmp(cache[REPORT_ID_NKRO].data,&(report_nkro_t){.report_id=REPORT_ID_NKRO},sizeof(report)));
        for(unsigned k=KC_A;k<=KC_G;k++) {
            if(mask & (1U<<(k-KC_A))) continue;
            del_key(k);
            send_keyboard_report(); drain();
        }
        unsigned visible=0;
        for(unsigned i=0;i<KEYBOARD_REPORT_KEYS;i++) {
            uint8_t key=keyboard_report->keys[i];
            if(!key) continue;
            assert(key>=KC_A && key<=KC_G);
            assert(!(visible & (1U<<(key-KC_A))));
            visible|=1U<<(key-KC_A);
        }
        assert(visible==(mask==127 ? 63 : mask));
        set_protocol(1);
        assert(!memcmp(wire[1][count[1]-1].bytes,&(report_keyboard_t){0},sizeof(boot_report)));
        report_nkro_t expected={.report_id=REPORT_ID_NKRO,.bits={(uint8_t)(mask<<4),mask>>4}};
        assert(!memcmp(&report,&expected,sizeof(report)));
        assert(!memcmp(wire[3][count[3]-1].bytes,&expected,sizeof(report)));
        assert(!memcmp(cache[REPORT_ID_NKRO].data,&expected,sizeof(report)));
        unsigned boot=count[1],nk=count[3];
        send_keyboard_report(); set_protocol(1);
        assert(count[1]==boot && count[3]==nk);
        clear_keys(); send_keyboard_report(); drain();
    }
    puts("All 128 A-G subsets survived Boot, both old pages released and duplicate reports suppressed");
}
static void test_boot_edges(void) {
    scan(1); // physical Shift
    for(unsigned k=KC_A;k<KC_G;k++) add_key(k);
    send_keyboard_report(); drain();
    set_protocol(0);
    unsigned boot=count[1];
    add_key(KC_G); add_key(KC_EXSEL);
    send_keyboard_report(); drain();
    assert(count[1]==boot && is_key_pressed(KC_G) && is_key_pressed(KC_EXSEL));
    del_key(KC_A); send_keyboard_report(); drain();
    assert(keyboard_report->keys[0]==KC_G && keyboard_report->keys[1]==KC_A+1);
    // A lower usage cannot evict an already visible key, even on re-press.
    add_key(KC_A); send_keyboard_report(); drain();
    assert(count[1]==boot+1 && keyboard_report->keys[0]==KC_G);
    playback.active=true;
    macro_edge(KC_LEFT_CTRL,true);
    macro_edge(KC_W,true); drain();
    set_protocol(1);
    assert(!playback.active && cache[REPORT_ID_NKRO].data[1]==2);
    assert(cache[REPORT_ID_NKRO].data[2]==0xf0 && cache[REPORT_ID_NKRO].data[3]==7);
    assert(cache[REPORT_ID_NKRO].data[2+KC_EXSEL/8]==(1U<<(KC_EXSEL%8)));
    assert(!is_key_pressed(KC_W));
    set_protocol(0);
    clear_keyboard(); drain();
    assert(!has_anykey() && get_first_key()==KC_NO && !keyboard_report->mods);
    set_protocol(1);
    assert(!memcmp(cache[REPORT_ID_NKRO].data,&(report_nkro_t){.report_id=REPORT_ID_NKRO},sizeof(report)));
    scan(0); drain();

    nut_settings.socd=true;
    for(unsigned k=KC_A;k<KC_G;k++) add_key(k);
    assert(nut_direction(KC_W,true)); drain();
    set_protocol(0);
    assert(nut_direction(KC_S,true)); drain();
    set_protocol(1);
    assert(cache[REPORT_ID_NKRO].data[2+KC_S/8]==(1U<<(KC_S%8)) && !is_key_pressed(KC_W));
    set_protocol(0);
    assert(nut_direction(KC_S,false)); drain();
    set_protocol(1);
    assert(cache[REPORT_ID_NKRO].data[2+KC_W/8]==(1U<<(KC_W%8)) && !is_key_pressed(KC_S));
    assert(nut_direction(KC_W,false));
    nut_settings.socd=false;
    clear_keyboard(); drain();
    puts("Boot-only new keys, slot stability, Shift, macro cancellation, forced clear and SOCD handover OK");
}
static void test_protocol(void) {
    transport=TRANSPORT_WLS;
    scan(2);
    assert(wireless.bits[0]==0x10);
    assert(control_request(HID_REQ_SetProtocol,0));
    assert(control_request(HID_REQ_GetProtocol,0) && control_reply==0);
    usb_event_queue_task();
    assert(keyboard_protocol==1);
    scan(0);
    assert(!wireless.bits[0] && !nkro_report->bits[0]);
    assert(!control_request(HID_REQ_SetProtocol,2));
    assert(control_request(HID_REQ_SetProtocol,1));
    transport=TRANSPORT_USB;
    scan(3);
    playback.active=true;
    macro_edge(KC_LEFT_CTRL,true);
    drain();
    for(unsigned i=0;i<3;i++) {
        assert(control_request(HID_REQ_SetProtocol,0));
        assert(keyboard_protocol==1 && (!i ? playback.active : !playback.active));
        drain();
        assert(!keyboard_protocol && !playback.active && nkro_report->bits[0]==0x10);
        assert(!cache[REPORT_ID_NKRO].data[1] && !cache[REPORT_ID_NKRO].data[2]);
        assert(wire[1][count[1]-1].bytes[0]==2 && wire[1][count[1]-1].bytes[2]==KC_A);
        assert(control_request(HID_REQ_SetProtocol,1));
        drain();
        assert(keyboard_protocol && !keyboard_report->keys[0]);
        assert(!wire[1][count[1]-1].bytes[0] && !wire[1][count[1]-1].bytes[2]);
        assert(cache[REPORT_ID_NKRO].data[1]==2 && cache[REPORT_ID_NKRO].data[2]==0x10);
    }
    scan(0); drain();
    assert(!cache[REPORT_ID_NKRO].data[1] && !cache[REPORT_ID_NKRO].data[2]);
    // An old protocol page must be empty even with an active shortcut.
    nut_chord_mask = 1u << 1; // Ctrl+C
    send_keyboard_report(); drain();
    set_protocol(0);
    assert(!cache[REPORT_ID_NKRO].data[1] && !cache[REPORT_ID_NKRO].data[2]);
    assert(wire[1][count[1]-1].bytes[0]==1 && wire[1][count[1]-1].bytes[2]==KC_C);
    set_protocol(1);
    assert(!memcmp(wire[1][count[1]-1].bytes,&(report_keyboard_t){0},sizeof(boot_report)));
    assert(cache[REPORT_ID_NKRO].data[1]==1 && cache[REPORT_ID_NKRO].data[2]==(1u<<KC_C));
    clear_keyboard(); drain(); assert(!nut_chord_mask && !cache[REPORT_ID_NKRO].data[1]);
    puts("V12 USB chord release and protocol handoff OK");
    test_boot_subsets();
    test_boot_edges();
    // Boot admits six ordinary keys. A released seventh must not reappear.
    for(unsigned k=4;k<=10;k++) add_key_to_report(k);
    send_keyboard_report(); drain();
    assert(control_request(HID_REQ_SetProtocol,0));
    drain();
    for(unsigned i=0;i<6;i++) assert(keyboard_report->keys[i]==4+i);
    for(unsigned k=4;k<=10;k++) del_key_from_report(k);
    send_keyboard_report(); drain();
    assert(control_request(HID_REQ_SetProtocol,1));
    drain();
    assert(!nkro_report->bits[0] && !nkro_report->bits[1]);
    // With NKRO disabled both protocols already use EP1, including releases.
    keymap_config.nkro=false;
    scan(3); drain();
    assert(control_request(HID_REQ_SetProtocol,0));
    drain();
    assert(!keyboard_protocol && keyboard_report->mods==2 && keyboard_report->keys[0]==KC_A);
    scan(0); drain();
    assert(!keyboard_report->mods && !keyboard_report->keys[0]);
    keymap_config.nkro=true;
    bus.state=USB_READY; bus.configuration=0; bus.receiving=0;
    usb_event_cb(&bus,USB_EVENT_RESET);
    assert(control_request(HID_REQ_GetProtocol,0) && control_reply==1);
    drain();
    assert(keyboard_protocol==1);
    puts("Background Boot request isolated, Shift+A converted three times, old pages released, reset defaults restored");
}
int main(void) {
    setup(); test_burst(); test_pressure(); test_fairness(); test_resume(); test_macro_disconnect(); test_raw(); test_protocol();
}
