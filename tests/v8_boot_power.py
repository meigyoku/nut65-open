# SPDX-License-Identifier: GPL-2.0-or-later
"""Run the prepared boards' startup, USB resume and battery cutoff paths on the host."""
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
qmk = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else root / "build/qmk"
radio = qmk / "keyboards/linker/wireless"


def function(path, signature):
    text = path.read_text()
    start = text.index(signature + " {")
    return text[start:text.index("\n}", start) + 2] + "\n"


failed = False
with tempfile.TemporaryDirectory(dir="/tmp") as folder:
    temp = Path(folder)
    env = dict(os.environ, TMPDIR=folder, CLANG_MODULE_CACHE_PATH=str(temp / "cache"))
    for name in ("nut65", "nut65cu"):
        board = qmk / "keyboards/leku" / name
        source = board / f"{name}.c"
        wls = board / "wls/wls.c"
        power = board / "nut_power.inc"
        text = power.read_text()
        # Keep the complete pin and SPI policy. Battery sampling and radio
        # polling are covered separately, so enter with lower_sleep asserted.
        (temp / "board.inc").write_text(
            text[text.index("static bool lights_asleep"):text.index("static void nut_check_battery(")]
            + function(wls, "void lpwr_stop_hook_pre(void)")
            + function(wls, "void lpwr_stop_hook_post(void)")
            + function(radio / "lowpower.c", "void lpwr_stop_cb(void)")
            + function(power, "static void nut_cutoff(uint8_t dev)")
            + function(source, "void keyboard_post_init_kb(void)")
            + function(source, "void suspend_wakeup_init_kb(void)")
            + function(board / "nut_controls.inc", "static void nut_music_task(void)")
            + function(board / "nut_controls.inc", "static bool nut_music(uint8_t command)")
        )
        binary = temp / name
        subprocess.run(["cc", *shlex.split(os.environ.get("CFLAGS", "-O2")),
                        "-std=c11", "-Wall", "-Wextra", "-Werror", "-Wno-unused-variable", "-Wno-unused-function",
                        "-I", temp, "-I", board, "-I", radio, root / "tests/v8_boot_power.c",
                        "-o", binary], check=True, cwd=temp, env=env)
        for mode in ("off", "rgb", "music"):
            failed |= subprocess.run([binary, mode], cwd=temp, env=env, timeout=10).returncode != 0
sys.exit(int(failed))
