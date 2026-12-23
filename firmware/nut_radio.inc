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
enum { NUT_REPORTS = 200, NUT_RECONNECT_MS = 8000, NUT_REPLAY_TICKS = 160 };
static nut_report_t fifo[NUT_REPORTS], current_keys, sent;
static uint8_t head, count, wake_target, sleep_target;
static bool synced, was_online, retry_requested;
static uint32_t wake_started, last_attempt, replay_sent_tick;
static bool attempted;
static enum { REPLAY_OFF, REPLAY_FIRST, REPLAY_WAIT } replay;
static uint16_t dropped;

// Auxiliary reports remember how many keyboard snapshots preceded them.
// With at most 200 outstanding keys, the 8-bit sequence is unambiguous
// even across wrap. No extra bytes are added to the 200 keyboard entries.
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

// The existing 8 s wake buffer belongs only to a previously connected sleeping
// host. An active connection that stops acknowledging must never replay history.
enum { NUT_STALL_MS = 250, NUT_RETRY_MS = 2000, NUT_INPUT_RETRY_MS = 700, NUT_AUTO_ATTEMPTS = 3 };
static uint32_t progress_at, state_since;
static uint16_t seen_losses, recovery_count, stale_count;
static uint8_t last_link, probes;
static uint8_t known_slot; // Last slot that was really online, until pairing.
static bool wake_input, repairing, probe_sent, verifying;

static void nut_forget_history(void) {
    if (smsg_cancel_inputs() || count || aux_count) ++stale_count;
    head = count = wake_target = sleep_target = 0;
    while (aux_count) {
        pending_releases |= aux_fifo[aux_head].page;
        aux_head = (aux_head + 1) % NUT_AUX_REPORTS;
        --aux_count;
    }
    pending_releases |= aux_inflight;
    aux_inflight = sent_buttons = tx_buttons = 0;
    wake_input = false;
    replay = REPLAY_OFF;
}

void nut_radio_reset(void) {
    head = count = wake_target = sleep_target = 0;
    aux_head = aux_count = key_seq = 0;
    pending_releases = sent_buttons = aux_inflight = tx_buttons = 0;
    synced = was_online = retry_requested = false;
    wake_input = repairing = probe_sent = verifying = attempted = false;
    probes = 0;
    replay = REPLAY_OFF;
    current_keys = (nut_report_t){0};
    dropped = md_diag.key_dropped;
    seen_losses = md_diag.disconnects;
    last_link = *md_getp_state();
    state_since = progress_at = timer_read32();
}

void nut_radio_resting(bool asleep) {
    // The host may leave before the keyboard falls asleep. Its first key is still
    // meant for the same slot, exactly as when the link drops during sleep.
    if (asleep && !repairing && (*md_getp_state() == MD_STATE_CONNECTED ||
        (*md_getp_state() == MD_STATE_DISCONNECTED && known_slot == wls_devs && !wake_target && !count))) {
        sleep_target = wls_devs;
        wake_input = false;
    }
    if (!sleep_target) return;
    if (nut_keys_busy || nut_debouncing) wake_input = true;
    // An empty background snapshot or a blink is not the first real stroke.
    // Fn and the local battery view don't generate a keyboard report.
    // Only disarm their wake marker when the link is actually online.
    if (!asleep && wake_input && !nut_keys_busy && !nut_debouncing && !count &&
        *md_getp_state() == MD_STATE_CONNECTED)
        sleep_target = 0;
}

bool nut_radio_pending(void) {
    return count || wake_target || aux_count ||
           (!repairing && pending_releases && *md_getp_state() == MD_STATE_CONNECTED);
}

static void nut_radio_push(void) {
    if (!count && !aux_count) progress_at = timer_read32();
    if (count < NUT_REPORTS) ++count;
    else ++md_diag.queue_full; // Coalesce the tail, always preserve the final release.
    fifo[(head + count - 1) % NUT_REPORTS] = current_keys;
}

