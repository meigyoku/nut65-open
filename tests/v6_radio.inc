// SPDX-License-Identifier: GPL-2.0-or-later
// Include in radio_extra_test.c. Run the generated scheduler and real encoders.
static void radio_v6_start(uint8_t dev) {
    ms=UINT32_MAX-5;
    wls_devs=dev;
    *md_getp_state()=MD_STATE_CONNECTED;
    nut_radio_reset();
    drain();
    tx=0;
}
static void radio_v6_test(uint8_t dev) {
    radio_v6_start(dev);
    assert(md_inquire_bat());
    wireless_task();
    wireless_send_nkro(&(report_nkro_t){.mods=2});
    extra(REPORT_ID_CONSUMER,0xe9);
    wireless_send_nkro(&(report_nkro_t){.mods=2,.bits={16}});
    wireless_send_mouse(&(report_mouse_t){.buttons=1,.x=3});
    extra(REPORT_ID_CONSUMER,0);
    wireless_send_nkro(NULL);
    wireless_send_mouse(NULL);
    drain();
    assert(tx==8 && log_tx[0][0]==0xa6 && log_tx[0][1]==0x53);
    assert(log_tx[1][0]==0xa1 && log_tx[1][1]==2);
    assert(log_tx[2][0]==0xa3 && log_tx[2][1]==0xe9);
    assert(log_tx[3][0]==0xa1 && log_tx[3][3]==4);
    assert(log_tx[4][0]==0xa8 && log_tx[4][1]==1 && log_tx[4][2]==3);
    assert(log_tx[5][0]==0xa3 && !log_tx[5][1]);
    assert(log_tx[6][0]==0xa1 && !log_tx[6][1] && !log_tx[6][3]);
    assert(log_tx[7][0]==0xa8 && !log_tx[7][1]);

    radio_v6_start(dev);
    assert(md_inquire_bat());
    wireless_task();
    uint16_t retries=md_diag.tx_retries, drops=md_diag.tx_dropped;
    ++ms;
    uint32_t pressed_at=ms;
    wireless_send_nkro(&(report_nkro_t){.bits={16}});
    for (unsigned n=0; n<20 && tx<2; ++n) { ++ms; wireless_task(); }
    assert(tx==2 && log_tx[1][0]==0xa1 && log_tx[1][3]==4);
    assert(ms-pressed_at==14);
    printf("Slot %u, 1 ms per iteration, no battery ACK, first A1 after %u ms, no poll retry\n",dev,(unsigned)(ms-pressed_at));
    assert(md_diag.tx_retries==retries && md_diag.tx_dropped==(uint16_t)(drops+1));
    wireless_send_nkro(&(report_nkro_t){.bits={48}});
    ++ms; tick(); // The queued second key is dispatched in this ACK iteration.
    assert(tx==3 && log_tx[2][0]==0xa1 && log_tx[2][4]==5);
    drain();
    assert(tx==3); // a lost poll must not force a redundant A2 bitmap

    radio_v6_start(dev);
    wireless_send_nkro(&(report_nkro_t){.bits={16}});
    wireless_task();
    ms+=11; wireless_task();
    assert(smsg_get_state()==smsg_state_retry);
    ++ms; ack=3; wireless_task();
    assert(tx==1 && !smsg_is_busy() && md_diag.tx_retries==retries);

    radio_v6_start(dev);
    nut_radio_resting(true);
    *md_getp_state()=MD_STATE_DISCONNECTED;
    wireless_send_nkro(&(report_nkro_t){.bits={16}});
    wireless_send_nkro(NULL);
    wireless_send_nkro(&(report_nkro_t){.mods=2,.bits={32}});
    tick(); tick();
    ms+=8000; tick();
    assert(!nut_radio_pending());
    *md_getp_state()=MD_STATE_CONNECTED;
    tx=0; drain();
    assert(tx==2 && log_tx[0][0]==0xa1 && log_tx[0][1]==2 && log_tx[0][3]==5);
    assert(log_tx[1][0]==0xa2);

    // The first auxiliary press may be the first event to see a restored
    // link right at expiry. Its ordering marker must use the live keys.
    radio_v6_start(dev);
    nut_radio_resting(true);
    *md_getp_state()=MD_STATE_DISCONNECTED;
    wireless_send_nkro(&(report_nkro_t){.bits={16}});
    wireless_send_nkro(NULL);
    wireless_send_nkro(&(report_nkro_t){.mods=2});
    tick(); tick();
    ms+=8000;
    *md_getp_state()=MD_STATE_CONNECTED;
    tx=0;
    extra(REPORT_ID_CONSUMER,0xe9);
    drain();
    assert(tx==3 && log_tx[0][0]==0xa1 && log_tx[0][1]==2);
    assert(log_tx[1][0]==0xa2 && log_tx[2][0]==0xa3 && !nut_radio_pending());

    // Lose a complete release retry budget, then let the module recover.
    for (unsigned page=0; page<3; ++page) {
        radio_v6_start(dev);
        if (page==0) extra(REPORT_ID_CONSUMER,0xe9);
        if (page==1) extra(REPORT_ID_SYSTEM,0x82);
        if (page==2) wireless_send_mouse(&(report_mouse_t){.buttons=3});
        drain();
        uint8_t op=log_tx[0][0];
        tx=0;
        if (page==0) extra(REPORT_ID_CONSUMER,0);
        if (page==1) extra(REPORT_ID_SYSTEM,0);
        if (page==2) wireless_send_mouse(&(report_mouse_t){.buttons=1,.x=8});
        wireless_task();
        drops=md_diag.tx_dropped;
        for (unsigned i=0; i<900 && md_diag.tx_dropped==drops; ++i) { ++ms; wireless_task(); }
        assert(md_diag.tx_dropped==(uint16_t)(drops+1));
        drain();
        assert(tx==42 && log_tx[41][0]==op && log_tx[41][1]==(page==2 ? 1 : 0));
        if (page==2) assert(!log_tx[41][2]);
    }

    // A constant stream of auxiliary reports must not overtake the keys
    // already waiting, even if every loop also makes one UART slot available.
    radio_v6_start(dev);
    wireless_send_nkro(&(report_nkro_t){.mods=2});
    wireless_task();
    wireless_send_nkro(&(report_nkro_t){.mods=2,.bits={16}});
    wireless_send_nkro(&(report_nkro_t){.mods=2});
    wireless_send_nkro(NULL);
    for (unsigned i=0; i<50; ++i) {
        extra(REPORT_ID_CONSUMER,i%2 ? 0 : 0xe9);
        ++ms; tick();
    }
    assert(!count && tx==51);
    drain();
    assert(tx==54 && log_tx[1][3]==4 && log_tx[2][1]==2 && !log_tx[2][3]);
    assert(log_tx[3][0]==0xa1 && !log_tx[3][1] && log_tx[4][0]==0xa3);

    // Both FIFO heads and the 8-bit ordering marker must wrap safely.
    radio_v6_start(dev);
    for (unsigned i=0; i<260; ++i) {
        tx=0;
        assert(md_inquire_bat());
        wireless_send_nkro(&(report_nkro_t){.bits={16}});
        extra(REPORT_ID_CONSUMER,0xe9);
        wireless_send_nkro(NULL);
        extra(REPORT_ID_CONSUMER,0);
        drain();
        assert(tx==5 && log_tx[1][0]==0xa1 && log_tx[1][3]==4);
        assert(log_tx[2][0]==0xa3 && log_tx[2][1]==0xe9);
        assert(log_tx[3][0]==0xa1 && !log_tx[3][3]);
        assert(log_tx[4][0]==0xa3 && !log_tx[4][1]);
    }
    radio_v6_start(dev);
    assert(md_inquire_bat());
    for (unsigned i=0; i<39; ++i) extra(REPORT_ID_CONSUMER,i%2 ? 0 : 0xe9);
    extra(REPORT_ID_CONSUMER,0);
    assert(aux_count==39 && pending_releases==AUX_CONSUMER);
    drain();
    assert(tx==41 && log_tx[39][1]==0xe9 && log_tx[40][0]==0xa3 && !log_tx[40][1]);

    // Relative movement is not idempotent. A lost ACK may mean the first
    // motion was already delivered. Retry buttons only.
    radio_v6_start(dev);
    wireless_send_mouse(&(report_mouse_t){.buttons=1,.x=4,.y=-2,.h=3,.v=-1});
    wireless_task();
    ms+=11; wireless_task(); ++ms; wireless_task();
    assert(tx==2 && !memcmp(log_tx[0],(uint8_t[]){0xa8,1,4,254,3,255},6));
    assert(!memcmp(log_tx[1],(uint8_t[]){0xa8,1,0,0,0,0},6));
    drain();

    radio_v6_start(dev);
    assert(md_inquire_bat());
    wireless_task();
    wireless_send_nkro(&(report_nkro_t){.mods=2});
    extra(REPORT_ID_CONSUMER,0xe9);
    wireless_send_mouse(&(report_mouse_t){.buttons=1,.x=8});
    wireless_devs_change(dev,dev==DEVS_2G4 ? DEVS_BT1 : DEVS_2G4,false);
    drain();
    assert(tx==7 && log_tx[0][0]==0xa6 && log_tx[6][0]==0xa6);
    releases(1);
    assert(!nut_radio_pending() && !aux_count);
    tx=0;
    *md_getp_state()=MD_STATE_CONNECTED;
    drain();
    assert(tx==2 && log_tx[0][0]==0xa1 && !log_tx[0][1] && log_tx[1][0]==0xa2);
}
