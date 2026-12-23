// SPDX-License-Identifier: GPL-2.0-or-later
// Use the input_test.c UART stub and tickless_test.c simulated TIM2.
uint32_t clock_advance(uint64_t tick);

static void poll_at(uint64_t tick, bool uart_busy) {
    ms = clock_advance(tick);
    busy = uart_busy;
    nut_radio_task();
}

static void reconnect_at(uint8_t slot, uint64_t start, bool first_busy) {
    init(slot);
    clock_advance(0);
    ms = clock_advance(start - 1);
    nut_radio_resting(true);
    link_state = MD_STATE_DISCONNECTED;
    key(0, 4); key(0, 5); key(0, 0);
    assert(!bases && count == 3);
    link_state = MD_STATE_CONNECTED;
    if (first_busy) {
        poll_at(start - 1, true);
        assert(!bases && count == 3);
    }
    poll_at(start, false);
    assert(bases == 1 && log_base[0].keys[0] == 4);
}

static void check_tail(uint64_t second) {
    assert(bases == 2 && log_base[1].keys[0] == 5);
    poll_at(second + 159, false);
    assert(bases == 2 && count == 1);
    poll_at(second + 160, false);
    assert(bases == 3 && !log_base[2].keys[0] && !count);
    // As soon as the backlog drains, even a same-tick online key is ungated.
    busy = false;
    key(0, 6);
    assert(bases == 4 && log_base[3].keys[0] == 6);
}

int main(void) {
    const uint64_t anchors[] = {20, 65460, 4294967220ULL};
    for (unsigned slot = DEVS_BT1; slot <= DEVS_BT3; ++slot) {
        for (unsigned i = 0; i < sizeof anchors / sizeof anchors[0]; ++i) {
            for (unsigned phase = 0; phase < 20; ++phase) {
                uint64_t start = anchors[i] + phase;
                reconnect_at(slot, start, false);
                for (unsigned n = 0; n < 160; ++n) {
                    poll_at(start + n, false);
                    assert(bases == 1 && count == 2);
                }
                poll_at(start + 160, false);
                check_tail(start + 160);

                reconnect_at(slot, start, true);
                poll_at(start + 160, true);
                poll_at(start + 204, true);
                assert(bases == 1);
                poll_at(start + 205, false);
                check_tail(start + 205);
            }
        }
        // A stalled task can miss entire 16-bit TIM2 periods. The virtual
        // timer keeps running. A 16-bit subtraction would see just one tick.
        uint64_t start = 4294967220ULL;
        reconnect_at(slot, start, false);
        uint64_t resume = start + 3 * 65536u + 1;
        poll_at(resume, false);
        // A 9.83 s stall is stale. Do not burst old reports after timer wrap.
        assert(bases==1 && count==0 && repairing && reconnects==2);
        poll_at(resume + 1, false);
        assert(bases==2 && !log_base[1].keys[0]);
        printf("BT%u: 20 phases at baseline, 16/32-bit wrap, immediate first, +159 held, "
               "+160 sent, UART busy to +204, long stall and online bypass OK\n", slot);
    }
    reconnect_at(DEVS_2G4, 20, false);
    poll_at(20, false);
    poll_at(20, false);
    assert(bases == 3 && log_base[1].keys[0] == 5 && !log_base[2].keys[0]);
    busy = false;
    key(0, 6);
    assert(bases == 4 && log_base[3].keys[0] == 6);
    puts("2.4 GHz: replay and online snapshots eligible in the same tick on a free UART");
}
