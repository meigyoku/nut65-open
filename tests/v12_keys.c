// SPDX-License-Identifier: GPL-2.0-or-later
#include "board-setup.inc"
typedef struct { uint8_t col,row; } keypos_t;
typedef struct { struct { keypos_t key; bool pressed; } event; } keyrecord_t;
enum { _BL=0, _FL=1, _MBL=2, _MFL=3, DEVS_USB=0, MD_STATE_CONNECTED=2,
       KC_1=30, KC_0=39, KC_MINS=45, KC_EQL=46, KC_F1=58, KC_F6=63, KC_F11=68, KC_F12=69,
       KC_MYCM=0xb3, KC_WHOM=0xb5, KC_MAIL=0xb1, KC_CALC=0xb2, KC_MSEL=0xaf, KC_MSTP=0xad,
       KC_MPRV=0xac, KC_MPLY=0xae, KC_MNXT=0xab, KC_MUTE=0xa8, KC_VOLD=0xaa, KC_VOLU=0xa9,
       KC_X=27, KC_C=6, KC_V=25, KC_F=9, KC_TAB=43, KC_H=11, KC_SPC=44,
       QK_GESC=0x7c16, KC_ESCAPE=41, KC_GRAVE=53, MOD_MASK_SHIFT=0x22, MOD_MASK_GUI=0x88,
       KC_LEFT_CTRL=224, KC_LEFT_ALT=226, KC_LEFT_GUI=227, KC_LCTL=224, KC_LALT=226, KC_LCMD=227,
       KC_CUT=123, KC_COPY, KC_PASTE, KC_FIND, HS_RWCK=0x7e1a, HS_YYIN, HS_DESK,
       RP_END=0x7e12, RP_P0, RP_P1, RP_P2, RGB_MOD=0x7821, MAC_FOCUS=0x7e19 };
