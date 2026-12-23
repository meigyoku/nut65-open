# SPDX-License-Identifier: GPL-2.0-or-later
"""Lose power at every byte and erase of a settings consolidation, on the real storage code."""
from pathlib import Path
import os
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
q = root / "build/qmk"
reset = (q / "keyboards/leku/nut65/nut65.c").read_text().split("void hs_reset_settings(void) {")[1].split("\n}")[0]
assert reset.index("nut_storage_fault = false;") < reset.index("eeconfig_init();")
with tempfile.TemporaryDirectory() as folder:
    t = Path(folder)
    for name in ("hal", "ch", "quantum", "spi_master", "wait", "debug"):
        (t / (name + ".h")).touch()
    (t / "timer.h").write_text("#include <stdint.h>\nuint32_t timer_read32(void); uint32_t timer_elapsed32(uint32_t);\n")
    (t / "util.h").write_text("#define MIN(a,b) ((a)<(b)?(a):(b))\n")
    (t / "eeprom.h").write_text("#include <stddef.h>\n#include <stdint.h>\n#include <stdbool.h>\n")
    (t / "driver.inc").write_text((q / "drivers/wear_leveling/wear_leveling_flash_spi.c").read_text())
    # The driver shares the test translation unit, so a warm session can be reproduced.
    source = (root / "tests/v13_storage.c").read_text().replace(
        '#include "eeprom_wear_leveling.c"', '#include "driver.inc"\n#include "eeprom_wear_leveling.c"')
    (t / "test.c").write_text(source)
    subprocess.run(["cc", "-std=gnu11", "-w", *shlex.split(os.environ.get("CFLAGS", "-O2")), "-DWIRELESS_ENABLE",
                    "-DWEAR_LEVELING_SPI_FLASH", "-DWEAR_LEVELING_BACKING_SIZE=8192", "-DWEAR_LEVELING_LOGICAL_SIZE=4096",
                    "-DEXTERNAL_FLASH_SPI_SLAVE_SELECT_PIN=12",
                    "-include", q / "drivers/wear_leveling/wear_leveling_flash_spi_config.h",
                    "-I", t, "-I", q / "drivers/flash", "-I", q / "drivers/eeprom", "-I", q / "quantum/wear_leveling",
                    "-I", q / "lib/fnv", q / "lib/fnv/hash_64a.c", q / "quantum/wear_leveling/wear_leveling.c",
                    t / "test.c", "-o", t / "test"], check=True)
    subprocess.run([t / "test"], check=True)
