# SPDX-License-Identifier: GPL-2.0-or-later
"""Compile the board and QMK speed/toggle paths in their real processing order."""
import json, os, re, shlex, subprocess, sys, tempfile
from pathlib import Path

here = Path(__file__).resolve().parent
tree = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else here.parent / "build/qmk"
quantum = tree / "quantum"
core = (quantum / "quantum.c").read_text()
assert core.index("process_record_kb(keycode, record) &&") < core.index("process_rgb(keycode, record) &&")
rgb = (quantum / "process_keycode/process_rgb.c").read_text()
matrix = (quantum / "rgb_matrix/rgb_matrix.c").read_text()


def section(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i)]


for name in ("nut65", "nut65cu"):
    board = tree / "keyboards/leku" / name
    src = (board / (name + ".c")).read_text()
    # Read the prepared source, so this needs no ARM build. CU has whole-line comments.
    info = json.loads(re.sub(r"^\s*//.*$", "", (board / "keyboard.json").read_text(), flags=re.M))
    step = info["rgb_matrix"]["speed_steps"]
    assert step == 40
    cases = section(src, "        case RGB_SPI:", "        case RGB_VAI:")
    if "        case RGB_TOG:" in src:
        cases += section(src, "        case RGB_TOG:", "        case MUS_CUT:")
    # Keep QMK's own RGB_TRIGGER_ON_KEYDOWN selection, shift reversal and
    # output functions. The audit originally assumed RGB fires on press.
    generated = (
        f"#define RGB_MATRIX_SPD_STEP {step}\n"
        + section(matrix, "void rgb_matrix_toggle_eeprom_helper(", "void rgb_matrix_enable(")
        + section(matrix, "void rgb_matrix_set_speed_eeprom_helper(", "void rgb_matrix_decrease_speed(void) {")
        + "void rgb_matrix_decrease_speed(void) { rgb_matrix_decrease_speed_helper(true); }\n"
        + "static bool board_case(uint16_t keycode, const keyrecord_t *record) { switch (keycode) {\n"
        + cases + "} return true; }\n"
        + section(rgb, "static void __attribute__((noinline)) handleKeycodeRGB(", "\n}") + "\n}\n"
        + section(rgb, "bool process_rgb(", "            case QK_UNDERGLOW_MODE_NEXT:")
        + section(rgb, "            case QK_UNDERGLOW_SPEED_UP:", "            case RGB_MODE_PLAIN:")
        + "    } } return true; }\n"
    )
    with tempfile.TemporaryDirectory() as folder:
        temp = Path(folder)
        (temp / "handlers.inc").write_text(generated)
        exe = temp / name
        subprocess.run(["cc", *shlex.split(os.environ.get("CFLAGS", "-O2")),
                        "-std=c11", "-Wall", "-Wextra", "-Werror", "-I", temp,
                        "-I", board, "-I", quantum, here / "v12_lights.c", "-o", exe], check=True)
        subprocess.run([exe], check=True)
