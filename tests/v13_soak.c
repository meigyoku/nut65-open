// SPDX-License-Identifier: GPL-2.0-or-later
// Random load on the real module.c, wireless.c, nut_radio.inc and smsg.c.
// One step is 1 ms and one main loop.
#include "common.inc"
static uint8_t rx[256]; static unsigned rd_, wr_;
static unsigned ackq[512], ackr, ackw; static unsigned dead_from, dead_to, downs, ups, selects, first_down, first_select, lat;
static unsigned loss_pm,jitter; static uint8_t host_key,host_kb[8],host_ex[14]; static uint32_t seed=1;
static uint32_t rnd(void){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
static uint8_t keylog[4096]; static unsigned keyat[4096];
static bool reannounce; // Reports CONNECTED again after an answered SELECT
static bool online_;
static void feed(const uint8_t *p,unsigned n){if(rd_==wr_)rd_=wr_=0;assert(wr_+n<=sizeof rx);memcpy(rx+wr_,p,n);wr_+=n;}
static void link_event(bool on){online_=on;feed((uint8_t[]){0x5b,on?0x32:0x33,on?0x8d:0x8e},3);}
static void uart_init(unsigned b){(void)b;}
static bool uart_available(void){return rd_<wr_;}
static uint8_t uart_read(void){return rx[rd_++];}
static bool deadf;static bool dead(void){return deadf;}
static unsigned announce_at; static bool announcing;
static void uart_transmit(const uint8_t *p,unsigned n){
    if(p[0]==0x61)return;
    if(p[0]==0xa6 && p[1]>=0x30 && p[1]<=0x33){++selects;if(!first_select)first_select=ms;}
    if(dead())return;
    if(loss_pm && rnd()%1000<loss_pm)return;
    unsigned due=ms+lat+(jitter?rnd()%(jitter+1):0); if(ackw!=ackr&&(int32_t)(due-ackq[(ackw-1)%512])<0)due=ackq[(ackw-1)%512];
    ackq[ackw++%512]=due;
    if(p[0]==0xa1){memcpy(host_kb,p+1,8);} if(p[0]==0xa2){memcpy(host_ex,p+1,14);}
    if(p[0]==0xa6 && p[1]>=0x30 && p[1]<=0x33 && (reannounce||!online_)){announcing=true;announce_at=ms+lat+(online_?5:700);}
    if(p[0]==0xa1){ if(p[3]){ if(!downs)first_down=ms; if(downs<4096){keylog[downs]=p[3];keyat[downs]=ms;} ++downs;} else ++ups; }
}
#include "module.c"
#include "wireless.c"
static bool asleep;
static void step(void){
    if(announcing&&ms==announce_at){announcing=false;link_event(true);}
    while(ackr!=ackw&&(int32_t)(ackq[ackr%512]-ms)<=0){++ackr;feed((uint8_t[]){0x61,13,10},3);}
    nut_radio_resting(asleep);
    wireless_task();
    ++ms;
}
static void until(unsigned t){while(ms<t)step();}
static void key(uint8_t k){nut_keys_busy=k!=0;if(k)asleep=false;wireless_send_keyboard(&(report_keyboard_t){.keys={k}});}
static unsigned t0_back=0;
static void start(unsigned slot){
    ms=UINT32_MAX-t0_back;lat=2;dead_from=dead_to=0;ackr=ackw=0;announcing=online_=false;loss_pm=jitter=0;host_key=0;stale_count=0;rd_=wr_=0;asleep=false;nut_keys_busy=false;reannounce=true;
    md_diag=(md_diag_t){0};wireless_init();wls_devs=slot;*md_getp_state()=MD_STATE_NONE;nut_radio_reset();md_devs_change(slot,false);
    for(unsigned z=0;z<1550;++z)step();assert(*md_getp_state()==MD_STATE_CONNECTED);assert(!smsg_is_busy()&&!nut_radio_pending());
    downs=ups=selects=first_down=first_select=0;
}
static const unsigned slots[]={DEVS_2G4,DEVS_BT1,DEVS_BT2,DEVS_BT3};

// Random presses (up to 14 held), module silence, link loss, media keys and lost
// frames across a clock wrap. After each round goes quiet, the module must hold
// exactly the physical keys and every queue must be empty.
static report_nkro_t phys;
static unsigned held(void){unsigned n=0;for(unsigned i=0;i<30;++i)n+=__builtin_popcount(phys.bits[i]);return n;}
static bool host_equal(void){
    uint8_t bits[30]={0};
    for(unsigned i=2;i<8;++i)if(host_kb[i])bits[host_kb[i]/8]|=1u<<(host_kb[i]%8);
    for(unsigned i=0;i<14;++i)bits[i]|=host_ex[i];
    return host_kb[0]==phys.mods && !memcmp(bits,phys.bits,14);
}
static void soak(unsigned slot,unsigned rounds,unsigned pm,unsigned L){
    t0_back=30000;start(slot);seed=slot*7919+pm*31+L;memset(&phys,0,sizeof phys);memset(host_kb,0,8);memset(host_ex,0,14);
    unsigned bad=0,maxq=0,events=0,outages=0,links=0,pend=0;
    for(unsigned r=0;r<rounds;++r){
        lat=L;jitter=3;loss_pm=pm;
        unsigned len=200+rnd()%1500,ev=1+rnd()%6; bool allow=rnd()%2;
        unsigned dead_left=0,down_left=0;
        for(unsigned i=0;i<len;++i){
            if(rnd()%ev==0){unsigned k=4+rnd()%90;if((phys.bits[k/8]>>(k%8)&1)||held()<14){phys.bits[k/8]^=1u<<(k%8);if(rnd()%8==0)phys.mods^=1u<<(rnd()%8);++events;nut_keys_busy=held()||phys.mods;wireless_send_nkro(&phys);}}
            if(rnd()%50==0)wireless_send_extra(&(report_extra_t){.report_id=REPORT_ID_CONSUMER,.usage=rnd()%2?0xe9:0});
            if(allow&&!dead_left&&!down_left&&rnd()%600==0){dead_left=1+rnd()%700;++outages;}
            if(allow&&!dead_left&&!down_left&&rnd()%900==0){down_left=1+rnd()%400;link_event(false);++links;}
            deadf=dead_left>0;if(dead_left)--dead_left;
            if(down_left&&!--down_left)link_event(true);
            step();if(count>maxq)maxq=count;
        }
        deadf=false;if(down_left)link_event(true);loss_pm=0;
        for(unsigned i=0;i<6000;++i)step();
        if(!host_equal())++bad; if(smsg_is_busy()||nut_radio_pending()||md_select_pending())++pend;
    }
    printf("  slot=%u loss=%u/1000 RTT=%u..%u ms: %u rounds, %u key changes, %u silences, %u link losses, queue peak %u/200, mismatches %u\n",
        slot,pm,L,L+3,rounds,events,outages,links,maxq,bad);
    assert(!bad&&!pend);
}
int main(void){
    for(unsigned i=0;i<4;++i){soak(slots[i],400,0,1);soak(slots[i],400,20,2);soak(slots[i],400,20,5);}
    puts("V13 soak OK");
}
