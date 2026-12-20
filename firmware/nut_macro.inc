// SPDX-License-Identifier: GPL-2.0-or-later
// Included in dynamic_keymap.c. Stream the VIA slot from the existing EEPROM
// cache. No second copy of the macro, event queue, sleeping or nested scan.
#include "wireless.h"
#include "action_util.h"
#include "report.h"
#include "timer.h"
#include "nut.h"
#include <string.h>

extern bool nut_usb_report_ready(void);
extern bool nut_usb_active(void);
extern void nut_cancel_reset(void);
extern bool nut_macro_media(uint8_t code, bool pressed);
extern void nut_macro_mouse(uint8_t code, bool pressed);
extern bool nut_storage_fault;

static struct {
    uint32_t since, blocked_at;
    uint16_t cursor, delay;
    uint8_t held[29]; // bitmap of VIA basic keys through KC_RIGHT_GUI
    uint8_t slot, skip, tap, shifted;
    bool active, blocked;
} playback;

bool nut_macro_active(void) { return playback.active; }

static bool macro_held(uint8_t key) {
    return key <= KC_RIGHT_GUI && (playback.held[key >> 3] & (1u << (key & 7)));
}

// Merge into a temporary copy. Never modify QMK's physical keys or modifiers.
// Physical 6KRO keys take precedence if all six slots are occupied.
void nut_macro_merge6(report_keyboard_t *report) {
    report->mods |= playback.held[KC_LEFT_CTRL >> 3];
    for (uint8_t key = KC_A; key <= KC_EXSEL; key++) {
        if (!macro_held(key)) continue;
        uint8_t empty = KEYBOARD_REPORT_KEYS;
        for (uint8_t i = 0; i < KEYBOARD_REPORT_KEYS; i++) {
            if (report->keys[i] == key) { empty = KEYBOARD_REPORT_KEYS; break; }
            if (!report->keys[i] && empty == KEYBOARD_REPORT_KEYS) empty = i;
        }
        if (empty < KEYBOARD_REPORT_KEYS) report->keys[empty] = key;
    }
}

void nut_macro_merge_nkro(report_nkro_t *report) {
    report->mods |= playback.held[KC_LEFT_CTRL >> 3];
    // KC_EXSEL (0xa4) shares a byte with system keys.
    for (unsigned i = 0; i < KC_EXSEL / 8; i++) report->bits[i] |= playback.held[i];
    report->bits[KC_EXSEL / 8] |= playback.held[KC_EXSEL / 8] & ((2u << (KC_EXSEL & 7)) - 1u);
}

static void macro_edge(uint8_t code, bool down) {
    if (macro_held(code) == down) return;
    const uint8_t bit = 1u << (code & 7);
    if (down) playback.held[code >> 3] |= bit;
    else playback.held[code >> 3] &= ~bit;
    if (IS_BASIC_KEYCODE(code) || IS_MODIFIER_KEYCODE(code)) send_keyboard_report();
    else if (IS_MOUSE_KEYCODE(code)) nut_macro_mouse(code, down);
    else nut_macro_media(code, down);
}

void nut_macro_cancel(void) {
    if (!playback.active) return;
    playback.active = false;
    bool keyboard = false;
    for (unsigned i = 0; i < sizeof(playback.held); i++) {
        uint8_t bits = playback.held[i];
        while (bits) {
            uint8_t key = i * 8 + __builtin_ctz(bits);
            bits &= bits - 1;
            if (IS_MOUSE_KEYCODE(key)) nut_macro_mouse(key, false);
            else if (IS_SYSTEM_KEYCODE(key) || IS_CONSUMER_KEYCODE(key)) nut_macro_media(key, false);
            else keyboard = true;
        }
    }
    memset(&playback, 0, sizeof(playback));
    if (keyboard) send_keyboard_report();
}

static uint8_t macro_at(uint16_t offset) {
    if (offset >= DYNAMIC_KEYMAP_MACRO_EEPROM_SIZE) return 0;
    return eeprom_read_byte((const uint8_t *)DYNAMIC_KEYMAP_MACRO_EEPROM_ADDR + offset);
}

