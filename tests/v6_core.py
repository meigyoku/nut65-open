"""Exercise V6 VIA playback, wireless flow control, the write journal and failure replies."""
from pathlib import Path
import os
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
qmk = root / "build/qmk"
radio = qmk / "keyboards/linker/wireless"


def section(path, first, after=None):
    text = (qmk / path).read_text()
    start = text.index(first)
    end = text.index(after, start) if after else len(text)
    return text[start:end] + "\n"


with tempfile.TemporaryDirectory() as folder:
    temp = Path(folder)
    for header in ("ch.h", "chibios_config.h", "debounce.h", "uart.h", "quantum.h", "action_util.h", "report.h", "timer.h"):
        (temp / header).touch()
    # Same clock, transport and acknowledged UART as the radio regression.
    stub = (root / "tests/radio_extra_test.c").read_text().split("static void releases(")[0]
    stub = stub.replace("void nut_macro_cancel(void) { ++macro_cancels; }", "void nut_macro_cancel(void);")
    stub = stub.replace(", macro_cancels;", ";").replace("log_tx[64]", "log_tx[512]").replace("tx<64", "tx<512")
    (temp / "radio.inc").write_text(stub)
    (temp / "tables.inc").write_text(
        section("quantum/send_string/send_string.h", "#define KCLUT_ENTRY", "// clang-format on") +
        section("quantum/send_string/send_string.c", "/* Bit-Packed look-up table", "// clang-format on"))
    (temp / "reports.inc").write_text(
        section("quantum/action_util.c", "extern bool nut_macro_active", "/** \\brief Send keyboard report") +
        section("quantum/action.c", "static uint32_t mouse_physical", "static void nut_mouse_send("))
    (temp / "storage.inc").write_text(
        section("drivers/eeprom/eeprom_wear_leveling.c", "bool nut_storage_fault;", "void eeprom_driver_format") +
        section("drivers/eeprom/eeprom_wear_leveling.c", "void eeprom_driver_erase(", "void eeprom_read_block") +
        section("drivers/eeprom/eeprom_wear_leveling.c", "void eeprom_write_block(").replace("(uint32_t)addr","(uintptr_t)addr") +
        section("quantum/dynamic_keymap.c", "extern void nut_macro_cancel", "uint8_t dynamic_keymap_get_layer_count") +
        section("quantum/dynamic_keymap.c", "void dynamic_keymap_macro_set_buffer") +
        section("keyboards/linker/wireless/md_raw.c", "void replaced_hid_send(", "void md_receive_raw_cb(") +
        section("keyboards/leku/nut65/wls/wls.c", "bool via_command_kb("))
    for model, name in enumerate(("nut65", "nut65cu"), 1):
        board = qmk / "keyboards/leku" / name
        binary = temp / name
        subprocess.run(["cc", "-std=gnu11", "-Wall", "-Wextra", "-Werror", "-Wno-unused-parameter",
                        "-Wno-unused-function", "-DBACKING_STORE_WRITE_SIZE=8", "-DWEAR_LEVELING_BACKING_SIZE=8192",
                        "-DWEAR_LEVELING_LOGICAL_SIZE=4096", "-DNKRO_ENABLE", f"-DNUT_MODEL={model}",
                        *shlex.split(os.environ.get("CFLAGS", "-O2")), "-I", temp, "-I", radio, "-I", board,
                        "-I", qmk/"quantum", "-I", qmk/"quantum/wear_leveling", "-I", qmk/"lib/fnv",
                        radio/"smsg.c", qmk/"quantum/wear_leveling/wear_leveling.c", qmk/"lib/fnv/hash_64a.c",
                        root/"tests/v6_core.c", "-o", binary], check=True)
        subprocess.run([binary], check=True)
