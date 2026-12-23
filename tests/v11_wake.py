# SPDX-License-Identifier: GPL-2.0-or-later
"""Host-only replay of a background reconnect and Apple media keys."""
from pathlib import Path
import subprocess, tempfile, os, shlex, sys
root = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]
qmk=root/'build/qmk'
radio=qmk/'keyboards/linker/wireless'
board=qmk/'keyboards/leku/nut65'
source=(root/'tests/radio_extra_test.c').read_text().split('static uint8_t log_tx')[0]
source=source.replace('void nut_apple_release(void) { ++apple_releases; }','')
power=(board/'nut_power.inc').read_text()
power=power[power.index('static void nut_poll_battery('):power.index('// Active input stays')]
panel=(board/'nut_status.inc').read_text()
panel=panel[panel.index('static void nut_link_task('):panel.index('static void nut_fn_up(')]
source+=r"""
static uint8_t rx[16];
static unsigned pos, n, now_us, ack_time, nselect, ctl[256], hit, rel, mode, media;
static void inject(unsigned a, unsigned b, unsigned c) {
    assert(n+3<=sizeof rx);
    rx[n++]=a; rx[n++]=b; rx[n++]=c;
}
static void uart_init(unsigned baud){assert(baud==115200);}
static bool uart_available(void){return pos<n;}
static uint8_t uart_read(void) {assert(pos<n); uint8_t b=rx[pos++];if(pos==n) n=pos=0;return b;}
static void uart_transmit(const uint8_t *data, unsigned len) {
    if(data[0]==0x61) return;
    if(data[0]==MD_SND_CMD_DEVCTRL) {
        ++ctl[data[1]];
        if(data[1]>=0x30 && data[1]<=0x33) ++nselect;
        if((mode==1 && data[1]==0xFF) ||
           (mode==2 && (data[1]==0x56 || data[1]==0x58)) ||
           (mode==3 && (data[1]==0xff || data[1]==0x56 || data[1]==0x58))) return;
    }
    if(data[0]==MD_SND_CMD_SEND_CONSUMER && (data[1] || data[2])) ++media;
    if(data[0]==MD_SND_CMD_SEND_KB) {
        if(data[3]==4) hit=now_us;
        else if(hit) rel=now_us;
    }
    ack_time=now_us+2000;
}
#include "module.c"
#include "wireless.c"
#define MATRIX_COLS 15
#define MATRIX_ROWS 6
typedef struct { uint8_t col,row; } keypos_t;
enum { MAC_SPOT=0x7e16, MAC_GLOBE, MAC_DICT, MAC_FOCUS, MAC_SIRI=0x7e1e, MAC_MCTL };
enum { AC_SEARCH=0x221, AC_NEXT_KEYBOARD_LAYOUT_SELECT=0x29d, AC_DESKTOP_SHOW_ALL_WINDOWS=0x29f };
#define IS_SYSTEM_KEYCODE(c) ((c)>=0xa5 && (c)<=0xa7)
#define IS_CONSUMER_KEYCODE(c) ((c)>=0xa8 && (c)<=0xc0)
#define KEYCODE2CONSUMER(c) (c)
#define KEYCODE2SYSTEM(c) ((c)-0xa5+0x81)
static uint16_t consumer, system_usage;
#define host_last_system_usage() system_usage
#define host_last_consumer_usage() consumer
static void host_consumer_send(uint16_t x){ consumer=x; wireless_send_extra(&(report_extra_t){.report_id=REPORT_ID_CONSUMER,.usage=x}); }
static void host_system_send(uint16_t x){ system_usage=x; wireless_send_extra(&(report_extra_t){.report_id=REPORT_ID_SYSTEM,.usage=x}); }
#include "nut_apple.inc"
static bool parking, lower_sleep, battery_known, charging_state, deep_idle, lights_asleep;
static uint8_t radio_setup_pending;
static uint32_t post_init_timer, polled_at;
static uint8_t charge_sent;
#define BATTERY_CAPACITY_LOW 15
#define nut_bat_fresh() true
#define nut_link(dev) (*md_getp_state())
enum { SIGNAL_IDLE, SIGNAL_WAIT, SIGNAL_PAIR, SIGNAL_OK, SIGNAL_FAIL, NUT_LINK_MS=30000 };
static struct { uint8_t previous_link, signal; unsigned signal_at; } panel;
static void nut_signal(unsigned signal){panel.signal=signal; panel.signal_at=ms;}
#define led_wakeup() ((void)0)
"""
source+=power+panel+r"""
static void step(void) {
    ms=now_us/1000;
    if(now_us==ack_time) {inject(0x61,0x0D,0x0A);ack_time=UINT32_MAX;}
    wireless_task();
    nut_poll_battery(0x65);
    nut_link_task();
    now_us+=250;
}
static void to(unsigned until_us){while(now_us<until_us)step();}
static void start(unsigned slot) {
    n=pos=ms=now_us=hit=rel=nselect=polled_at=media=0; mode=0;
    memset(ctl,0,sizeof ctl);
    ack_time=UINT32_MAX;
    md_diag=(md_diag_t){0};
    wireless_init();
    wls_devs=slot;
    nut_radio_reset();
    *md_getp_state()=MD_STATE_CONNECTED;
    panel.previous_link=MD_STATE_CONNECTED;
    radio_setup_pending=false; battery_known=true; charge_sent=0x65;
    to(10000); assert(!smsg_is_busy() && !count);
    nut_radio_resting(true); assert(sleep_target==slot);
    inject(0x5b,0x33,0x8e); to(20000);
    assert(*md_getp_state()==MD_STATE_DISCONNECTED);
}
static void setup_case(unsigned slot,unsigned noacks){
    start(slot); mode=noacks;
    // Background reconnect. Initial empty KB and NKRO reports receive ACKs.
    inject(0x5b,0x32,0x8d); to(25000); assert(ctl[0xff]);
    wireless_send_keyboard(&(report_keyboard_t){.keys={4}});
    to(45000); wireless_send_keyboard(NULL); to(1800000);
    assert(hit>0 && rel>hit && !nut_radio_pending() && !smsg_is_busy());
    assert(md_diag.tx_dropped==mode && !md_diag.key_dropped);
    printf("slot=%u missing=%u setup tries FF/56/58=%u/%u/%u key_wait=%.2f ms release_wait=%.2f ms tx_dropped=%u setup_pending=%u\n",slot,noacks,ctl[0xff],ctl[0x56],ctl[0x58],(hit-25000)/1000.,(rel-45000)/1000.,md_diag.tx_dropped,radio_setup_pending);
    assert(ctl[0xff]==1 && ctl[0x56]==1 && ctl[0x58]==1 && !radio_setup_pending);
    // Only the current setup frame may block a new key, never the other two.
    assert(hit - 25000 < 20000 && rel - 45000 < 20000);
}
static void apple_case(unsigned slot,unsigned code){
    start(slot);
    keypos_t pos1={.col=4,.row=0};
    assert(nut_media_key(code,true,pos1));to(40000);
    assert(nut_media_key(code,false,pos1));to(2500000);
    printf("slot=%u asleep-then-disconnect first_key=0x%x automatic channel reselects=%u\n",slot,code,nselect);
    assert(nselect>=1 && nselect<=2 && !media);
    inject(0x5b,0x32,0x8d); to(2600000);
    assert(!media && !consumer); // Recover the slot without replaying system actions.
}
int main(void) {
    const unsigned slots[]={1,2,3,6};
    for(unsigned i=0;i<4;++i) {
        for(unsigned m=0;m<=3;m++) setup_case(slots[i],m);
        apple_case(slots[i],0xa9);
        apple_case(slots[i],MAC_GLOBE);
        apple_case(slots[i],MAC_SIRI);
        apple_case(slots[i],MAC_SPOT);
        apple_case(slots[i],MAC_DICT);
        apple_case(slots[i],MAC_MCTL);
    }
}
"""
with tempfile.TemporaryDirectory() as folder:
    tmp=Path(folder)
    for name in ('ch','chibios_config','quantum','debounce','uart'):(tmp/(name+'.h')).touch()
    (tmp/'test.c').write_text(source)
    subprocess.run(['cc','-std=c11',*shlex.split(os.getenv("CFLAGS","-O2")),'-I',tmp,'-I',radio,'-I',board,radio/'smsg.c',tmp/'test.c','-o',tmp/'test'],check=True)
    subprocess.run([tmp/'test'],check=True)