void dynamic_keymap_macro_send(uint8_t id) {
    nut_cancel_reset();
    // Last byte != 0 marks a partial or interrupted VIA upload.
    if (playback.active || nut_storage_fault || id >= DYNAMIC_KEYMAP_MACRO_COUNT ||
        macro_at(DYNAMIC_KEYMAP_MACRO_EEPROM_SIZE - 1)) return;
    const uint8_t dev = wireless_get_current_devs();
    if (dev == DEVS_USB ? !nut_usb_active() : *md_getp_state() != MD_STATE_CONNECTED) return;
    playback.active = true;
    playback.slot = dev;
    playback.skip = id;
}

void nut_macro_task(void) {
    if (!playback.active) return;
    uint8_t dev = wireless_get_current_devs();
    if (dev != playback.slot || nut_storage_fault ||
        (dev == DEVS_USB ? !nut_usb_active() : *md_getp_state() != MD_STATE_CONNECTED)) {
        nut_macro_cancel();
        return;
    }
    // Even finding a late slot is bounded. A corrupt/short buffer cannot wrap.
    for (unsigned budget = 32; playback.skip && budget; --budget) {
        if (playback.cursor >= DYNAMIC_KEYMAP_MACRO_EEPROM_SIZE) {
            nut_macro_cancel();
            return;
        }
        if (!macro_at(playback.cursor++)) --playback.skip;
    }
    if (playback.skip) return;
    const uint32_t now = timer_read32();
    if (now - playback.since < playback.delay) return;
    bool ready = dev == DEVS_USB ? nut_usb_report_ready() : !nut_radio_pending() && !smsg_is_busy();
    if (!ready) {
        if (!playback.blocked) {
            playback.blocked = true;
            playback.blocked_at = now;
        } else if (now - playback.blocked_at >= 500) nut_macro_cancel();
        return;
    }
    playback.blocked = false;
    playback.since = now;
    playback.delay = (dev == DEVS_USB || dev == DEVS_2G4) ? 1 : 8;

    // At most one key transition per turn, with physical reports going first.
    if (playback.shifted == 2) {
        playback.shifted = 1;
        macro_edge(playback.tap, true);
        return;
    }
    if (playback.tap) {
        uint8_t tap = playback.tap;
        playback.tap = 0;
        macro_edge(tap, false);
        return;
    }
    if (playback.shifted) {
        playback.shifted = 0;
        macro_edge(KC_LEFT_SHIFT, false);
        return;
    }
    uint8_t code = macro_at(playback.cursor++);
    uint8_t op = SS_TAP_CODE;
    if (code == SS_QMK_PREFIX) {
        op = macro_at(playback.cursor++);
        if (op == SS_DELAY_CODE) {
            uint16_t delay = 0;
            for (unsigned i = 0; i <= 4; i++) {
                uint8_t digit = macro_at(playback.cursor++);
                if (i && digit == '|') { playback.delay = delay; return; }
                if (i == 4 || digit < '0' || digit > '9') break;
                delay = 10 * delay + digit - '0';
            }
            nut_macro_cancel();
            return;
        }
        code = macro_at(playback.cursor++);
        if ((op != SS_TAP_CODE && op != SS_DOWN_CODE && op != SS_UP_CODE) ||
            !(IS_BASIC_KEYCODE(code) || IS_MODIFIER_KEYCODE(code) || IS_MOUSE_KEYCODE(code) ||
              IS_CONSUMER_KEYCODE(code) || IS_SYSTEM_KEYCODE(code))) {
            nut_macro_cancel();
            return;
        }
    } else {
        if (!code || code >= 128) { nut_macro_cancel(); return; }
        // NUT65 uses the stock QMK US ASCII table (no AltGr or dead keys).
        uint8_t key = pgm_read_byte(&ascii_to_keycode_lut[code]);
        if (!IS_BASIC_KEYCODE(key)) { nut_macro_cancel(); return; }
        // Apply implicit Shift only to this tap, never release an explicit hold.
        if (!macro_held(key) && (pgm_read_byte(&ascii_to_shift_lut[code >> 3]) & (1u << (code & 7))) && !macro_held(KC_LEFT_SHIFT)) {
            playback.shifted = 2;
            playback.tap = key;
            macro_edge(KC_LEFT_SHIFT, true);
            return;
        }
        code = key;
    }
    if (op == SS_TAP_CODE && !macro_held(code)) playback.tap = code;
    macro_edge(code, op != SS_UP_CODE);
}
