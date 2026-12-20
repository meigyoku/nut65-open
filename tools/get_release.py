#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Get exactly the approved user bundle. Never execute its files or touch USB."""
from hashlib import sha256
from http.client import HTTPException
from io import BytesIO
from pathlib import Path
from tempfile import TemporaryDirectory
from urllib.parse import urlsplit
from urllib.request import build_opener, HTTPRedirectHandler
from zipfile import BadZipFile, ZipFile
import stat
import sys

ROOT = Path(__file__).resolve().parents[1]
NAME = "NUT65-Open-V9-rc1.1"
URL = f"https://github.com/meigyoku/nut65-open/releases/download/v9-rc1.1/{NAME}.zip"
# Pinned in the source tree, never learned from a download or included in the user ZIP.
ZIP_SHA256 = "55804488b25d6c992610672168f8f7e26588f33d13ca3e267569f7dfe6e5f1ec"
MANIFEST_SHA256 = "9f2c94d8566cf69c3be6ea501c9b8b5aa930fed425d6b284161f62c2dba4c318"
LIMIT = 8 * 1024 * 1024
FILES = frozenset({
    "AGENTS.md", "doctor.py", "flash.py", "FLASH.md", "FLASH.zh-CN.md",
    "docs/AI-GUIDE.md", "docs/AI-GUIDE.zh-CN.md", "LICENSE", "LICENSE-GPL-3.0",
    "NOTICE.md", "NUT65.html", "NUT65-Open-en.pdf", "NUT65-Open-zh.pdf",
    "firmware/NUT65-Standard-E51A.bin", "firmware/NUT65-CU-E545.bin",
    "via/nut65-custom.json", "via/nut65cu-custom.json",
})


class Stop(Exception):
    pass


class GitHubRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        url = urlsplit(newurl)
        if url.scheme != "https" or url.netloc not in {
            "github.com", "release-assets.githubusercontent.com", "objects.githubusercontent.com"
        }:
            raise Stop("Unexpected download host. Do not use a mirror.")
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def is_link(p):
    # Also reject junctions and other Windows reparse points.
    return p.is_symlink() or (p.exists() and
        getattr(p.lstat(), "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT)


def download(root):
    local = root / (NAME + ".zip")
    if is_link(local):
        raise Stop("Unexpected link at the local ZIP.")
    if local.exists():
        if not local.is_file():
            raise Stop("Expected a regular ZIP file.")
        with local.open("rb") as f:
            return f.read(LIMIT + 1)
    with build_opener(GitHubRedirect).open(URL, timeout=40) as response:
        if response.status != 200:
            raise Stop("Unexpected HTTP status.")
        return response.read(LIMIT + 1)


def verify(folder):
    def checked(name):
        p = folder / name
        if is_link(p.parent) or is_link(p) or not p.is_file() or p.stat().st_size > LIMIT:
            raise Stop(f"Missing or unsafe file: {name}")
        return p.read_bytes()

    if is_link(folder) or not folder.is_dir():
        raise Stop("Unsafe release directory.")
    manifest = checked("SHA256SUMS")
    if sha256(manifest).hexdigest() != MANIFEST_SHA256:
        raise Stop("Unexpected manifest. Keep this folder untouched.")
    rows = [line.split("  ", 1) for line in manifest.decode().splitlines()]
    if len(rows) != len(FILES) or any(len(row) != 2 for row in rows) or {row[1] for row in rows} != FILES:
        raise Stop("Incomplete file list.")
    for digest, name in rows:
        if sha256(checked(name)).hexdigest() != digest:
            raise Stop(f"File checksum mismatch: {name}")


def prepare(root):
    dest = root / NAME
    if dest.exists() or is_link(dest):
        verify(dest)
        return dest
    data = download(root)
    if len(data) > LIMIT or sha256(data).hexdigest() != ZIP_SHA256:
        raise Stop("Wrong release or ZIP checksum. Nothing extracted.")
    with ZipFile(BytesIO(data)) as z, TemporaryDirectory(dir=root) as tmp:
        expected = {f"{NAME}/{name}" for name in FILES | {"SHA256SUMS"}}
        if len(z.infolist()) != len(expected) or set(z.namelist()) != expected:
            raise Stop("Unexpected archive layout.")
        if sum(e.file_size for e in z.infolist()) > 2 * LIMIT:
            raise Stop("Release exceeds the unpacked size limit.")
        for entry in z.infolist():
            if stat.S_ISLNK(entry.external_attr >> 16):
                raise Stop("Archive contains a link.")
            path = Path(tmp) / entry.filename
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open("xb") as file:
                file.write(z.read(entry))
        staged = Path(tmp) / NAME
        verify(staged)
        if dest.exists() or is_link(dest):
            raise Stop("Release directory appeared during verification.")
        staged.rename(dest)
    return dest


def main():
    if sys.version_info < (3, 11) or len(sys.argv) != 1:
        print("Use Python 3.11+ without script arguments.")
    else:
        try:
            dest = prepare(ROOT)
            print(f"Verified package: {dest.name}/")
            print("Package only. No USB access. Read AGENTS.md in this folder.")
            print("RESULT=PASS")
            return 0
        except Stop as error:
            print(error)
        except (OSError, BadZipFile, ValueError, EOFError, HTTPException, KeyboardInterrupt) as error:
            print(f"Cannot prepare package ({type(error).__name__}). Check network, disk and release.")
    print("RESULT=STOP")
    return 1


if __name__ == "__main__":
    sys.exit(main())
