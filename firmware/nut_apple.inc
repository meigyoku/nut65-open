// SPDX-License-Identifier: GPL-2.0-or-later
// Apple Accessory Design Guidelines, Tables 14-3/14-4. System and Consumer
// are different usage pages. In particular Consumer 0x9B is NOT Focus.
_Static_assert(MAC_SPOT == 0x7E16 && MAC_GLOBE == 0x7E17 && MAC_DICT == 0x7E18 &&
               MAC_FOCUS == 0x7E19 && MAC_SIRI == 0x7E1E && MAC_MCTL == 0x7E1F,
               "VIA Apple key positions changed");

// One HID usage per page. The macro and any number of physical positions
// can hold the same usage. A different usage supersedes every older owner.
typedef struct {
    uint16_t usage;
    uint8_t owners[(1 + MATRIX_ROWS * MATRIX_COLS + 7) / 8]; // bit 0 = macro
} nut_media_page_t;
static nut_media_page_t consumer_page, system_page;

// Called before changing the transport, while the previous host is selected.
void nut_apple_release(void) {
    if (consumer_page.usage) {
        consumer_page = (nut_media_page_t){0};
        host_consumer_send(0);
    }
    if (system_page.usage) {
        system_page = (nut_media_page_t){0};
        host_system_send(0);
    }
}

static bool nut_media_send(uint16_t keycode, bool pressed, uint8_t owner) {
    uint16_t usage;
    bool system = false;
    switch (keycode) {
        case MAC_SPOT:  usage = AC_SEARCH; break;
        case MAC_GLOBE: usage = AC_NEXT_KEYBOARD_LAYOUT_SELECT; break;
        case MAC_DICT:  usage = 0x00D8; break;
        case MAC_SIRI:  usage = 0x00CF; break;
        case MAC_MCTL:  usage = AC_DESKTOP_SHOW_ALL_WINDOWS; break;
        case MAC_FOCUS:
            // The module's A4 bitmap defines only Power, Sleep and Wake.
            if (pressed && wireless_get_current_devs() != DEVS_USB) return true;
            system = true;
            usage = 0x009B;
            break;
        default:
            if (IS_SYSTEM_KEYCODE(keycode)) {
                system = true;
                usage = KEYCODE2SYSTEM(keycode);
            } else if (IS_CONSUMER_KEYCODE(keycode)) {
                usage = KEYCODE2CONSUMER(keycode);
            } else return false;
    }
    nut_media_page_t *page = system ? &system_page : &consumer_page;
    // QMK can clear or replace a page directly (for example on Magic keys).
    if (page->usage && page->usage != (system ? host_last_system_usage() : host_last_consumer_usage()))
        *page = (nut_media_page_t){0};
    const uint8_t bit = 1u << (owner & 7);
    uint8_t *slot = &page->owners[owner >> 3];
    if (pressed) {
        if (keycode >= MAC_SPOT && wireless_get_current_devs() != DEVS_USB && *md_getp_state() != MD_STATE_CONNECTED) {
            // Ask the original slot to reconnect. Never queue a deferred
            // Spotlight, Dictation, Globe, Siri or Mission Control action.
            nut_radio_request();
            return true;
        }
        if (page->usage == usage) {
            *slot |= bit;
            return true;
        }
        *page = (nut_media_page_t){.usage = usage};
        *slot = bit;
    } else {
        if (page->usage != usage || !(*slot & bit)) return true;
        *slot &= ~bit;
        for (uint8_t i = 0; i < sizeof(page->owners); ++i)
            if (page->owners[i]) return true;
        page->usage = 0;
        usage = 0;
    }
    if (system) host_system_send(usage);
    else host_consumer_send(usage);
    return true;
}

static bool nut_media_key(uint16_t keycode, bool pressed, keypos_t pos) {
    if (pos.row >= MATRIX_ROWS || pos.col >= MATRIX_COLS) return false;
    return nut_media_send(keycode, pressed, 1 + pos.row * MATRIX_COLS + pos.col);
}

bool nut_macro_media(uint8_t keycode, bool pressed) {
    return nut_media_send(keycode, pressed, 0);
}
