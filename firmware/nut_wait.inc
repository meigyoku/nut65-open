// SPDX-License-Identifier: GPL-2.0-or-later
// WB32FQ95. The CPU waits in WFI, with TIM2 and UART3 still running.
// Only this thread consumes these two bits, reserved while in nut_wait_input().
#define NUT_ROW_EVENT EVENT_MASK(28)
#define NUT_RX_EVENT  EVENT_MASK(29)
static const pin_t wake_rows[] = MATRIX_ROW_PINS;
static const pin_t wake_cols[] = MATRIX_COL_PINS;
static bool row_vectors_ready;
static bool empty_timeout;
_Static_assert(DIODE_DIRECTION == ROW2COL && MATRIX_ROWS == 6 && MATRIX_COLS == 15, "Check wake wiring");
_Static_assert(CH_CFG_ST_FREQUENCY == 20000, "Check system tick");
_Static_assert(CH_CFG_ST_RESOLUTION == 16 && CH_CFG_INTERVALS_SIZE == 32 &&
               CH_CFG_ST_TIMEDELTA == 2 && WB32_ST_USE_TIM2, "Require tickless TIM2");
enum { NUT_LIGHT_MS = 2, NUT_DEEP_MS = 20 };

static void nut_row_irq(void *thread) {
    chSysLockFromISR();
    chEvtSignalI(thread, NUT_ROW_EVENT);
    chSysUnlockFromISR();
}

static bool nut_any_wake_row_low(void) {
    for (unsigned i = 0; i < MATRIX_ROWS; ++i)
        if (wake_rows[i] != NO_PIN && !gpio_read_pin(wake_rows[i])) return true;
    return false;
}

// QMK still services its tick and tasks on a skipped scan. Consume this hint
// once. A key arriving after the last sample will also be checked before WFI.
bool matrix_can_read(void) {
    if (!empty_timeout) return true;
    empty_timeout = false;
    return nut_keys_busy || nut_debouncing || nut_radio_pending() || smsg_is_busy() ||
           md_rx_pending() || readPin(HS_BAT_CABLE_PIN) != charging_state;
}

// The legacy battery cutoff path arms additional lines and disables their
// vectors on return. Release those edges before any subsequent normal wait.
static void nut_clear_stop_events(void) {
    chSysLock();
    for (unsigned i = 0; i < MATRIX_ROWS; ++i)
        if (wake_rows[i] != NO_PIN) palDisableLineEventI(wake_rows[i]);
    palDisableLineEventI(HS_BAT_CABLE_PIN);
    palDisableLineEventI(A12);
    palDisableLineEventI(UART_RX_PIN);
    row_vectors_ready = false;
    chSysUnlock();
}

static void nut_wait_input(uint8_t timeout_ms) {
    const eventmask_t mask = NUT_ROW_EVENT | NUT_RX_EVENT;
    event_listener_t rx;
    thread_t *thread = chThdGetSelfX();
    // Arm before sampling. Both an edge just before the wait and a key
    // already held when the interrupt is enabled must reach the next scan.
    chEvtGetAndClearEvents(mask);
    chEvtRegisterMaskWithFlags(chnGetEventSource(&UART_DRIVER), &rx, NUT_RX_EVENT, CHN_INPUT_AVAILABLE);
    chSysLock();
    if (!row_vectors_ready) {
        irqInit();
        row_vectors_ready = true;
    }
    for (unsigned i = 0; i < MATRIX_COLS; ++i) {
        if (wake_cols[i] == NO_PIN) continue;
        gpio_write_pin_low(wake_cols[i]);
        gpio_set_pin_output_open_drain(wake_cols[i]);
    }
    for (unsigned i = 0; i < MATRIX_ROWS; ++i) {
        if (wake_rows[i] == NO_PIN) continue;
        palSetLineCallbackI(wake_rows[i], nut_row_irq, thread);
        palEnableLineEventI(wake_rows[i], PAL_EVENT_MODE_FALLING_EDGE);
    }
    palSetLineCallbackI(HS_BAT_CABLE_PIN, nut_row_irq, thread);
    palEnableLineEventI(HS_BAT_CABLE_PIN, PAL_EVENT_MODE_BOTH_EDGES);
    chSysUnlock();

    waitInputPinDelay();
    empty_timeout = false;
    if (!nut_any_wake_row_low() && !md_rx_pending() && readPin(HS_BAT_CABLE_PIN) == charging_state) {
        // RM2905025 §5.4.1. FCLKSD divides core FCLK only during hardware
        // Sleep. Do not change the running PLL, UART baud or TIM2 prescaler.
        bool slow = timeout_ms == NUT_DEEP_MS && !(PWR->CR0 & PWR_CR0_FCLKSD);
        if (slow) PWR->CR0 |= PWR_CR0_FCLKSD;
        eventmask_t wake = chEvtWaitAnyTimeout(mask, TIME_MS2I(timeout_ms));
        if (slow) PWR->CR0 &= ~PWR_CR0_FCLKSD;
        // Check levels with every column still driven, even if EXTI missed
        // the edge. An actual event always gets a full scan.
        empty_timeout = !wake && !nut_any_wake_row_low();
    }

    chSysLock();
    palDisableLineEventI(HS_BAT_CABLE_PIN);
    for (unsigned i = 0; i < MATRIX_ROWS; ++i)
        if (wake_rows[i] != NO_PIN) palDisableLineEventI(wake_rows[i]);
    for (unsigned i = 0; i < MATRIX_COLS; ++i)
        if (wake_cols[i] != NO_PIN) gpio_set_pin_input_high(wake_cols[i]);
    chSysUnlock();
    chEvtUnregister(chnGetEventSource(&UART_DRIVER), &rx);
    // Allow every row to rise before the first column is selected again.
    wait_us(30);
    // Process an already received link-state frame before a zero-debounce
    // key can reach the radio. The ordinary main loop handles partial frames.
    if (chEvtGetAndClearEvents(mask)) empty_timeout = false;
    if (uart_available()) {
        empty_timeout = false;
        md_main_task();
    }
}
