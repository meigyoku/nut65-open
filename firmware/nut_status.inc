// SPDX-License-Identifier: GPL-2.0-or-later
// Fn is a real momentary layer key, independent of the Apple Globe HID usage.
enum { NUT_HOLD_MS = 3000, NUT_LINK_MS = 30000 };
enum { SIGNAL_IDLE, SIGNAL_WAIT, SIGNAL_PAIR, SIGNAL_OK, SIGNAL_FAIL };
static struct {
    bool fn, showing, muted, chord, confirm;
    uint8_t hold_layer;
    keypos_t fn_pos, trigger;
    uint16_t battery_keys[MATRIX_ROWS];
    uint16_t hold;
    uint32_t hold_at;
    uint8_t signal, previous_link;
    uint32_t signal_at;
} panel;

static bool nut_same_key(keypos_t a, keypos_t b) {
    return a.row == b.row && a.col == b.col;
}

static void nut_signal(uint8_t signal) {
    panel.signal = signal;
    panel.signal_at = timer_read32();
}

// A late pairing result can arrive after the ordinary light-off deadline.
static bool nut_pair_feedback(void) {
    return panel.signal == SIGNAL_PAIR || panel.signal == SIGNAL_OK || panel.signal == SIGNAL_FAIL;
}

static uint8_t nut_link(uint8_t dev) {
    if (dev != DEVS_USB) return *md_getp_state();
    return USB_DRIVER.state == USB_ACTIVE && USB_DRIVER.configuration ?
           MD_STATE_CONNECTED : MD_STATE_DISCONNECTED;
}

static void nut_link_start(uint8_t dev, bool pair) {
    panel.previous_link = nut_link(dev);
    nut_signal(pair ? SIGNAL_PAIR : panel.previous_link == MD_STATE_CONNECTED ? SIGNAL_OK : SIGNAL_WAIT);
}

static void nut_link_task(void) {
    uint8_t link = nut_link(wireless_get_current_devs());
    if (link != panel.previous_link) {
        panel.previous_link = link;
        if (link == MD_STATE_CONNECTED) {
            if (wireless_get_current_devs() != DEVS_USB) radio_setup_pending = true;
            nut_signal(SIGNAL_OK);
            led_wakeup();
        } else if (link == MD_STATE_PAIRING) nut_signal(SIGNAL_PAIR);
        else if (link == MD_STATE_REJECT) nut_signal(SIGNAL_FAIL);
        else if (panel.signal != SIGNAL_PAIR) nut_signal(SIGNAL_WAIT);
    }
    uint32_t elapsed = timer_elapsed32(panel.signal_at);
    if ((panel.signal == SIGNAL_OK && elapsed >= 720) ||
        (panel.signal == SIGNAL_FAIL && elapsed >= 900) ||
        (panel.signal != SIGNAL_IDLE && elapsed >= NUT_LINK_MS))
        nut_signal(SIGNAL_IDLE);
}

static void nut_fn_up(void) {
    panel.fn = false;
    if (panel.chord) panel.hold = 0;
}

// Also called before a VIA write or macro can invalidate the original chord.
void nut_cancel_reset(void) {
    if (panel.hold == EE_CLR) {
        panel.hold = 0;
        panel.confirm = false;
    }
}

// Observe releases before any recording, layer or VIA handling can consume them.
static void nut_observe(uint16_t keycode, keyrecord_t *record) {
    keypos_t pos = record->event.key;
    if (pos.row >= MATRIX_ROWS || pos.col >= MATRIX_COLS) return;
    if (record->event.pressed && panel.hold == EE_CLR) panel.hold = 0;
    if (!record->event.pressed) {
        if (panel.fn && nut_same_key(panel.fn_pos, pos)) nut_fn_up();
        if (panel.hold && nut_same_key(panel.trigger, pos)) panel.hold = 0;
    } else if (keycode == MO(_FL) || keycode == MO(_MFL)) {
        panel.fn = true;
        panel.fn_pos = pos;
    }
}

static uint8_t nut_channel(uint16_t keycode) {
    switch (keycode) {
        case KC_BT1: return DEVS_BT1;
        case KC_BT2: return DEVS_BT2;
        case KC_BT3: return DEVS_BT3;
        case KC_2G4: return DEVS_2G4;
        default: return DEVS_USB;
    }
}

static bool nut_shortcut(uint16_t keycode, keyrecord_t *record) {
    // A battery request is explicit (default Fn + Space), even with RGB disabled.
    // Track the switch, so releasing Fn first or editing the keymap cannot latch it.
    if (keycode == HS_BATQ) {
        keypos_t pos = record->event.key;
        if (record->event.pressed && pos.row < MATRIX_ROWS && pos.col < MATRIX_COLS) {
            panel.battery_keys[pos.row] |= 1u << pos.col;
            panel.showing = true;
            battery_known = false;
        }
        return true;
    }
    const bool service = keycode == EE_CLR;
    if (!service && keycode != SYS_CUT && (keycode < KC_BT1 || keycode > KC_USB)) return false;
    if (!record->event.pressed || record->event.key.row >= MATRIX_ROWS || record->event.key.col >= MATRIX_COLS) return true;

    panel.hold = 0;
    if (service) {
        panel.hold_layer = read_source_layers_cache(record->event.key);
        panel.confirm = false;
    } else if (keycode != SYS_CUT) {
        uint8_t dev = nut_channel(keycode);
        uint8_t current = wireless_get_current_devs();
        usb_auto_manual();
        if (dev == current && dev == DEVS_USB) {
            eeconfig_confinfo_update(); // Pin an automatically selected USB connection.
            nut_link_start(dev, false);
        } else {
            // The cached CONNECTED flag can outlive the host. A short press
            // explicitly reselects even the current slot, without pairing.
            wireless_devs_change(current, dev, false);
            if (current == dev) {
                panel.previous_link = nut_link(dev);
                nut_signal(panel.previous_link == MD_STATE_CONNECTED ? SIGNAL_IDLE : SIGNAL_WAIT);
            }
        }
        hs_rgb_blink_set_timer(timer_read32());
        if (dev == DEVS_USB) return true;
    }
    // A third key cannot mutate this operation, and a new slot replaces it.
    panel.hold = keycode;
    panel.chord = panel.fn;
    panel.hold_at = timer_read32();
    panel.trigger = record->event.key;
    return true;
}

