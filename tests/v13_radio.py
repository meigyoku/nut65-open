# SPDX-License-Identifier: GPL-2.0-or-later
"""Host and module failures on the real radio code: wake order, silence, self recovery and random load."""
from pathlib import Path
import os
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
radio = root / "build/qmk/keyboards/linker/wireless"
with tempfile.TemporaryDirectory() as folder:
    t = Path(folder)
    for name in ("quantum", "uart", "usb_endpoints", "usb_main"):
        (t / (name + ".h")).touch()
    (t / "common.inc").write_text((root / "tests/radio_extra_test.c").read_text().split("static uint8_t log_tx")[0])
    for name in ("v13_radio", "v13_soak"):
        subprocess.run(["cc", "-std=gnu11", "-w", *shlex.split(os.environ.get("CFLAGS", "-O2")), "-I", t, "-I", radio,
                        "-I", root / "build/qmk/keyboards/leku/nut65", root / "tests" / (name + ".c"),
                        radio / "smsg.c", "-o", t / name], check=True)
        subprocess.run([t / name], check=True)
