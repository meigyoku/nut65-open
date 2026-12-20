# SPDX-License-Identifier: GPL-2.0-or-later
"""Build the user zip and a rebuildable source zip. No hardware or network I/O."""
from hashlib import sha256
from pathlib import Path
import base64
import json
import shutil
import subprocess
import sys
import tempfile
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED
import upstream

root = Path(__file__).resolve().parents[1]
out = root / "output"
tag = "NUT65-Open-V9-rc1.1"


def sums(items):
    return "".join(f"{sha256(data).hexdigest()}  {name}\n" for name, data in sorted(items.items())).encode()


def archive(name, files):
    path = out / (name + ".zip")
    contents = dict(files)
    contents["SHA256SUMS"] = sums(files)
    with ZipFile(path, "w", compression=ZIP_DEFLATED) as z:
        for file, data in sorted(contents.items()):
            # Keep packaging time out of the downloadable ZIP checksum.
            entry = ZipInfo(name + "/" + file)
            entry.create_system = 3
            entry.external_attr = 0o100644 << 16
            z.writestr(entry, data, compress_type=ZIP_DEFLATED)
    with ZipFile(path) as z:
        assert z.testzip() is None and len(z.namelist()) == len(contents)
        for file, data in contents.items():
            assert z.read(name + "/" + file) == data
    print(path.name, len(contents), "files", path.stat().st_size, "bytes")
    return path


def sources():
    # Only tracked source from the selected upstream trees. No Git metadata,
    # local build outputs, unrelated tools, precompiled libraries or examples.
    base = upstream.BASE
    if (base/"SHA256SUMS").is_file():
        return {row.split("  ",1)[1]: (base/row.split("  ",1)[1]).read_bytes()
                for row in (base/"SHA256SUMS").read_text().splitlines()}
    files = {}
    for folder in [*upstream.PINS, *("qmk/"+s for s in upstream.MODULES)]:
        path = base / folder
        entries = subprocess.check_output(["git","ls-files","-t","-z"],cwd=path).decode().split("\0")
        for entry in entries:
            if not entry.startswith("H "):
                continue
            name = entry[2:]
            p = path / name
            if not p.is_file() or p.is_symlink() or name.startswith("."):
                continue
            if p.suffix.lower() in {".hex",".exe",".dll",".bin",".a",".o",".zip",".7z",".jar",".uf2"}:
                continue
            if folder.startswith("qmk/lib/chibios"):
                if "/" in name and not name.startswith("os/"):
                    continue
                if name.startswith("os/common/ext/") and not name.startswith(("os/common/ext/ARM/","os/common/ext/CMSIS/WB32/")):
                    continue
                if name.startswith("os/hal/ports/") and not name.startswith(("os/hal/ports/common/","os/hal/ports/WB32/")):
                    continue
            if folder == "qmk/lib/lufa" and "/" in name and not name.startswith("LUFA/"):
                continue
            if folder == "cu" and name.startswith("keyboards/leku/nut65_shared/") and p.name not in {"hs_debounce.c","cu_debounce.h"}:
                continue
            files[folder+"/"+name] = p.read_bytes()
    return files


def source_zip():
    upstream.verify()
    deps = sources()
    data = {".upstream/"+k:v for k,v in deps.items()}
    data[".upstream/SHA256SUMS"] = sums(deps)
    # Project source directories are deliberately flat.
    for folder in [".github/workflows","docs","driver","firmware","flash","tests","tools","via"]:
        for path in (root/folder).iterdir():
            if path.suffix in {".h",".c",".inc",".patch",".js",".cjs",".html",".css",".py",".txt",".sh",".json",".md",".yml",".csv",".png"}:
                assert path.is_file() and not path.is_symlink() and not path.name.endswith((".studio.json",".layout.json"))
                data[folder+"/"+path.name] = path.read_bytes()
    for name in (".gitignore",".gitattributes","AGENTS.md","doctor.py","LICENSE","LICENSE-GPL-3.0","NOTICE.md","README.md","README.zh-CN.md"):
        data[name] = (root/name).read_bytes()
    return archive(tag+"-source",data)


def release():
    data = {name:(root/name).read_bytes() for name in ("LICENSE","LICENSE-GPL-3.0","NOTICE.md","NUT65.html")}
    for name in ("AGENTS.md","doctor.py","docs/AI-GUIDE.md","docs/AI-GUIDE.zh-CN.md"):
        data[name] = (root/name).read_bytes()
    for name in ("flash.py","FLASH.md","FLASH.zh-CN.md"):
        data[name] = (root/"flash"/name).read_bytes()
    for lang in ("en","zh"):
        name = f"NUT65-Open-{lang}.pdf"
        data[name] = (out/"pdf"/name).read_bytes()
    manifest = (root/"build/SHA256SUMS").read_text().splitlines()
    for board, model in (("nut65","Standard-E51A"),("nut65cu","CU-E545")):
        blob = (root/"build"/(board+".bin")).read_bytes()
        assert f"{sha256(blob).hexdigest()}  {board}.bin" in manifest
        data[f"firmware/NUT65-{model}.bin"] = blob
        file = f"via/{board}-custom.json"
        data[file] = (root/file).read_bytes()
    assets = json.loads(data["NUT65.html"].split(b'<script id="assets" type="application/json">')[1].split(b'</script>')[0])
    for name, payload in data.items():
        if name.endswith((".pdf",".json")):
            assert base64.b64decode(assets[Path(name).name],validate=True) == payload
    zip_path = archive(tag,data)
    with tempfile.TemporaryDirectory() as temp, ZipFile(zip_path) as z:
        z.extractall(temp)
        for model in ("standard","cu"):
            subprocess.run([sys.executable,"-B","flash.py","check",model],cwd=Path(temp)/tag,check=True)
    return zip_path


if __name__ == "__main__":
    if not __debug__:
        sys.exit("Validation requires Python assertions.")
    out.mkdir(exist_ok=True)
    files = [release(),source_zip()]
    # Standalone downloads must be the same files as the ones inside the user ZIP.
    studio = out / "NUT65.html"
    shutil.copyfile(root / studio.name, studio)
    files.append(studio)
    for lang in ("en", "zh"):
        guide = out / f"NUT65-Open-{lang}.pdf"
        shutil.copyfile(out / "pdf" / guide.name, guide)
        files.append(guide)
    (out/"SHA256SUMS").write_bytes(sums({p.name:p.read_bytes() for p in files}))
