# SPDX-License-Identifier: GPL-2.0-or-later
"""V12 scheduler, UART and real Raw HID routing with a local VIA reply stub."""
from pathlib import Path
import os, shlex, subprocess, tempfile

tests = Path(__file__).resolve().parent
tree = tests.parent / 'build/qmk'
radio = tree / 'keyboards/linker/wireless'
fixtures = (tests / 'radio_extra_test.c').read_text().split('static uint8_t log_tx')[0]
with tempfile.TemporaryDirectory() as tmp:
    temp = Path(tmp)
    for name in ('quantum', 'uart', 'usb_endpoints', 'usb_main'):
        (temp/(name+'.h')).touch()
    for name, pid in [('nut65','0xe51a'), ('nut65cu','0xe545')]:
        (temp/'common.inc').write_text(fixtures.replace('0xe51a',pid))
        exe = temp/'radio'
        subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-Wno-unused-parameter',
                        *shlex.split(os.getenv('CFLAGS','-O2')), '-I',temp,'-I',radio,'-I',tree/'keyboards/leku'/name,
                        tests/'v12_radio.c',tests/'v11_via.c',radio/'smsg.c','-o',exe],check=True)
        subprocess.run([exe],check=True)
