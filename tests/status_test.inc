// SPDX-License-Identifier: GPL-2.0-or-later
// Hardware adapter for the board's actual Fn, link, LED and Apple key logic.
typedef struct { uint8_t col, row; } keypos_t;
typedef struct { struct { keypos_t key; bool pressed; } event; } keyrecord_t;
enum { _BL, _FL, _MBL, _MFL };
enum { DEVS_USB, DEVS_BT1, DEVS_BT2, DEVS_BT3, DEVS_2G4 = 6 };
enum { MD_STATE_NONE, MD_STATE_PAIRING, MD_STATE_CONNECTED, MD_STATE_DISCONNECTED, MD_STATE_REJECT };
enum { KC_BT1=0x7e00, KC_BT2, KC_BT3, KC_2G4, KC_USB, HS_BATQ, SYS_CUT=0x7e0a };
enum { MAC_SPOT=0x7e16, MAC_GLOBE, MAC_DICT, MAC_FOCUS, MAC_SIRI=0x7e1e, MAC_MCTL };
enum { AC_SEARCH=0x221, AC_NEXT_KEYBOARD_LAYOUT_SELECT=0x29d, AC_DESKTOP_SHOW_ALL_WINDOWS=0x29f };
enum { HS_RGB_BLINK_INDEX_BT1=4, HS_RGB_BLINK_INDEX_BT2=3, HS_RGB_BLINK_INDEX_BT3=2,
       HS_RGB_BLINK_INDEX_2G4=1, HS_RGB_BLINK_INDEX_USB=0, HS_RGB_INDEX_WIN_LOCK=7 };
static struct { unsigned state, configuration; } USB_DRIVER = {1,1};
static bool pressed_keys[6][15], battery_known = true, retain_link;
static uint8_t radio_setup_pending;
static uint8_t channel, link, default_layer, mac_cmd;
static unsigned pairings, switches, connected, changes, n_consumer, n_system, radio_requests;
void nut_radio_request(void) { ++radio_requests; }
static uint16_t consumer, system_usage;
#define USB_ACTIVE 1
#define wireless_get_current_devs() channel
#define md_getp_state() (&link)
#define keymap_is_mac_system() (default_layer == _MBL)
#define MO(l) (0x5220 + (l))
#define matrix_is_on(r,c) pressed_keys[r][c]
static uint16_t matrix_get_row(uint8_t r) {
    uint16_t mask=0;
    for(unsigned c=0;c<15;++c) if(pressed_keys[r][c]) mask|=1u<<c;
    return mask;
}
#define set_single_persistent_default_layer(l) do { ++changes; default_layer = (l); } while (0)
#define layer_move(l) assert((l)==0)
#define md_send_devctrl_bat(x) (mac_cmd = (x))
#define hs_rgb_blink_set_timer(x) ((void)0)
#define usb_auto_manual() ((void)0)
#define led_wakeup() (++connected)
#define rgb_matrix_power_enabled() true
static void host_consumer_send(uint16_t v) { consumer=v; ++n_consumer; }
static void host_system_send(uint16_t v) { system_usage=v; ++n_system; }
#define host_last_system_usage() system_usage
#define host_last_consumer_usage() consumer
static void rgb_matrix_set_color_all(uint8_t r,uint8_t g,uint8_t b) {
    for (unsigned i=0; i<RGB_MATRIX_LED_COUNT; ++i) rgb_matrix_set_color(i,r,g,b);
}
static void wireless_devs_change(uint8_t old, uint8_t dest, bool reset);
#ifndef MATRIX_ROWS
#    define MATRIX_ROWS 6
#    define MATRIX_COLS 15
bool nut_debouncing;
#if NUT_MODEL == 1
#define rl_rgb_brightness_val 55
#endif
#endif
enum { EE_CLR=0x7c03, HS_FREQ=0x7e0e };
static unsigned resets;
static uint16_t service_key;
static uint8_t service_layer=_MFL;
#define hs_reset_settings() (++resets)
#define read_source_layers_cache(pos) (_MFL)
#define layer_switch_get_layer(pos) (service_layer)
#define dynamic_keymap_get_keycode(layer,row,col) (service_key)
#define IS_SYSTEM_KEYCODE(c) ((c)>=0xa5 && (c)<=0xa7)
#define IS_CONSUMER_KEYCODE(c) ((c)>=0xa8 && (c)<=0xc0)
#define KEYCODE2CONSUMER(c) ((c)==0xa9 ? 0xe9 : (c))
#define KEYCODE2SYSTEM(c) ((c)-0xa5+0x81)
#include "../firmware/nut_apple.inc"
#include "../firmware/nut_status.inc"
static void wireless_devs_change(uint8_t old, uint8_t dest, bool reset) {
    assert(old == channel);
    nut_apple_release();
    channel = dest;
    if (!retain_link || old != dest || reset) link = MD_STATE_DISCONNECTED;
    if (reset) ++pairings;
    else ++switches;
    panel.hold = 0;
    nut_link_start(dest,reset);
}

