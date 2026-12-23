// SPDX-License-Identifier: GPL-2.0-or-later
// The module firmware and host HID are outside this simulation. An ACK only
// retires a UART packet. Neither a retry nor a replay counts as a typed key.
#include "wake_stubs.inc"

static const uint8_t ack[] = {0x61, 0x0d, 0x0a};
static const uint8_t connected[] = {0x5b, 0x32, 0x8d};
static const uint8_t disconnected[] = {0x5b, 0x33, 0x8e};
static const uint8_t battery[] = {0x5c, 80, 0xac};
static uint8_t rx[32];
static unsigned rd, wr;

static void feed(const uint8_t *src, unsigned len) {
    if (rd == wr) rd = wr = 0;
    assert(wr + len <= sizeof rx);
    memcpy(rx + wr, src, len);
    wr += len;
}

static void uart_init(unsigned baud) { assert(baud == 115200); }
static bool uart_available(void) { return rd < wr; }
static uint8_t uart_read(void) { assert(rd < wr); return rx[rd++]; }

typedef struct {
    uint32_t at;
    report_keyboard_t keys;
    bool disconnected;
} key_frame_t;
static key_frame_t keys[64];
static unsigned nkeys, bitmaps, selects, cases;
static unsigned ack_delay;
static uint32_t ack_at, suppress_down_before;
static bool drop_next_release, nkro, trace;

static void uart_transmit(const uint8_t *data, unsigned len) {
    if (data[0] == 0x61) {
        assert(len == sizeof ack && !memcmp(data, ack, len));
        return; // MCU acknowledging a module notification
    }
    uint8_t sum = 0;
    for (unsigned i = 0; i + 1 < len; ++i) sum += data[i];
    assert(sum == data[len - 1]);
    ack_at = ms + ack_delay;
    switch (data[0]) {
        case MD_SND_CMD_SEND_KB: {
            assert(len == 10 && nkeys < sizeof keys / sizeof keys[0]);
            key_frame_t *frame = &keys[nkeys++];
            frame->at = ms;
            frame->disconnected = *md_getp_state() == MD_STATE_DISCONNECTED;
            memcpy(&frame->keys, data + 1, sizeof frame->keys);
            if (frame->keys.keys[0]) {
                if (ms < suppress_down_before) ack_at = UINT32_MAX;
            } else if (drop_next_release) {
                drop_next_release = false;
                ack_at = UINT32_MAX;
            }
            break;
        }
        case MD_SND_CMD_SEND_NKRO:
            assert(len == 16);
            // Every scripted chord fits in A1. No stale usages may hide in A2.
            for (unsigned i = 1; i + 1 < len; ++i) assert(!data[i]);
            ++bitmaps;
            break;
        case MD_SND_CMD_DEVCTRL:
            assert(len == 3);
            assert(data[1] == (wireless_get_current_devs() == DEVS_2G4 ? 0x30 :
                               0x30 + wireless_get_current_devs()));
            ++selects;
            break;
        default:
            assert(false);
    }
}

#include "module.c"
#include "wireless.c"

// Simulate an active board after wake. wireless_task() invokes this between
// the RX poll and the HID scheduler, as it does on the board.
void lpwr_task(void) { nut_radio_resting(false); }

// One keyboard scan followed by housekeeping per simulated millisecond. Calls
// that inject a report or a UART byte before step() run in the same iteration.
static void step(void) {
    if (ms == ack_at) feed(ack, sizeof ack);
    wireless_task();
    ++ms;
}

static void until(unsigned at) {
    assert(ms <= at);
    while (ms < at) step();
}

static void settled(void) {
    assert(!md_rx_pending() && !smsg_is_busy() && !nut_radio_pending());
    assert(!md_diag.bad_sum && !md_diag.queue_full);
}

static void init_slot(uint8_t slot) {
    ++cases;
    ms = 0;
    nkeys = selects = bitmaps = 0;
    ack_at = UINT32_MAX;
    suppress_down_before = 0;
    drop_next_release = nut_keys_busy = nut_debouncing = false;
    md_diag = (md_diag_t){0};
    wireless_init();
    *md_getp_state() = MD_STATE_NONE;
    wls_devs = slot;
    nut_radio_reset();
}

static void start(uint8_t slot) {
    init_slot(slot);
    feed(connected, sizeof connected);
    until(30);
    settled();
    assert(nkeys == 1 && bitmaps == 1 && !selects);
    nut_radio_resting(true);
    assert(sleep_target == slot);
    ms = nkeys = bitmaps = 0;
    ack_at = UINT32_MAX;
}

