# SPDX-License-Identifier: GPL-2.0-or-later
"""Sleep through transient reconnections with the user's light/deep idle deadlines."""
from pathlib import Path
import tempfile, subprocess, os, shlex, sys
root = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]
tree=root/'build/qmk'
radio=tree/'keyboards/linker/wireless'
board=tree/'keyboards/leku/nut65'
panel=(board/'nut_status.inc').read_text()
src=(root/'tests/input_test.c').read_text().split('#ifdef NUT_TEST_REAL_CLOCK')[0]
src=src.replace('../firmware/','')
src=src.replace('static bool nut_pair_feedback(void) { return feedback; }','')
src+=r"""
enum { SIGNAL_IDLE, SIGNAL_WAIT, SIGNAL_PAIR, SIGNAL_OK, SIGNAL_FAIL, NUT_LINK_MS=30000 };
static struct {uint8_t signal,previous_link; uint32_t signal_at;} panel;
static struct {unsigned state; uint8_t configuration;} USB_DRIVER;
#define USB_ACTIVE 1
#define led_wakeup() ((void)0)
"""
src+=panel[panel.index('static void nut_signal('):panel.index('static void nut_fn_up(')]
src+=r"""
static void tick(void){
    busy=false; // TX succeeds before the next step
    lpwr_task(); nut_radio_task(); nut_poll_battery(0x65); nut_link_task();
    ++ms;
}
static void run(unsigned n){while(n--) tick();}
// Debounce the real positions. The default Fn and Fn+Space are local
// controls and emit no keyboard reports. Only the letter uses NKRO.
static matrix_row_t raw[6], cooked[6];
static void physical(bool fn, bool space, bool letter, unsigned duration) {
    unsigned old = cooked[2];
    raw[4] = ((unsigned)fn << 11) | ((unsigned)space << 5);
    raw[2] = ((unsigned)letter << 1);
    for (unsigned scan=0; scan<duration; ++scan) {
        cycles += 96000;
        if (debounce(raw,cooked,6,scan==0)) {
            if (old != cooked[2]) {
                old = cooked[2];
                report_nkro_t a = {.bits={old?16:0}};
                wireless_send_nkro(&a);
            }
            last_matrix_activity_trigger();
        }
        tick();
    }
}
static void scenario(unsigned slot, unsigned idle, unsigned brief, unsigned prior){
    init(slot); nut_sleep=(nut_sleep_t){{120,20},{120,20}};
    confinfo.hs_music_cut=false;
    activity=5000;
    ms=last_bat_at=activity+idle;
    panel.previous_link=MD_STATE_CONNECTED; panel.signal=SIGNAL_IDLE;
    run(10); assert(lights_asleep && sleep_target==slot);
    link_state=MD_STATE_DISCONNECTED; run(1000);
    assert(lights_asleep && sleep_target==slot);
    if(brief) {
        link_state=MD_STATE_CONNECTED; run(brief);
        link_state=MD_STATE_DISCONNECTED;
    }
    run(60000);
    assert(lights_asleep && !nut_keys_busy && !nut_debouncing);
    bases=extras=0;
    if(prior) {
        nut_settings.down=nut_settings.up=5; debounce_init(6);
        physical(true,false,false,50);
        if(prior==2) { physical(true,true,false,50); physical(true,false,false,50); }
        physical(false,false,false,100);
        assert(!count && !reconnects && sleep_target==slot);
        physical(false,false,true,40);
        physical(false,false,false,300);
        assert(count==2 && wake_target==slot);
        link_state=MD_STATE_CONNECTED; run(100);
        assert(!count && reconnects==1 && bases==2 && log_base[0].keys[0]==4 && !log_base[1].keys[0]);
        return;
    }
    unsigned marker=sleep_target;
    nut_keys_busy=true; nut_debouncing=true; run(1);
    nut_debouncing=false; key(0,4); last_matrix_activity_trigger(); run(40);
    nut_keys_busy=false; key(0,0); last_matrix_activity_trigger(); run(60);
    unsigned queued=count;
    link_state=MD_STATE_CONNECTED; run(100);
    unsigned presses=0;
    for(unsigned i=0;i<bases;i++)if(log_base[i].keys[0]==4)++presses;
    printf("slot=%u sleep=%s transient_connection=%ums marker=%u queued=%u A_downs=%u reselect=%u\n",slot,idle>1200000?"deep":"light",brief,marker,queued,presses,reconnects);
    assert(presses == 1 && queued == 2 && marker == slot && bases == 2 && !log_base[1].keys[0]);
    assert(!count && reconnects==1);
}
int main(void){
    const unsigned slots[]={1,2,3,6};
    const unsigned widths[]={0,1,100,700,719,720,721,800};
    for(unsigned i=0;i<4;++i)
        for(unsigned j=0;j<sizeof widths/sizeof *widths;++j) {
            scenario(slots[i],121000,widths[j],0);
            scenario(slots[i],16*3600000,widths[j],0);
        }
    for(unsigned i=0;i<4;i++)for(unsigned prior=1;prior<=2;prior++){
        scenario(slots[i],121000,0,prior);
        scenario(slots[i],16*3600000,0,prior);
    }
    puts("V12 Fn and battery first: four slots x light/deep x two local chords, 16/16 A press and release pairs");
}
"""
with tempfile.TemporaryDirectory() as d:
    tmp=Path(d)
    for h in ('ch','chibios_config','debounce','uart','quantum'):(tmp/(h+'.h')).touch()
    (tmp/'wait_test.inc').write_text((root/'tests/wait_test.inc').read_text().replace('../firmware/',''))
    (tmp/'idle.c').write_text(src)
    subprocess.run(['cc','-std=c11',*shlex.split(os.getenv("CFLAGS","-O2")),'-I',tmp,'-I',radio,'-I',board,radio/'smsg.c',tmp/'idle.c','-o',tmp/'idle'],check=True)
    subprocess.run([tmp/'idle'],check=True)
