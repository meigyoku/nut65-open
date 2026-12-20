// SPDX-License-Identifier: GPL-2.0-or-later
// Exercise the actual wait routine. Simulate pins and ChibiOS events, not timing.
typedef unsigned pin_t, eventmask_t, event_listener_t, thread_t;
enum { ROW2COL, DIODE_DIRECTION=ROW2COL, MATRIX_ROWS=6, MATRIX_COLS=15, NO_PIN=255,
       A12=10, UART_RX_PIN=11, PAL_EVENT_MODE_FALLING_EDGE=2, CHN_INPUT_AVAILABLE=4,
       CH_CFG_ST_FREQUENCY=20000, CH_CFG_ST_RESOLUTION=16, CH_CFG_INTERVALS_SIZE=32,
       CH_CFG_ST_TIMEDELTA=2, WB32_ST_USE_TIM2=1, PAL_EVENT_MODE_BOTH_EDGES=3,
       PWR_CR0_FCLKSD=8 };
static struct { unsigned CR0; } power_regs;
#define PWR (&power_regs)
#define MATRIX_ROW_PINS {5,6,7,8,9,NO_PIN}
#define MATRIX_COL_PINS {12,13,14,15,16,17,18,19,20,21,22,23,24,25,26}
#define EVENT_MASK(i) (1u<<(i))
#define TIME_MS2I(x) ((x)*20u)
#define waitInputPinDelay() ((void)0)
#define UART_DRIVER 3
#define chnGetEventSource(p) 3
static bool locked, in_irq, listener, rx_byte, vectors, cols[27], edges[27];
static unsigned requested, events, thread_id, rx_calls, wake_at, row_pin;
static void (*callbacks[27])(void *);
static void *args[27];
enum { TIMEOUT, HELD, BEFORE_WAIT, IN_WAIT, UART, CABLE, CABLE_EDGE,
       MISSED_ROW_IRQ, LATE_ROW_IRQ, LATE_UART, MISSED_CABLE_IRQ };
static void chSysLock(void) { assert(!locked && !in_irq); locked=true; }
static void chSysUnlock(void) { assert(locked); locked=false; }
static void chSysLockFromISR(void) { assert(in_irq && !locked); locked=true; }
static void chSysUnlockFromISR(void) { assert(in_irq && locked); locked=false; }
static unsigned *chThdGetSelfX(void) { return &thread_id; }
static void irqInit(void) { assert(locked); vectors=true; }
static unsigned chEvtGetAndClearEvents(unsigned mask) {
    assert(!locked);
    unsigned pending = events & mask;
    events &= ~mask;
    return pending;
}
static void chEvtRegisterMaskWithFlags(unsigned src,unsigned *r,unsigned m,unsigned f) {
    assert(!locked && !listener && src==3 && f==4);
    listener=true; *r=m;
}
static void chEvtUnregister(unsigned src,unsigned *r) {
    assert(!locked && listener && src==3 && *r==EVENT_MASK(29)); listener=false;
}
static void chEvtSignalI(void *t,unsigned m) { assert(t==&thread_id && locked && in_irq); events |= m; }
static void palSetLineCallbackI(unsigned p,void (*fn)(void *),void *arg) {
    assert(locked && p>=4 && p<=9 && !callbacks[p]);
    callbacks[p]=fn; args[p]=arg;
}
static void palEnableLineEventI(unsigned p,unsigned edge) {
    assert(locked && edge==(p==HS_BAT_CABLE_PIN ? 3u : 2u) && callbacks[p] && !edges[p] && vectors); edges[p]=true;
}
static void palDisableLineEventI(unsigned p) {
    assert(locked && p>=4 && p<=11); edges[p]=false; callbacks[p]=NULL;
}
static void row_event(void) {
    assert(!locked && !in_irq && edges[row_pin]); in_irq=true;
    callbacks[row_pin](args[row_pin]); in_irq=false;
}
static bool gpio_read_pin(unsigned p) {
    assert(!locked && p>=5 && p<=9 && edges[p]);
    if (p==row_pin && wake_at==BEFORE_WAIT) row_event();
    if (p==row_pin && requested && wake_at==LATE_ROW_IRQ) row_event();
    return !(p==row_pin && (wake_at==HELD || (requested && wake_at==MISSED_ROW_IRQ)));
}
static void gpio_set_pin_output_open_drain(unsigned p) { assert(locked && p>=12 && p<=26); cols[p]=true; }
static void gpio_set_pin_input_high(unsigned p) { assert(locked && p>=12 && p<=26); cols[p]=false; }
static bool uart_available(void) { assert(!locked); return rx_byte; }
static bool md_rx_pending(void) { return partial_rx || uart_available(); }
static void md_main_task(void) { assert(!locked && rx_byte); ++rx_calls; rx_byte=false; }
static unsigned chEvtWaitAnyTimeout(unsigned mask,unsigned ticks) {
    assert(!locked && listener && mask==(EVENT_MASK(28)|EVENT_MASK(29)));
    for (unsigned p=12; p<=26; ++p) assert(cols[p]);
    for (unsigned p=4; p<=9; ++p) assert(edges[p]);
    assert(ticks==40 || (ticks==400 && (PWR->CR0 & PWR_CR0_FCLKSD)));
    if (wake_at==IN_WAIT) row_event();
    if (wake_at==CABLE_EDGE) {
        pins[HS_BAT_CABLE_PIN]=!pins[HS_BAT_CABLE_PIN];
        in_irq=true;
        callbacks[HS_BAT_CABLE_PIN](args[HS_BAT_CABLE_PIN]);
        in_irq=false;
    }
    if (wake_at==UART) { rx_byte=true; events |= EVENT_MASK(29); }
    if (wake_at==LATE_UART) rx_byte=true;
    if (wake_at==MISSED_CABLE_IRQ) pins[HS_BAT_CABLE_PIN]=!pins[HS_BAT_CABLE_PIN];
    if (wake_at!=TIMEOUT && wake_at<=CABLE_EDGE) assert(events & mask);
    else assert(!(events & mask));
    requested=ticks;
    return chEvtGetAndClearEvents(mask);
}
#include "../firmware/nut_wait.inc"

