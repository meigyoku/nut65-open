"""Exercise both wireless keyboard pages with the generated V11 or V12 driver."""
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
root = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else here.parent
radio = root / "build/qmk/keyboards/linker/wireless"
fixture = (here / "radio_extra_test.c").read_text().split("static void extra(")[0]
with tempfile.TemporaryDirectory() as folder:
    temp = Path(folder)
    for header in ("quantum.h", "uart.h"):
        (temp / header).touch()
    (temp / "radio_fixture.inc").write_text(fixture)
    binary = temp / "nkro"
    subprocess.run(["cc", *shlex.split(os.environ.get("CFLAGS", "-O2")), "-std=c11",
                    "-Wall", "-Wextra", "-Werror", "-Wno-unused-parameter", "-I", temp,
                    "-I", radio, "-I", root / "firmware", radio / "smsg.c",
                    here / "v12_nkro.c", "-o", binary], check=True)
    subprocess.run([binary], check=True)
