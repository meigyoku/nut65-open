"""Run offline with Python 3 and an existing Chrome or Chromium installation."""
import os
import json
import re
import shutil
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CHROME = (os.environ.get("CHROME") or shutil.which("google-chrome") or shutil.which("chromium") or
          "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome")
SOURCES = {"nut65": "qmk", "nut65cu": "cu"}


def check_board(name, folder):
    via = json.loads((ROOT / "via" / (name + "-custom.json")).read_bytes())
    rows = 6
    assert via["matrix"] == {"rows": rows, "cols": 15}
    keys = [k.splitlines()[0] for line in via["layouts"]["keymap"][:5]
            for k in line if isinstance(k, str)]
    assert len(keys) == len(set(keys)) == 67
    vid, pid = int(via["vendorId"], 16), int(via["productId"], 16)
    print(f"{name}  {vid:04X}:{pid:04X}  custom {rows}x15  {len(keys)} keys")
    board = ROOT / ".upstream" / folder / "keyboards/leku" / name
    if board.is_dir():
        # The pinned CU source has whole-line comments in keyboard.json.
        source = (board / "keyboard.json").read_text(encoding="utf8")
        kb = json.loads(re.sub(r"^\s*//.*$", "", source, flags=re.M))
        assert (int(kb["usb"]["vid"], 16), int(kb["usb"]["pid"], 16)) == (vid, pid)
        assert kb["matrix_pins"]["rows"] == ["A1", "A2", "A3", "A4", "C13", "NO_PIN"]
        assert len(kb["matrix_pins"]["cols"]) == 15
        layout = kb["layouts"]["LAYOUT"]["layout"]
        assert keys == [",".join(map(str, k["matrix"])) for k in layout if k["matrix"][0] < 5]
        assert "VIA_ENABLE = yes" in (board / "keymaps/default/rules.mk").read_text()
        bundled = json.loads((board / (name.upper() + ".json")).read_bytes())
        assert bundled["matrix"] == {"rows": 6, "cols": 15}
        assert int(bundled["productId"], 16) == pid and int(bundled["vendorId"], 16) == vid
        print("  customKeycodes (open / source definition)",
              len(via["customKeycodes"]), "/", len(bundled["customKeycodes"]))
        print(f"  source {kb['processor']} / {kb['bootloader']}  6x15  " +
              ("different from factory CU definition" if rows == 5 else "matches VIA"))
    else:
        print("  SKIP source comparison (no local checkout)")
    return {"vid": vid, "pid": pid, "keys": keys}


def check_driver(boards):
    page = (ROOT / "NUT65.html").read_text(encoding="utf8")
    mock = (ROOT / "tests/driver.js").read_text(encoding="utf8")
    entry = '<script id="via">'
    assert page.count(entry) == 1
    page = page.replace(entry, "<script>" + mock + "</script>" + entry)
    run = ("<script>testDriver(" + json.dumps(boards) +
           ").catch(error => document.body.dataset.failure = error.stack);</script>")
    with tempfile.TemporaryDirectory(prefix="nut65-test-") as temp:
        test = Path(temp) / "driver.html"
        test.write_text(page.replace("</body>", run + "</body>"), encoding="utf8")
        result = subprocess.run([CHROME, "--headless", "--disable-background-networking",
                                 "--disable-extensions", "--disable-sync", "--no-first-run",
                                 "--user-data-dir=" + temp + "/profile", "--virtual-time-budget=5000",
                                 "--dump-dom", test.as_uri()+"#zh-CN"], capture_output=True, text=True, timeout=30)
        body = re.search(r"<body[^>]*>", result.stdout)
        assert result.returncode == 0 and body and 'data-tests="passed"' in body[0], (
            body[0] if body else result.stderr[-900:])
    print("Local HTML + mock WebHID passed (no physical devices)")


if __name__ == "__main__":
    check_driver([check_board(n, s) for n, s in SOURCES.items()])
