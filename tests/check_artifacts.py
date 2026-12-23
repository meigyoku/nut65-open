"""Verify linked firmware, not just the source definitions."""
import json
import re
import struct
import subprocess
from pathlib import Path

root = Path(__file__).resolve().parents[1]
for board, pid, leds in (("nut65", 0xE51A, 151), ("nut65cu", 0xE545, 88)):
    build = root / "build"
    stem = build / "qmk/.build" / f"leku_{board}_default"
    data = (build / f"{board}.bin").read_bytes()
    assert data == stem.with_suffix(".bin").read_bytes() and 0 < len(data) <= 128 * 1024
    symbols = {}
    for line in subprocess.check_output(["arm-none-eabi-nm", "-S", stem.with_suffix(".elf")], text=True).splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[2] in {"__heap_base__", "__heap_end__"}:
            symbols[parts[2]] = int(parts[0],16), 0
        if len(parts) == 4:
            a, size, kind, name = parts
            symbols[name] = int(a, 16), int(size, 16)
    assert {"nut_command", "debounce", "via_init_kb", "usb_auto_task", "raw_hid_receive",
            "nut_radio_resting", "nut_row_irq", "chEvtWaitAnyTimeout", "palSetLineCallbackI", "nut_radio_link", "nut_radio_diagnostics", "md_select_pending", "md_tx_guarded", "smsg_hid_ready", "smsg_cancel_inputs", "nut_radio_flash_pause", "nut_store_replace", "nut_store_recover", "md_select_unanswered", "nut_chords_clear", "lpwr_task", "matrix_output_unselect_delay",
            "rgb_matrix_indicators_kb", "smsg_reserve_switch", "nut_status_frame",
            "nut_apple_release", "nut_boot_active", "nut_mac_lock", "nut_row_down",
            "nut_radio_prepare_cutoff", "md_battery_time", "pre_process_record_kb"} <= symbols.keys()
    assert symbols["md_pkt_payload"][1] >= 49
    assert symbols["fifo"][1] == 200 * 22

    def block(name):
        address, size = symbols[name]
        offset = address - 0x08000000
        return data[offset:offset + size]

    assert "nut_radio_arm" not in symbols
    heap = symbols["__heap_end__"][0] - symbols["__heap_base__"][0]
    assert heap >= 4096
    assert {"nut_macro_cancel", "nut_macro_task", "nut_macro_merge_nkro", "nut_macro_merge6",
            "nut_usb_active", "nut_usb_report_ready", "nut_cached_action", "nut_cancel_reset",
            "nut_timer_ticks", "nut_fill_boot_keys", "nut_storage_fault", "md_poll", "matrix_can_read"} <= symbols.keys()
    assert symbols["playback"][1] <= 64 and symbols["last_frame"][1] == leds * 3
    assert symbols["aux_fifo"][1] == 39 * 7
    # Inspect real EP descriptors in the initialized data section as well as
    # the USB descriptors below. These offsets are for the pinned ARM ABI.
    headers = subprocess.check_output(["arm-none-eabi-objdump", "-h", stem.with_suffix(".elf")], text=True)
    vma, lma = [int(n,16) for n in re.search(r"\.data\s+\w+\s+(\w+)\s+(\w+)", headers).groups()]
    ep_base, ep_size = symbols["usb_endpoints_in"]
    assert ep_size == 3 * 168
    for i, spec in enumerate([(3,8,32), (1,8,8), (2,4,32)]):
        assert struct.unpack_from("<III", data, ep_base-vma+lma-0x08000000+i*168+140) == spec
    disassembly = subprocess.check_output(["arm-none-eabi-objdump", "-d", stem.with_suffix(".elf")], text=True)

    def asm(name):
        return disassembly.split(f"<{name}>:\n")[1].split("\n\n")[0]

    assert "<__aeabi_uldivmod>" not in asm("timer_read32")
    assert "r3, #0" in asm("send_report") and "#2000" not in asm("send_report")
    assert "<obqResetI>" not in asm("usb_endpoint_in_send")
    assert "<obqPostFullBufferS>" in asm("usb_endpoint_in_send")
    assert "<nut_macro_cancel>" in asm("usb_event_queue_task") and "<nut_macro_cancel>" in asm("clear_keyboard")
    assert "<nut_macro_task>" in asm("housekeeping_task_user")
    assert "send_string_with_delay" not in asm("dynamic_keymap_macro_send")
    assert "get_protocol_eq" not in asm("ws2812_setleds")
    print(f"{board}: {heap} bytes linker heap, playback {symbols['playback'][1]} B, EP3 8x32, EP1 8x8, EP2 4x32, non-blocking reports OK")

    # V3's SysTick reload and V4's TIM2 prescaler are BOTH 4799. Verify
    # the peripheral, IRQ route, overflow extension and actual vector table.
    init = asm("st_lld_init")
    assert all(x in init for x in ("#4799", "#65535", "#21", "40002000", "<nvicEnableVector>"))
    assert "e000e000" not in init + asm("wb32_stop_mode")
    assert all("40002000" in asm(name) for name in ("stGetCounter", "stStartAlarm"))
    assert "<st_lld_serve_interrupt>" in asm("Vector94")
    assert "<chSysTimerHandlerI>" in asm("st_lld_serve_interrupt")
    assert all("#32768" in asm(name) for name in ("timer_init", "update_fn"))
    assert data[0x3c:0x40] == data[0x40:0x44]  # SysTick uses the default handler.
    for irq in ("Vector5C", "Vector60", "Vector64", "Vector68", "Vector80", "Vector94", "VectorC0", "VectorC4"):
        assert struct.unpack_from("<I", data, int(irq[6:], 16))[0] == (symbols[irq][0] | 1)
    assert {"nut_led_reset_renderer", "nut_led_power_on", "led_rail"} <= symbols.keys()
    power = asm("nut_lights_sleep") + asm("nut_led_power_on")
    assert all(f"<{f}>" in power for f in ("spiStop", "spiStart", "spiSelect", "nut_led_reset_renderer"))
    house = asm("housekeeping_task_user")
    assert all(f"<{f}>" in house for f in ("chEvtWaitAnyTimeout", "irqInit", "md_rx_pending"))
    # VIA response stores the board-specific version in bytes 2..5 (Thumb).
    model = 1 if board == "nut65" else 2
    assert bytes.fromhex(f"4e23 a370 3623 e370 {model:02x}23 2371 0d23 6371") in block("raw_hid_receive")
    assert "<usbWakeupHost>" in asm("pre_process_record_kb")
    assert "#2382" in asm("dynamic_keymap_macro_get_buffer_size")
    assert "#32" in asm("dynamic_keymap_macro_get_count")
    assert "<dynamic_keymap_set_keycode>" in asm("keyboard_post_init_kb")
    # The firmware dispatches these commands one at a time from a read-only table.
    assert any(n.startswith("setup.") and block(n)==bytes((0xff,86,88)) for n in symbols)
    assert "<md_send_devctrl>" in house and "<nut_radio_diagnostics>" in asm("nut_command")
    # Thumb WFI must be present in both the ChibiOS idle thread and STOP.
    for function in ("__idle_thread", "wb32_stop_mode"):
        assert b"\x30\xbf" in block(function)
    config = block("ConfigurationDescriptor")
    assert len(config) == struct.unpack_from("<H", config, 2)[0]
    pos = 0
    endpoints = {}
    while pos < len(config):
        size, kind = config[pos:pos + 2]
        assert size >= 2 and pos + size <= len(config)
        if kind == 5 and config[pos + 3] & 3 == 3:
            endpoints[config[pos + 2]] = config[pos + 6]
        pos += size
    assert endpoints[0x81] == endpoints[0x83] == 1
    # USB system (Focus), consumer (Globe et al.) and NKRO share the interface.
    shared = block("SharedReport")
    assert bytes.fromhex("05 01 09 80 A1 01 85 03 19 01 2A B7 00 15 01 26 B7 00") in shared
    assert bytes.fromhex("05 0C 09 01 A1 01 85 04 19 01 2A A0 02 15 01 26 A0 02") in shared
    assert bytes.fromhex("05 01 09 06 A1 01 85 06") in shared
    assert symbols["rgb_matrix_ws2812_array"][1] == leds * 3
    descriptor = symbols["DeviceDescriptor"][0] - 0x08000000
    assert struct.unpack_from("<HH", data, descriptor + 8) == (0x342D, pid)
    via = json.loads((root / f"via/{board}-custom.json").read_bytes())
    assert int(via["productId"],16) == pid and int(via["vendorId"],16) == 0x342D
    assert via["matrix"] == dict(rows=6, cols=15)
    assert via["customKeycodes"][8]["shortName"] == "BAR_FX"
    info = json.loads((build / f"qmk/keyboards/leku/{board}/keyboard.json").read_bytes())
    assert len(via["customKeycodes"]) == len(info["keycodes"]) == 32
    for index, code, label in [(22,"MAC_SPOT","Spotlight"), (23,"MAC_GLOBE","Globe"),
                               (24,"MAC_DICT","Dictation"), (25,"MAC_FOCUS","Focus (USB)"),
                               (30,"MAC_SIRI","Siri"), (31,"MAC_MCTL","Mission Control")]:
        assert info["keycodes"][index]["key"] == code and via["customKeycodes"][index]["name"] == label
    layout = info["rgb_matrix"]["layout"][:-80]
    assert [led["matrix"] for led in layout[:5]] == [[1,i] for i in range(5,0,-1)]
    assert (layout[26]["matrix"] == [3,8] if board == "nut65" else
            len(layout) == 8 and layout[7]["matrix"] == [4,1])
    origin, length = symbols["keymaps"]
    assert length == 5*6*15*2
    stock = json.loads((root / "driver/defaults-v10.json").read_bytes())
    assert list(struct.unpack("<450H", block("keymaps"))) == stock["map"]
    previous = json.loads((root / "driver/defaults-v9.json").read_bytes())
    assert [n for n in range(450) if previous["map"][n] != stock["map"][n]] == [142, 322]
    assert not set(stock["map"] + stock["encoders"]) & {0x7011,0x7012,0x7013}
    assert info["features"]["nkro"] and info["usb"]["force_nkro"]
    assert "COMMAND_ENABLE" not in (stem.parent / ("obj_" + stem.name) / "cflags.txt").read_text()
    assert "<host_nkro_send>" in asm("send_keyboard_report") + asm("send_nkro_report")
    assert not set(stock["map"]) & {0x7e09,0x7e0e,0x7e0f,0x7e1d}
    assert not {"usb_mode_test_report_task","hs_matrix_loop","hs_color_test","hs_frequency_test"} & symbols.keys()
    assert stock['map'][271:283] == [0xbe,0xbd,0x7e1f,0x7e16,0x7e18,0x7e19,0xac,0xae,0xab,0xa8,0xaa,0xa9]
    if board == "nut65":
        assert sorted(block("nut_boot_path")) == [n for n in range(71) if n not in (10,11,13,14)]
    encoders = struct.unpack("<10H", block("encoder_map"))
    assert [encoders[i ^ 1] for i in range(10)] == stock["encoders"]

    def key(layer, row, column):
        offset = origin - 0x08000000 + ((layer*6 + row)*15 + column)*2
        return struct.unpack_from("<H", data, offset)[0]

    for base in (0, 2):
        assert [key(base, row, 14) for row in range(4)] == [0x4A,0x4D,0x4B,0x4E]
        fn = base + 1
        assert key(base,3,7) == 0x11 and key(fn,3,7) == 0
        assert key(base,4,11) == 0x5220 + fn and key(fn,3,8) == 0x7E0A
        # Fn -> right Shift -> Esc enters maintenance layer 4 and QK_BOOT.
        # Fn+Esc alone is EE_CLR, an entirely different operation.
        assert key(fn,3,12) == 0x5224 and key(4,0,0) == 0x7C00
        assert key(fn,0,0) == 0x7C03 and "<bootloader_jump>" in asm("process_record_kb")
        assert [key(fn, row, 14) for row in range(4)] == [0x7E0D,0x7E0C,0x7E10,0x7E11]
        assert key(fn,0,13) == 0x7E0B and key(fn,3,6) == 0x7E08
        assert key(fn,2,3) == 1  # transparent Fn+D
        assert [key(fn,1,i) for i in range(1,6)] == list(range(0x7E00,0x7E05))
    print(f"{board}: {len(data)} bytes, 342D:{pid:04X}, {leds} LEDs, v1.2 VIA, Fn + right Shift + Esc DFU, Mac Fn, startup, Apple HID, 1 ms USB, TIM2 tickless, IRQ vectors, WFI, LED SPI and radio FIFO OK")
