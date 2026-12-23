// SPDX-License-Identifier: GPL-2.0-or-later
// Board-specific policy. The WB32 port still owns the clock and EXTI sequence.
void last_matrix_activity_trigger(void);
uint32_t hs_rgb_blink_get_timer(void);
void lpwr_stop_cb(void);
static bool nut_pair_feedback(void);
static bool nut_bat_fresh(void);
extern bool nut_macro_active(void);
extern void nut_macro_cancel(void);

// lights_asleep belongs to the keyboard idle policy. A dark keyboard can
// still be scanning at full speed and using the active battery poll period.
static bool lights_asleep, deep_idle, parking;
// A slot change or a new connection assigns true, restarting at step 1.
static uint8_t radio_setup_pending;
static enum { LED_RAIL_OFF, LED_RAIL_ON, LED_RAIL_DRAIN } led_rail;
static bool nut_led_status_requested(void);
static bool nut_music_muted(void);
void nut_led_reset_renderer(void);
static uint32_t park_since;
static uint8_t parked_dev;
static uint8_t charge_sent;
static uint32_t polled_at;
static bool battery_known;

// ws2812_init owns SPIM2 for the lifetime of the board and supplies a
// static SPIConfig. The flash is on a separate QSPI peripheral.
static const SPIConfig *led_spi_config;

bool rgb_matrix_power_enabled(void) { return led_rail == LED_RAIL_ON; }
bool wireless_battery_poll_enabled(void) { return false; }

// On ROW2COL an empty column did not pull any row low. Keep the complete OEM
// recovery time wherever a row actually needs to rise. Do not change sampling.
void matrix_output_unselect_delay(uint8_t line, bool key_pressed) {
    (void)line;
    if (key_pressed) wait_us(30);
    else wait_us(10);
}

// Cold boot and the battery STOP path leave B6/B7 as inputs. Set the
// latches before changing direction, with the strip and boost both off.
static void nut_led_pins_init(void) {
    // EEPROM reset can re-enter post_init in the middle of a music pulse.
    // End the pulse even when an active SPI transfer must keep its supply.
    music_ms = 0;
    gpio_write_pin_low(HS_MUSIC_MODE_PIN);
    gpio_write_pin_low(HS_MUSIC_CUT_PIN);
    if (led_rail != LED_RAIL_OFF) {
        if (confinfo.hs_music_cut && !nut_music_muted()) gpio_write_pin_high(HS_MUSIC_CUT_PIN);
        return;
    }
    gpio_write_pin_low(LED_POWER_EN_PIN);
    gpio_write_pin_low(HS_LED_BOOSTING_PIN);
    gpio_set_pin_output(HS_MUSIC_MODE_PIN);
    gpio_set_pin_output(HS_MUSIC_CUT_PIN);
    gpio_set_pin_output(HS_LED_BOOSTING_PIN);
    gpio_set_pin_output(LED_POWER_EN_PIN);
}

static bool nut_led_power_on(void) {
    // STOP will return B6/B7 to inputs. No late command may raise the rail
    // while the low-battery path owns the pins and parks the radio.
    if (parking || lower_sleep) return false;
    if (led_rail == LED_RAIL_ON) return true;
    if (led_spi_config) {
        if (spiStart(&WS2812_SPI_DRIVER, led_spi_config) != HAL_RET_SUCCESS) return false;
        spiSelect(&WS2812_SPI_DRIVER);
        led_spi_config = NULL;
    }
    if (led_rail == LED_RAIL_OFF) {
        gpio_write_pin_high(HS_LED_BOOSTING_PIN);
        gpio_write_pin_high(LED_POWER_EN_PIN);
        if (confinfo.hs_music_cut && !nut_music_muted()) gpio_write_pin_high(HS_MUSIC_CUT_PIN);
    }
    // Also discard a partial frame if an off request was cancelled in flight.
    nut_led_reset_renderer();
    led_rail = LED_RAIL_ON;
    return true;
}

// An all-black synchronized frame does not need two live LED supplies.
// Independent strip modes, recording and the board indicators own their light.
static bool nut_rgb_needed(void) {
    const bool enabled = rgb_matrix_is_enabled();
    if (enabled) {
        const uint8_t main_effect = rgb_matrix_get_mode();
        // Dark keeps the stored HSV, and strip effect 12 overwrites the bar
        // with black. CU has no separate main LEDs once the bar is overridden.
        bool matrix = main_effect == 45 || (main_effect != RGB_MATRIX_CUSTOM_NUT_DARK && rgb_matrix_get_val());
#if NUT_MODEL == 2
        matrix = matrix && nut_settings.mode == NUT_SYNC;
#endif
        const bool strip = nut_settings.mode == NUT_BATTERY ||
                           (nut_settings.mode == NUT_STRIP && confinfo.rgb_light_mode != 12);
        if (matrix || strip || rgbrec_is_started() || ind_status != ind_state_none) return true;
    }
    // A stopped renderer cannot retire one-shot pulses. Finish them at zero
    // brightness, or discard them on master-off so they never replay later.
    for (uint8_t i = 0; i < RGB_MATRIX_BLINK_COUNT; ++i) {
        if (!blink_rgbs[i].remain_time || blink_rgbs[i].index == RGB_MATRIX_BLINK_INDEX_BAT ||
            blink_rgbs[i].index == RGB_MATRIX_BLINK_INDEX_IND) continue;
        if (enabled) return true;
        blink_rgbs[i].remain_time = blink_rgbs[i].time = 0;
        blink_rgbs[i].flip = false;
    }
    if (!enabled) return false;
    if (host_keyboard_led_state().caps_lock || (!keymap_is_mac_system() && keymap_config.no_gui)) return true;
    return confinfo.hs_led_tog_flag && (charging_state || *md_getp_bat() <= BATTERY_CAPACITY_LOW);
}

