// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Both output pages are also the previous snapshot. Keep held keys on their
// page unless a new high usage needs a slot that only A1 can provide.
static inline void nut_split_report(const report_nkro_t *in, report_keyboard_t *base, uint8_t *extra) {
    base->mods = in->mods;
    report_nkro_t left = *in;
    for (unsigned i = 0; i < KEYBOARD_REPORT_KEYS; ++i) {
        uint8_t key = base->keys[i];
        if (!key) continue;
        unsigned byte = key / 8;
        uint8_t bit = 1u << (key % 8);
        if (byte < NKRO_REPORT_BITS && (left.bits[byte] & bit)) left.bits[byte] &= ~bit;
        else base->keys[i] = 0;
    }
    // Only the six base slots can represent usages >= 112 (e.g. VIA F21).
    // Move a representable key to the bitmap if one of those slots is needed.
    for (unsigned byte = MD_SND_CMD_NKRO_LEN; byte < NKRO_REPORT_BITS; ++byte) {
        while (left.bits[byte]) {
            unsigned bit = __builtin_ctz(left.bits[byte]);
            left.bits[byte] &= ~(1u << bit);
            unsigned slot = 0;
            while (slot < KEYBOARD_REPORT_KEYS && base->keys[slot]) ++slot;
            if (slot == KEYBOARD_REPORT_KEYS) {
                while (slot && base->keys[slot - 1] >= MD_SND_CMD_NKRO_LEN * 8) --slot;
                if (!slot) break; // All six slots already carry high usages.
                uint8_t old = base->keys[--slot];
                left.bits[old / 8] |= 1u << (old % 8);
            }
            base->keys[slot] = byte * 8 + bit;
        }
    }
    unsigned slot = 0;
    for (unsigned byte = 0; byte < MD_SND_CMD_NKRO_LEN; ++byte) {
        // Release absent bitmap keys and exclude survivors from slot allocation.
        extra[byte] &= left.bits[byte];
        left.bits[byte] &= ~extra[byte];
        while (left.bits[byte]) {
            unsigned bit = __builtin_ctz(left.bits[byte]);
            left.bits[byte] &= ~(1u << bit);
            while (slot < KEYBOARD_REPORT_KEYS && base->keys[slot]) ++slot;
            if (slot < KEYBOARD_REPORT_KEYS) base->keys[slot++] = byte * 8 + bit;
            else extra[byte] |= 1u << bit;
        }
    }
}
