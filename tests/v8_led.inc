// Exercise board-level gates on an awake keyboard, without changing the USB,
// radio, debounce or battery state. All timer steps are simulated.
static void led_gate_test(uint8_t dev) {
    init(dev);
    pins[HS_BAT_CABLE_PIN]=charging_state=dev==DEVS_USB;
    confinfo.hs_music_cut=false;
    nut_sleep=(nut_sleep_t){{0,254},{0,254}};
    rgb_on=true;
    lpwr_task();
    assert(rgb_matrix_power_enabled());
    effect=RGB_MATRIX_CUSTOM_NUT_DARK;
    nut_settings.mode=NUT_SYNC;
    lpwr_task(); assert(!pins[LED_POWER_EN_PIN] && !pins[HS_LED_BOOSTING_PIN]);
    nut_settings.mode=NUT_STRIP; confinfo.rgb_light_mode=12;
    lpwr_task(); assert(!rgb_matrix_power_enabled());
    host_led.caps_lock=true; lpwr_task(); assert(rgb_matrix_power_enabled());
    host_led.caps_lock=false; lpwr_task(); assert(!rgb_matrix_power_enabled());
    confinfo.rgb_light_mode=11; lpwr_task(); assert(rgb_matrix_power_enabled());
    confinfo.rgb_light_mode=0; effect=13;
    brightness=0;
    nut_settings.mode=NUT_SYNC;
    lpwr_task();
    assert(!rgb_matrix_power_enabled() && !pins[LED_POWER_EN_PIN] && !pins[HS_LED_BOOSTING_PIN]);
    // The battery and status callbacks are perpetual. Only one-shot
    // feedback should wake a synchronized, zero-brightness matrix.
    blink_rgbs[7].index=RGB_MATRIX_BLINK_INDEX_BAT;
    blink_rgbs[8].index=RGB_MATRIX_BLINK_INDEX_IND;
    blink_rgbs[7].remain_time=blink_rgbs[8].remain_time=201;
    blink_rgbs[9].index=255;
    blink_rgbs[9].remain_time=501;
    lpwr_task(); assert(rgb_matrix_power_enabled());
    blink_rgbs[9].remain_time=0;
    lpwr_task(); assert(!rgb_matrix_power_enabled());
    unsigned writes=gpio_writes;
    for (unsigned i=0;i<2000;++i) {
        nut_keys_busy=i&1; lpwr_task(); assert(!rgb_matrix_power_enabled());
    }
    nut_keys_busy=false;
    assert(gpio_writes==writes);
    for (int mode=NUT_STRIP; mode<=NUT_BATTERY; ++mode) {
        nut_settings.mode=mode; lpwr_task(); assert(rgb_matrix_power_enabled());
    }
    nut_settings.mode=NUT_SYNC;
    effect=45; lpwr_task(); assert(rgb_matrix_power_enabled()); effect=21;
    bool *indicators[]={&host_led.caps_lock,&keymap_config.no_gui,&recording,&link_view};
    for(unsigned i=0;i<4;++i) {
        *indicators[i]=true; lpwr_task(); assert(rgb_matrix_power_enabled());
        *indicators[i]=false; lpwr_task(); assert(!rgb_matrix_power_enabled());
    }
    confinfo.hs_led_tog_flag=true; bat=14; lpwr_task(); assert(rgb_matrix_power_enabled());
    bat=85; lpwr_task(); assert(rgb_matrix_power_enabled()==charging_state);
    confinfo.hs_led_tog_flag=false;
    brightness=1; lpwr_task(); assert(rgb_matrix_power_enabled());
    rgb_on=false;
    blink_rgbs[2].remain_time=501;
    lpwr_task();
    assert(!blink_rgbs[2].remain_time && blink_rgbs[7].remain_time==201);
    assert(!rgb_matrix_power_enabled() && !pins[LED_POWER_EN_PIN] && !pins[HS_LED_BOOSTING_PIN]);
    assert(!lights_asleep && !deep_idle && !parking);
    unsigned start_edges=gpio_writes, restarts=resets_rgb;
    for(unsigned i=0;i<2000;++i) {
        ms+=2; nut_keys_busy=i&1; nut_debouncing=i%4==1;
        lpwr_task();
        assert(!rgb_matrix_power_enabled() && !lights_asleep && !deep_idle);
    }
    nut_keys_busy=nut_debouncing=false;
    assert(gpio_writes==start_edges && !parks && !reconnects && !stops);
    nut_idle();
    assert(!yield_us && requested==(dev==DEVS_USB?0:40)); // V13: 2 ms edge wait once dark.
    requested=0;
    assert(!led_stops && !led_starts);
    charge_sent=0x65;
    nut_poll_battery(0x65); busy=false;
    ms+=(dev==DEVS_USB ? 999 : 4999);nut_poll_battery(0x65);assert(polls==1);
    ++ms;nut_poll_battery(0x65);assert(polls==2);busy=false;
    // A temporary view or a link indication may request power even with
    // the stored global preference off. No active keys are needed for this.
    for(unsigned kind=0;kind<2;kind++) {
        battery_view=kind==0; link_view=kind==1;
        lpwr_task(); assert(rgb_matrix_power_enabled() && pins[LED_POWER_EN_PIN] && pins[HS_LED_BOOSTING_PIN]);
        assert(!rgb_on && resets_rgb==++restarts);
        battery_view=link_view=false;
        lpwr_task();assert(!rgb_matrix_power_enabled() && !pins[LED_POWER_EN_PIN] && !pins[HS_LED_BOOSTING_PIN]);
    }
    // Re-enable or disable while the SPI IRQ still owns the frame.
    rgb_on=true;lpwr_task();
    WS2812_SPI_DRIVER.state=SPI_ACTIVE;
    rgb_on=false;lpwr_task();lpwr_task();
    assert(!rgb_matrix_power_enabled() && pins[LED_POWER_EN_PIN] && pins[HS_LED_BOOSTING_PIN]);
    rgb_on=true;lpwr_task();assert(rgb_matrix_power_enabled());
    rgb_on=false;lpwr_task();
    WS2812_SPI_DRIVER.state=SPI_READY;
    lpwr_task();assert(!rgb_matrix_power_enabled() && !pins[LED_POWER_EN_PIN] && !pins[HS_LED_BOOSTING_PIN]);
    confinfo.hs_music_cut=true;lpwr_task();
    assert(rgb_matrix_power_enabled() && pins[HS_MUSIC_CUT_PIN]);
    pins[HS_MUSIC_MODE_PIN]=true;music_ms=80;lpwr_task();
    assert(pins[HS_MUSIC_MODE_PIN] && pins[HS_MUSIC_CUT_PIN]);
    music_ms=0;pins[HS_MUSIC_MODE_PIN]=false;
    confinfo.hs_music_cut=false;lpwr_task();assert(!rgb_matrix_power_enabled() && !pins[HS_MUSIC_CUT_PIN]);
    if (dev!=DEVS_USB) {
        activity=ms;nut_sleep=(nut_sleep_t){{120,20},{120,20}};
        ms+=119999;lpwr_task();assert(!lights_asleep);
        ++ms;lpwr_task();assert(lights_asleep && !deep_idle);
        ms=activity+1200000;lpwr_task();lpwr_task();
        assert(led_stops==1 && !led_starts && deep_idle);
        activity=ms;nut_keys_busy=true;
        lpwr_task();assert(!lights_asleep && !rgb_matrix_power_enabled() && !pins[LED_POWER_EN_PIN]);
        assert(!led_starts);
        battery_view=true;spi_fault=true;
        lpwr_task();assert(!pins[LED_POWER_EN_PIN] && !pins[HS_LED_BOOSTING_PIN] && !rgb_matrix_power_enabled());
        spi_fault=false;lpwr_task();assert(led_starts==1 && pins[LED_POWER_EN_PIN] && pins[HS_LED_BOOSTING_PIN]);
        battery_view=false;nut_keys_busy=false;lpwr_task();
        assert(!rgb_matrix_power_enabled() && !pins[HS_LED_BOOSTING_PIN]);
    }
    rgb_on=true;lpwr_task();
    printf("Port %u: 2000 zero brightness + 2000 master off iterations, no rail churn, temporary status, music, SPI drain and sleep policy OK\n",dev);
}
