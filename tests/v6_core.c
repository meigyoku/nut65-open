// SPDX-License-Identifier: GPL-2.0-or-later
#include "radio.inc"
#include "keycodes.h"
#include "send_string/send_string_keycodes.h"
#include "wear_leveling.h"
#include "wear_leveling_internal.h"
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define XXXXXXX KC_NO
#include "tables.inc"

static uint8_t backing[8192];
static unsigned writes, erases, cancel_reset;
static uint32_t bad_read = UINT32_MAX;
static bool fail;
bool backing_store_init(void) { return true; }
bool backing_store_lock(void) { return true; }
bool backing_store_unlock(void) { return true; }
bool backing_store_erase(void) { ++erases; memset(backing,0,sizeof backing); return true; }
bool backing_store_write(uint32_t a, uint64_t v) {
    assert(a+8<=sizeof backing); ++writes;
    if (fail) return false;
    memcpy(backing+a,&v,8); return true;
}
bool backing_store_read(uint32_t a, uint64_t *v) {
    if (a==bad_read) return false;
    assert(a+8<=sizeof backing);
    memcpy(v,backing+a,8); return true;
}
static uint8_t eeprom_read_byte(const uint8_t *addr) {
    uint8_t v;
    assert(wear_leveling_read((uintptr_t)addr,&v,1)!=WEAR_LEVELING_FAILED);
    return v;
}
#define DYNAMIC_KEYMAP_MACRO_COUNT 32
#define DYNAMIC_KEYMAP_MACRO_EEPROM_SIZE 2382
#define DYNAMIC_KEYMAP_MACRO_EEPROM_ADDR 1714

static report_keyboard_t physical6, usb6, *keyboard_report=&physical6;
static report_nkro_t physical, usb, *nkro_report=&physical;
static bool use6, ready=true;
static uint8_t mods;
static unsigned edges, media, mouse;
#define get_mods_for_report() mods
static void host_keyboard_send(report_keyboard_t *p) { ++edges; usb6=*p; }
static void host_nkro_send(report_nkro_t *p) {
    ++edges;
    if (wls_devs==DEVS_USB) usb=*p;
    else wireless_send_nkro(p);
}
static void nut_mouse_send(uint8_t code, bool down) { mouse=down?code:0; }
#include "reports.inc"
void send_keyboard_report(void) { if(use6) send_6kro_report(); else send_nkro_report(); }
bool nut_usb_report_ready(void) { return ready; }
static bool active=true;
bool nut_usb_active(void) { return active; }
void nut_cancel_reset(void) { ++cancel_reset; }
bool nut_macro_media(uint8_t code, bool down) { media=down?code:0; return true; }
static bool raw_from_module;
enum {RAW_EPSIZE=32, USB_ACTIVE=1, USB_ENDPOINT_IN_RAW, id_dynamic_keymap_set_keycode=5,
      id_dynamic_keymap_reset=6, id_dynamic_keymap_get_buffer=18,
      id_dynamic_keymap_set_buffer, id_dynamic_keymap_macro_get_buffer=14, id_dynamic_keymap_macro_set_buffer,
      id_eeprom_reset=10, id_unhandled=255};
static struct {int state;} USB_DRIVER={USB_ACTIVE};
static uint8_t reply[32];
#define send_report(id,data,n) memcpy(reply,data,n)
#define hs_rgb_blink_set_timer(t) ((void)0)
#define hs_reset_settings() assert(0)
bool nut_command(uint8_t *p, uint8_t n) { return false; }
#include "storage.inc"

