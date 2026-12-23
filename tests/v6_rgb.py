# SPDX-License-Identifier: GPL-2.0-or-later
"""Run the prepared QMK renderer against a simulated 3 MHz SPI peripheral."""
import json
import os
import shlex
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def section(path, start, end=None):
    text = path.read_text(errors="replace")
    begin = text.index(start)
    return text[begin:text.index(end, begin) if end else None] + "\n"


def function(path, start):
    return section(path, start, "\n}") + "}\n"


def generate(qmk, board, temp):
    # Compile the exact production functions. Exclude unrelated USB, hardware
    # setup, keyboard and EEPROM dependencies by function/section boundaries.
    quantum = qmk / "quantum"
    rgb = quantum / "rgb_matrix"
    spi = qmk / "platforms/chibios/drivers/ws2812_spi.c"
    matrix = rgb / "rgb_matrix.c"
    header = rgb / "rgb_matrix.h"
    blink = qmk / "keyboards/linker/wireless/rgb_matrix_blink.c"
    record = board / "rgb_record/rgb_record.c"
    layout = json.loads((board / "keyboard.json").read_text())["rgb_matrix"]["layout"]
    # QMK uses the last LED at each coordinate, including the shared dummy cell.
    cells = [[255] * 15 for _ in range(6)]
    for index, led in enumerate(layout):
        if "matrix" in led:
            row, col = led["matrix"]
            cells[row][col] = index
    points = [[led["x"], led["y"]] for led in layout]
    flags = [led["flags"] for led in layout]
    data = json.dumps([cells, points, flags]).replace("[", "{").replace("]", "}")
    (temp / "types.inc").write_text(
        section(quantum / "color.h", "#define RGB_AZURE")
        + section(rgb / "rgb_matrix_types.h", "#if defined(RGB_MATRIX_KEYPRESSES)")
        + section(qmk / "drivers/ws2812.h", "#ifndef WS2812_TIMING", "void ws2812_init(")
        + section(header, "#ifndef RGB_MATRIX_LED_FLUSH_LIMIT", "enum rgb_matrix_effects")
        + function(header, "static inline bool rgb_matrix_check_finished_leds(")
        + section(rgb / "rgb_matrix_drivers.h", "typedef struct {")
        + f'_Static_assert(RGB_MATRIX_LED_COUNT == {len(layout)}, "LED layout mismatch");\n'
        + f"static const led_config_t g_led_config = {data};\n"
    )
    (temp / "rgb_matrix_effects.inc").write_text(
        '#include "solid_color_anim.h"\n#include "cycle_left_right_anim.h"\n'
    )
    (temp / "renderer.inc").write_text(
        section(quantum / "led_tables.c", "const uint8_t CIE1931_CURVE", "#endif")
        + section(quantum / "color.c", "RGB hsv_to_rgb_impl(", "RGB hsv_to_rgb_nocie(")
        + section(spi, "#define BYTES_FOR_LED_BYTE", "void ws2812_init(")
        + section(spi, "void ws2812_setleds(")
        + section(rgb / "rgb_matrix_drivers.c", "// LED color buffer", "\n#endif\n")
        + section(matrix, "// globals", "// split rgb matrix")
        + section(matrix, "void rgb_matrix_update_pwm_buffers(", "void rgb_matrix_handle_key_event(")
        + function(matrix, "RGB rgb_matrix_hsv_to_rgb(")
        + function(matrix, "struct rgb_matrix_limits_t rgb_matrix_get_limits(")
        + section(board / "rgb_record/rgb_rgblight.c", "void hs_rgblight_increase(")
        + '#pragma GCC diagnostic push\n#pragma GCC diagnostic ignored "-Wunused-parameter"\n'
        + section(board / f"{board.name}.c", "blink_rgb_t blink_rgbs[", "void nkr_indicators_hook(uint8_t index) {")
        + function(blink, "bool rgb_matrix_blink_set(")
        + function(blink, "bool rgb_matrix_blink_set_color(")
        + function(blink, "bool rgb_matrix_blink_set_interval_times(")
        + function(blink, "bool rgb_matrix_blink_task(")
        + '#pragma GCC diagnostic pop\n'
        + function(board / "nut_controls.inc", "static void nut_draw_bar(")
        + function(board / "nut_controls.inc", "static inline void nut_limit_bar(")
        + function(board / "nut_status.inc", "bool nut_status_frame(")
        + function(board / "nut_status.inc", "static void nut_draw_status(")
        + function(board / f"{board.name}.c", "bool rgb_matrix_indicators_kb(")
        + function(record, "static inline RGB hs_to_rgb(")
        + function(record, "static inline void rgb_matrix_set_hs(")
        + function(record, "void rgbrec_play(")
        + section(matrix, "// Generic effect runners", "// globals")
        + section(matrix, "void rgb_matrix_test(", "void rgb_matrix_indicators(void)")
    )
    (temp / "rgb_matrix_runners.inc").write_text('#include "runners/effect_runner_i.h"\n')


def run(qmk, flags=()):
    dest = ROOT / "build/v6/rgb"
    dest.mkdir(parents=True, exist_ok=True)
    for name in ("nut65", "nut65cu"):
        board = qmk / "keyboards/leku" / name
        with tempfile.TemporaryDirectory(dir=dest) as folder:
            temp = Path(folder)
            generate(qmk, board, temp)
            env = dict(os.environ, TMPDIR=folder, CLANG_MODULE_CACHE_PATH=str(temp / "cache"))
            binary = temp / name
            subprocess.run(["cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                            *flags, "-I", temp, "-I", board, "-I", qmk / "keyboards/linker/wireless", "-I", qmk / "quantum/rgb_matrix/animations",
                            ROOT / "tests/v6_rgb.c", "-o", binary], check=True, env=env)
            subprocess.run([binary], check=True, env=env, timeout=10)


if __name__ == "__main__":
    run(ROOT / "build/qmk", shlex.split(os.environ.get("CFLAGS", "")))
