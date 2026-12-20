// SPDX-License-Identifier: GPL-2.0-or-later
// tests/v6_keys.py supplies the selected tree's actual QMK event path.
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include "../firmware/nut.h"

#define MATRIX_ROWS 6
#define MATRIX_COLS 15
#define DYNAMIC_KEYMAP_ENABLE
#define DYNAMIC_KEYMAP_LAYER_COUNT 5
#define TIMER_DIFF_16(a,b) ((uint16_t)((a)-(b)))
static uint16_t now;
#define timer_read() now
#include "action.h"
#include "action_layer.h"
#include "action_tapping.h"
#include "quantum_keycodes.h"

layer_state_t default_layer_state=1, layer_state;
bool disable_action_cache;
static uint16_t map[5][MATRIX_ROWS][MATRIX_COLS];
static uint16_t keymap_key_to_keycode(uint8_t layer, keypos_t key) {
    assert(layer<5 && key.row<MATRIX_ROWS && key.col<MATRIX_COLS);
    return map[layer][key.row][key.col];
}
bool nut_is_mac(void) {return default_layer_state==4;}
static bool pre_process_record_kb(uint16_t c,keyrecord_t *r) {(void)c;(void)r;return true;}
static void post_process_record_kb(uint16_t c,keyrecord_t *r) {(void)c;(void)r;}
void process_record_tap_hint(keyrecord_t *r) {(void)r;}
void clear_keyboard(void) {assert(!"unexpected tap queue overflow");}
void debug_event(keyevent_t e) {(void)e;}
void debug_record(keyrecord_t r) {(void)r;}
static nut_axis_t axis;
static bool consume;
static uint16_t raw;
static bool process_record_kb(uint16_t code,keyrecord_t *r) {
    raw=code;
    if(code==KC_A || code==KC_D) {
        nut_axis_event(&axis,code==KC_D,r->event.pressed);
        return false;
    }
    return !consume;
}
#include "key_logic.inc"

static action_t action;
static uint8_t count;
static unsigned dispatched;
void process_record(keyrecord_t *r) {
    if (IS_NOEVENT(r->event) || !process_record_quantum(r)) return;
    ++dispatched;
    action=store_or_get_action(r->event.pressed,r->event.key);
    count=r->tap.count;
    if (action.kind.id==ACT_LAYER_TAP && !count) {
        uint8_t bit=1u<<action.layer_tap.val;
        if (r->event.pressed) layer_state|=bit;
        else layer_state&=~bit;
    }
}
static void edge(int col,bool pressed) {
    ++now;
    keyrecord_t r={.event=MAKE_KEYEVENT(0,col,pressed)};
    assert(pre_process_record_quantum(&r));
    action_tapping_process(r);
}
static void tick(void) {
    now+=TAPPING_TERM+1;
    action_tapping_process((keyrecord_t){.event=MAKE_TICK_EVENT});
}

int main(void) {
    // A write between edges must not change either board dispatch or QMK release.
    map[0][0][1]=KC_A; edge(1,true); assert(axis.held[0]);
    map[0][0][1]=KC_D; edge(1,false); assert(!axis.active && !axis.held[0]);
    edge(1,true); assert(axis.active==2); edge(1,false); assert(!axis.active);
    map[0][0][1]=EE_CLR; edge(1,true); map[0][0][1]=KC_B; edge(1,false); assert(raw==EE_CLR);
    map[0][0][1]=KC_LCTL; edge(1,true); map[0][0][1]=KC_NO; edge(1,false);
    assert(raw==KC_LCTL && action.code==ACTION_KEY(KC_LCTL));
    // A consumed down must not resurrect a stale action on a fall-through up.
    consume=true; map[0][0][1]=KC_LCMD; edge(1,true); consume=false; edge(1,false);
    assert(action.code==ACTION_NO);

    keymap_config.no_gui=true;
    for (int side=0;side<2;++side) {
        uint16_t cmd=side?KC_RCMD:KC_LCMD;
        map[2][0][1]=map[0][0][1]=cmd;
        default_layer_state=4; edge(1,true); assert(action.code==cmd);
        default_layer_state=1; edge(1,false); assert(action.code==cmd);
        edge(1,true); assert(action.code==ACTION_NO);
        default_layer_state=4; edge(1,false); assert(action.code==ACTION_NO);
    }
    map[2][0][1]=LGUI(KC_C); edge(1,true); assert(action.key.mods==MOD_LGUI);
    default_layer_state=1; edge(1,false); assert(action.key.mods==MOD_LGUI);
    map[0][0][1]=LGUI(KC_C); edge(1,true); assert(!action.key.mods); edge(1,false);
    keymap_config.no_gui=false;

    // MT rewritten during the tap window. Exercise the real QMK queue at wrap.
    now=65530;
    map[0][0][1]=LCTL_T(KC_X);
    unsigned before=dispatched;
    edge(1,true); assert(dispatched==before);
    map[0][0][1]=KC_B; edge(1,false);
    assert(dispatched==before+2 && count==1 && action.code==ACTION_MODS_TAP_KEY(MOD_LCTL,KC_X));
    tick();
    map[0][0][1]=LCTL_T(KC_X); edge(1,true); map[0][0][1]=KC_Y;
    tick(); assert(!count && action.code==ACTION_MODS_TAP_KEY(MOD_LCTL,KC_X));
    edge(1,false); assert(action.code==ACTION_MODS_TAP_KEY(MOD_LCTL,KC_X));

    // Resolve a waiting key on the newly active LT layer, then release LT first.
    map[0][0][1]=LT(1,KC_SPC); map[1][0][1]=KC_TRNS;
    map[0][0][2]=KC_B; map[1][0][2]=KC_C;
    edge(1,true); edge(2,true); tick();
    assert(layer_state==2 && raw==KC_C && action.code==KC_C);
    map[0][0][1]=KC_X; map[1][0][2]=KC_Z;
    edge(1,false); assert(!layer_state); edge(2,false);
    assert(raw==KC_C && action.code==KC_C);
    map[0][0][1]=MO(1); edge(1,true); assert(layer_state==2);
    map[0][0][1]=KC_NO; edge(1,false); assert(!layer_state);
    printf("Board %d: live VIA edits, SOCD, Win lock, MT taps/holds, LT queue and MO releases OK\n",NUT_MODEL);
}
