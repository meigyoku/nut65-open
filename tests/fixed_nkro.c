// SPDX-License-Identifier: GPL-2.0-or-later
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "keycodes.h"

#define MATRIX_ROWS 6
#define MATRIX_COLS 15
#define NUM_ENCODERS 1
#define DYNAMIC_KEYMAP_LAYER_COUNT 5
static uint8_t raw[920];
#define DYNAMIC_KEYMAP_EEPROM_ADDR raw
#define DYNAMIC_KEYMAP_ENCODER_EEPROM_ADDR (raw + 900)
#define eeprom_read_byte(p) (*(const uint8_t *)(p))
static uint16_t stored;
static unsigned saves, clears;
#define eeprom_read_word(addr) stored
#define eeconfig_update_keymap(value) do {stored=(value);++saves;} while (0)
#define eeconfig_update_handedness(x) ((void)0)
#define clear_keyboard() (++clears)
typedef struct { struct { bool pressed; } event; } keyrecord_t;
#include "handlers.inc"

int main(void) {
    // Older images could save a cleared NKRO bit. Keep every other flag.
    for (unsigned i=0;i<=UINT16_MAX;i++) {
        stored=i;
        keymap_config.raw=eeconfig_read_keymap();
        assert(keymap_config.nkro && keymap_config.raw==(i|0x80));
        assert(stored==i);
    }
    keyrecord_t event={.event={true}};
    stored=0;
    keymap_config.raw=eeconfig_read_keymap();
    for (int code=NK_ON;code<=NK_TOGG;code++) {
        event.event.pressed=true;
        assert(!process_magic(code,&event));
        event.event.pressed=false;
        assert(!process_magic(code,&event));
        assert(!saves && !clears && keymap_config.nkro);
    }
    event.event.pressed=true;
    assert(!process_magic(GU_TOGG,&event));
    assert(keymap_config.nkro && keymap_config.no_gui && saves==1 && clears==1);
    assert(!process_magic(GU_TOGG,&event));
    assert(keymap_config.nkro && !keymap_config.no_gui && saves==2);

    // Legacy aliases can be anywhere. Custom N and neighbouring values must survive.
    uint8_t expected[900]={0}, before[920], out[28];
    const uint16_t keys[]={NK_TOGG,0x7010,NK_OFF,0x7014,NK_ON,KC_N,KC_TRNS,0x7e16,0xffff};
    for (int i=0;i<460;i++) {
        uint16_t key=i==142 ? NK_TOGG : i==322 ? KC_F4 : keys[i%9];
        raw[2*i]=key>>8;raw[2*i+1]=key;
        uint16_t want=(key>=0x7011 && key<=0x7013)?0:key;
        if (i<450) {
            expected[i*2]=want>>8;expected[i*2+1]=want;
            assert(dynamic_keymap_get_keycode(i/90,i%90/15,i%15)==want);
        } else {
            assert(dynamic_keymap_get_encoder((i-450)/2,0,!(i%2))==want);
        }
    }
    memcpy(before,raw,sizeof raw);
    for (unsigned start=0;start<=901;start++) for (unsigned n=1;n<=sizeof out;n++) {
        memset(out,0xf4,sizeof out);
        dynamic_keymap_get_buffer(start,n,out);
        for (unsigned i=0;i<n;i++) assert(out[i]==(start+i<900?expected[start+i]:0));
        if (n<sizeof out) assert(out[n]==0xf4);
    }
    dynamic_keymap_get_buffer(UINT16_MAX,sizeof out,out);
    for (unsigned i=0;i<sizeof out;i++) assert(!out[i]);
    assert(!memcmp(before,raw,sizeof raw));
    puts("Fixed NKRO: 65536 saved flag combinations, Win lock, retired keys, 450 switches, encoders, unaligned VIA reads and unchanged EEPROM OK");
}
