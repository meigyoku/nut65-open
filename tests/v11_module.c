// SPDX-License-Identifier: GPL-2.0-or-later
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#define VENDOR_ID 0x342d
#define PRODUCT_ID 0xe51a
#define PRODUCT "NUT65"
#define MD_DONGLE_PRODUCT "NUT65 2.4G Wireless"
#define MANUFACTURER "LEKU"
#include "module.h"
static uint32_t now;
#define timer_read32() now
#define timer_elapsed32(t) (now-(t))
#define sync_timer_read32 timer_read32
#define sync_timer_elapsed32 timer_elapsed32
static uint8_t rx[64], tx[128][50];
static unsigned rd, wr, n;
static bool uart_available(void) { return rd<wr; }
static uint8_t uart_read(void) { assert(rd<wr); return rx[rd++]; }
static void uart_init(unsigned baud) { assert(baud==115200); }
static void uart_transmit(const uint8_t *p, unsigned len) {
    if (p[0]==0x61) return;
    assert(n<128 && len<=sizeof tx[0] && p[0]>=0xa1);
    memcpy(tx[n++], p, len);
}
#include "module.c"
static void feed(uint8_t byte) {
    if (wr==rd) wr=rd=0;
    assert(wr<sizeof rx);
    rx[wr++]=byte;
}
static void link(uint8_t state) { feed(0x5b); feed(state); feed(0x5b+state); }
static void ack(void) { feed(0x61); feed(13); feed(10); md_main_task(); }
static void tick(unsigned elapsed) { now+=elapsed; md_main_task(); }
static void start(void) {
    now=UINT32_MAX-8; rd=wr=n=0;
    md_init(); md_diag=(md_diag_t){0};
    *md_getp_state()=MD_STATE_CONNECTED;
}
int main(void) {
    for(unsigned prefix=1; prefix<=2; prefix++){
        start();
        md_send_kb((uint8_t[8]){0,0,4}); tick(0);
        feed(0x61); if(prefix==2) feed(13); tick(2);
        link(0x33); tick(2);
        assert(*md_getp_state()==MD_STATE_DISCONNECTED); ack();
    }
    // Corrupt 0x61 prefixes arriving faster than the gap timeout must not hold
    // a pending TX in retry forever. A following status frame must still work.
    start(); md_send_kb((uint8_t[8]){0}); tick(0);
    for(unsigned i=0;i<1500;++i) { feed(0x61); tick(1); }
    assert(md_diag.key_dropped==1 && !smsg_is_busy());
    link(0x33); tick(1); assert(*md_getp_state()==MD_STATE_DISCONNECTED);
    // Raw data containing ACK bytes and status bytes is opaque.
    start();
    const uint8_t raw[]={0xaf,0x60,6,0x61,0x0d,0x0a,0x5b,0x33,0x8e};
    uint8_t sum=0;
    for(unsigned i=0;i<sizeof(raw);++i) { feed(raw[i]); sum+=raw[i]; }
    feed(sum); tick(1);
    assert(md_diag.raw_rx==1 && md_diag.acked==0 && md_diag.disconnects==0);
    link(0x33); link(0x32); tick(1);
    assert(md_diag.disconnects==1 && *md_getp_state()==MD_STATE_CONNECTED);
    // No guard on the fast path. Guard only after a retransmission.
    start();
    md_send_kb((uint8_t[8]){0,0,4}); md_send_kb((uint8_t[8]){0});
    tick(0); ack(); assert(n==2 && !md_tx_guarded()); ack();
    start();
    md_send_kb((uint8_t[8]){0,0,4}); md_send_kb((uint8_t[8]){0});
    tick(0); tick(11); tick(1); assert(n==2 && tx[1][3]==4);
    tick(2); ack(); assert(md_tx_guarded() && n==2);
    tick(2); ack(); assert(n==2 && md_diag.acked==1);
    tick(1); assert(n==3 && tx[2][3]==0 && !md_tx_guarded());
    tick(11); tick(1); assert(n==4 && tx[3][3]==0);
    ack(); assert(md_diag.acked==2 && md_diag.tx_retries==2);
    // A late ACK from an expired background command cannot confirm SELECT.
    start(); md_send_devctrl(0x53); md_devs_change(DEVS_BT1,true);
    tick(0); tick(11); tick(1); assert(md_tx_guarded() && n==1);
    tick(2); ack(); assert(md_diag.acked==0 && n==1);
    tick(1); assert(n==2 && tx[1][1]==0x31 && md_select_pending());
    // A lost power setting does not block higher priority packets for 40 retries.
    const uint8_t soft[]={0x53,0xff,0x56,0x58};
    for(unsigned j=0; j<sizeof(soft); ++j) {
        start();
        md_send_devctrl(soft[j]); tick(0); tick(11); tick(1);
        assert(!smsg_is_busy() && n==1 && !md_diag.tx_retries && md_diag.tx_dropped==1);
    }
    const uint8_t slots[]={DEVS_BT1, DEVS_BT2, DEVS_BT3, DEVS_2G4};
    for(unsigned j=0; j<sizeof(slots); ++j) {
        uint8_t slot=slots[j], select=slot==DEVS_2G4 ? 0x30 : 0x30+slot;
        // Old-slot CONNECTED while waiting for an earlier unrelated packet.
        start(); link(0x32); tick(1);
        *md_getp_state()=MD_STATE_DISCONNECTED;
        md_send_devctrl(0x53); md_devs_change(slot,false);
        tick(0); link(0x32); tick(1);
        assert(md_select_pending() && *md_getp_state()==MD_STATE_DISCONNECTED);
        ack(); assert(n==2 && tx[1][1]==select);
        ack(); assert(!md_select_pending() && *md_getp_state()==MD_STATE_DISCONNECTED);
        // CONNECTED between SELECT and its ACK must be latched, not ignored.
        md_devs_change(slot,false); tick(1); link(0x32); tick(1);
        assert(*md_getp_state()==MD_STATE_DISCONNECTED && md_select_pending());
        ack(); assert(!md_select_pending() && *md_getp_state()==MD_STATE_CONNECTED);
        md_devs_change(slot,false); tick(1); ack(); // Same slot can omit CONNECTED.
        assert(!md_select_pending() && *md_getp_state()==MD_STATE_CONNECTED);
        // A timed-out same-slot probe might lose only its ACK. No new CONNECTED
        // notification is required unless a real transition revokes eligibility.
        for (unsigned reason=0;reason<=6;++reason) {
            start(); md_devs_change(slot,false); tick(1); ack();
            assert(*md_getp_state()==MD_STATE_CONNECTED);
            md_devs_change(slot,false); tick(1);
            if(reason==5){ link(0x33); tick(1); }
            for(unsigned i=0;i<1200;++i) tick(1);
            assert(*md_getp_state()==MD_STATE_DISCONNECTED && md_diag.select_failed==1);
            if(reason>=1 && reason<=3){link(reason==1 ? 0x33 : reason==2 ? 0x36 : 0x31); tick(1);}
            if(reason==4){md_devs_change(DEVS_USB,false);tick(1);ack();}
            // V13: a CONNECTED after the failed SELECT belongs to this slot,
            // unless another slot (4: USB, 6: Bluetooth) was requested.
            link(0x32); tick(1);
            md_devs_change(reason==6 ? (slot==DEVS_BT1 ? DEVS_BT2 : DEVS_BT1) : slot,false);
            tick(1); ack();
            assert(!md_select_pending());
            assert(*md_getp_state()==(reason==4 || reason==6 ? MD_STATE_DISCONNECTED : MD_STATE_CONNECTED));
        }
        // A missing SELECT ACK must not erase a slot or arm PAIR.
        start(); md_devs_change(slot,true); tick(1);
        link(0x32); tick(1);
        for(unsigned i=0;i<1200;++i) tick(1);
        assert(n==MD_SEND_PKT_RETRY+1 && md_diag.select_failed==1 && !md_select_pending());
        for(unsigned i=0;i<n;++i) assert(tx[i][0]==0xa6 && tx[i][1]==select);
        link(0x32); tick(1);
        assert(*md_getp_state()==MD_STATE_DISCONNECTED);
        // A failed selection can recover, but only after a new confirmed command.
        md_devs_change(slot,false); tick(1); link(0x32); ack();
        assert(*md_getp_state()==MD_STATE_CONNECTED);
        // Validate normal order. Hold the route until final connection or timeout.
        for(unsigned finish=0; finish<4; ++finish) {
            start(); md_devs_change(slot,true); tick(0);
            assert(md_select_pending() && n==1 && tx[0][1]==select);
            ack();
            if (slot==DEVS_2G4) {
                assert(n==2 && tx[1][0]==0xab); ack();
                assert(n==3 && tx[2][0]==0xac && tx[2][1]==40); ack();
                assert(n==4 && tx[3][0]==0xad); ack();
            }
            assert(tx[n-1][0]==0xa6 && tx[n-1][1]==0x52); ack();
            if(slot!=DEVS_2G4) { assert(tx[n-1][0]==0xa9); ack(); }
            assert(tx[n-1][0]==0xa6 && tx[n-1][1]==0x51);
            if (finish==0) link(0x32);
            ack();
            if (finish) {
                assert(md_select_pending() && !smsg_is_busy());
                link(0x33); tick(1); link(0x31); tick(39);
                assert(md_select_pending() && *md_getp_state()==MD_STATE_PAIRING);
                if(finish==1) {link(0x32); tick(1);}
                if(finish==2) {link(0x36); tick(1);}
                if(finish==3) {tick(29959); assert(md_select_pending()); tick(1);}
            }
            assert(!md_select_pending());
            assert(*md_getp_state()==(finish==3 ? MD_STATE_DISCONNECTED :
                   finish==2 ? MD_STATE_REJECT : MD_STATE_CONNECTED));
        }
        // Superseding before transmit, in flight or between ACK and the next
        // command must invalidate the old transaction, including same-slot retries.
        for(unsigned phase=0; phase<3; ++phase) {
            start(); md_devs_change(slot,true);
            if (phase) tick(0);
            if (phase==2) {feed(0x61); feed(13); feed(10); md_poll();}
            md_devs_change(slot,false);
            if (phase==1) ack(); else tick(1);
            assert(n==(phase?2u:1u) && tx[n-1][1]==select);
            ack(); assert(!md_select_pending() && !smsg_is_busy());
        }
        start(); md_devs_change(slot,true); tick(0);
        md_send_devctrl(MD_SND_CMD_DEVCTRL_USB); ack();
        assert(!md_select_pending() && n==2 && tx[1][1]==0x11); ack();
        start(); for(unsigned i=0;i<39;++i) md_send_devctrl(0x53);
        md_devs_change(slot,true);
        assert(md_diag.queue_full==1 && md_diag.select_failed==1 && !md_select_pending());
        tick(0); for(unsigned i=0;i<39;++i) ack();
        assert(n==39 && !smsg_is_busy());
    }
    puts("V11 module: 4 slots, split ACK, guard/wrap, latched reconnect, stale selection, failed/cancelled pairing, power and cutoff OK");
}