static void report(uint8_t mods, uint8_t code) {
    nut_keys_busy = mods || code;
    if (nkro) {
        report_nkro_t r = {.mods = mods};
        if (code) r.bits[code / 8] = 1u << (code % 8);
        wireless_send_nkro(&r);
    } else {
        wireless_send_keyboard(&(report_keyboard_t){.mods = mods, .keys = {code}});
    }
}

static void expect(unsigned i, uint8_t mods, uint8_t code) {
    report_keyboard_t r = {.mods = mods, .keys = {code}};
    assert(i < nkeys && !memcmp(&keys[i].keys, &r, sizeof r));
}

static void offline_on_wake(void) {
    feed(disconnected, sizeof disconnected);
    md_main_task(); // nut_wait_input() handles already available bytes
    assert(*md_getp_state() == MD_STATE_DISCONNECTED);
}

static void restore(unsigned at) {
    until(at);
    feed(connected, sizeof connected);
    until(at + 150);
    settled();
}

static void tap(void) {
    report(0, 4);
    until(20);
    report(0, 0);
}

static void online(uint8_t slot) {
    start(slot);
    tap();
    until(50);
    settled();
    assert(nkeys == 2 && !bitmaps && !selects && keys[0].at == 0 && keys[1].at == 20);
    expect(0, 0, 4);
    expect(1, 0, 0);
}

static void unknown_link(uint8_t slot) {
    init_slot(slot);
    nut_radio_resting(true);
    assert(!sleep_target);
    tap();
    restore(100);
    assert(nkeys == 1 && bitmaps == 1 && keys[0].at >= 100);
    expect(0, 0, 0);
}

// Probe both sides of the FIFO -> smsg handoff. The gap can leave a packet
// queued before md_poll sees a disconnect, even though no byte was sent yet.
enum arrival {
    WAKE, BEFORE_REPORT, AFTER_REPORT, SPLIT_AFTER_REPORT, SPLIT_9, STALE_10,
    LATE_1, LATE_20, LATE_40, BOTH_AT_40, ARRIVALS
};
static void interleaving(uint8_t slot, enum arrival when) {
    start(slot);
    if (when == WAKE) offline_on_wake();
    if (when == BEFORE_REPORT) feed(disconnected, 3);
    if (when == SPLIT_9 || when == STALE_10) {
        feed(disconnected, 1);
        md_main_task();
        assert(md_rx_pending());
    }
    report(0, 4);
    if (when == AFTER_REPORT || when == SPLIT_AFTER_REPORT) {
        assert(!nkeys);
        feed(disconnected, when == AFTER_REPORT ? 3 : 1);
    }
    if (when == LATE_1 || when == SPLIT_AFTER_REPORT) {
        until(1);
        if (when == LATE_1) feed(disconnected, 3);
        else feed(disconnected + 1, 2);
    }
    if (when == SPLIT_9 || when == STALE_10) {
        until(when == SPLIT_9 ? 9 : 10);
        assert(!nkeys && md_rx_pending());
        feed(disconnected + 1, 2);
    }
    until(20);
    if (when == LATE_20) feed(disconnected, 3);
    report(0, 0);
    until(40);
    if (when == LATE_40 || when == BOTH_AT_40) feed(disconnected, 3);
    if (when == BOTH_AT_40) feed(connected, 3);
    until(100);
    unsigned early = nkeys;
    if (when == BOTH_AT_40) {
        settled();
        assert(*md_getp_state() == MD_STATE_CONNECTED);
    } else {
        restore(100);
    }
    assert(nkeys >= 2 && nkeys <= 3 && !md_diag.tx_retries);
    expect(0, 0, 4);
    for (unsigned i = 1; i < nkeys; ++i) expect(i, 0, 0);
    if (when == WAKE || when == BEFORE_REPORT || when == AFTER_REPORT || when == SPLIT_AFTER_REPORT || when == SPLIT_9) {
        assert(!early && selects == 1 && bitmaps == 1 && keys[0].at == 100);
    }
    if (when == LATE_40) {
        // These two ACKed reports must never be blindly duplicated on reconnect.
        assert(early == 2 && nkeys == 3 && bitmaps == 1 && keys[2].at >= 100);
    }
    if (trace && (when == WAKE || when == AFTER_REPORT || when == STALE_10 || when == LATE_40))
        printf("  %s: A1 before recovery=%u, first down=%u ms, disconnected at TX=%u, unknown bytes=%u\n",
               when == WAKE ? "ready" : when == AFTER_REPORT ? "after submit" :
               when == STALE_10 ? "10 ms split" : "40 ms late (ACKed)",
               early, (unsigned)keys[0].at, keys[0].disconnected, md_diag.unknown);
}

