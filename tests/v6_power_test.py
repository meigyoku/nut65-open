"""Compile the generated startup and QMK matrix paths with simulated I/O."""
from pathlib import Path
import os
import shlex
import subprocess
import sys
import tempfile

cflags = shlex.split(os.environ.get("CFLAGS", "-O2"))

root = Path(__file__).resolve().parents[1]
qmk = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else root / "build/qmk"
radio = qmk / "keyboards/linker/wireless"


def function(path, signature):
    text = path.read_text()
    start = text.index(signature + " {")
    return text[start:text.index("\n}", start) + 2] + "\n"


with tempfile.TemporaryDirectory() as directory:
    temp = Path(directory)
    transport = radio / "transport.c"
    wireless = radio / "wireless.c"
    startup = (
        function(transport, "void wls_transport_enable(bool enable)")
        + function(transport, "void set_transport(transport_t new_transport)")
        + function(transport, "transport_t get_transport(void)")
        + function(wireless, "uint8_t wireless_get_current_devs(void)")
        + function(wireless, "void wireless_devs_change(uint8_t old_devs, uint8_t new_devs, bool reset)")
        + function(qmk / "tmk_core/protocol/chibios/chibios.c", "void protocol_post_init(void)")
    )
    (temp / "matrix_task.inc").write_text(function(qmk / "quantum/keyboard.c", "static bool matrix_task(void)"))
    for model, name in enumerate(("nut65", "nut65cu"), 1):
        board = qmk / "keyboards/leku" / name / (name + ".c")
        init = function(board, "void keyboard_post_init_kb(void)")
        start = init.index("    wireless_init();")
        end = init.index("    post_init_timer = timer_read32();", start)
        init_block = init[start:init.index("\n", end)]
        (temp / "startup.inc").write_text(
            startup + function(board, "void wireless_post_task(void)") +
            "static void start_slot(void) {\n" + init_block + "\n}\n"
        )
        binary = temp / name
        subprocess.run(["cc", *cflags, "-std=c11", "-Wall", "-Wextra", "-Werror", f"-DNUT_MODEL={model}",
                        "-I", temp, "-I", radio, root / "tests/v6_power_test.c", "-o", binary], check=True)
        subprocess.run([binary], check=True)