static bool no_record_fg, hs_frequency_test, test_white_light_flag, mac, nkro;
static uint8_t link=MD_STATE_CONNECTED, mods, macro_mods;
static report_nkro_t real_nkro, emitted_nkro, *nkro_report=&real_nkro;
static report_keyboard_t real_boot, emitted_boot, *keyboard_report=&real_boot;
#define NKRO_ENABLE
#define get_mods() mods
#define get_mods_for_report() mods
#define host_keyboard_send(p) (emitted_boot=*(p))
#define host_nkro_send(p) (emitted_nkro=*(p))
bool nut_macro_active(void) {return !!macro_mods;}
void nut_macro_merge6(report_keyboard_t *r){r->mods|=macro_mods;}
void nut_macro_merge_nkro(report_nkro_t *r){r->mods|=macro_mods;}
#include "chords.inc"
static void send_keyboard_report(void){++reports; if(nkro)send_nkro_report();else send_6kro_report();}
static void raw(uint8_t key,bool down) {
    if (key>=224) {
        if (down) mods|=1u<<(key-224); else mods&=~(1u<<(key-224));
    } else {
        if (down) real_nkro.bits[key/8]|=1u<<(key%8); else real_nkro.bits[key/8]&=~(1u<<(key%8));
        uint8_t *slot=memchr(real_boot.keys,key,sizeof(real_boot.keys));
        if (down && !slot) slot=memchr(real_boot.keys,0,sizeof(real_boot.keys));
        if (slot) *slot=down?key:0;
    }
    send_keyboard_report();
}
#define register_code(c) raw(c,true)
#define unregister_code(c) raw(c,false)
#define register_code16(c) raw(c,true)
#define unregister_code16(c) raw(c,false)
#define keymap_is_mac_system() mac
#define md_getp_state() (&link)
#define wireless_get_current_devs() DEVS_USB
#define read_source_layers_cache(p) 0
#define keycode_at_keymap_location_raw(l,r,c) 0
#define dynamic_keymap_get_keycode(l,r,c) 0
#define dynamic_keymap_set_keycode(l,r,c,v) ((void)0)
#define eeprom_read_byte(ptr) (*(ptr))
#define nut_media_key(c,d,p) false
#define hs_rgb_blink_set_timer(t) ((void)0)
#define MO(l) (0x5220+(l))
#define IS_QK_MOMENTARY(k) ((k)>=0x5220 && (k)<0x5240)
#define rgbrec_register_record(k,r) ((void)0)
#define nut_observe(k,r) ((void)0)
#define rgb_matrix_set_color_all(...) ((void)0)
static void nut_report_power(uint8_t *p) {}
#include "nut_function.inc"
#include "filters.inc"
static bool edge(uint16_t code, uint8_t col, bool pressed) {
    keyrecord_t rec={.event={{col,2},pressed}};
    return process_record_kb(code,&rec);
}
static bool held(uint8_t key) {
    if(nkro) return (emitted_nkro.bits[key/8]>>(key%8))&1;
    return memchr(emitted_boot.keys,key,6)!=NULL;
}
static uint8_t sent_mods(void) {return nkro?emitted_nkro.mods:emitted_boot.mods;}
static void test_record(void) {
    for(int socd=0;socd<2;socd++) {
        nut_reset_keys(); nut_settings.socd=socd;
        assert(edge(KC_A,1,true)==!socd);
        recording=true;
        assert(edge(KC_A,1,false)==!socd);
        recording=false;
        assert(!axes[1].active && !axes[1].held[0] && !keys[KC_A]);
        uint8_t req[32]={0xda,'N','6','5',NUT_VERSION,NUT_MODEL,NUT_WRITE,1,0,0,40,40,!socd,0,0,4,13,0,255,96,135,0,0,30,10,15,15};
        assert(nut_command(req,32) && req[9]==NUT_OK);
        nut_settings.socd=socd;
        // A duplicate mapping used to paint a key must not release the original.
        assert(edge(KC_D,1,true)==!socd);
        recording=true; assert(!edge(KC_D,2,true));
        recording=false; assert(!edge(KC_D,2,false));
        assert(axes[1].held[1]==1 && axes[1].active==2);
        assert(edge(KC_D,1,false)==!socd && !axes[1].active);
        // A modifier held before recording must also reach the QMK release path.
        assert(edge(KC_LEFT_CTRL,3,true));
        recording=true;
        assert(edge(KC_LEFT_CTRL,3,false));
        recording=false;
    }
}
static void test_gesc(void) {
    for (int n=0;n<2;n++) {
        nkro=n;
        for (uint8_t mod=2;mod<=8;mod*=4) {
            mods=0;
            assert(!edge(QK_GESC,1,true) && held(KC_ESCAPE));
            mods=mod;
            assert(!edge(QK_GESC,2,true));
            assert(held(KC_ESCAPE) && held(KC_GRAVE) && sent_mods()==mod);
            assert(!edge(QK_GESC,2,false));
            mods=0;
            assert(!edge(QK_GESC,1,false));
            assert(!held(KC_ESCAPE) && !held(KC_GRAVE) && !sent_mods());
        }
        // Duplicate positions and a real Esc have independent ownership.
        assert(!edge(QK_GESC,1,true) && !edge(QK_GESC,2,true));
        assert(!edge(QK_GESC,1,false) && held(KC_ESCAPE));
        raw(KC_ESCAPE,true);
        assert(!edge(QK_GESC,2,false) && held(KC_ESCAPE));
        raw(KC_ESCAPE,false);
        assert(!held(KC_ESCAPE));
    }
}
static void test_chords(void) {
    uint16_t codes[]={KC_CUT,KC_COPY,KC_PASTE,KC_FIND,HS_RWCK,HS_YYIN,HS_DESK};
    uint8_t base[]={KC_X,KC_C,KC_V,KC_F,KC_TAB,KC_H,KC_D};
    for(int n=0;n<2;n++)for(int m=0;m<2;m++)for(unsigned i=0;i<7;i++){
        nkro=n; mac=m;
        uint8_t mod=i<4?(mac?8:1):i==4?4:8;
        mods=2; macro_mods=0x40;
        unsigned before=reports;
        assert(!edge(codes[i],1,true));
        assert(sent_mods()==(0x42|mod) && held(base[i]) && mods==2 && reports==before+1);
        assert(!edge(codes[i],2,true));
        assert(!edge(codes[i],1,false));
        assert(held(base[i]) && sent_mods()==(0x42|mod));
        // A real key and modifier pressed later must survive combination release.
        raw(base[i],true); mods|=mod;
        mac=!mac; recording=true;
        assert(!edge(codes[i],2,false));
        assert(held(base[i]) && mods==(2|mod) && sent_mods()==(0x42|mod));
        recording=false; raw(base[i],false);
        assert(!held(base[i]) && sent_mods()==(0x42|mod));
        mods=macro_mods=0; send_keyboard_report(); assert(!sent_mods());
    }
    // Original V11 repro: left Ctrl held before pressing the Copy binding.
    mac=false;
    raw(KC_LEFT_CTRL,true);
    assert(!edge(KC_COPY,1,true) && held(KC_C));
    assert(!edge(KC_COPY,1,false) && !held(KC_C) && sent_mods()==1 && mods==1);
    raw(KC_LEFT_CTRL,false);
    // Full Boot reports keep physical keys, without a naked synthetic Ctrl.
    nkro=false;
    for (unsigned i=0;i<6;i++) real_boot.keys[i]=10+i;
    send_keyboard_report();
    assert(!edge(KC_COPY,1,true) && !sent_mods() && !held(KC_C));
    assert(!memcmp(real_boot.keys,emitted_boot.keys,sizeof(real_boot.keys)));
    assert(!edge(KC_COPY,1,false));
    memset(&real_boot,0,sizeof(real_boot));
    send_keyboard_report();
}
#ifndef V11_ORIGINAL_KEYS
static void test_all_tags(void) {
    // Keep every tag active across a system change. Clear while still held,
    // then send releases as they arrive after the new transport becomes active.
    uint16_t codes[]={KC_CUT,KC_COPY,KC_PASTE,KC_FIND,KC_CUT,KC_COPY,KC_PASTE,KC_FIND,
                      HS_RWCK,HS_YYIN,HS_DESK,QK_GESC,QK_GESC};
    uint8_t usages[]={KC_X,KC_C,KC_V,KC_F,KC_TAB,KC_H,KC_D,KC_ESCAPE,KC_GRAVE};
    nkro=true;
    for (unsigned i=0;i<13;i++) {
        mac=i>=4;
        mods=i==12?2:0;
        assert(!edge(codes[i],i,true));
    }
    assert(nut_chord_mask==0x1fff && sent_mods()==15);
    for (unsigned i=0;i<sizeof(usages);i++) assert(held(usages[i]));
    nut_chords_clear();
    mods=0;
    send_keyboard_report();
    assert(!nut_chord_mask && !sent_mods());
    for (unsigned i=0;i<sizeof(usages);i++) assert(!held(usages[i]));
    raw(KC_ESCAPE,true);
    for (unsigned i=0;i<13;i++) assert(!edge(codes[i],i,false));
    assert(held(KC_ESCAPE));
    raw(KC_ESCAPE,false);
}
#endif
int main(int argc, char **argv) {
    if (argc==1 || argv[1][0]=='r') test_record();
    if (argc==1 || argv[1][0]=='c') test_chords();
    if (argc==1 || argv[1][0]=='g') test_gesc();
#ifndef V11_ORIGINAL_KEYS
    if (argc==1 || argv[1][0]=='a') test_all_tags();
#endif
    printf("Board %d: recorded press ownership, SOCD off/on, writes after record, 7 Windows/Mac shortcuts, 6KRO/NKRO physical and macro overlap, dual GESC OK\n",NUT_MODEL);
}
