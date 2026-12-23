// Copyright 2024 Su (@isuua)
// SPDX-License-Identifier: GPL-2.0-or-later
// Each FIFO slot owns its payload even when a VIA reply yields to HID.
#include "smsg.h"
#include "module.h"
#include <string.h>

enum { SMSG_NUM = 40, SMSG_PAYLOAD_LEN = 50 };
typedef struct {
    uint8_t length; // zero in a queued slot means cancelled, awaiting retirement
    uint8_t data[SMSG_PAYLOAD_LEN];
} packet_t;
static packet_t packets[SMSG_NUM];
static uint8_t rd, wr;
static smsg_states_t state;
static bool head_started, raw_yielded;

static uint8_t next_slot(uint8_t i) {
    return i + 1 == SMSG_NUM ? 0 : i + 1;
}

void smsg_init(void) {
    rd = wr = 0;
    state = smsg_state_free;
    head_started = raw_yielded = false;
}

bool smsg_is_busy(void) { return rd != wr; }
bool smsg_can_push(void) { return next_slot(wr) != rd; }
smsg_states_t smsg_get_state(void) { return state; }
void smsg_set_state(smsg_states_t value) { state = value; }

void smsg_reserve_switch(void) {
    // Keep the one ACK owner. Reserve five releases and up to six commands.
    unsigned used = (wr + SMSG_NUM - rd) % SMSG_NUM;
    if (used + 11 < SMSG_NUM) return;
    wr = (head_started || state != smsg_state_free) ? next_slot(rd) : rd;
    raw_yielded = false;
}

bool smsg_push(uint8_t *buf, uint32_t size) {
    if (!size || size > SMSG_PAYLOAD_LEN || !smsg_can_push()) return false;
    packets[wr].length = size;
    memcpy(packets[wr].data, buf, size);
    wr = next_slot(wr);
    return true;
}

uint32_t smsg_peek(uint8_t *buf) {
    if (!smsg_is_busy()) return 0;
    head_started = true;
    memcpy(buf, packets[rd].data, packets[rd].length);
    return packets[rd].length;
}

void smsg_pop(void) {
    if (!smsg_is_busy()) return;
    if (packets[rd].data[0] == MD_SND_CMD_RAW) raw_yielded = false;
    head_started = false;
    rd = next_slot(rd);
}

// A single waiting reply may yield to a single snapshot (including both
// keyboard pages). Move the whole reply to a fresh slot before retiring it.
bool smsg_hid_ready(void) {
    return !smsg_is_busy() || (!head_started && !raw_yielded && state == smsg_state_free &&
           next_slot(rd) == wr && packets[rd].data[0] == MD_SND_CMD_RAW);
}

void smsg_hid_commit(void) {
    if (!smsg_is_busy() || head_started || raw_yielded || next_slot(rd) == wr ||
        packets[rd].data[0] != MD_SND_CMD_RAW) return;
    if (smsg_push(packets[rd].data, packets[rd].length)) {
        smsg_pop();
        raw_yielded = true;
    }
}

// Keep all explicit releases and control traffic. Never pop the ACK owner
// here: a late ACK must retire its own packet even when input is obsolete.
bool smsg_cancel_inputs(void) {
    bool changed = false;
    for (uint8_t i = rd; i != wr; i = next_slot(i)) {
        packet_t *p = &packets[i];
        switch (p->data[0]) {
            case MD_SND_CMD_SEND_KB:
            case MD_SND_CMD_SEND_NKRO:
            case MD_SND_CMD_SEND_MOUSE:
            case MD_SND_CMD_SEND_SYSTEM:
            case MD_SND_CMD_SEND_CONSUMER:
                for (unsigned n = 1; n + 1 < p->length; ++n) {
                    if (!p->data[n]) continue;
                    p->length = 0;
                    changed = true;
                    break;
                }
                break;
        }
    }
    return changed;
}

bool smsg_cancelled(void) {
    return smsg_is_busy() && !packets[rd].length;
}
