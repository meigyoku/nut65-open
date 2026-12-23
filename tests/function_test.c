// SPDX-License-Identifier: GPL-2.0-or-later
// Exercise press-time routing, independent Windows/Mac locks and migration.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../firmware/nut.h"

#define MATRIX_ROWS 6
#define MATRIX_COLS 15
typedef struct { uint8_t col,row; } keypos_t;
typedef struct { struct { keypos_t key; bool pressed; } event; } keyrecord_t;
enum { KC_CUT=123,KC_COPY,KC_PASTE,KC_FIND,HS_RWCK=0x7e1a,HS_YYIN,HS_DESK,QK_GESC=0x7c16 };
#define MOD_MASK_SHIFT 0x22
#define MOD_MASK_GUI 0x88
#define get_mods() 0
uint16_t nut_chord_mask;
static void send_keyboard_report(void) {assert(false);}
enum { _BL, _FL, _MBL, _MFL, DEVS_USB=0, DEVS_2G4=6, MD_STATE_CONNECTED=1 };
enum { KC_1=30, KC_0=39, KC_MINS=45, KC_EQL=46, KC_F1=58, KC_F6=63, KC_F11=68, KC_F12=69,
       KC_MYCM=0xb3, KC_WHOM=0xb5, KC_MAIL=0xb1, KC_CALC=0xb2, KC_MSEL=0xaf, KC_MSTP=0xad,
       KC_MPRV=0xac, KC_MPLY=0xae, KC_MNXT=0xab, KC_MUTE=0xa8, KC_VOLD=0xaa, KC_VOLU=0xa9 };
enum { MAC_SPOT=0x7e16, MAC_GLOBE, MAC_DICT, MAC_FOCUS, MAC_SIRI=0x7e1e, MAC_MCTL };
enum { AC_SEARCH=0x221, AC_NEXT_KEYBOARD_LAYOUT_SELECT=0x29d, AC_DESKTOP_SHOW_ALL_WINDOWS=0x29f };
static const uint16_t apple[12]={0xbe,0xbd,MAC_MCTL,MAC_SPOT,MAC_DICT,MAC_FOCUS,0xac,0xae,0xab,0xa8,0xaa,0xa9};
static const uint16_t win[12]={0xb3,0xb5,0xb1,0xb2,0xaf,0xad,0xac,0xae,0xab,0xa8,0xaa,0xa9};
static const uint8_t numbers[12]={30,31,32,33,34,35,36,37,38,39,45,46};
static const uint16_t usages[4]={0x29f,0x221,0xd8,0x9b};
static uint16_t stored[12],output;
static uint8_t lock_byte,source,dev,link=MD_STATE_CONNECTED;
static bool mac;
static unsigned writes,win_saves;
void nut_radio_request(void) { assert(false); } // Good links never trigger recovery.
static struct { bool hs_cut_f_layer; } confinfo;
#define NUT_FN_ADDR (&lock_byte)
#define eeprom_read_byte(ptr) (*(ptr))
#define eeprom_update_byte(ptr,v) (*(ptr)=(v))
#define eeconfig_confinfo_update() (++win_saves)
#define keymap_is_mac_system() mac
#define read_source_layers_cache(p) source
#define wireless_get_current_devs() dev
#define md_getp_state() (&link)
static unsigned idx(uint8_t l,uint8_t r,uint8_t c) {
    assert(l==3 && !r && c>0 && c<=12); return c-1;
}
static uint16_t keycode_at_keymap_location_raw(uint8_t l,uint8_t r,uint8_t c) {
    assert(!r && c>0 && c<=12);
    if(l==_BL) return numbers[c-1];
    if(l==_FL) return KC_F1+c-1;
    return apple[idx(l,r,c)];
}
static uint16_t dynamic_keymap_get_keycode(uint8_t l,uint8_t r,uint8_t c) {return stored[idx(l,r,c)];}
static void dynamic_keymap_set_keycode(uint8_t l,uint8_t r,uint8_t c,uint16_t v) {
    stored[idx(l,r,c)]=v; ++writes;
}
static void register_code(uint8_t c) {assert(!output); output=c;}
static void unregister_code(uint8_t c) {assert(output==c); output=0;}
static void host_system_send(uint16_t c) {assert(dev==DEVS_USB && (!c || c==0x9b)); output=c;}
static void host_consumer_send(uint16_t c) {output=c;}
#define host_last_system_usage() output
#define host_last_consumer_usage() output
#define IS_SYSTEM_KEYCODE(c) ((c)>=0xa5 && (c)<=0xa7)
#define IS_CONSUMER_KEYCODE(c) ((c)>=0xa8 && (c)<=0xc0)
#define KEYCODE2CONSUMER(c) (c)
#define KEYCODE2SYSTEM(c) ((c)-0xa5+0x81)
#include "../firmware/nut_apple.inc"
#include "../firmware/nut_function.inc"

