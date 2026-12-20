// SPDX-License-Identifier: GPL-2.0-or-later
// Included in wireless.c. The module accepts an 8-byte keyboard report plus
// a separate bitmap for overflow usages. Never wait for its ACK in a key event.
#include "nut.h"
#include "nut_nkro.h"

typedef struct {
    report_keyboard_t base;
    uint8_t extra[MD_SND_CMD_NKRO_LEN];
} nut_report_t;

_Static_assert(sizeof(report_keyboard_t) == MD_SND_CMD_KB_LEN, "Radio expects boot reports");
// ChibiOS extends TIM2 to 32 bits at 20 kHz, before millisecond rounding.
uint32_t nut_timer_ticks(void);
enum { NUT_REPORTS = 192, NUT_RECONNECT_MS = 8000, NUT_REPLAY_TICKS = 160 };
static nut_report_t fifo[NUT_REPORTS], current_keys, sent;
static uint8_t head, count, wake_target, sleep_target;
static bool synced, was_online, retry_requested, resyncing;
static uint32_t wake_started, last_attempt, replay_sent_tick;
static bool attempted;
static enum { REPLAY_OFF, REPLAY_FIRST, REPLAY_WAIT } replay;
static uint16_t dropped;

// Auxiliary reports remember how many keyboard snapshots preceded them.
// With at most 192 outstanding keys, the 8-bit sequence is unambiguous
// even across wrap. No extra bytes are added to the 192 keyboard entries.
enum { NUT_AUX_REPORTS = 39, AUX_SYSTEM = 1, AUX_CONSUMER = 2, AUX_MOUSE = 4 };
typedef struct {
    uint8_t after, page, data[5];
} nut_aux_report_t;
static nut_aux_report_t aux_fifo[NUT_AUX_REPORTS];
static uint8_t aux_head, aux_count, key_seq;
static uint8_t pending_releases, sent_buttons, aux_inflight, tx_buttons;

static bool nut_aux_due(void) {
    return aux_count && aux_fifo[aux_head].after == key_seq;
}

void nut_radio_reset(void) {
    head = count = wake_target = sleep_target = 0;
    aux_head = aux_count = key_seq = 0;
    pending_releases = sent_buttons = aux_inflight = tx_buttons = 0;
    synced = was_online = false;
    resyncing = retry_requested = false;
    replay = REPLAY_OFF;
    attempted = false;
    current_keys = (nut_report_t){0};
    dropped = md_diag.key_dropped;
}

// Remember a connected slot across idle. This marker never changes the link,
// sends a packet or starts the recovery timer. Debounce may span many scans.
void nut_radio_resting(bool asleep) {
    if (asleep && *md_getp_state() == MD_STATE_CONNECTED) sleep_target = wls_devs;
    // Fn can finish debouncing without producing a HID report. Retain the
    // previous slot until its chord emits a report or all keys are released.
    if (!asleep && !nut_keys_busy && !nut_debouncing && !count) sleep_target = 0;
}

bool nut_radio_pending(void) {
    return count || wake_target || aux_count ||
           (pending_releases && *md_getp_state() == MD_STATE_CONNECTED);
}

static void nut_radio_push(void) {
    // At overload keep the oldest events and replace the tail with the current
    // full state. A final key-up must never be lost to a full transmit queue.
    if (count < NUT_REPORTS) ++count;
    fifo[(head + count - 1) % NUT_REPORTS] = current_keys;
}

static void nut_recover_idle_link(void) {
    // Only an actual disconnect during an established idle session qualifies
    // for replay. Start at the first report, even with a zero debounce time.
    if (sleep_target == wls_devs && !wake_target && *md_getp_state() == MD_STATE_DISCONNECTED) {
        wake_target = wls_devs;
        wake_started = timer_read32();
    }
    if (wake_target) sleep_target = 0;
}

