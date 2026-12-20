"""Exercise the prepared QMK key resolver and tapping queue with host-side I/O."""
from pathlib import Path
import os
import shlex
import subprocess
import sys
import tempfile

cflags = shlex.split(os.environ.get("CFLAGS", "-O2"))

root = Path(__file__).resolve().parents[1]
tree = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else root / "build/qmk"
q = tree / "quantum"


def part(name, first, end=None):
    source = (q / name).read_text()
    start = source.index(first)
    stop = source.index(end, start) if end else len(source)
    line = source.count("\n", 0, start) + 1
    return f'\n#line {line} "{name}"\n' + source[start:stop] + "\n"


# Keep the actual QMK types, layer cache, action decoder, tapping queue and
# pre-dispatch logic. Stop at the board callback, before unrelated QMK features.
source = (q / "quantum.c").read_text()
start = source.index("/* Convert record into usable keycode")
if "nut_cached_action(" in source:
    start = source.rindex("#ifdef NUT_MODEL", 0, start)
dispatch = source[start:source.index("    // This is how you use actions here", start)]
dispatch += "    return process_record_kb(keycode,record);\n}\n"
logic = (
    part("keycode_config.h", "typedef union", "extern keymap_config_t") +
    part("keycode_config.c", "keymap_config_t keymap_config;") +
    part("keymap_common.c", "/* converts key to action */", "// translates key to keycode") +
    part("action_layer.c", "uint8_t source_layers_cache", "#endif\n\n/** \\brief Store or get action") +
    part("action_layer.c", "action_t store_or_get_action", "#ifndef NO_ACTION_LAYER\nlayer_state_t update_tri_layer_state") +
    dispatch +
    part("action.c", "bool is_tap_record(", "/** \\brief Debug print") +
    part("action_tapping.c", "#ifndef NO_ACTION_TAPPING")
)
scratch = root / "build/v6/keys"
scratch.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory(dir=scratch) as tmp:
    out = Path(tmp)
    for header in ["progmem.h", "timer.h", "sequencer.h"]:
        (out / header).touch()
    (out / "key_logic.inc").write_text(logic)
    for model in [1, 2]:
        executable = out / f"v6_keys{model}"
        subprocess.run(["cc", *cflags, "-std=gnu11", "-Wall", "-Wextra", "-Werror", "-I", tmp,
                        "-I", q, "-I", q / "keymap_extras", f"-DNUT_MODEL={model}",
                        root / "tests/v6_keys.c", "-o", executable], check=True)
        subprocess.run([executable], check=True)