// Exclude only the synchronous journal consolidation from the scheduler
// watchdog, never extend the actual reconnect window or packet deadlines.
void nut_radio_flash_pause(uint32_t elapsed_ms) {
    if (count || aux_count) progress_at += elapsed_ms;
}

static void nut_recover_idle_link(void) {
    if (sleep_target == wls_devs && !wake_target && *md_getp_state() == MD_STATE_DISCONNECTED) {
        wake_target = wls_devs;
        wake_started = timer_read32();
        sleep_target = 0;
    }
}

// Re-select the existing slot without pairing. Nothing here resets the module
// or disconnects a healthy link. Back off after failed attempts; after three
// attempts further selections require fresh user input.
static void nut_link_fault(void) {
    if (!repairing && !verifying) {
        probes = 0;
        attempted = false;
    }
    repairing = true;
    verifying = false;
    probe_sent = false;
    synced = was_online = false;
    nut_forget_history();
}

void nut_radio_request(void) {
    if (wls_devs == DEVS_USB || md_select_pending()) return;
    uint8_t state = *md_getp_state();
    // Never interrupt intentional pairing. A stranded state is recoverable on
    // a subsequent physical request, without sending the action to a new host.
    if (state == MD_STATE_PAIRING && timer_elapsed32(state_since) < 30000u) return;
    if (state == MD_STATE_REJECT && timer_elapsed32(state_since) < 1000u) return;
    if (state != MD_STATE_CONNECTED || repairing) retry_requested = true;
}

static void nut_radio_link(void) {
    if (lpwr_get_state() != LPWR_NORMAL || wls_devs == DEVS_USB) return;
    const uint8_t link = *md_getp_state();
    bool changed = link != last_link;
    if (changed) {
        last_link = link;
        state_since = timer_read32();
    }
    bool loss = md_diag.disconnects != seen_losses;
    seen_losses = md_diag.disconnects;
    // The UART may still own an input even after the snapshot FIFO emptied.
    if ((loss || (changed && link != MD_STATE_CONNECTED)) && smsg_cancel_inputs() &&
        !count && !aux_count) ++stale_count;
    if (link == MD_STATE_PAIRING || link == MD_STATE_REJECT) {
        known_slot = 0;
        if (changed || count || was_online || wake_target) nut_radio_reset();
        return;
    }
    if (wake_target && timer_elapsed32(wake_started) >= NUT_RECONNECT_MS) {
        nut_forget_history();
        attempted = retry_requested = false;
    }
    // Preserve the edge even if a disconnect and a connect share one RX poll.
    if (loss && link == MD_STATE_CONNECTED) {
        synced = was_online = false;
        if (!wake_target && !sleep_target) nut_forget_history();
    }
    if (link != MD_STATE_CONNECTED) {
        if (count) nut_recover_idle_link();
        if (!wake_target && (count || aux_count || aux_inflight)) nut_forget_history();
        sent_buttons = tx_buttons = 0;
        synced = was_online = false;
        replay = REPLAY_OFF;
        return;
    }
    if (md_select_pending()) return;
    known_slot = wls_devs;
    if (repairing) {
        if (!probe_sent && !changed) return;
        repairing = probe_sent = false;
        verifying = true;
        synced = was_online = false;
    }
    if (!was_online) {
        replay = wake_target && count && wls_devs != DEVS_2G4 ? REPLAY_FIRST : REPLAY_OFF;
        if (!count) nut_radio_push();
        progress_at = timer_read32();
        if (!verifying) attempted = false;
        retry_requested = false;
        dropped = md_diag.key_dropped;
        was_online = true;
        wake_target = 0;
    }
    // Account for the whole A1+A2 snapshot. One expired part cannot cause its
    // sibling to start a second independent and unbounded resync loop.
    if (dropped != md_diag.key_dropped ||
        ((count || aux_count) && timer_elapsed32(progress_at) >= NUT_STALL_MS)) {
        dropped = md_diag.key_dropped;
        nut_link_fault();
    } else if (verifying && synced && !smsg_is_busy()) {
        // A SELECT acknowledgement alone does not establish that either
        // keyboard page works. Wait for a complete A1/A2 with no drops.
        verifying = attempted = false;
        probes = 0;
    }
}

