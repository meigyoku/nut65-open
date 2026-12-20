# SPDX-License-Identifier: GPL-2.0-or-later
"""Run the linked tree's keymap and Magic handlers with a private EEPROM stub."""
from pathlib import Path
import os, shlex, subprocess, tempfile

root = Path(__file__).resolve().parents[1]
q = root / "build/qmk/quantum"


def function(file, signature):
    text = (q/file).read_text()
    start = text.index(signature)
    return text[start:text.index("\n}",start)+2]+"\n"


for model in ("nut65","nut65cu"):
    board = q.parent / "keyboards/leku" / model
    assert 'case NK_TOGG:' not in (board / f'{model}.c').read_text()
    assert 'keymap_config.nkro' not in (board / 'wls/wls.c').read_text()
    assert 'NK_TOGG' not in (board / 'keymaps/default/keymap.c').read_text()

config = (q/'keycode_config.h').read_text()
body = config[config.index('typedef union {'):config.index('extern keymap_config_t')]
body += "static keymap_config_t keymap_config;\n"
body += function("eeconfig.c","uint16_t eeconfig_read_keymap(void)")
body += function("process_keycode/process_magic.c","bool process_magic(")
for signature in ("void *dynamic_keymap_key_to_eeprom_address(", "static uint16_t nut_read_mapping(",
                  "uint16_t dynamic_keymap_get_keycode(", "void *dynamic_keymap_encoder_to_eeprom_address(",
                  "uint16_t dynamic_keymap_get_encoder(", "void dynamic_keymap_get_buffer("):
    body += function("dynamic_keymap.c",signature)
with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp)
    (d/"handlers.inc").write_text(body)
    exe=d/"check"
    subprocess.run(["cc", *shlex.split(os.environ.get("CFLAGS","-O2")), "-std=gnu11",
                    "-Wall","-Wextra","-Werror","-I",d,"-I",q,root/"tests/fixed_nkro.c","-o",exe],check=True)
    subprocess.run([exe],check=True)
