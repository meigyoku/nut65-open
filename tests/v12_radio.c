// SPDX-License-Identifier: GPL-2.0-or-later
// End point is the UART, not the host. All times are simulated milliseconds.
#include "common.inc"
static uint8_t rx[128];
static unsigned read_at, end, ack_at, resume, raw, raw_at, down, up, stale, held, pages, mouse;
static unsigned wire_count;
static uint8_t key_log[512];
static bool nkro;
static void feed(const uint8_t *p, unsigned size) {
    if (read_at == end) read_at = end = 0;
    assert(end + size <= sizeof(rx));
    memcpy(rx + end, p, size);
    end += size;
}
static void link_event(bool online) {
    feed((uint8_t[]){0x5b,online?0x32:0x33,online?0x8d:0x8e},3);
}
static void query(void) {
    uint8_t data[36] = {0xaf,0x60,32,1};
    for (unsigned i=0;i<35;i++) data[35]+=data[i];
    feed(data,sizeof(data));
}
static void uart_init(unsigned baud) { assert(baud==115200); }
static bool uart_available(void) { return read_at < end; }
static uint8_t uart_read(void) { assert(uart_available()); return rx[read_at++]; }
static void uart_transmit(const uint8_t *p, unsigned n) {
    if(p[0]==0x61) return;
    uint8_t sum=0;
    for(unsigned i=0;i+1<n;++i) sum+=p[i];
    assert(sum==p[n-1]);
    ++wire_count;
    ack_at=ms<resume?UINT32_MAX:ms+2;
    switch(p[0]) {
        case 0xaf:
            assert(n==36 && p[1]==0x61 && p[2]==32 && p[3]==1 && p[4]==0 && p[5]==12);
            for(unsigned i=6;i<35;i++)assert(!p[i]);
            ++raw; raw_at=ms; break;
        case 0xa1:
            assert(n==10);
            if(p[3]) {
                assert(down<sizeof key_log); key_log[down++]=p[3];
                if(ms>=resume && p[3]==4) ++stale;
                if(ms>=resume && p[3]==5) ++held;
            } else ++up;
            break;
        case 0xa2:
            assert(n==16); ++pages;
            if(ms>=resume && resume) for(unsigned i=1;i+1<n;i++)assert(!p[i]);
            break;
        case 0xa8: assert(n==7); ++mouse; break;
        case 0xa3: assert(n==4); if(ms>=resume && resume) assert(!p[1]&&!p[2]); break;
        case 0xa4: assert(n==3); break;
        case 0xa6: assert(n==3); break;
        default: assert(false);
    }
}
#include "module.c"
#include "wireless.c"
static void step(void) {
    if(ms==ack_at) feed((uint8_t[]){0x61,13,10},3);
    wireless_task();
    ++ms;
}
static void until(unsigned t) {while(ms<t)step();}
static void key(uint8_t k) {
    if(nkro){
        report_nkro_t r={0};
        if(k) r.bits[k/8]|=1u<<(k%8);
        wireless_send_nkro(&r);
    } else wireless_send_keyboard(&(report_keyboard_t){.keys={k}});
}
static void start(unsigned slot) {
    ms=resume=0; ack_at=UINT32_MAX;
    md_diag=(md_diag_t){0};
    wireless_init(); wls_devs=slot; nut_radio_reset();
    link_event(true); until(20);
    assert(!smsg_is_busy() && !nut_radio_pending());
    ms=down=up=raw=raw_at=stale=held=pages=mouse=wire_count=0;
    ack_at=UINT32_MAX;
}
static void outage(unsigned slot,unsigned gap,bool edge,bool keep) {
    start(slot); resume=gap;
    key(4); until(30); key(0);
    if(edge) link_event(false);
    until(300); assert(!count && down && !stale);
    if(keep) key(5);
    until(gap); if(edge) link_event(true);
    until(gap+3000);
    assert(!stale && held==keep && pages && !smsg_is_busy() && !nut_radio_pending());
    if(keep){key(0);until(ms+30);}
    assert(up);
}
// Leave a nonzero A2 awaiting A1 and disconnect with no upper FIFO left.
static void two_pages(unsigned slot) {
    start(slot);resume=80;
    wireless_send_nkro(&(report_nkro_t){.bits={0xf0,7}});
    step(); assert(!count && down==1);
    link_event(false); step(); key(0);
    until(80); assert(down==1 && !pages);
    link_event(true); until(200);
    assert(!stale && up && pages==1 && !smsg_is_busy());
}
static void capacity(unsigned slot,unsigned taps) {
    start(slot); nut_radio_resting(true); link_event(false); until(10);
    for(unsigned i=0;i<taps;++i) {
        key(4+i%12); until(ms+30); key(0); until(ms+40);
    }
    assert(count==200);
    link_event(true); until(ms+2000);
    assert(!count && !smsg_is_busy() && down==100 && up==100);
    for(unsigned i=0;i<down;++i) assert(key_log[i]==4+i%12);
    uint8_t diag[32]={0}; nut_radio_diagnostics(diag);
    assert(!diag[12] && diag[28]==(taps-100)*2 && !diag[29] && !md_diag.key_dropped);
}
static void mixed(unsigned slot,unsigned type) {
    start(slot);
    // Exercise packet-index wrap with one valid VIA query and continuous input.
    query();
    for(unsigned i=0;i<360;i++) {
        if(type==0)key(i%2?0:4);
        else if(type==1)wireless_send_nkro(&(report_nkro_t){.bits={0xf0,(i%2?11:7)},.mods=i%2});
        else wireless_send_mouse(&(report_mouse_t){.x=i%2?1:-1});
        until(ms+(type==1?4:2));
    }
    until(ms+600);
    assert(raw==1 && raw_at==(type==1?4u:2u));
    assert(!md_diag.queue_full && !md_diag.tx_retries && !smsg_is_busy());
    if(type==0)assert(down==180 && up==180);
    if(type==1)assert(pages==360 && wire_count==721);
    if(type==2)assert(mouse==360);
}
static void cancel_ack(unsigned slot) {
    start(slot); resume=1000; key(4); step();
    link_event(false); step(); assert(smsg_cancelled() && smsg_get_state()==smsg_state_busy);
    until(10); feed((uint8_t[]){0x61,13},2); until(13);
    assert(smsg_is_busy() && !md_diag.tx_retries);
    feed((uint8_t[]){10},1); step(); assert(md_tx_guarded() && !smsg_is_busy());
    key(0); resume=0; link_event(true); until(60);
    assert(down==1 && up==1 && !smsg_is_busy());

    start(slot); resume=30; key(4); until(12);
    md_poll(); assert(smsg_get_state()==smsg_state_free);
    nut_link_fault(); md_start_tx();
    assert(down==1 && !md_diag.tx_retries && md_tx_guarded());
    key(0);until(200);assert(!stale && up && !smsg_is_busy());

    start(slot); resume=350;
    wireless_send_extra(&(report_extra_t){.report_id=REPORT_ID_CONSUMER,.usage=0xe9});
    until(30); wireless_send_extra(&(report_extra_t){.report_id=REPORT_ID_CONSUMER});
    until(1500); assert(!smsg_is_busy() && !aux_count && !pending_releases);
}
int main(void) {
    const unsigned slots[]={DEVS_2G4,DEVS_BT1,DEVS_BT2,DEVS_BT3};
    for(unsigned j=0;j<4;j++) {
        unsigned slot=slots[j];
        for(unsigned mode=0;mode<2;++mode){
            nkro=mode;
            outage(slot,350,false,false); outage(slot,350,true,false);
            outage(slot,350,false,true); outage(slot,600,false,false);
            capacity(slot,100); capacity(slot,104);
            mixed(slot,0); cancel_ack(slot);
        }
        mixed(slot,1); mixed(slot,2); two_pages(slot);
        printf("V12 %04X slot=%u: 350/600 ms stale downs=0, held resync, 100/100 taps, overflow=8, VIA+HID, A2 and split ACK OK\n",PRODUCT_ID,slot);
    }
    return 0;
}