static void event(uint16_t code, uint8_t row, uint8_t col, bool down) {
    keyrecord_t rec = {.event={{col,row},down}};
    pressed_keys[row][col]=down;
    nut_observe(code,&rec);
    bool handled=nut_shortcut(code,&rec);
    assert(handled == (code==EE_CLR || code==HS_BATQ || code==SYS_CUT || (code>=KC_BT1 && code<=KC_USB)));
    nut_status_task();
}

static void panel_test(void) {
    static const uint8_t dest[] = {DEVS_BT1,DEVS_BT2,DEVS_BT3,DEVS_2G4,DEVS_USB};
    enabled = false;
    battery = 24;
    nut_settings = NUT_DEFAULTS;
    ms = UINT32_MAX-1024;
    assert(nut_music(NUT_NEXT));
    event(MO(_FL),4,11,true);
    ms += 1499; nut_status_task(); assert(!panel.showing && pin[0]);
    ms += 20000; nut_status_task();
    assert(!nut_led_status_requested() && !panel.showing && !nut_status_frame());
    assert(pin[0] && battery_known); // Fn never steals the music bus, even after wrap.
    event(HS_BATQ,4,5,true);
    assert(panel.showing && nut_led_status_requested() && nut_status_frame() && !pin[0] && !battery_known);
    event(MO(_FL),4,11,false);
    assert(panel.showing && !pin[0]);
    rgb_matrix_set_color_all(33,47,21);
    nut_draw_status();
    for (int i=0; i<RGB_MATRIX_LED_COUNT; ++i) {
        RGB c=rgb_matrix_ws2812_array[i];
        assert(c.r==(i>=NUT_FIRST && i<NUT_FIRST+19 ? 55 : 0) && !c.g && !c.b);
    }
    event(HS_BATQ,1,14,true);
    event(HS_BATQ,1,14,false);
    assert(panel.showing && !pin[0]); // Another battery key is still down.
    event(KC_A,4,5,false); // The keycode changed under us.
    default_layer=_MBL;
    channel=DEVS_USB;
    assert(!panel.showing && !nut_status_frame() && !enabled && pin[0]);
    assert(nut_settings.mode == NUT_SYNC && nut_music(NUT_OFF));
    enabled = true;
    for (int k=0; k<4; ++k) {
        ms=UINT32_MAX-1000;
        event(MO(_MFL),4,11,true);
        event(KC_BT1+k,1,k+1,true);
        assert(channel==dest[k] && panel.signal==SIGNAL_WAIT);
        ++ms; event(KC_A,2,1,true); event(KC_A,2,1,false);
        ms+=2998; nut_status_task(); assert(pairings==(unsigned)k);
        ++ms; nut_status_task(); assert(panel.signal==SIGNAL_PAIR && pairings==(unsigned)k+1);
        event(KC_BT1+k,1,k+1,false); event(MO(_MFL),4,11,false);
        link=MD_STATE_PAIRING;
        nut_status_task(); nut_draw_status();
        RGB first=rgb_matrix_ws2812_array[4-k];
        assert(k==3 ? first.g==100 : first.b==100);
        ms+=150; nut_draw_status();
        RGB off=rgb_matrix_ws2812_array[4-k];
        assert(!off.r && !off.g && !off.b);
        radio_setup_pending=false;
        link=MD_STATE_CONNECTED; nut_status_task();
        assert(radio_setup_pending);
        radio_setup_pending=false;
        nut_status_task(); assert(!radio_setup_pending);
        assert(panel.signal==SIGNAL_OK && nut_pair_feedback());
        for (unsigned pulse=0; pulse<4; ++pulse) {
            nut_draw_status();
            RGB c=rgb_matrix_ws2812_array[4-k];
            assert((k==3 ? c.g : c.b)==(pulse%2?0:160));
            ms+=120; nut_status_task();
        }
        ms+=240; nut_status_task(); assert(panel.signal==SIGNAL_IDLE && !nut_pair_feedback());
    }
    assert(pairings==4 && switches==4);
    for (int k=0; k<4; ++k) {
        channel=dest[k]; link=MD_STATE_CONNECTED;
        event(MO(_MFL),4,11,true);
        event(KC_BT1+k,1,k+1,true);
        assert(switches==5u+k && channel==dest[k] && panel.signal==SIGNAL_WAIT);
        ms+=25; event(KC_BT1+k,1,k+1,false); event(MO(_MFL),4,11,false);
        ms+=3100; nut_status_task();
        assert(pairings==4 && !panel.hold && panel.signal==SIGNAL_WAIT);
        link=MD_STATE_CONNECTED; nut_status_task(); assert(panel.signal==SIGNAL_OK);
    }
    // The module can leave CONNECTED unchanged during a same-slot selection.
    // Send a real command but do not claim the host confirmed it.
    retain_link=true;
    event(MO(_MFL),4,11,true); event(KC_2G4,1,4,true);
    assert(switches==9 && panel.signal==SIGNAL_IDLE && link==MD_STATE_CONNECTED);
    ms+=30; event(KC_2G4,1,4,false); event(MO(_MFL),4,11,false);
    assert(!panel.hold && pairings==4);
    retain_link=false;
    event(MO(_MFL),4,11,true);
    event(KC_BT1,1,1,true); ms+=2999;
    event(MO(_MFL),4,11,false); ms+=100; nut_status_task();
    event(KC_BT1,1,1,false); assert(pairings==4 && !panel.showing);
    event(MO(_MFL),4,11,true);
    event(KC_BT2,1,2,true); ms+=1200;
    event(KC_BT3,1,3,true); ms+=1800;
    event(KC_BT2,1,2,false); assert(pairings==4);
    ms+=1200; nut_status_task(); assert(pairings==5 && channel==DEVS_BT3);
    event(KC_BT3,1,3,false);
    link=MD_STATE_REJECT; nut_status_task(); assert(panel.signal==SIGNAL_FAIL);
    event(KC_USB,1,5,true); ms+=4000; nut_status_task(); assert(pairings==5 && !panel.hold);
    event(KC_USB,1,5,false);
    event(SYS_CUT,3,8,true); ms+=2999; nut_status_task(); assert(!changes);
    ++ms; nut_status_task(); assert(changes==1 && !keymap_is_mac_system() && mac_cmd==0x81);
    ms+=3000; nut_status_task(); assert(changes==1);
    event(SYS_CUT,3,8,false); event(MO(_MFL),4,11,false);
    event(MO(_FL),4,11,true); event(SYS_CUT,3,8,true);
    ms+=3000; nut_status_task(); assert(changes==2 && keymap_is_mac_system() && mac_cmd==0x80);
    event(SYS_CUT,3,8,false); event(MO(_FL),4,11,false);

    // These controls must work with the RGB master off and the clock at 0.
    enabled=false; ms=0; service_key=EE_CLR;
    keyrecord_t virtual_key={.event={{0,253},true}};
    nut_observe(MO(_MFL),&virtual_key);
    assert(!panel.fn && nut_shortcut(EE_CLR,&virtual_key) && !panel.hold);
    event(MO(_MFL),4,11,true); event(SYS_CUT,3,8,true);
    nut_cancel_reset(); assert(panel.hold==SYS_CUT);
    ms=3000; nut_debouncing=true; nut_status_task(); assert(changes==2);
    nut_debouncing=false; event(SYS_CUT,3,8,false); event(MO(_MFL),4,11,false);
    ms=0;
    {
        service_key=EE_CLR;
        event(service_key,0,0,true); ms+=10001; nut_status_task(); assert(panel.confirm);
        nut_cancel_reset(); nut_status_task();
        assert(!resets && !panel.confirm && !panel.hold);
        event(service_key,0,0,false);
    }
    ms=0; service_key=EE_CLR;
    event(MO(_MFL),4,11,true); event(EE_CLR,0,0,true);
    ms=5010; nut_status_task(); assert(!resets);
    event(MO(_MFL),4,11,false); nut_status_task(); assert(!resets);
    event(EE_CLR,0,0,false);
    ms=UINT32_MAX-120;
    event(EE_CLR,0,0,true); service_key=KC_A;
    ms+=5001; nut_status_task(); nut_status_task(); assert(!resets);
    event(EE_CLR,0,0,false);
    service_key=EE_CLR;
    event(EE_CLR,0,0,true); service_layer=_MBL;
    ms+=5001; nut_status_task(); nut_status_task(); assert(!resets && !panel.hold);
    event(EE_CLR,0,0,false); service_layer=_MFL;
    event(EE_CLR,0,0,true); ms+=5010; nut_status_task();
    nut_debouncing=true; nut_status_task(); assert(!resets);
    pressed_keys[0][0]=false; nut_debouncing=false;
    nut_status_task(); assert(!resets && !panel.hold);
    event(EE_CLR,0,0,true); event(KC_A,2,1,true);
    ms+=5100; nut_status_task(); nut_status_task(); assert(!resets);
    event(KC_A,2,1,false); event(EE_CLR,0,0,false);
    ms=0; event(EE_CLR,0,0,true);
    ms=5000; nut_status_task(); assert(!resets);
    ++ms; nut_status_task(); nut_status_task(); nut_status_task(); assert(resets==1);
    event(EE_CLR,0,0,false);
    event(HS_FREQ,4,2,true); ms+=10001; nut_status_task();
    assert(!panel.hold);
    event(HS_FREQ,4,2,false);

}

