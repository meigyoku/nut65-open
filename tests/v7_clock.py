"""Link the TIM2 simulation and QMK clock to the radio scheduler, without hardware."""
from pathlib import Path
import os
import shlex
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
qmk = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else root / "build/qmk"
wireless = qmk / "keyboards/linker/wireless"
with tempfile.TemporaryDirectory() as folder:
    tmp = Path(folder)
    for name in ("ch", "chibios_config", "debounce", "uart", "quantum"):
        (tmp / f"{name}.h").touch()
    cc = ["cc", *shlex.split(os.environ.get("CFLAGS", "-O2")), "-std=c11", "-Wall", "-Wextra",
          "-Werror", "-Wno-unused-parameter", "-DNUT_TEST_REAL_CLOCK", "-I", tmp]
    subprocess.run([*cc, "-I", qmk / "platforms/chibios", "-I", qmk / "platforms",
                    "-I", qmk / "lib/chibios/os/rt/include", "-c", root / "tests/tickless_test.c",
                    "-o", tmp / "clock.o"], check=True)
    subprocess.run([*cc, "-Wno-unused-function", "-I", wireless, wireless / "smsg.c",
                    tmp / "clock.o", root / "tests/input_test.c", "-o", tmp / "radio"], check=True)
    subprocess.run([tmp / "radio"], check=True)
