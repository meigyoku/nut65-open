"""Offline V11 UART control and pairing transaction tests."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os, shlex, subprocess, sys

root = Path(__file__).resolve().parents[1]
radio = (Path(sys.argv[1]) if len(sys.argv) > 1 else root / "build/qmk") / "keyboards/linker/wireless"
with TemporaryDirectory() as directory:
    tmp = Path(directory)
    for name in ["quantum.h", "uart.h"]:
        (tmp / name).touch()
    target = tmp / "module"
    subprocess.run(["cc", *shlex.split(os.getenv("CFLAGS", "-O2")), "-fshort-wchar",
                    "-Wall", "-Wextra", "-Werror", "-Wno-unused-parameter", "-std=c11",
                    "-I", tmp, "-I", radio, radio/"smsg.c", root/"tests/v11_module.c",
                    "-o", target], check=True)
    subprocess.run([target], check=True)
