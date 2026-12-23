# Input and power checks

[简体中文概览](../README.zh-CN.md) · [Raw traces](debounce.csv) · [Replay](../tests/compare.py) · [Studio test](../tests/open-studio.cjs)

v1.2.1 changes only Studio. It ships the v1.2 firmware images, so every result below applies to both.

## Two overlapping switches

The host harness compiles the three C functions below with the same synthetic 6 × 15 matrix. It samples every 100 µs. The global filters use their integer millisecond timers. Open uses a simulated cycle counter. For the community implementation, the adapter supplies the selected interval and stubs the activity notification. Each run starts in a fresh process. No host, switch mechanics, USB or radio latency enters this measurement.

A closes at 0 ms. B closes at each integer from 1 to 8 ms. A opens at each integer from 9 to 24 ms. B opens at 40 ms. The grid contains 128 deliberately overlapping inputs. A complete trace must have A down, B down, A up, B up in that order.

| Implementation | 8 ms complete | A missing | Stable single press confirmed |
| --- | ---: | ---: | ---: |
| [Supplier QMK, 3164abd3](https://github.com/hangshengkeji/qmk_firmware/blob/3164abd395cd9396c54d6a7df4a03af3db45b8e2/quantum/debounce/sym_defer_g.c) | 92/128 | 36 | 8 ms |
| [Nut65CU, a3a02cc1](https://github.com/Colorfulshadow/Nut65CU/blob/a3a02cc1e2014f47d1000695c89820a33a68f4b5/keyboards/leku/nut65_shared/hs_debounce.c) | 92/128 | 36 | 8 ms |
| [NUT65 Open v1.2](../firmware/nut_debounce.c) | 128/128 | 0 | 8 ms |

With B closing at 5 ms and A opening at 10 ms, the two global filters restart their timer at every change. They first emit B at 18 ms. Open confirms A at 8 ms and B at 13 ms.

The grid deliberately stresses global timers. Its ratios do not estimate typing error rates. At 1 ms the community filter passed 127/128 and Open passed 128/128. With a simulated contact opening from 12 to 13 ms during a single press, Open at 0.5 ms registers a second press. Keep the default 4 ms unless the switches have been tested.

Run `python3 -B tests/compare.py` after preparing the sources. Compare `build/debounce.csv` with the checked-in traces. Each pair in the raw input column is a time in microseconds and a two-bit switch state. The simulation is deterministic.

## v1.2 against v1.1

The same host programs drive the real wireless and storage code of both releases with a simulated module and flash chip. They measure firmware behavior under the stated conditions, not radio quality.

| Simulated condition | v1.1 | v1.2 |
| --- | --- | --- |
| Power lost at any point while saved settings are consolidated | 4,063 of 4,114 cut points left storage locked, factory reset included | 0 locked and 0 earlier settings lost in 24,741 cut points |
| Computer disconnects first, keyboard sleeps 9 hours, five keys typed on waking | 0 of 5 delivered on all four wireless channels | 5 of 5, the first after 702 ms with a 700 ms reconnection |
| One setup command unanswered when waking | First key waits 454 ms | First key waits 13 ms |
| Lights off, before light sleep | Wakes every 0.4 or 0.6 ms | Wakes every 2 ms, or at once on a key press |
| Estimated pause while settings are consolidated | About 168 ms | About 137 ms, or 182 ms if repeated without deep sleep |

**A deliberate trade-off.** If the module stops answering for more than about 0.25 seconds while the link still looks connected, v1.2 drops unsent keys and selects the channel again. v1.1 kept them and typed them late. In a test with five taps per second and a 0.8 second pause, v1.1 eventually delivered 54 of 55 taps and v1.2 delivered 50. Typing resumes within 300 ms of the module answering.

Consolidation happens after roughly 500 saved changes. The pause figures assume typical flash timings. Sources: [storage](../tests/v13_storage.c), [wireless recovery](../tests/v13_radio.c), [sleep and wake](../tests/v11_idle.py), [setup commands](../tests/v11_wake.py), [random input](../tests/v13_soak.c).

### Known limits

- Module replies carry no sequence number. If a reply takes longer than 10 ms and a frame is also lost, a key release can still be missed until the next key change. v1.1 behaves the same.
- Losing power in the middle of saving a single setting can make that one setting read as zero. Other settings are unaffected. v1.1 behaves the same.
- There is no watchdog. The receiver and the wireless module keep their own firmware.

## Studio and firmware checks

- [Rollover tests](../tests/fixed_nkro.py) exercise all 65,536 stored flag combinations and check that retired actions cannot toggle NKRO, clear held keys or write settings. Single-key, encoder and bulk reads agree even at odd byte boundaries. [USB simulations](../tests/v6_usb_test.c) check all 128 subsets of A–G across Boot and Report protocol changes. Radio firmware can queue extra keys, but the physical wireless limit remains unmeasured.

- For a synthetic change to every matrix entry, the mock for each board counted 450 individual write requests with batching disabled and 33 with batching enabled. A batched report carries up to 14 adjacent keycodes. The count excludes reads, identity checks, and acknowledgments. The test covers sparse edits, the last key, write rejection and readback. This measures packet count only.
- [Power tests](../tests/v8_led.inc) exercise USB, 2.4 GHz and all three Bluetooth slots. Each path runs 2,000 iterations at synchronized zero brightness and 2,000 with master RGB off. With no indicator demand, the mock detects no repeated rail toggling. Actual current savings require a meter.
- [Key ownership tests](../tests/v12_keys.c) cover light recording, SOCD, Mac shortcuts and overlapping macros. [Queue tests](../tests/v12_radio.c) cover full queues, cancelled resends and Studio reads during typing.
- [Shortcut tests](../tests/status_test.inc) cover holding Fn for an extended period, timer wrap, two mapped battery keys, releasing Fn first, explicit status, pairing and protected reset.

## Scope and hardware acceptance

The [Weikav downloads](https://weikav.com/waikv-software/) do not establish that a retail binary matches the supplier checkout. Other projects use different tradeoffs. [damex](https://github.com/damex/qmk_firmware/blob/03a09f6f580d2c4e4be01cde10dc90cd296d6bb3/keyboards/weikav/nut65/keyboard.json) includes an eager press path. [Colorfulshadow](https://github.com/Colorfulshadow/Nut65CU/tree/a3a02cc1e2014f47d1000695c89820a33a68f4b5) offers per-device profiles. No speed, battery life or overall ranking is claimed for untested firmware.

For physical validation, record the board revision, image hash, OS, switches, receiver and distance. On both models and both hosts, test upgrade and recovery, saved mappings and macros, USB re-enumeration, all physical positions, rollover, OS shortcuts, charging indicators and pairing. Measure input-to-host median and p99 with the same switches and thresholds. Repeat through shallow idle, deep idle and overnight wake. Log dropped, duplicated, reordered and stuck keys. Measure battery-side current for identical typing and idle traces with lighting on, synchronized at zero, and globally disabled. Record any difference in usable battery capacity and charge state. These hardware checks are pending for both boards.
