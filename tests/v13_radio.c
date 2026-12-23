// SPDX-License-Identifier: GPL-2.0-or-later
// Real module.c, wireless.c, nut_radio.inc and smsg.c. Simulates the clock, the
// module end of the UART and the host link. One step is 1 ms and one main loop.
// The module acknowledges after 2 ms, or not at all between dead_from and dead_to.
#include "common.inc"
static uint8_t rx[256]; static unsigned rd_, wr_;
static unsigned ackq[512], ackr, ackw; static unsigned dead_from, dead_to, downs, ups, selects, first_down, first_select, lat;
static unsigned loss_pm,jitter; static uint8_t host_key; static uint32_t seed=1;
static uint32_t rnd(void){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
static unsigned select_at[4096]; static uint8_t keylog[4096]; static unsigned keyat[4096];
static bool reannounce; // Reports CONNECTED again after an answered SELECT
static bool online_;    
static void feed(const uint8_t *p,unsigned n){if(rd_==wr_)rd_=wr_=0;assert(wr_+n<=sizeof rx);memcpy(rx+wr_,p,n);wr_+=n;}
static void link_event(bool on){online_=on;feed((uint8_t[]){0x5b,on?0x32:0x33,on?0x8d:0x8e},3);}
static void uart_init(unsigned b){(void)b;}
static bool uart_available(void){return rd_<wr_;}
static uint8_t uart_read(void){return rx[rd_++];}
static bool dead(void){return ms>=dead_from && ms<dead_to;}
static unsigned connect_ms=700; static unsigned announce_at; static bool announcing;
static void uart_transmit(const uint8_t *p,unsigned n){
    if(p[0]==0x61)return;
    if(p[0]==0xa6 && p[1]>=0x30 && p[1]<=0x33){if(selects<4096){select_at[selects]=ms;}++selects;if(!first_select)first_select=ms;}
    if(dead())return;
    if(loss_pm && rnd()%1000<loss_pm)return; 
    unsigned due=ms+lat+(jitter?rnd()%(jitter+1):0); if(ackw!=ackr&&(int32_t)(due-ackq[(ackw-1)%512])<0)due=ackq[(ackw-1)%512];
    ackq[ackw++%512]=due;
    if(p[0]==0xa1)host_key=p[3];
    if(p[0]==0xa6 && p[1]>=0x30 && p[1]<=0x33 && (reannounce||!online_)){announcing=true;announce_at=ms+lat+(online_?5:connect_ms);}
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
static void start(unsigned slot){
    ms=-1500;lat=2;dead_from=dead_to=0;ackr=ackw=0;announcing=online_=false;loss_pm=jitter=0;host_key=0;stale_count=0;rd_=wr_=0;asleep=false;nut_keys_busy=false;reannounce=true;
    md_diag=(md_diag_t){0};wireless_init();wls_devs=slot;*md_getp_state()=MD_STATE_NONE;nut_radio_reset();md_devs_change(slot,false);
    for(unsigned z=0;z<1550;++z)step();assert(ms==50&&*md_getp_state()==MD_STATE_CONNECTED);assert(!smsg_is_busy()&&!nut_radio_pending());
    downs=ups=selects=first_down=first_select=0;
}
static const unsigned slots[]={DEVS_2G4,DEVS_BT1,DEVS_BT2,DEVS_BT3};
// A host that sleeps before or after the keyboard. Five taps wake it again.
static void overnight(void){
    for(unsigned i=0;i<4;++i)for(unsigned order=0;order<2;++order)for(unsigned hours=0;hours<=9;hours+=9){
        start(slots[i]);
        if(!order){until(120000);asleep=true;until(120100);link_event(false);}
        else {until(60000);link_event(false);until(120000);asleep=true;}
        until(200000);
        if(hours){ms+=hours*3600000u;last_rx=ms;}
        const unsigned t0=ms;
        for(unsigned k=0;k<5;++k){key(4+k);until(ms+40);key(0);until(ms+110);}
        until(ms+3000);
        assert(downs==5&&selects==1&&first_down-t0<1000&&!host_key&&!nut_radio_pending());
        for(unsigned k=0;k<5;++k)assert(keylog[k]==4+k);
        // Nothing is kept for another channel or after pairing.
        link_event(false);until(ms+100);asleep=true;until(ms+100);assert(sleep_target==slots[i]);
        *md_getp_state()=MD_STATE_PAIRING;until(ms+5);assert(!sleep_target&&!known_slot);
    }
    // Never wake-buffer a slot that was not online since it was selected.
    start(DEVS_BT1);link_event(false);until(ms+100);
    nut_radio_leave();wls_devs=DEVS_BT2;*md_getp_state()=MD_STATE_DISCONNECTED;
    asleep=true;until(ms+100);assert(!sleep_target);
    puts("  Host asleep first or last, 4 slots, 0 and 9 h: 5/5 taps in order, first within 1 s");
}
// The link looks connected, but the module stops answering while someone types.
static void outage(void){
    unsigned worst=0,most=0;
    for(unsigned T=50;T<=6000;T+=T<1000?50:250){
        start(DEVS_2G4);dead_from=1000;dead_to=1000+T;
        unsigned at[80],pressed=0,first=0,lost=0,q=0;
        until(1000);
        while(ms<12000){at[pressed]=ms;key(4+pressed%26);++pressed;until(ms+40);key(0);until(ms+160);}
        until(ms+500);
        for(unsigned p=0;p<pressed;++p){
            bool got=false;
            for(unsigned d=q;d<downs;++d)if(keylog[d]==4+p%26&&keyat[d]>=at[p]&&keyat[d]<at[p]+4000){got=true;q=d+1;break;}
            if(at[p]>=dead_to&&!got)++lost;
            if(got&&!first&&keyat[q-1]>=dead_to)first=keyat[q-1]-dead_to;
        }
        // The stall itself may retire input, the time after it may not.
        assert(first&&first<=1000&&lost<=4);
        if(T<=240)assert(downs==pressed);
        if(first>worst)worst=first;
        if(lost>most)most=lost;
        assert(!host_key&&!nut_radio_pending()&&*md_getp_state()==MD_STATE_CONNECTED);
    }
    printf("  Module silent for 50 to 6000 ms: typing resumes within %u ms, at most %u later taps lost\n",worst,most);
}
// An answered SELECT may be reconnecting. Typing must not restart it early.
static void patient(void){
    start(DEVS_BT1);link_event(false);until(ms+100);connect_ms=2500;selects=0;
    for(unsigned k=0;k<20;++k){key(4+k);until(ms+40);key(0);until(ms+110);}
    assert(selects==2&&select_at[1]-select_at[0]>=2000);
    connect_ms=700;
    // With nobody typing, the background attempts keep their old pace and limit.
    start(DEVS_2G4);until(1000);dead_from=1000;dead_to=60000;key(4);until(ms+40);key(0);until(30000);
    unsigned rounds=1;for(unsigned i=1;i<selects;++i)if(select_at[i]-select_at[i-1]>100){++rounds;assert(select_at[i]-select_at[i-1]>=1400);}
    assert(rounds<=4);
    puts("  Slow reconnection is not interrupted, unattended retries stay at 2 s and stop");
}
// The module comes back by itself and says CONNECTED just once.
static void unblocked(void){
    for(unsigned r=0;r<2;++r)for(unsigned drop=0;drop<2;++drop){
        start(DEVS_2G4);reannounce=r;
        if(drop){until(900);link_event(false);until(1000);}
        until(1000);dead_from=1000;dead_to=3000;
        key(4);until(ms+40);key(0);until(2990);
        dead_to=ms;online_=true;feed((uint8_t[]){0x5b,0x32,0x8d},3);
        until(3100);unsigned base=downs,p=0;
        while(ms<23000){key(5+p%20);++p;until(ms+40);key(0);until(ms+160);}
        assert(downs-base==p&&!host_key&&*md_getp_state()==MD_STATE_CONNECTED);
    }
    // After asking for another slot, the same notice proves nothing.
    for(unsigned back=0;back<2;++back){
        start(DEVS_BT1);dead_from=ms;dead_to=ms+60000;
        md_devs_change(DEVS_BT2,false);wls_devs=DEVS_BT2;until(ms+700);
        if(back){md_devs_change(DEVS_BT1,false);wls_devs=DEVS_BT1;until(ms+700);}
        assert(!md_select_pending()&&*md_getp_state()==MD_STATE_DISCONNECTED);
        feed((uint8_t[]){0x5b,0x32,0x8d},3);until(ms+50);
        assert(*md_getp_state()==MD_STATE_DISCONNECTED);
    }
    puts("  Self-recovered link accepted on the proved slot only, 4/4 cases deliver every tap");
}
int main(void){overnight();outage();patient();unblocked();puts("V13 radio OK");}
