# SPDX-License-Identifier: GPL-2.0-or-later
"""No network or hardware. Only use synthetic ZIPs during negative tests."""
from contextlib import redirect_stdout
from hashlib import sha256
import importlib.util
from io import BytesIO, StringIO
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
from zipfile import ZipFile, ZipInfo

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("fetch", ROOT / "tools/get_release.py")
fetch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fetch)


def digest(data):
    return sha256(data).hexdigest()


class ReleaseTest(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory()))
        self.dest = self.root / fetch.NAME
        self.zip = self.root / (fetch.NAME + ".zip")
        self.client = self.enterContext(patch.object(fetch, "build_opener"))
        self.enterContext(patch.object(fetch, "ROOT", self.root))
        self.enterContext(patch.object(sys, "argv", ["get_release.py"]))
        self.pack()

    def pack(self, extra=None, link=False, tamper=False):
        files = {name: name.encode() for name in fetch.FILES}
        files["flash.py"] = b'raise RuntimeError("must never execute")'
        manifest = "".join(f"{digest(data)}  {name}\n" for name, data in sorted(files.items())).encode()
        files["SHA256SUMS"] = manifest
        if extra:
            files[extra] = b"unapproved"
        if tamper:
            files["doctor.py"] = b"changed"
        with ZipFile(self.zip, "w") as z:
            for name, data in files.items():
                entry = ZipInfo(f"{fetch.NAME}/{name}")
                if link and name == "doctor.py":
                    entry.external_attr = 0o120777 << 16
                z.writestr(entry, data)
        self.enterContext(patch.object(fetch, "ZIP_SHA256", digest(self.zip.read_bytes())))
        self.enterContext(patch.object(fetch, "MANIFEST_SHA256", digest(manifest)))

    def run_helper(self, ok=False):
        out = StringIO()
        with redirect_stdout(out):
            result = fetch.main()
        self.assertEqual(result, 0 if ok else 1, out.getvalue())
        self.assertEqual(out.getvalue().splitlines()[-1], "RESULT=PASS" if ok else "RESULT=STOP")

    def test_offline_and_cached(self):
        self.run_helper(True)
        self.zip.unlink()
        self.run_helper(True)
        self.client.assert_not_called()
        self.assertTrue((self.dest/"AGENTS.md").is_file())

    def test_download(self):
        data = self.zip.read_bytes()
        self.zip.unlink()
        stream = BytesIO(data)
        stream.status = 200
        self.client.return_value.open.return_value = stream
        self.run_helper(True)
        self.client.return_value.open.assert_called_once_with(fetch.URL, timeout=40)

    def test_wrong_hash_stops_before_zip_parse(self):
        self.zip.write_bytes(b"not the official release")
        with patch.object(fetch, "ZipFile") as archive:
            self.run_helper()
            archive.assert_not_called()
        self.assertFalse(self.dest.exists())
        self.client.assert_not_called()

    def test_unsafe_layout_and_tampered_contents(self):
        for args in ({"extra":"../escape"}, {"extra":"unexpected"}, {"link":True}, {"tamper":True}):
            self.pack(**args)
            self.run_helper()
            self.assertFalse(self.dest.exists())
            self.assertFalse((self.root/"escape").exists())

    def test_changed_files_are_never_repaired_silently(self):
        self.run_helper(True)
        for name in ("firmware/NUT65-Standard-E51A.bin","flash.py","SHA256SUMS"):
            path=self.dest/name
            old=path.read_bytes()
            path.write_bytes(b"changed")
            self.run_helper()
            self.assertEqual(path.read_bytes(), b"changed")
            path.write_bytes(old)

    def test_download_error_and_bad_flags(self):
        self.zip.unlink()
        self.client.return_value.open.side_effect = TimeoutError()
        self.run_helper()
        self.assertFalse(self.dest.exists())
        self.client.reset_mock()
        sys.argv.append("--flash")
        self.run_helper()
        self.client.assert_not_called()

    def test_redirects(self):
        for url in ("http://github.com/test","https://example.org/test","https://github.com@example.org/x"):
            with self.assertRaises(fetch.Stop):
                fetch.GitHubRedirect().redirect_request(None,None,302,"",{},url)

    def test_operator_boundaries(self):
        rules=(ROOT/"AGENTS.md").read_text(encoding="utf-8")
        for value in ("342D:DFA0","4E360109","4E360209","RESULT=PASS", "Never run a write command"):
            self.assertIn(value,rules)
        for forbidden in ("flash.py flash", "FLASH E51A", "FLASH E545"):
            self.assertNotIn(forbidden,rules)
        for doc,lang in [("README.md","#en"), ("README.zh-CN.md","#zh-CN")]:
            self.assertIn("https://meigyoku.github.io/nut65-open/"+lang,(ROOT/doc).read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