static void play(uint8_t *data, unsigned length) {
    assert(!nut_macro_active() && length<=2382 && data[length-1]==0);
    dynamic_keymap_macro_set_buffer(0,length,data);
    dynamic_keymap_macro_send(0);
    assert(nut_macro_active());
}
static void step(void) { ++ms; nut_macro_task(); }
static void finish(void) {
    unsigned budget=12000;
    while(nut_macro_active()){ assert(budget--); step(); }
}
static void wireless(void) {
    const uint8_t slots[]={DEVS_2G4,DEVS_BT1,DEVS_BT2,DEVS_BT3};
    uint8_t buf[121]; memset(buf,'a',120); buf[120]=0;
    for(unsigned i=0;i<4;++i){
        tx=ack=ms=0;
        wireless_init(); wls_devs=slots[i]; *md_getp_state()=MD_STATE_CONNECTED;
        nut_radio_reset(); drain(); tx=0;
        play(buf,sizeof buf);
        unsigned scans=0;
        while(nut_macro_active()){
            assert(++scans<5000);
            tick(); step();
        }
        drain();
        assert(tx==240 && !md_diag.tx_dropped);
        for (unsigned j=0;j<tx;j++) assert(log_tx[j][0]==0xa1 && log_tx[j][3]==((j&1)?0:KC_A));
        printf("Model %d slot %u, 120/120 macro taps, 240 ordered UART reports with ACK, 0 drops\n",NUT_MODEL,slots[i]);
    }
    uint8_t hold[]={1,2,KC_LEFT_SHIFT,1,4,'9','9','9','9','|',0};
    play(hold,sizeof hold); step(); drain();
    wireless_devs_change(wls_devs,DEVS_2G4,false);
    assert(!nut_macro_active());
    drain();
}
static void overlap(void) {
    wls_devs=DEVS_USB; transport=TRANSPORT_USB;
    uint8_t text[]="A";
    play(text,sizeof text);
    unsigned n=edges;
    step(); assert(usb.mods==2 && !usb.bits[0]);
    step(); assert(usb.mods==2 && usb.bits[0]==16);
    step(); assert(usb.mods==2 && !usb.bits[0]);
    step(); assert(!usb.mods && !usb.bits[0]);
    finish(); assert(edges==n+4);
    uint8_t chord[]={1,2,KC_LCTL,1,1,KC_C,1,3,KC_LCTL,1,4,'9','9','9','9','|',0};
    mods=1; send_keyboard_report();
    ms=UINT32_MAX-15; play(chord,sizeof chord);
    for(unsigned i=0;i<5;i++) step();
    assert(nut_macro_active() && usb.mods==1 && mods==1);
    const uint32_t start=ms;
    for(unsigned i=0;i<9998;i++){
        if(i<2){physical.bits[0]=i?0:16; send_keyboard_report(); assert(usb.bits[0]==physical.bits[0]);}
        step();
    }
    assert(nut_macro_active() && ms-start==9998);
    step(); assert(!nut_macro_active() && mods==1 && usb.mods==1);
    mods=0;send_keyboard_report();
    uint8_t hold[]={1,2,KC_LCTL,1,2,KC_A,1,4,'5','0','|',0};
    play(hold,sizeof hold); step();step();
    mods=1;physical.bits[0]=16;send_keyboard_report();finish();
    assert(usb.mods==1 && usb.bits[0]==16);
    mods=0;physical.bits[0]=0;send_keyboard_report();
    use6=true;physical6.keys[3]=KC_B;
    play(hold,sizeof hold);step();step();
    assert(usb6.keys[0]==KC_A && usb6.keys[3]==KC_B && usb6.mods==1);
    finish(); assert(usb6.keys[3]==KC_B && !usb6.keys[0] && !usb6.mods);
    use6=false;
    uint8_t aux[]={1,2,KC_VOLU,1,2,QK_MOUSE_BUTTON_1,0};
    register_mouse(QK_MOUSE_BUTTON_1,true); play(aux,sizeof aux); finish();
    assert(!media && mouse==QK_MOUSE_BUTTON_1);
    register_mouse(QK_MOUSE_BUTTON_1,false); assert(!mouse);
    puts("  Nonblocking 9999ms, wrap, physical Ctrl/key ownership, uppercase, 6KRO, mouse, media and slot cancellation OK");
}
static void boundaries(void) {
    uint8_t block[]={1,2,KC_LCTL,1,1,KC_A,0};
    active=false;
    dynamic_keymap_macro_send(0);
    assert(!nut_macro_active());
    active=true;play(block,sizeof block);step();active=false;step();
    assert(!nut_macro_active() && !usb.mods);
    active=true;
    play(block,sizeof block); step(); assert(usb.mods==1);
    ready=false; for(unsigned i=0;i<500;i++) step();
    assert(nut_macro_active() && playback.cursor==3);
    step(); assert(!nut_macro_active() && !usb.mods);
    ready=true;
    play(block,sizeof block);step();uint8_t sentinel=255;
    dynamic_keymap_macro_set_buffer(2381,1,&sentinel);
    assert(!nut_macro_active() && !usb.mods);
    dynamic_keymap_macro_send(0);assert(!nut_macro_active());
    dynamic_keymap_macro_reset();
    uint8_t bad[]={1,2,KC_LCTL,1,4,'9','9','9','9','9','|',0};
    play(bad,sizeof bad);finish();assert(!usb.mods);
    static uint8_t last[2382];
    memset(last,'a',sizeof last);memset(last+2349,0,31);last[2381]=0;
    dynamic_keymap_macro_set_buffer(0,sizeof last,last);
    dynamic_keymap_macro_send(31);step();
    assert(playback.cursor==32 && nut_macro_active());
    const unsigned n=edges;
    finish();assert(edges==n+2);
    dynamic_keymap_macro_reset();
    uint8_t f[32]={0};const uint8_t ops[]={14,15,18,19};
    cancel_reset=0;
    for(unsigned i=0;i<4;i++){
        f[0]=ops[i];f[3]=28;assert(!via_command_kb(f,sizeof f));
        f[3]=29;assert(via_command_kb(f,sizeof f) && reply[0]==255);
    }
    assert(cancel_reset==2);
    puts("  Suspend, backpressure timeout, incomplete upload, corrupt macro, end-of-buffer and VIA chunk bounds OK");
}
static void storage(void) {
    uint8_t buf[28];memset(buf,'7',sizeof buf);
    unsigned n=writes;dynamic_keymap_macro_set_buffer(0,sizeof buf,buf);
    assert(writes==n+6);n=writes;
    dynamic_keymap_macro_set_buffer(0,sizeof buf,buf);assert(writes==n);
    buf[2]='8';buf[27]='9';dynamic_keymap_macro_set_buffer(0,sizeof buf,buf);
    assert(writes==n+2);assert(wear_leveling_init()!=WEAR_LEVELING_FAILED);
    for(unsigned i=0;i<sizeof buf;++i)assert(macro_at(i)==buf[i]);
    fail=true;buf[0]='x';dynamic_keymap_macro_set_buffer(0,1,buf);
    assert(nut_storage_fault);n=writes;
    uint8_t f[32]={15};assert(via_command_kb(f,32));
    assert(!memcmp(reply,"\xffN6W",4));
    dynamic_keymap_macro_set_buffer(1,1,buf);assert(n==writes);
    fail=false;eeprom_driver_init();assert(!nut_storage_fault);
    assert(macro_at(0)=='7');
    unsigned saved=erases;
    const uint32_t addresses[]={0,4096,4104};
    for(unsigned i=0;i<3;i++){
        bad_read=addresses[i];eeprom_driver_init();
        assert(nut_storage_fault);
        eeprom_driver_erase();
        dynamic_keymap_macro_set_buffer(0,1,buf);
        assert(macro_at(0)=='x' && writes==n && saved==erases);
        bad_read=UINT32_MAX;eeprom_driver_init();
        assert(!nut_storage_fault && macro_at(0)=='7');
    }
    uint8_t log_byte=backing[4104];
    backing[4104]=7<<3; // invalid 7-byte length in a five-byte journal field
    eeprom_driver_init();assert(nut_storage_fault && erases==saved);
    backing[4104]=log_byte;
    backing[4096]^=1;
    eeprom_driver_init();assert(nut_storage_fault && erases==saved);
    backing[4096]^=1;
    eeprom_driver_init();assert(!nut_storage_fault && macro_at(0)=='7');
    puts("  28 changed bytes -> 6 journal entries, sparse change -> 2, unchanged -> 0, power cycle and write fault OK");
}
int main(void) {
    assert(wear_leveling_init()!=WEAR_LEVELING_FAILED);
    wireless();overlap();boundaries();storage();
}