static void check_press(int i,uint16_t raw,uint16_t expected) {
    keyrecord_t rec={.event={{i+1,0},true}};
    bool used=nut_row_press(raw,&rec);
    // Unchanged keys fall through to the board's media handler or QMK.
    if (!used && expected && !nut_media_key(raw,true,rec.event.key)) register_code(raw);
    assert(output==expected);
    nut_toggle_fn_lock();
    uint8_t old=source;
    source=_BL;
    rec.event.pressed=false;
    assert(nut_row_release(&rec)==used);
    if (!used && expected && !nut_media_key(raw,false,rec.event.key)) unregister_code(raw);
    assert(!output);
    assert(!nut_row_release(&rec));
    source=old;
    nut_toggle_fn_lock();
}
int main(void) {
    for(int i=0;i<12;i++) stored[i]=KC_F1+i;
    stored[3]=4; stored[4]=1; stored[5]=0;
    lock_byte=0xff;
    nut_row_init();
    assert(!nut_mac_lock && writes==9 && stored[3]==4 && stored[4]==1 && stored[5]==0);
    for (int i=0;i<12;i++) if (i<3 || i>5) assert(stored[i]==apple[i]);
    stored[0]=KC_F1;
    nut_row_init(); assert(writes==9 && stored[0]==KC_F1);
    mac=true; source=_MFL;
    for(int lock=0;lock<=1;lock++) {
        for(int i=0;i<12;i++) {
            dev=DEVS_USB;
            uint16_t action=i>=2 && i<=5 ? usages[i-2] : apple[i];
            check_press(i,apple[i],lock ? KC_F1+i : action);
            check_press(i,numbers[i],0);
            check_press(i,4,0);
            check_press(i,KC_F1+i,0);
            source=_MBL;
            check_press(i,apple[i],0);
            source=_MFL;
        }
        for (dev=1;dev<=DEVS_2G4;dev++) {
            if (dev==4 || dev==5) continue;
            check_press(5,MAC_FOCUS,KC_F6);
            check_press(3,MAC_SPOT,lock ? KC_F1+3 : AC_SEARCH);
        }
        nut_toggle_fn_lock();
        nut_mac_lock=false;
        nut_row_init();
        assert(nut_mac_lock==!lock && !confinfo.hs_cut_f_layer && !win_saves);
    }
    mac=false; dev=DEVS_USB; source=_FL;
    for (int lock=0;lock<=1;lock++) {
        for (int i=0;i<12;i++) {
            source=_BL;
            check_press(i,numbers[i],lock ? KC_F1+i : numbers[i]);
            source=_FL;
            check_press(i,KC_F1+i,lock ? win[i] : KC_F1+i);
            if (lock) {
                keyrecord_t custom={.event={{5,3},true}};
                source=4;
                assert(!nut_row_press(KC_1,&custom));
                assert(!nut_row_press(KC_F1,&custom));
                for (source=0;source<5;source++) {
                    keyrecord_t misplaced={.event={{i+1,0},true}};
                    assert(!nut_row_press(KC_1,&custom));
                    assert(!nut_row_press(KC_F1,&custom));
                    if (source!=_FL) assert(!nut_row_press(KC_F1+i,&misplaced));
                    if (source!=_BL) assert(!nut_row_press(numbers[i],&misplaced));
                    assert(!nut_row_press(KC_F1+(i+1)%12,&misplaced));
                    assert(!nut_row_press(numbers[(i+1)%12],&misplaced));
                }
            }
        }
        nut_toggle_fn_lock();
        assert(confinfo.hs_cut_f_layer==!lock && !nut_mac_lock);
    }
    keyrecord_t dummy={.event={{1,2},true}};
    assert(!nut_chord_press(KC_1,&dummy));
    nut_chords_clear();
    assert(win_saves && !output);
    nut_apple_release();
    printf("Board %d: per-position V4 migration, Mac + Windows Fn Lock, Fn-up first, USB Focus, wireless F6 and VIA overrides OK\n",NUT_MODEL);
}