static void ack_loss(uint8_t slot, unsigned resume_ack) {
    start(slot);
    suppress_down_before = resume_ack;
    tap();
    until(40);
    feed(disconnected, 3);
    until(100);
    feed(connected, 3);
    until(600);
    settled();
    assert(nkeys >= 2 && md_diag.tx_retries && md_diag.tx_retries <= MD_SEND_PKT_RETRY);
    unsigned downs = 0;
    while (downs < nkeys && keys[downs].keys.keys[0]) {
        expect(downs, 0, 4);
        ++downs;
    }
    // A recovered implementation may cancel the old transfer. UART retries
    // are allowed, but no new tap may follow a release or exhaust the queue.
    assert(downs && downs == 1u + md_diag.tx_retries && downs < nkeys);
    for (unsigned i = downs; i < nkeys; ++i) expect(i, 0, 0);
    if (trace) printf("  %s: down attempts=%u, last=%u ms, release=%u ms, drops=%u\n",
                      resume_ack == 100 ? "ACK resumes at 100 ms" : "no down ACK",
                      downs, (unsigned)keys[downs - 1].at, (unsigned)keys[downs].at, md_diag.key_dropped);
}

static void duplicate_ack(uint8_t slot) {
    start(slot);
    drop_next_release = true;
    tap();
    until(21);
    assert(nkeys == 2 && smsg_is_busy());
    feed(ack, sizeof ack); // stale ACK for the down, after the up went on wire
    step();
    if (trace) printf("  Untagged duplicate ACK without prior MCU retry (protocol limit), unconfirmed release retired=%u\n", !smsg_is_busy());
    until(80);
    settled();
    expect(0, 0, 4);
    for (unsigned i = 1; i < nkeys; ++i) expect(i, 0, 0);
}

static void expiry(uint8_t slot, unsigned at, bool held, bool switch_slot) {
    start(slot);
    offline_on_wake();
    tap();
    if (held) {
        until(30);
        report(2, 5);
    }
    if (switch_slot) {
        until(50);
        wireless_devs_change(slot, slot == DEVS_BT1 ? DEVS_2G4 : DEVS_BT1, false);
    }
    restore(at);
    assert(nkeys && keys[0].at >= at && bitmaps == 1);
    if (!switch_slot && at < 8000) {
        assert(nkeys == 2);
        expect(0, 0, 4);
        expect(1, 0, 0);
    } else {
        assert(nkeys == 1);
        expect(0, held ? 2 : 0, held ? 5 : 0);
    }
}

static void chords(uint8_t slot) {
    start(slot);
    offline_on_wake();
    nut_keys_busy = true; // Fn alone emits no HID report. Inject resolved F1.
    feed(battery, 3);
    until(4);
    assert(*md_getp_bat() == 80 && *md_getp_state() == MD_STATE_DISCONNECTED);
    assert(!nkeys && !selects && sleep_target == slot);
    report(0, 58);
    until(10); report(0, 0);
    until(20); report(2, 0);
    until(25); report(2, 4);
    until(30); report(2, 0);
    until(35); report(0, 0);
    until(40); report(0, 5);
    until(45); report(0, 0);
    restore(100);
    assert(nkeys == 8 && bitmaps == 1 && keys[0].at == 100);
    expect(0, 0, 58); expect(1, 0, 0);
    expect(2, 2, 0);  expect(3, 2, 4);
    expect(4, 2, 0);  expect(5, 0, 0);
    expect(6, 0, 5);  expect(7, 0, 0);
    if (slot != DEVS_2G4)
        for (unsigned i = 1; i < nkeys; ++i) assert(keys[i].at - keys[i - 1].at >= 8);
}

int main(void) {
    const uint8_t slots[] = {DEVS_BT1, DEVS_BT2, DEVS_BT3, DEVS_2G4};
    const unsigned delays[] = {1, 2, 5, 10, 11, 12};
    puts("Wake observations (BT1, boot report, ACK delay 2 ms, UART only)");
    for (unsigned i = 0; i < sizeof slots / sizeof slots[0]; ++i) {
        uint8_t slot = slots[i];
        for (unsigned mode = 0; mode < 2; ++mode) {
            nkro = mode;
            for (unsigned j = 0; j < sizeof delays / sizeof delays[0]; ++j) {
                ack_delay = delays[j];
                trace = slot == DEVS_BT1 && !nkro && ack_delay == 2;
                online(slot);
                unknown_link(slot);
                for (enum arrival a = WAKE; a < ARRIVALS; ++a) interleaving(slot, a);
                ack_loss(slot, 100);
                ack_loss(slot, UINT32_MAX);
                duplicate_ack(slot);
                expiry(slot, 7999, false, false);
                expiry(slot, 8000, false, false);
                expiry(slot, 8001, true, false);
                expiry(slot, 100, false, true);
                chords(slot);
            }
        }
    }
    printf("Wake UART: %u cases, 4 slots, boot/NKRO, 6 ACK delays, ordering, expiry, switch and chords OK\n", cases);
}