static void wait_test(void) {
    for (row_pin=5; row_pin<=9; ++row_pin) {
        for (wake_at=TIMEOUT; wake_at<=MISSED_CABLE_IRQ; ++wake_at) {
            unsigned before=rx_calls;
            events=EVENT_MASK(28)|EVENT_MASK(2); // stale and unrelated events
            requested=0;
            pins[HS_BAT_CABLE_PIN]=wake_at==CABLE;
            PWR->CR0 = 1;
            nut_wait_input(20);
            assert(matrix_can_read()==(wake_at!=TIMEOUT));
            assert(matrix_can_read()); // Never skip two scans on one timeout.
            assert(requested==((wake_at==HELD || wake_at==CABLE) ? 0 : 400));
            assert(PWR->CR0==1 && !edges[HS_BAT_CABLE_PIN] && !callbacks[HS_BAT_CABLE_PIN]);
            assert(rx_calls==before+(wake_at==UART || wake_at==LATE_UART) && !listener && !locked && events==EVENT_MASK(2));
            for (unsigned p=5; p<=26; ++p) assert(!edges[p] && !cols[p] && !callbacks[p]);
        }
    }
    wake_at=TIMEOUT; row_pin=5; pins[HS_BAT_CABLE_PIN]=false;
    vectors=false;
    nut_clear_stop_events();
    nut_wait_input(2);
    assert(vectors && requested==40 && !matrix_can_read());
    PWR->CR0=9;
    nut_wait_input(20);
    assert(PWR->CR0==9 && !matrix_can_read());
    PWR->CR0=0;
    // Held before the next WFI, even if the edge fell between sampling passes.
    wake_at=HELD; requested=0; nut_wait_input(20);
    assert(!requested && matrix_can_read());
    wake_at=TIMEOUT;
    bool *guards[]={&nut_keys_busy, &nut_debouncing, &busy, &partial_rx, &pins[HS_BAT_CABLE_PIN]};
    for (unsigned i=0; i<sizeof(guards)/sizeof(guards[0]); ++i) {
        nut_wait_input(2);
        *guards[i]=true;
        assert(matrix_can_read());
        *guards[i]=false;
    }
    puts("Idle scan: all five rows, timeout, missed/late IRQ, UART, cable and one-shot guards OK");
}
