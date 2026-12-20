"""Exercise the production USB task with stubbed clock, radio and USB hardware."""
from pathlib import Path
import os
import shlex
import subprocess
import tempfile

cflags = shlex.split(os.environ.get("CFLAGS", "-O2"))

ROOT = Path(__file__).resolve().parents[1]

if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        for header in ("quantum.h", "wireless.h", "usb_main.h"):
            (Path(tmp) / header).touch()
        binary = Path(tmp) / "usb_test"
        subprocess.run(["cc", *cflags, "-std=c11", "-Wall", "-Wextra", "-Werror", "-I", tmp,
                        ROOT / "tests/usb_test.c", "-o", binary], check=True)
        subprocess.run([binary], check=True)