static void nut_lights_sleep(bool sleep) {
    lights_asleep = sleep;
    // NUT_DARK (46) is still enabled: the independent strip may be in use.
    if (!sleep && (nut_rgb_needed() || confinfo.hs_music_cut || music_ms || nut_led_status_requested())) {
        nut_led_power_on();
        return;
    }

    if (led_rail != LED_RAIL_OFF) {
        // Block new renders and let the SPI IRQ finish without stalling input.
        // The existing 0% emergency cutoff must never wait on a stuck SPI.
        led_rail = LED_RAIL_DRAIN;
        if (!lower_sleep && WS2812_SPI_DRIVER.state == SPI_ACTIVE) return;
        gpio_write_pin_low(HS_MUSIC_MODE_PIN);
        gpio_write_pin_low(HS_MUSIC_CUT_PIN);
        gpio_write_pin_low(LED_POWER_EN_PIN);
        gpio_write_pin_low(HS_LED_BOOSTING_PIN);
        led_rail = LED_RAIL_OFF;
    }

    // Stop SPIM2 only for deep idle. A dark wake need not restart it.
    if (sleep && deep_idle && !led_spi_config &&
        WS2812_SPI_DRIVER.state == SPI_READY && WS2812_SPI_DRIVER.config) {
        led_spi_config = WS2812_SPI_DRIVER.config;
        spiStop(&WS2812_SPI_DRIVER);
    }
}

// Independent of both the RGB renderer and the user's two idle deadlines.
static void nut_check_battery(void) {
    static bool empty;
    static bool was_plugged;
    static uint32_t since;
    if (was_plugged != charging_state) {
        was_plugged = charging_state;
        // A wired zero must never be counted as a sample on battery.
        *md_getp_bat() = 0xff;
        battery_known = false;
    }
    if (charging_state || *md_getp_bat() > BATTERY_CAPACITY_STOP ||
        (!lower_sleep && timer_elapsed32(md_battery_time()) > 5000u)) {
        empty = false;
        lower_sleep = false;
    } else if (!empty) {
        empty = true;
        since = timer_read32();
    } else if (!lower_sleep && timer_elapsed32(since) >= 26000) {
        nut_macro_cancel();
        clear_keyboard();
        lower_sleep = true;
    }
}

static void nut_poll_battery(uint8_t charge) {
    // A raw edge can wake us several scans before its first report is queued.
    if (parking || lower_sleep || nut_debouncing || nut_radio_pending() || smsg_is_busy() || md_rx_pending()) return;
    // One low-priority command per empty queue. A key arriving while it is
    // in flight gets the next turn before the rest of the setup sequence.
    if (radio_setup_pending && !post_init_timer && wireless_get_current_devs() != DEVS_USB) {
        static const uint8_t setup[] = {0xFF, MD_SND_CMD_DEVCTRL_SLEEP_BT_DIS, MD_SND_CMD_DEVCTRL_SLEEP_2G4_DIS};
        md_send_devctrl(setup[radio_setup_pending - 1]);
        if (++radio_setup_pending == sizeof setup + 1) radio_setup_pending = 0;
        return;
    }
    if (charge != charge_sent) {
        charge_sent = charge;
        md_send_devctrl(charge);
        battery_known = false;
        return;
    }
    // A lost reply must not keep a stale high reading on a minute interval.
    // Keep the last sample for diagnostics. A low reading still polls at 1 s.
    const uint32_t period = (charging_state || *md_getp_bat() <= BATTERY_CAPACITY_LOW)
                                ? 1000 : (!nut_bat_fresh() ? 5000 :
                                          deep_idle ? 60000 : lights_asleep ? 15000 : 5000);
    if (!battery_known || timer_elapsed32(polled_at) >= period) {
        md_send_devctrl(MD_SND_CMD_DEVCTRL_INQVOL);
        polled_at = timer_read32();
        battery_known = true;
    }
}

