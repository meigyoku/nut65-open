// SPDX-License-Identifier: GPL-2.0-or-later
// Real QMK timer and ChibiOS conversion code, simulated TIM2 and VT callback.
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#define CH_CFG_ST_FREQUENCY 20000
#define CH_CFG_ST_RESOLUTION 16
#define CH_CFG_INTERVALS_SIZE 32
#define CH_CFG_TIME_TYPES_SIZE 32
#define chDbgAssert(cond, text) assert(cond)
#define chDbgCheck(cond) assert(cond)
#include "chtime.h"
typedef struct ch_virtual_timer { uint64_t due; } virtual_timer_t;
static uint64_t now;
static bool locked;
static void chSysLock(void) { assert(!locked); locked=true; }
static void chSysUnlock(void) { assert(locked); locked=false; }
#define chSysLockFromISR chSysLock
#define chSysUnlockFromISR chSysUnlock
static uint16_t chVTGetSystemTimeX(void) { assert(locked); return (uint16_t)now; }
#define chVTObjectInit(timer) ((timer)->due=0)
#define chVTSet(timer,ticks,fn,arg) ((timer)->due=now+(ticks))
#define chVTSetI chVTSet
#include "timer.c"

static void advance(uint64_t target) {
    while (target >= update_timer.due) {
        now=update_timer.due;
        update_fn(&update_timer,NULL);
        assert(update_timer.due==now+32768);
    }
    now=target;
}
#ifdef NUT_TEST_REAL_CLOCK
// Start each radio scenario with a fresh simulated TIM2 and VT queue.
uint32_t clock_advance(uint64_t tick) {
    if (!tick) {
        now = last_systime = overflow = 0;
        timer_init();
    }
    advance(tick);
    assert(nut_timer_ticks() == (uint32_t)tick);
    return timer_read32();
}
#else
int main(void) {
    assert(TIME_US2I(400)==8 && TIME_US2I(600)==12 && TIME_MS2I(20)==400);
    now=65529;
    timer_init();
    uint64_t base=now;
    // Clock reads during typing, long idle, then a jump across the 32-bit tick wrap.
    for (uint64_t dt=0;dt<72ull*3600*20000;dt+=dt<50000 ? 1 : 19807) {
        advance(base+dt);
        assert(nut_timer_ticks()==(uint32_t)(base+dt));
        assert(timer_read32()==(dt+19)/20);
    }
    timer_clear();
    advance(now+16ull*3600*20000);
    assert(nut_timer_ticks()==(uint32_t)now);
    assert(timer_read32()==57600000u);
    puts("TIM2 mock + QMK timer.c: 72h, 16-bit/32-bit tick wrap, 16h callback-only interval OK");
}
#endif