static void nut_hold_task(void) {
    if (panel.fn && !matrix_is_on(panel.fn_pos.row, panel.fn_pos.col)) nut_fn_up();
    if (!panel.hold) return;
    if (!matrix_is_on(panel.trigger.row, panel.trigger.col) || rgbrec_is_started()) {
        panel.hold = 0;
        return;
    }
    if (panel.hold == EE_CLR) {
        if (timer_elapsed32(panel.hold_at) <= 5000u) return;
        // Wait for another scan after crossing the deadline. A stalled main
        // loop must not confirm a destructive hold from an old cooked matrix.
        if (!panel.confirm || nut_debouncing) {
            panel.confirm = true;
            return;
        }
        uint16_t code = panel.hold;
        panel.hold = 0;
        // A remapped LT/OSL can leave its layer without a normal Fn release.
        if (layer_switch_get_layer(panel.trigger) != panel.hold_layer) return;
        if (dynamic_keymap_get_keycode(panel.hold_layer, panel.trigger.row, panel.trigger.col) != code) return;
        hs_reset_settings();
        return;
    }
    if (timer_elapsed32(panel.hold_at) < NUT_HOLD_MS || nut_debouncing) return;
    uint16_t code = panel.hold;
    panel.hold = 0;
    if (code == SYS_CUT) {
        bool mac = !keymap_is_mac_system();
        set_single_persistent_default_layer(mac ? _MBL : _BL);
        layer_move(0);
        md_send_devctrl_bat(mac ? 0x80 : 0x81);
    } else {
        uint8_t dev = nut_channel(code);
        if (dev != wireless_get_current_devs() || dev == DEVS_USB) return;
        wireless_devs_change(dev, dev, true);
        hs_rgb_blink_set_timer(timer_read32());
    }
}

static bool nut_led_status_requested(void) {
    return panel.showing || panel.signal != SIGNAL_IDLE;
}

static bool nut_music_muted(void) {
    return panel.showing && !music_ms;
}

static void nut_status_task(void) {
    nut_hold_task();
    nut_link_task();
    if (panel.showing) {
        panel.showing = false;
        for (uint8_t r = 0; r < MATRIX_ROWS; ++r) {
            panel.battery_keys[r] &= matrix_get_row(r);
            if (panel.battery_keys[r]) panel.showing = true;
        }
    }
    // Give B6 back to the LED chain for the temporary bar. A B7 pulse must
    // finish first. Never write a temporary view to flash.
    bool mute = confinfo.hs_music_cut && nut_music_muted();
    if (mute != panel.muted) {
        panel.muted = mute;
        if (mute) gpio_write_pin_low(HS_MUSIC_CUT_PIN);
        else if (confinfo.hs_music_cut && rgb_matrix_power_enabled()) gpio_write_pin_high(HS_MUSIC_CUT_PIN);
    }
}

// QMK normally skips all indicators when VIA disables the entire RGB matrix.
// Request one temporary dark effect without changing the saved or live mode.
static bool nut_boot_active(void);
bool nut_status_frame(void) {
    return nut_boot_active() || panel.showing || (!rgb_matrix_is_enabled() && panel.signal != SIGNAL_IDLE);
}

static void nut_draw_status(void) {
    if (!panel.showing && panel.signal == SIGNAL_IDLE) return;
    if (panel.showing || !rgb_matrix_is_enabled()) rgb_matrix_set_color_all(0, 0, 0);
    if (panel.showing) {
        nut_draw_bar(true);
        if (panel.signal == SIGNAL_IDLE) return;
    }
    uint8_t dev = wireless_get_current_devs();
    uint8_t led;
    switch (dev) {
        case DEVS_BT1: led = HS_RGB_BLINK_INDEX_BT1; break;
        case DEVS_BT2: led = HS_RGB_BLINK_INDEX_BT2; break;
        case DEVS_BT3: led = HS_RGB_BLINK_INDEX_BT3; break;
        case DEVS_2G4: led = HS_RGB_BLINK_INDEX_2G4; break;
        case DEVS_USB: led = HS_RGB_BLINK_INDEX_USB; break;
        default: return;
    }
    uint32_t t = timer_elapsed32(panel.signal_at);
    uint8_t level = 100;
    switch (panel.signal) {
        case SIGNAL_WAIT: if ((t / 500) & 1) level = 0; break;
        case SIGNAL_PAIR: if ((t / 150) & 1) level = 0; break;
        case SIGNAL_OK: level = t < 120 || (t >= 240 && t < 360) ? 160 : 0; break;
        case SIGNAL_FAIL:
            rgb_matrix_set_color(led, (t / 150) & 1 ? 0 : 150, 0, 0);
            return;
    }
    if (panel.showing && !level) level = 20;
    if (dev == DEVS_USB) rgb_matrix_set_color(led, level, level, level);
    else if (dev == DEVS_2G4) rgb_matrix_set_color(led, 0, level, 0);
    else rgb_matrix_set_color(led, 0, 0, level);
}
