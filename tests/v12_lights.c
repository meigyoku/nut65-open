// SPDX-License-Identifier: GPL-2.0-or-later
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "config.h"
#include "keycodes.h"
#include "quantum_keycodes_legacy.h"

#define RGB_MATRIX_ENABLE
#define MOD_MASK_SHIFT 0x22
#define get_mods() mods
#define rgbrec_is_started() false
#define rgb_matrix_blink_set_remain_time(...) ((void)0)
#define rgb_matrix_blink_set_interval_times(...) ((void)0)
#define rgb_matrix_blink_set(...) ((void)0)
#define dprintf(...) ((void)0)
#define eeconfig_flag_rgb_matrix(save) (dirty += (save))
#define eeconfig_confinfo_update() (++legacy)
typedef void (*rgb_func_pointer)(void);
typedef struct { struct {bool pressed;} event; } keyrecord_t;
enum { STARTING=1 };
static unsigned rgb_task_state, mods, dirty, legacy;
static struct { bool hs_rgb_tog_flag; } confinfo;
static struct { uint8_t speed, enable; } rgb_matrix_config;
static uint8_t qadd8(unsigned a, unsigned b) { return a+b>255 ? 255 : a+b; }
static uint8_t qsub8(unsigned a, unsigned b) { return a>b ? a-b : 0; }
#include "handlers.inc"

static void tap(uint16_t code) {
    unsigned before = dirty;
    if (board_case(code, &(keyrecord_t){{true}})) process_rgb(code, &(keyrecord_t){{true}});
    assert(dirty == before); // This QMK target handles underglow on release.
    if (board_case(code, &(keyrecord_t){{false}})) process_rgb(code, &(keyrecord_t){{false}});
    assert(dirty <= before+1);
}

int main(void) {
    _Static_assert(RGB_TOG == 0x7820 && RGB_SPD == 0x782a, "VIA RGB aliases changed");
    rgb_matrix_config.speed=135;
    tap(RGB_SPD);
    unsigned a=rgb_matrix_get_speed();
    tap(RGB_SPD);
    unsigned b=rgb_matrix_get_speed();
    rgb_matrix_config.speed=20;
    tap(RGB_SPD);
    unsigned c=rgb_matrix_get_speed();
    tap(RGB_TOG);
    unsigned on=rgb_matrix_config.enable;
    tap(RGB_TOG);
    printf("Model %d RGB_SPD 135 -> %u -> %u and 20 -> %u; RGB_TOG 0 -> %u -> %u, legacy writes=%u\n",
           NUT_MODEL, a, b, c, on, rgb_matrix_config.enable, legacy);
    assert(a==95 && b==55 && c==0);
    assert(on==1 && !rgb_matrix_config.enable && !legacy && !confinfo.hs_rgb_tog_flag);
    for (unsigned shifted=0; shifted<2; ++shifted) {
        mods=shifted ? MOD_MASK_SHIFT : 0;
        for (unsigned speed=0;speed<256;speed++) {
            rgb_matrix_config.speed=speed;
            tap(shifted ? RGB_SPI : RGB_SPD);
            unsigned expected=speed>=55 && speed<=95 ? 55 : qsub8(speed,40);
            assert(rgb_matrix_get_speed()==expected);
            rgb_matrix_config.speed=speed;
            tap(shifted ? RGB_SPD : RGB_SPI);
            assert(rgb_matrix_get_speed()==qadd8(speed,40));
        }
    }
    puts("Both speed directions with/without Shift: 1024 release paths, at most one dirty flag each");
}
