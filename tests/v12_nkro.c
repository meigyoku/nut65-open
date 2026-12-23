// SPDX-License-Identifier: GPL-2.0-or-later
// Observe the actual A1/A2 packets the scheduler commits to the mock UART.
#include "radio_fixture.inc"

enum { BASE = 1, BITMAP = 2 };
static report_keyboard_t primary;
static uint8_t overflow[MD_SND_CMD_NKRO_LEN];
static unsigned orders;

static void set(report_nkro_t *r, unsigned key, bool press) {
    if (press) r->bits[key / 8] |= 1u << (key % 8);
    else r->bits[key / 8] &= ~(1u << (key % 8));
}

static void send_check(report_nkro_t *r, unsigned pages) {
    tx = 0;
    wireless_send_nkro(r);
    drain();
    unsigned i = 0;
    if (pages & BASE) {
        assert(i < tx && log_tx[i][0] == MD_SND_CMD_SEND_KB);
        memcpy(&primary, log_tx[i++] + 1, sizeof primary);
    }
    if (pages & BITMAP) {
        assert(i < tx && log_tx[i][0] == MD_SND_CMD_SEND_NKRO);
        memcpy(overflow, log_tx[i++] + 1, sizeof overflow);
    }
    if (i != tx) fprintf(stderr, "Expected %u page(s), got %u (A1[0]=%u A2[1]=%u)\n",
                         i, tx, log_tx[0][3], log_tx[1][2]);
    assert(i == tx);
    report_nkro_t actual = {.mods = primary.mods};
    memcpy(actual.bits, overflow, sizeof overflow);
    for (unsigned n = 0; n < KEYBOARD_REPORT_KEYS; ++n) {
        unsigned key = primary.keys[n];
        if (!key) continue;
        assert(key < NKRO_REPORT_BITS * 8);
        assert(!(actual.bits[key / 8] & (1u << (key % 8))));
        set(&actual, key, true);
    }
    report_nkro_t empty = {0};
    assert(!memcmp(&actual, r ? r : &empty, sizeof actual));
}

// Hold four overflow keys as all six primary keys are released in every order.
static void permutations(report_nkro_t *r, unsigned remaining) {
    if (!remaining) {
        ++orders;
        assert(overflow[1] == 0x3c);
        return;
    }
    for (unsigned i = 0; i < 6; ++i) if (remaining & (1u << i)) {
        set(r, i + 4, false); send_check(r, BASE);
        permutations(r, remaining ^ (1u << i));
        set(r, i + 4, true); send_check(r, BASE);
    }
}

static void run_slot(uint8_t slot) {
    wireless_init();
    wls_devs = slot;
    *md_getp_state() = MD_STATE_CONNECTED;
    nut_radio_reset(); drain();
    report_nkro_t r = {0};
    for (unsigned k = 4; k < 10; ++k) set(&r, k, true);
    send_check(&r, BASE);
    set(&r, 10, true); send_check(&r, BITMAP);
    set(&r, 4, false); send_check(&r, BASE);
    assert(!primary.keys[0] && overflow[1] == 4);
    send_check(&r, 0); // identical snapshot is silent
    set(&r, 4, true); send_check(&r, BASE);
    for (unsigned k = 11; k < 14; ++k) set(&r, k, true);
    send_check(&r, BITMAP);
    orders = 0;
    permutations(&r, 63);
    assert(orders == 720);
    set(&r, 4, false); send_check(&r, BASE);
    set(&r, 10, false); send_check(&r, BITMAP);
    set(&r, 10, true); send_check(&r, BASE); // new press may occupy a free slot
    r.mods = 2; send_check(&r, BASE);
    send_check(NULL, BASE | BITMAP);
    send_check(NULL, 0);

    // A high usage must evict a low usage from a full base. A seventh high
    // usage cannot fit until another high key is released.
    r = (report_nkro_t){0};
    for (unsigned k = 106; k <= 111; ++k) set(&r, k, true);
    send_check(&r, BASE);
    for (unsigned k = 112; k <= 117; ++k) {
        set(&r, k, true); send_check(&r, BASE | BITMAP);
    }
    set(&r, 118, true);
    tx = 0; wireless_send_nkro(&r); drain();
    assert(tx == 0 && overflow[13] == 0xfc);
    set(&r, 112, false); send_check(&r, BASE);
    for (unsigned k = 113; k <= 118; ++k) {
        set(&r, k, false); send_check(&r, BASE);
    }
    send_check(NULL, BITMAP);
    printf("NKRO slot %u: A-G release, %u orders, re-press, 6 high slots and NULL clear OK\n", slot, orders);
}

int main(void) {
    run_slot(DEVS_2G4);
    run_slot(DEVS_BT1);
    run_slot(DEVS_BT2);
    run_slot(DEVS_BT3);
}
