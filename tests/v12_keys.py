"""Host integration of both board filters and QMK report merging. No device access."""
from pathlib import Path
import os, shlex, subprocess, sys, tempfile

root = Path(__file__).resolve().parents[1]
qmk = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else root / 'build/qmk'
for model, name in enumerate(('nut65','nut65cu'),1):
    board=qmk/'keyboards/leku'/name
    code=(board/f'{name}.c').read_text()
    pre=(root/'tests/firmware_test.c').read_text().split('#include "../firmware/nut_nkro.h"')[0]
    pre=pre.replace('../firmware/', '').replace('#define rgbrec_is_started() false', 'static bool recording;\n#define rgbrec_is_started() recording')
    pre=pre.replace('static void send_keyboard_report(void) { ++reports; }','static void send_keyboard_report(void);')
    # Preserve the filters and the exact cut/copy and OEM combination cases, if present.
    logic=code[code.index('bool process_record_user('):code.index('        case RL_VAI:')]
    for begin,end in [('        case QK_GESC:', '        case KC_FTOG:'),('        case KC_CUT:', '        case BT_TEST:'),('        case HS_RWCK:', '        case RGB_TOG:')]:
        if begin in code:
            logic+=code[code.index(begin):code.index(end,code.index(begin))]
    logic+='    default: return true;\n    }\n}\n'
    quantum=(qmk/'quantum/action_util.c').read_text()
    reports=quantum[quantum.index('extern bool nut_macro_active'):quantum.index('/** \\brief Send keyboard report')]
    # Keep the V11 negative controls runnable. Its original board has no overlay.
    if '        case QK_GESC:' in code and 'nut_chord_mask' not in reports:
        reports+='#define V11_ORIGINAL_KEYS\n'
    with tempfile.TemporaryDirectory() as folder:
        tmp=Path(folder)
        for h in ('ch','chibios_config','debounce'):(tmp/f'{h}.h').touch()
        (tmp/'board-setup.inc').write_text(pre)
        (tmp/'filters.inc').write_text(logic)
        (tmp/'chords.inc').write_text(reports)
        binary=tmp/'keys'
        subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-parameter',
                        '-Wno-unused-variable',*shlex.split(os.getenv('CFLAGS','-O2')),f'-DNUT_MODEL={model}',
                        '-I',tmp,'-I',board,root/'tests/v12_keys.c','-o',binary],check=True)
        subprocess.run([binary,*sys.argv[2:]],check=True)