// Active input stays on the normal scan path. Raw changes end the idle wait
// before the user's per-key debounce interval, whose clock can stop in WFI.
static void nut_idle(void) {
    const uint8_t dev = wireless_get_current_devs();
    if (parking || lower_sleep || nut_debouncing || nut_radio_pending() || post_init_timer ||
        smsg_is_busy() || usb_auto_pending() || music_ms || nut_macro_active() || md_rx_pending()) return;
    if (dev == DEVS_USB && readPin(HS_BAT_CABLE_PIN)) return;
    const uint32_t idle = last_input_activity_elapsed();
    // With every light off there is nothing to render, so a wireless keyboard
    // need not wait for the light sleep deadline. An edge ends this wait at
    // once, where the timed naps below had to run out first.
    const bool dark = dev != DEVS_USB && led_rail == LED_RAIL_OFF && idle >= 200;
    if ((lights_asleep || dark) && !nut_keys_busy) {
        uint8_t percent = *md_getp_bat();
        bool can_slow = deep_idle && !charging_state && !readPin(HS_BAT_CABLE_PIN) &&
                        !radio_setup_pending && percent > BATTERY_CAPACITY_LOW && nut_bat_fresh();
        nut_wait_input(can_slow ? NUT_DEEP_MS : NUT_LIGHT_MS);
        return;
    }
    if (dev == DEVS_USB) return;
    if (dev == DEVS_2G4) {
        if (idle >= 200 && !nut_keys_busy) chThdSleep(TIME_US2I(400));
    } else if (idle >= 12) {
        chThdSleep(TIME_US2I(600));
    }
}

// The only shutdown is the OEM 0% battery cutoff. Never share this state
// machine with ordinary idle, including when the host itself has gone away.
static void nut_cutoff(uint8_t dev) {
    if (!parking) {
        if (readPin(HS_BAT_CABLE_PIN) || smsg_is_busy()) return;
        nut_radio_prepare_cutoff();
        deep_idle = false;
        nut_lights_sleep(true);
        parking = true;
        parked_dev = dev;
        park_since = timer_read32();
        lpwr_set_state(LPWR_PRESLEEP);
        md_send_devctrl(MD_SND_CMD_DEVCTRL_USB);
        return;
    }
    if (lower_sleep && !readPin(HS_BAT_CABLE_PIN)) {
        if (timer_elapsed32(park_since) < 15 || smsg_is_busy()) return;
        lpwr_set_state(LPWR_STOP);
        lpwr_stop_cb();
        // The debounce clock must be counting before the next matrix scan.
        CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
        DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
        nut_clear_stop_events();
        if (lpwr_get_state() == LPWR_STOP) {
            park_since = timer_read32();
            return;
        }
    }
    parking = false;
    nut_led_pins_init();
    lpwr_set_state(LPWR_NORMAL);
    last_matrix_activity_trigger();
    if (dev == parked_dev && dev != DEVS_USB) {
        md_devs_change(dev, false);
        radio_setup_pending = true;
    }
    charge_sent = 0;
    nut_lights_sleep(false);
}

// Both stages retain LPWR_NORMAL, the existing radio connection, UART, clock
// and matrix state. The two deadlines are measured from the same last input.
void lpwr_task(void) {
    const uint8_t dev = wireless_get_current_devs();
    lpwr_set_timeout_manual(false);
    if (parking || lower_sleep) {
        nut_cutoff(dev);
        return;
    }
    const uint32_t idle = last_input_activity_elapsed();
    const bool cable = readPin(HS_BAT_CABLE_PIN);
    const bool active = nut_keys_busy || nut_debouncing || !idle || music_ms || rgbrec_is_started() ||
                        usb_auto_pending() || post_init_timer || cable != charging_state ||
                        nut_radio_pending() || nut_macro_active();
    const bool feedback = nut_pair_feedback();
    deep_idle = false;
    if (dev == DEVS_USB) {
        // Fn+T can leave USB selected on battery with no cable. Preserve that
        // selection, but avoid running the LEDs indefinitely after unplug.
        nut_lights_sleep(!active && !feedback && !cable && idle >= 30000);
        nut_radio_resting(false);
        return;
    }
    const nut_timeout_t t = dev == DEVS_2G4 ? nut_sleep.dongle : nut_sleep.bt;
    const bool pairing = *md_getp_state() == MD_STATE_PAIRING &&
                         timer_elapsed32(hs_rgb_blink_get_timer()) < 30000;
    // A connection flash may wake the LEDs while the keyboard is still
    // untouched. Preserve the same-slot wake marker across that interval.
    const bool deep_due = !active && !pairing && t.deep_min != NUT_DEEP_OFF && idle >= t.deep_min * 60000u;
    const bool resting = deep_due || (!active && !pairing && t.light_s && idle >= t.light_s * 1000u);
    nut_radio_resting(resting);
    deep_idle = deep_due && !feedback;
    if (deep_idle) nut_storage_idle(); // At most one 4 KB erase after a settings consolidation.
    nut_lights_sleep(resting && !feedback);
}