static void nut_radio_link(void) {
    if (lpwr_get_state() != LPWR_NORMAL) return;
    uint8_t link = *md_getp_state();
    if (wls_devs == DEVS_USB || link == MD_STATE_PAIRING || link == MD_STATE_REJECT ||
        (wake_target && wake_target != wls_devs)) {
        nut_radio_reset();
        return;
    }
    if (wake_target && timer_elapsed32(wake_started) >= NUT_RECONNECT_MS) {
        // Expire historical taps, not the live state of keys still held on
        // this slot. QMK suppresses identical reports until the next change.
        count = wake_target = sleep_target = 0;
        attempted = retry_requested = false;
    }
    if (link != MD_STATE_CONNECTED) {
        // Do not replay movements or media actions after a disconnect.
        // A queued release, however, must still clear the same host's page.
        while (aux_count) {
            pending_releases |= aux_fifo[aux_head].page;
            aux_head = (aux_head + 1) % NUT_AUX_REPORTS;
            --aux_count;
        }
        pending_releases |= aux_inflight;
        sent_buttons = aux_inflight = tx_buttons = 0;
        // A battery packet may have held the first report in the FIFO.
        if (count) nut_recover_idle_link();
        if (!wake_target) count = 0;
        synced = was_online = false;
        replay = REPLAY_OFF;
        return;
    }
    if (!was_online) {
        // Never replay ordinary out-of-range typing. Reconcile held keys only.
        replay = wake_target && count && wls_devs != DEVS_2G4 ? REPLAY_FIRST : REPLAY_OFF;
        if (!count) nut_radio_push();
        attempted = retry_requested = resyncing = false;
        dropped = md_diag.key_dropped;
        was_online = true;
        wake_target = 0;
    }
    if (dropped != md_diag.key_dropped) {
        dropped = md_diag.key_dropped;
        if (resyncing) {
            // A missing UART ACK is not proof of radio disconnection.
            // Stop generating retries, keep newer keys.
            synced = resyncing = false;
            return;
        }
        resyncing = true;
        synced = false;
        if (!count) nut_radio_push();
    }
}

static void nut_radio_task(void) {
    if (lpwr_get_state() != LPWR_NORMAL) return;
    nut_radio_link();
    // A row IRQ may coincide with the first byte of a disconnect frame.
    // Keep the wake report in the FIFO until we know the slot's state.
    if (smsg_is_busy() || (sleep_target && md_rx_pending())) return;
    if (!was_online) {
        // A mouse, media key and keyboard report share a single retry timer.
        if (*md_getp_state() == MD_STATE_DISCONNECTED && (retry_requested || (wake_target && count)) &&
            (!attempted || timer_elapsed32(last_attempt) >= 2000u)) {
            attempted = true;
            last_attempt = timer_read32();
            retry_requested = false;
            md_devs_change(wls_devs, false);
        }
        return;
    }
    if (synced) resyncing = false; // Last complete snapshot was acknowledged.
    if (!count || nut_aux_due()) return;
    if (replay == REPLAY_WAIT && nut_timer_ticks() - replay_sent_tick < NUT_REPLAY_TICKS) return;

    // Start only on an empty UART queue. Both parts therefore always fit.
    nut_report_t *next = &fifo[head];
    if (!synced || memcmp(&next->base, &sent.base, sizeof(sent.base)))
        md_send_kb((uint8_t *)&next->base);
    if (!synced || memcmp(next->extra, sent.extra, sizeof(sent.extra)))
        md_send_nkro(next->extra);
    sleep_target = 0; // Never replay a key already handed to the module.
    sent = *next;
    synced = true;
    head = (head + 1) % NUT_REPORTS;
    ++key_seq;
    --count;
    if (replay != REPLAY_OFF) {
        // A blocked UART must not cause catch-up bursts. Start the next gap
        // at this submission, using unsigned subtraction across tick wrap.
        replay = count ? REPLAY_WAIT : REPLAY_OFF;
        if (count) replay_sent_tick = nut_timer_ticks();
    }
}

static void nut_radio_submit(void) {
    nut_recover_idle_link();
    if (was_online || wake_target) nut_radio_push();
    else retry_requested = true;
    nut_radio_task();
}

void wireless_send_keyboard(report_keyboard_t *report) {
    nut_radio_link();
    if (wls_devs == DEVS_USB || *md_getp_state() == MD_STATE_PAIRING || *md_getp_state() == MD_STATE_REJECT) return;
    current_keys = (nut_report_t){0};
    if (report) current_keys.base = *report;
    nut_radio_submit();
}

void wireless_send_nkro(report_nkro_t *report) {
    nut_radio_link();
    if (wls_devs == DEVS_USB || *md_getp_state() == MD_STATE_PAIRING || *md_getp_state() == MD_STATE_REJECT) return;
    memset(current_keys.extra, 0, sizeof(current_keys.extra));
    if (report) nut_split_report(report, &current_keys.base, current_keys.extra);
    else current_keys.base = (report_keyboard_t){0};
    nut_radio_submit();
}

static void nut_radio_leave(void) {
    // Queue explicit releases before the module's channel-change command,
    // including wireless-to-wireless switches. Discard all unsent snapshots.
    nut_radio_reset();
    smsg_reserve_switch();
    if (wls_devs != DEVS_USB && *md_getp_state() == MD_STATE_CONNECTED) {
        md_send_kb((uint8_t *)&current_keys.base);
        md_send_nkro(current_keys.extra);
    }
}
