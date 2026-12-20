"""Compile the firmware logic against a fake timer and I/O, with no USB access."""
from pathlib import Path
import os
import shlex
import subprocess
import tempfile

cflags = shlex.split(os.environ.get("CFLAGS", "-O2"))

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as temp:
    for header in ["ch.h", "chibios_config.h", "debounce.h", "uart.h", "quantum.h"]:
        (Path(temp) / header).touch()
    binary = Path(temp) / "input"
    wireless = root / "build/qmk/keyboards/linker/wireless"
    subprocess.run(["cc", *cflags, "-std=c11", "-Wall", "-Wextra", "-Werror",
                    "-I", temp, "-I", wireless, wireless / "smsg.c", root / "tests/input_test.c",
                    "-o", binary], check=True)
    subprocess.run([binary], check=True)
    qmk = root / "build/qmk"
    for name, flags in [
        ("tickless", ["-I", qmk / "platforms/chibios", "-I", qmk / "platforms",
                      "-I", qmk / "lib/chibios/os/rt/include"]),
        ("uart", ["-I", wireless, wireless / "smsg.c"]),
        ("radio_extra", ["-I", wireless, "-I", root / "firmware", wireless / "smsg.c"]),
    ]:
        binary = Path(temp) / name
        subprocess.run(["cc", *cflags, "-std=c11", "-Wall", "-Wextra", "-Werror", "-I", temp,
                        "-Wno-unused-parameter", *flags, root / f"tests/{name}_test.c",
                        "-o", binary], check=True)
        subprocess.run([binary], check=True)
    for model in (1, 2):
        for name in ("boot", "function"):
            binary = Path(temp) / f"{name}{model}"
            subprocess.run(["cc", *cflags, "-std=c11", "-Wall", "-Wextra", "-Werror", f"-DNUT_MODEL={model}",
                            root / f"tests/{name}_test.c", "-o", binary], check=True)
            subprocess.run([binary], check=True)
        binary = Path(temp) / f"model{model}"
        subprocess.run(["cc", *cflags, "-std=c11", "-Wall", "-Wextra", "-Werror", "-I", temp,
                        f"-DNUT_MODEL={model}", root / "tests/firmware_test.c", "-o", binary], check=True)
        subprocess.run([binary], check=True)