static void nut_radio_task(void) {
    if (lpwr_get_state() != LPWR_NORMAL || wls_devs == DEVS_USB) return;
    nut_radio_link();
    if (md_select_pending() || md_tx_guarded() || (sleep_target && md_rx_pending())) return;
    if (!was_online) {
        if (smsg_is_busy()) return;
        bool automatic = repairing && probes < NUT_AUTO_ATTEMPTS;
        const bool wanted = retry_requested || (wake_target && count);
        // Someone is typing and the last SELECT got no answer: try again soon.
        // An answered one may still be reconnecting, so never cut that short.
        const uint32_t backoff = wanted && md_select_unanswered() ? NUT_INPUT_RETRY_MS : NUT_RETRY_MS;
        if ((wanted || automatic) && (!attempted || timer_elapsed32(last_attempt) >= backoff)) {
            attempted = true;
            last_attempt = timer_read32();
            retry_requested = false;
            if (repairing) {
                probe_sent = true;
                if (probes < NUT_AUTO_ATTEMPTS) ++probes;
            }
            ++recovery_count;
            md_devs_change(wls_devs, false);
        }
        return;
    }
    if (!count || nut_aux_due() || !smsg_hid_ready()) return;
    if (replay == REPLAY_WAIT && nut_timer_ticks() - replay_sent_tick < NUT_REPLAY_TICKS) return;
    nut_report_t *next = &fifo[head];
    if (!synced || memcmp(&next->base, &sent.base, sizeof(sent.base)))
        md_send_kb((uint8_t *)&next->base);
    if (!synced || memcmp(next->extra, sent.extra, sizeof(sent.extra)))
        md_send_nkro(next->extra);
    smsg_hid_commit();
    if (wake_input || nut_keys_busy || memcmp(next, &(nut_report_t){0}, sizeof *next))
        sleep_target = 0;
    sent = *next;
    synced = true;
    progress_at = timer_read32();
    head = (head + 1) % NUT_REPORTS;
    ++key_seq;
    --count;
    if (replay != REPLAY_OFF) {
        replay = count ? REPLAY_WAIT : REPLAY_OFF;
        if (count) replay_sent_tick = nut_timer_ticks();
    }
}

static void nut_radio_submit(void) {
    nut_recover_idle_link();
    if ((was_online && !md_select_pending()) || wake_target) nut_radio_push();
    else nut_radio_request();
    // Only wireless_task() may commit to UART, after this scan's md_poll().
}

static bool nut_accept_keys(void) {
    nut_radio_link();
    if (wls_devs == DEVS_USB) return false;
    if (*md_getp_state() == MD_STATE_PAIRING || *md_getp_state() == MD_STATE_REJECT) {
        nut_radio_request();
        return false;
    }
    return true;
}

void wireless_send_keyboard(report_keyboard_t *report) {
    if (!nut_accept_keys()) return;
    current_keys = (nut_report_t){0};
    if (report) current_keys.base = *report;
    nut_radio_submit();
}

void wireless_send_nkro(report_nkro_t *report) {
    if (!nut_accept_keys()) return;
    if (report) nut_split_report(report, &current_keys.base, current_keys.extra);
    else current_keys = (nut_report_t){0};
    nut_radio_submit();
}

static void nut_radio_leave(void) {
    // Queue explicit releases before the module's channel-change command,
    // including wireless-to-wireless switches. Discard all unsent snapshots.
    if (smsg_cancel_inputs()) ++stale_count;
    nut_radio_reset();
    smsg_reserve_switch();
    if (wls_devs != DEVS_USB && *md_getp_state() == MD_STATE_CONNECTED) {
        md_send_kb((uint8_t *)&current_keys.base);
        md_send_nkro(current_keys.extra);
    }
}
