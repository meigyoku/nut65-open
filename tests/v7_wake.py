"""Exercise the wake FIFO and generated UART driver with scripted link frames."""
from pathlib import Path
import os
import shlex
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
tree = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else root / "build/qmk"
radio = tree / "keyboards/linker/wireless"
scratch = root / "build/v7-scratch/wake"
scratch.mkdir(parents=True, exist_ok=True)
cflags = shlex.split(os.environ.get("CFLAGS", "-O2"))

# Share the QMK types, clock and transport with the other radio tests. Replace
# their immediate ACK mock with byte input and a timestamped transmit log.
fixture = (root / "tests/radio_extra_test.c").read_text()
fixture = fixture[:fixture.index("static uint8_t log_tx")]
fixture = fixture.replace("void lpwr_task(void) {}", "")
with tempfile.TemporaryDirectory(dir=scratch) as folder:
    temp = Path(folder)
    for header in ("ch.h", "chibios_config.h", "quantum.h", "debounce.h", "uart.h"):
        (temp / header).touch()
    (temp / "wake_stubs.inc").write_text(fixture)
    binary = temp / "wake"
    subprocess.run(["cc", *cflags, "-std=c11", "-Wall", "-Wextra", "-Werror",
                    "-Wno-unused-parameter", "-I", temp, "-I", radio, "-I", root / "firmware",
                    radio / "smsg.c", root / "tests/v7_wake.c", "-o", binary], check=True)
    subprocess.run([binary], check=True)
