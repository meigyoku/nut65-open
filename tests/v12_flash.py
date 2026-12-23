"""Exercise real SPI flash / wear leveling and radio scheduling, with host memory only."""
from pathlib import Path
import os, shlex, subprocess, sys, tempfile

tests = Path(__file__).resolve().parent
root = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else tests.parent
qmk = root / "build/qmk"
radio = qmk / "keyboards/linker/wireless"
board = qmk / "keyboards/leku/nut65"
fixture = (tests / "radio_extra_test.c").read_text().split("static void releases(")[0]
with tempfile.TemporaryDirectory() as name:
    d = Path(name)
    for h in ("hal", "ch", "quantum", "uart", "spi_master", "wait", "debug"):
        (d / (h+".h")).touch()
    (d / "util.h").write_text("#define MIN(a,b) ((a)<(b)?(a):(b))\n")
    (d / "timer.h").write_text("#include <stdint.h>\n#ifndef timer_read32\nuint32_t timer_read32(void);\nuint32_t timer_elapsed32(uint32_t);\n#endif\n")
    (d / "radio.inc").write_text(fixture)
    exe = d / "flash"
    flags = shlex.split(os.getenv("CFLAGS", "-O2"))
    inc = [d, radio, board, qmk/"drivers/flash", qmk/"quantum/wear_leveling", qmk/"lib/fnv"]
    subprocess.run(["cc", *flags, "-std=c11", "-Wall", "-Wextra", "-Werror",
                    "-Wno-unused-parameter", "-Wno-unused-function", "-DWIRELESS_ENABLE",
                    "-DWEAR_LEVELING_SPI_FLASH", "-DWEAR_LEVELING_BACKING_SIZE=8192",
                    "-DWEAR_LEVELING_LOGICAL_SIZE=4096", "-DEXTERNAL_FLASH_SPI_SLAVE_SELECT_PIN=12",
                    "-include", qmk / "drivers/wear_leveling/wear_leveling_flash_spi_config.h",
                    *["-I"+str(p) for p in inc], radio/"smsg.c", qmk/"lib/fnv/hash_64a.c",
                    qmk/"quantum/wear_leveling/wear_leveling.c",
                    qmk/"drivers/wear_leveling/wear_leveling_flash_spi.c",
                    tests/"v12_flash.c", "-o", exe], check=True)
    subprocess.run([exe], check=True)