static bool nut_apple_key(uint16_t code, bool down) {
    return nut_media_key(code,down,(keypos_t){code%15,0});
}

static void apple_test(void) {
    const uint16_t code[] = {MAC_SPOT,MAC_GLOBE,MAC_DICT,MAC_SIRI,MAC_MCTL};
    const uint16_t usage[] = {0x221,0x29d,0xd8,0xcf,0x29f};
    link=MD_STATE_CONNECTED;
    for (unsigned i=0; i<3; ++i) {
        channel=i==0 ? DEVS_USB : i==1 ? DEVS_2G4 : DEVS_BT2;
        n_consumer=n_system=0;
        for (int k=0; k<5; ++k) {
            assert(nut_apple_key(code[k],true) && consumer==usage[k]);
            assert(nut_apple_key(code[k],false) && !consumer);
        }
        assert(nut_apple_key(MAC_FOCUS,true) && system_usage==(i?0:0x9b));
        assert(nut_apple_key(MAC_FOCUS,false) && !system_usage);
        assert(n_consumer==10 && n_system==(i?0u:2u));
        assert(!nut_apple_key(KC_A,true));
    }
    channel=DEVS_USB;
    nut_apple_key(MAC_GLOBE,true); nut_apple_key(MAC_SPOT,true);
    nut_apple_key(MAC_GLOBE,false);
    assert(consumer==0x221);
    nut_apple_key(MAC_FOCUS,true);
    wireless_devs_change(DEVS_USB,DEVS_BT1,false);
    assert(!consumer && !system_usage);
    unsigned total = n_consumer+n_system;
    nut_apple_key(MAC_GLOBE,true); nut_apple_key(MAC_GLOBE,false);
    assert(n_consumer+n_system==total && radio_requests==1);
    channel=DEVS_USB;
    keypos_t p={4,0}, q={12,0};
    assert(nut_media_key(MAC_SPOT,true,p) && nut_media_key(0xa9,true,q));
    assert(nut_media_key(MAC_SPOT,false,p) && consumer==0xe9);
    assert(nut_media_key(0xa9,false,q) && !consumer);
    assert(nut_media_key(0xa9,true,q) && nut_media_key(MAC_SPOT,true,p));
    assert(nut_media_key(0xa9,false,q) && consumer==0x221);
    assert(nut_media_key(MAC_SPOT,true,q) && nut_media_key(MAC_SPOT,false,p) && consumer==0x221);
    assert(nut_macro_media(0xa9,true) && nut_media_key(MAC_SPOT,false,q) && consumer==0xe9);
    assert(nut_media_key(0xa9,true,p) && nut_macro_media(0xa9,false) && consumer==0xe9);
    assert(nut_media_key(MAC_FOCUS,true,p) && nut_media_key(0xa6,true,q));
    assert(nut_media_key(MAC_FOCUS,false,p) && system_usage==0x82 && consumer==0xe9);
    assert(nut_media_key(0xa6,false,q) && !system_usage);
    assert(nut_media_key(0xa9,false,p) && !consumer && !nut_macro_media(KC_A,true));
    // An overlapping physical key and macro share one usage until both release.
    for (int reverse=0; reverse<2; ++reverse) {
        n_consumer=0;
        if (reverse) {
            assert(nut_macro_media(0xa9,true) && nut_media_key(0xa9,true,p));
            assert(nut_media_key(0xa9,false,p) && consumer==0xe9 && n_consumer==1);
            assert(nut_macro_media(0xa9,false));
        } else {
            assert(nut_media_key(0xa9,true,p) && nut_macro_media(0xa9,true));
            assert(nut_macro_media(0xa9,false) && consumer==0xe9 && n_consumer==1);
            assert(nut_media_key(0xa9,false,p));
        }
        assert(!consumer && n_consumer==2);
    }
    assert(nut_media_key(0xa9,true,p) && nut_media_key(0xa9,true,q));
    assert(nut_media_key(0xa9,false,q) && consumer==0xe9);
    assert(nut_media_key(MAC_SPOT,true,q) && consumer==0x221);
    assert(nut_media_key(MAC_SPOT,false,q) && !consumer);
    assert(nut_macro_media(0xa9,true) && nut_media_key(0xa9,false,p) && consumer==0xe9);
    assert(nut_macro_media(0xa9,false) && !consumer);
    assert(nut_media_key(0xa6,true,p) && nut_macro_media(0xa6,true));
    assert(nut_macro_media(0xa6,false) && system_usage==0x82);
    assert(nut_media_key(0xa6,false,p) && !system_usage);
    assert(nut_media_key(0xa9,true,q));
    host_consumer_send(0);
    assert(nut_macro_media(0xa9,true) && consumer==0xe9);
    assert(nut_macro_media(0xa9,false) && !consumer);
    assert(nut_media_key(0xa9,false,q) && !consumer);
    printf("Board %d: plain Fn, explicit battery view, pairing, mode toggle and Apple HID reports passed\n", NUT_MODEL);
}
