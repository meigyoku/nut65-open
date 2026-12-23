"""Wireless queue tests with a local VIA reply stub; no hardware."""
from pathlib import Path
import subprocess,tempfile,shlex,os
here=Path(__file__).resolve().parent
root=here.parent
radio=root/"build/qmk/keyboards/linker/wireless"
board=root/"build/qmk/keyboards/leku/nut65"
fixtures=(root/"tests/radio_extra_test.c").read_text().split("static uint8_t log_tx")[0]
with tempfile.TemporaryDirectory() as s:
    temp=Path(s)
    for name in ('quantum.h','uart.h','usb_endpoints.h','usb_main.h'):
        (temp/name).touch()
    (temp/"common.inc").write_text(fixtures)
    exe=temp/"check"
    subprocess.run(["cc","-Wall","-Wextra","-Werror","-Wno-unused-parameter","-std=c11",*shlex.split(os.getenv("CFLAGS","-O2")),"-I",temp,"-I",radio,"-I",board,here/"v11_radio.c",here/"v11_via.c",radio/"smsg.c","-o",exe],check=True)
    subprocess.run([exe],check=True)
