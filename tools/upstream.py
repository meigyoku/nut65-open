# SPDX-License-Identifier: GPL-2.0-or-later
"""Fetch locked checkouts on request. Also support Git-free release snapshots."""
from hashlib import sha256
from pathlib import Path
import subprocess

BASE = Path(__file__).resolve().parents[1] / ".upstream"
PINS = {
    "qmk": ("hangshengkeji/qmk_firmware", "3164abd395cd9396c54d6a7df4a03af3db45b8e2"),
    "cu": ("Colorfulshadow/Nut65CU", "a3a02cc1e2014f47d1000695c89820a33a68f4b5"),
}
SPARSE = {
    "qmk": ["keyboards/leku/nut65/keymaps/default", "keyboards/leku/nut65/rgb_record",
            "keyboards/leku/nut65/wls", "keyboards/linker/wireless", "builddefs", "data",
            "drivers", "lib", "platforms", "quantum", "tmk_core", "util", "layouts"],
    "cu": ["keyboards/leku/nut65cu", "keyboards/leku/nut65_shared", "patches"],
}
MODULES = ["lib/chibios", "lib/chibios-contrib", "lib/lufa", "lib/printf", "lib/vusb"]


def git(path, *args):
    return subprocess.check_output(["git", *args], cwd=path, text=True).strip()


def verify():
    sums = BASE / "SHA256SUMS"
    if sums.is_file() and not (BASE / "qmk/.git").exists():
        for row in sums.read_text().splitlines():
            expected, name = row.split("  ", 1)
            file = BASE / name
            if not file.resolve().is_relative_to(BASE.resolve()) or sha256(file.read_bytes()).hexdigest() != expected:
                raise ValueError(f"Unexpected source file {name}")
        return
    for name, (_, revision) in PINS.items():
        path = BASE / name
        if not (path / ".git").exists() or git(path,"rev-parse","HEAD") != revision:
            raise ValueError(f"Expected {name} at {revision}. See tools/upstream.py.")
        if git(path,"status","--porcelain","--untracked-files=no"):
            raise ValueError(f"Modified upstream checkout: {name}")
    for sub in MODULES:
        q = BASE / "qmk"
        if git(q/sub,"rev-parse","HEAD") != git(q,"rev-parse","HEAD:"+sub):
            raise ValueError(f"Wrong or missing submodule {sub}")


def fetch():
    if (BASE/"SHA256SUMS").exists():
        verify()
        print("Using the release snapshot.")
        return
    BASE.mkdir(exist_ok=True)
    for name, (repo, revision) in PINS.items():
        path = BASE/name
        if not path.exists():
            path.mkdir()
            git(path, "init", "-q")
            git(path, "remote", "add", "origin", f"https://github.com/{repo}.git")
            git(path, "sparse-checkout", "set", "--cone", *SPARSE[name])
            git(path, "fetch", "--depth=1", "--filter=blob:none", "origin", revision)
            git(path, "checkout", "--detach", revision)
    q = BASE / "qmk"
    if any(not (q/sub/".git").exists() for sub in MODULES):
        git(q, "submodule", "update", "--init", "--depth=1", "--", *MODULES)
    verify()
    print("Both pinned trees and five submodules verified.")


if __name__ == "__main__":
    fetch()
