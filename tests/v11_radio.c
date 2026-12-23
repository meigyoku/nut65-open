// SPDX-License-Identifier: GPL-2.0-or-later
// UART scheduler and driver replay. No host HID, wireless module, real timer or RF.
#include "common.inc"
enum test { NORMAL, DELAY, STALE, RAW, BACKLOG, FRAGMENT, AUX, FAULT };
static enum test scenario;
static unsigned lost_to, sync_kb, sync_bits, mute_base;
static unsigned mode, nkeys, ndowns, nups, nselect, nraw, naux, first, sel_at, nuse, nrelease, nctrl;
static uint32_t ack_at;
static unsigned first_stale_key, first_stale_delay, retry_at, second_at, keep;
static unsigned last_backlog_tx, min_backlog_gap, below_8ms;
static uint8_t wire[128];
static unsigned in, out;
static void feed(const uint8_t *data, unsigned n) {
    if (in==out) in=out=0;
    assert(in+n<=sizeof wire);
    memcpy(wire+in,data,n); in+=n;
}
static void ack(void) {feed((uint8_t[]){0x61,0x0d,0x0a},3);}
static void online(void) {feed((uint8_t[]){0x5b,0x32,0x8d},3);}
static void query(void) {
    uint8_t bytes[36]={0xaf,0x60,0x20,1};
    for(unsigned i=0;i<35;i++) bytes[35]+=bytes[i];
    feed(bytes,36);
}
static bool uart_available(void){return in>out;}
static uint8_t uart_read(void) {assert(in>out); return wire[out++];}
static void uart_init(unsigned baud) {assert(baud==115200);}
static void uart_transmit(const uint8_t *p,unsigned n) {
    if(p[0]==0x61) return;
    uint8_t sum=0;
    for(unsigned i=0;i<n-1;i++) sum+=p[i];
    assert(sum==p[n-1]);
    ack_at=ms+2;
    if (p[0]==0xa1) {
        ++nkeys;
        if (p[3]) {
            if(!ndowns)first=ms;
            if(++ndowns==2)retry_at=ms;
        } else { if (!nups) second_at=ms; ++nups; }
        if (scenario==DELAY && p[3]) { ack_at=UINT32_MAX; ++nuse; }
        if (scenario==DELAY && !p[3] && nups==1) {ack_at=UINT32_MAX; ++nrelease;}
        if (scenario==BACKLOG && ms>=12000) {
            if (last_backlog_tx) {
                unsigned gap=ms-last_backlog_tx;
                if (gap<min_backlog_gap) min_backlog_gap=gap;
                if (gap<8) ++below_8ms;
            }
            last_backlog_tx=ms;
            if (p[3]) {
                if (!first_stale_key) {first_stale_key=p[3]; first_stale_delay=ms-(p[3]-4u)*200u;}
                ++nuse;
            }
        }
    }
    if (scenario==FAULT) {
        if (ms<lost_to && (!mute_base || p[0]==0xa1)) ack_at=UINT32_MAX;
        if (ms>=lost_to && p[0]==0xa1 && !p[1] && !p[3]) ++sync_kb;
        if (ms>=lost_to && p[0]==0xa2) ++sync_bits;
    }
    if (p[0]==0xa3) ++naux;
    if (p[0]==0xa6) { if(!nselect) sel_at=ms; ++nselect; }
    if (p[0]==0xaf) {++nraw;ack_at=ms+8;}
    if (scenario==BACKLOG && ms<12000) ack_at=UINT32_MAX;
    if (scenario==STALE && keep && p[0]==0xa6) ack_at=UINT32_MAX;
    if (scenario==AUX && ms<12000) ack_at=UINT32_MAX;
}
#include "module.c"
#include "wireless.c"
static void step(void) {
    if (ms==ack_at) ack();
    wireless_task();
    ++ms;
}
static void until(unsigned v) {while(ms<v)step();}
static void key(unsigned code) {
    if(mode) {
        report_nkro_t r={0}; if(code)r.bits[code/8]=1u<<(code%8);
        wireless_send_nkro(&r);
    } else wireless_send_keyboard(&(report_keyboard_t){.keys={code}});
}
static void vol(uint16_t u){wireless_send_extra(&(report_extra_t){.report_id=REPORT_ID_CONSUMER,.usage=u});}
static void init(unsigned slot, enum test which) {
    scenario=NORMAL; ms=0;
    md_diag=(md_diag_t){0}; wireless_init(); wls_devs=slot; nut_radio_reset();
    ack_at=UINT32_MAX; online(); until(40);
    assert(!nut_radio_pending()&&!smsg_is_busy()&&!md_rx_pending());
    ms=nkeys=ndowns=nups=nselect=nraw=naux=first=sel_at=nuse=nrelease=nctrl=0;
    first_stale_key=first_stale_delay=retry_at=second_at=keep=0;
    ack_at=UINT32_MAX; scenario=which;
}
static bool show(unsigned slot) {return !mode && slot==DEVS_2G4;}
static void delayed(unsigned slot,unsigned second) {
    init(slot,DELAY);
    for(;ms<100;){
        if(ms==0)key(4);
        if(ms==10)key(0);
        if(ms==14 || (ms==16 && second))ack();
        step();
    }
    assert(ndowns==2 && retry_at==12 && second_at==17);
    assert(nups==2 && !smsg_is_busy() && !md_diag.key_dropped);
    if(show(slot))printf("Delayed ACK: down=0,%u release=%u (first release lost), ACKs=14%s release_attempts=%u drops=%u busy=%u\n",retry_at,second_at,second?",16":"",nups,md_diag.key_dropped,smsg_is_busy());
}
static void stale(unsigned slot,unsigned late,unsigned fail) {
    unsigned old=slot==DEVS_BT1?DEVS_2G4:DEVS_BT1;
    init(old,STALE); keep=fail;
    wireless_devs_change(old,slot,false);
    step();
    if (late)online(); // Old channel's CONNECTED at 1 ms. Slot select has not gone onto UART.
    step();
    assert(!nselect); unsigned early=(*md_getp_state()==MD_STATE_CONNECTED);
    assert(!early);
    until(30); key(4); until(50); key(0); until(1200);
    assert(sel_at==10 && !ndowns);
    if(show(slot))printf("Switch: early_CONNECT=%u lose_select=%u first_select=%u at_2ms_connected=%u down_frames=%u first_down=%u select_attempts=%u tx_dropped=%u\n",late,fail,sel_at,early,ndowns,first,nselect,md_diag.tx_dropped);
}
static void stale_input(unsigned slot) {
    init(slot,BACKLOG);
    last_backlog_tx=below_8ms=0; min_backlog_gap=UINT32_MAX;
    while(ms<12000){
        if(ms%200==0) key(4+ms/200);
        if(ms%200==30)key(0);
        step();
    }
    unsigned queued=count; until(13000);
    assert(!nuse && !queued && !nut_radio_pending() && !smsg_is_busy());
    assert(!below_8ms);
    if (!mode) printf("Slot %u: backlog gaps under 8 ms=%u, post-recovery down frames=%u\n",
                     slot,below_8ms,nuse);
    if(show(slot))printf("12 s no ACK with CONNECTED, 60 taps at 5/s: dropped=%u queued=%u UART downs after recovery=%u first_key=%u age=%u ms\n",md_diag.key_dropped,queued,nuse,first_stale_key,first_stale_delay);
}
static void via_load(unsigned slot, unsigned period) {
    init(slot,RAW);
    while(ms<1600){
        if(ms%period==0)query();
        if(ms==100)key(4);
        if(ms==130)key(0);
        step();
    }
    unsigned queued=count;
    until(1800);
    assert(nraw==md_diag.raw_rx && nraw==md_diag.raw_tx && !md_diag.queue_full && !md_diag.tx_retries);
    assert(first>=100 && first<=125 && ndowns==1 && nups==1);
    if(show(slot))printf("Pipelined VIA reads: period=%ums raw_TX=%u first_key_at=%ums (pressed at 100ms) queued_at_1600ms=%u retries=%u queue_full=%u\n",period,nraw,first,queued,md_diag.tx_retries,md_diag.queue_full);
}
static void split(unsigned slot,unsigned prefix,unsigned delay) {
    init(slot,FRAGMENT);
    const uint8_t data[]={0x61,0x0d}; feed(data,prefix);
    until(delay); feed((uint8_t[]){0x5b,0x33,0x8e},3);step();
    key(4);until(30);key(0);until(200);
    assert(*md_getp_state()==MD_STATE_DISCONNECTED && nselect>0);
    if(show(slot))printf("Split: ACK prefix %u bytes, next complete disconnect at +%ums, connected=%u select_attempts=%u bad_sum=%u unknown=%u\n",prefix,delay,*md_getp_state()==MD_STATE_CONNECTED,nselect,md_diag.bad_sum,md_diag.unknown);
}
static void split_inflight(unsigned slot,unsigned prefix,unsigned delay) {
    init(slot,FRAGMENT);
    key(4); step();
    assert(smsg_is_busy() && nkeys==1 && ack_at==2);
    ack_at=UINT32_MAX;
    until(2);
    const uint8_t data[]={0x61,0x0d,0x0a};
    feed(data,prefix);
    until(2+delay);
    feed((uint8_t[]){0x5b,0x33,0x8e},3);
    step();
    until(25); key(0);
    until(50); key(5);
    until(80); key(0);
    until(200);
    assert(*md_getp_state()==MD_STATE_DISCONNECTED && nselect>0);
    if(show(slot))printf("In-flight key: %u ACK bytes, disconnect +%u ms, connected=%u select_attempts=%u bad_sum=%u retries=%u\n",
                        prefix,delay,*md_getp_state()==MD_STATE_CONNECTED,nselect,md_diag.bad_sum,md_diag.tx_retries);
}
static void aux_stall(unsigned slot) {
    init(slot,AUX);
    while(ms<12000) {
        if(ms%200==0)vol(0xe9);
        if(ms%200==30)vol(0);
        if(ms==6000)key(4);
        if(ms==6040)key(0);
        step();
    }
    unsigned before=naux;
    until(13000);
    assert(!first && !nut_radio_pending() && !smsg_is_busy());
    if(show(slot))printf("12 s ACK outage with 60 media taps: auxiliary UART submissions after recovery=%u stale key downs=%u (pressed at 6000ms), aux_dropped=%u\n",naux-before,ndowns,md_diag.aux_dropped);
}
// A raw reply that has not yet started must not own the UART before
// the first keyboard frame, or consume the sleep marker on a pending report.
static void raw_and_wake(unsigned slot) {
    init(slot,RAW); nut_radio_resting(true);
    query(); key(4); step();
    assert(ndowns==1 && nraw==0);
    until(20); key(0); until(80);
    assert(nraw==1 && nups==1 && !smsg_is_busy());
}
static void two_edges(unsigned slot) {
    init(slot,NORMAL);
    key(4); until(20);
    feed((uint8_t[]){0x5b,0x33,0x8e},3); online();
    until(40);
    assert(ndowns==2 && md_diag.disconnects==1 && !nselect);
    key(0); until(60); assert(nups==1);
    uint8_t diag[32]={0};
    md_diag.bad_sum=0x1234;
    nut_radio_diagnostics(diag);
    assert(diag[10]==slot && diag[11]==MD_STATE_CONNECTED && !diag[12] && !diag[13]);
    assert(diag[14]==1 && !diag[15] && diag[20]==0x34 && diag[21]==0x12);
}
static void no_ack(unsigned slot,unsigned duration,unsigned kb_only) {
    init(slot,FAULT); lost_to=0; mute_base=kb_only;
    key(4); until(20);
    assert(ndowns==1 && !smsg_is_busy());
    lost_to=ms+duration; sync_kb=sync_bits=0;
    key(0); until(lost_to);
    unsigned before=md_diag.selects;
    if (duration>5000) {
        assert(before==3 && !smsg_is_busy());
        // After exhausting the automatic budget, only new input may re-arm.
        until(ms+5000); assert(md_diag.selects==before);
        key(5); until(ms+100); key(0);
    }
    until(ms+3000);
    assert(!repairing && !verifying && !md_select_pending() && synced && !smsg_is_busy());
    assert(sync_kb && sync_bits && md_diag.selects<=4);
    if(show(slot))printf("Outage %u ms (A1-only=%u): selects during=%u total=%u, post-outage released A1=%u A2=%u\n",duration,kb_only,before,md_diag.selects,sync_kb,sync_bits);
}
static void abandoned(unsigned slot, unsigned rejected) {
    init(slot,NORMAL);
    if (rejected) feed((uint8_t[]){0x5b,0x36,0x91},3);
    else feed((uint8_t[]){0x5b,0x31,0x8c},3);
    step(); key(4); until(30); key(0); until(500);
    assert(!nselect && !nkeys);
    until(rejected ? 1100:30100); key(5); step();
    assert(nselect==1 && !nkeys); until(ms+40); key(0); online(); until(ms+100);
    assert(!ndowns && *md_getp_state()==MD_STATE_CONNECTED);
}
int main(void) {
    const unsigned slots[]={DEVS_BT1,DEVS_BT2,DEVS_BT3,DEVS_2G4};
    for(mode=0;mode<2;mode++)for(unsigned i=0;i<4;i++) {
        unsigned s=slots[i];
        delayed(s,0);delayed(s,1);
        stale(s,0,0);stale(s,1,0);stale(s,1,1);
        stale_input(s);
        via_load(s,8);via_load(s,20);
        split(s,0,2);split(s,1,2);split(s,2,2);split(s,2,10);
        split_inflight(s,3,2);split_inflight(s,1,2);split_inflight(s,2,2);split_inflight(s,2,10);
        aux_stall(s);
        raw_and_wake(s); two_edges(s);
        no_ack(s,1000,0); no_ack(s,4000,0);
        no_ack(s,60000,0); no_ack(s,60000,1);
        abandoned(s,0); abandoned(s,1);
    }
    puts("All 25 acceptance cases passed for 2.4G, BT1, BT2, BT3 x 6KRO/NKRO (200 cases). One scheduler step per simulated ms.");
}
