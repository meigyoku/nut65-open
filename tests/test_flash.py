# SPDX-License-Identifier: GPL-2.0-or-later
"""Host-only tests. The real USB loader is replaced before any command runs."""
import ctypes as c
from contextlib import redirect_stdout, redirect_stderr
from hashlib import sha256
from io import StringIO
from pathlib import Path
from struct import pack, unpack_from
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "flash"))
import flash


def image(model="standard", size=764, version=13):
    target = flash.TARGETS[model]
    raw = bytearray([0x70 + version] * size)
    raw[:8] = pack("<II", 0x20000400, 0x080001B9)
    raw[101:119] = bytes.fromhex("12010002000000402d34") + pack("<H", target.pid) + bytes.fromhex("180001020001")
    raw[180:196] = bytes.fromhex(f"4e23a3703623e370{target.model:02x}232371{version:02x}236371")
    return bytes(raw)


class MockUSB:
    """Test the exact packets at the libusb boundary, including failure status."""
    def __init__(self):
        self.pids = [0xDFA0]
        self.rom = bytearray(image(size=1024, version=8))
        self.chip = 0x3A50E980
        self.names = (b"Westberry Tech.", b"WB Device in DFU Mode")
        self.cleanup = []
        self.writes = []
        self.reads = 0
        self.fault = None
        self.opened = 0
        self.packet = b""

    def libusb_init_context(self, ctx, options, count):
        ctx._obj.value = 12
        return 0

    def libusb_get_device_list(self, ctx, devices):
        self.list = (c.c_void_p * len(self.pids))(*range(100, 100 + len(self.pids)))
        c.cast(devices, c.POINTER(c.POINTER(c.c_void_p)))[0] = self.list
        return len(self.pids)

    def libusb_get_device_descriptor(self, dev, desc):
        desc.raw = pack("<7xBHH6x", 64, 0x342D, self.pids[dev - 100])
        return 0

    def libusb_open(self, dev, handle):
        self.opened += 1
        handle._obj.value = 1234
        return 0

    def libusb_get_string_descriptor_ascii(self, handle, index, buf, length):
        buf.value = self.names[index - 1]
        return len(buf.value)

    def libusb_claim_interface(self, handle, interface):
        return 0 if self.fault != "claim" else -6

    def libusb_release_interface(self, handle, interface):
        self.cleanup.append("release")
        return 0

    def libusb_close(self, handle):
        self.cleanup.append("close")

    def libusb_free_device_list(self, devices, unref):
        self.cleanup.append("free")

    def libusb_exit(self, ctx):
        self.cleanup.append("exit")

    def libusb_bulk_transfer(self, handle, ep, buf, length, count, timeout):
        assert handle.value == 1234 and timeout == 5000
        if ep == 1:
            self.packet = c.string_at(buf, length)
            count._obj.value = length - int(self.fault == "short_write")
            return 0
        assert ep == 0x81 and length == 1024
        reply = self.reply(self.packet)
        if self.fault == "disconnect":
            return -4
        if self.fault == "wrong_echo":
            reply = b"\xff" + reply[1:]
        if self.fault == "short_read":
            reply = reply[:-1]
        c.memmove(buf, reply, len(reply))
        count._obj.value = len(reply)
        return 0

    def reply(self, packet):
        if packet == b"\x01\0":
            return b"\x01\0\x0d\x04" + pack("<III", self.chip, len(self.rom), 36 * 1024)
        if packet == bytes.fromhex("83000000e8030000"):
            self.writes.append(("reset",))
            return b"\x83\0"
        assert packet[1:4] == b"\0" * 3
        pos = unpack_from("<I", packet, 4)[0] - 0x08000000
        assert 0 <= pos <= len(self.rom) - 256 and pos % 256 == 0
        if packet[0] == 0x72:
            assert packet[8:] == b"\0\x01"
            self.reads += 1
            if self.fault == "protect":
                return b"\x72\x1a"
            page = self.rom[pos:pos + 256]
            if self.fault == self.reads:
                page[0] ^= 1
            return b"\x72\0" + page
        if packet[0] == 0x5E:
            assert packet[8:] == b"\1\0\0\0"
            self.writes.append(("erase", pos))
            if self.fault == "erase_protected":
                return b"\x5e\x1a"
            self.rom[pos:pos + 256] = b"\xff" * 256
            return b"\x5e\0"
        if packet[0] == 0x6A:
            assert packet[8:12] == b"\0\1\0\0" and len(packet) == 268
            self.writes.append(("program", pos))
            if self.fault == "write_fail":
                return b"\x6a\x12"
            self.rom[pos:pos + 256] = packet[12:]
            return b"\x6a\0"
        raise AssertionError("Unexpected WB32 command")


class PlatformTest(unittest.TestCase):
    def test_platform_library_paths_and_abi(self):
        for host, loader, expected in (
            ("darwin", "CDLL", "/opt/homebrew/opt/libusb/lib/libusb-1.0.dylib"),
            ("win32", "WinDLL", "C:/msys64/ucrt64/bin/libusb-1.0.dll"),
        ):
            with patch.object(sys, "platform", host), patch.object(Path, "is_file", return_value=True), \
                    patch.object(c, loader, create=True) as mock:
                usb = flash.load_usb()
                mock.assert_called_once_with(str(Path(expected)))
                self.assertIs(usb.libusb_get_device_list.restype, c.c_ssize_t)
                self.assertEqual(len(usb.libusb_bulk_transfer.argtypes), 6)


class FlashTest(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        (self.root / "firmware").mkdir()
        self.loader = self.enterContext(patch.object(flash, "load_usb"))
        self.loader.return_value = self.usb = MockUSB()
        self.enterContext(patch.object(flash, "ROOT", self.root))
        self.enterContext(patch.object(sys.stdin, "isatty", return_value=True))
        self.confirm = self.enterContext(patch("builtins.input", return_value="FLASH E51A"))
        self.enterContext(redirect_stdout(StringIO()))
        self.enterContext(redirect_stderr(StringIO()))
        self.manifest = self.root / "SHA256SUMS"
        self.release(image())

    def release(self, data, model="standard"):
        name = "firmware/" + flash.TARGETS[model].filename
        (self.root / name).write_bytes(data)
        self.manifest.write_text(f"{sha256(data).hexdigest()}  {name}\n", encoding="utf-8")

    def test_offline_checks(self):
        for model in flash.TARGETS:
            self.release(image(model), model)
            self.assertEqual(flash.main(["check", model]), 0)
        self.loader.assert_not_called()

    def test_release_rejected_before_usb(self):
        other_family = image().replace(bytes.fromhex("3623e370"), bytes.fromhex("5023e370"))
        for data in (other_family, image("cu"), image(version=8), image(version=9), image(version=10), image(size=131073), b"X" * 200,
                     b"\0" * 8 + image()[8:], image() + image("cu")):
            self.release(data)
            self.assertEqual(flash.main(["flash", "standard"]), 1)
        self.release(image())
        entry = self.manifest.read_text()
        for line in ("", entry + entry, "f" * 64 + entry[64:], entry[:64] + "  wrong" + entry[64:]):
            self.manifest.write_text(line)
            self.assertEqual(flash.main(["flash", "standard"]), 1)
        self.loader.assert_not_called()

    def test_terminal_required(self):
        with patch.object(sys.stdin, "isatty", return_value=False):
            self.assertEqual(flash.main(["flash", "standard"]), 1)
        self.loader.assert_not_called()

    def test_device_isolation(self):
        for pids in ([], [0xDFA0, 0xDFA0], [0xDFA0, 0xE51A], [0xE545, 0xDFA0]):
            self.usb.pids = pids
            self.assertEqual(flash.main(["flash", "standard"]), 1)
        self.assertEqual(self.usb.opened, 0)
        self.usb.pids = [0xDFA0]
        self.usb.names = (b"Other", b"Other")
        self.assertEqual(flash.main(["flash", "standard"]), 1)
        self.assertEqual(self.usb.writes, [])
        self.confirm.assert_not_called()

    def test_wrong_installed_app_or_chip(self):
        for installed in (image("cu", 1024), b"\xff" * 1024, image(size=1023), image(size=512)):
            self.usb.rom = bytearray(installed)
            self.assertEqual(flash.main(["flash", "standard"]), 1)
        self.usb.rom = bytearray(image(size=1024))
        self.usb.chip = 0
        self.assertEqual(flash.main(["flash", "standard"]), 1)
        self.assertEqual(self.usb.writes, [])
        self.confirm.assert_not_called()

    def test_preflight_failures(self):
        for fault in ("claim", "short_write", "short_read", "protect", "wrong_echo", "disconnect", 5, 9):
            self.usb.fault = fault
            self.usb.reads = 0
            self.assertEqual(flash.main(["flash", "standard"]), 1)
            self.assertEqual(self.usb.writes, [])
            self.assertEqual(self.usb.cleanup[-3:], ["close", "free", "exit"])

    def test_wrong_confirmation(self):
        self.confirm.return_value = "FLASH E545"
        self.assertEqual(flash.main(["flash", "standard"]), 1)
        self.assertEqual(self.usb.writes, [])

    def test_verification_failure_never_resets(self):
        # Reads 1–8 preflight, 9–14 page checks, 15–22 full verification.
        for fault in ("erase_protected", "write_fail", 10, 15, 22):
            self.loader.return_value = board = MockUSB()
            board.fault = fault
            self.assertEqual(flash.main(["flash", "standard"]), 1)
            self.assertNotIn(("reset",), board.writes)
            if fault == "erase_protected":
                self.assertEqual(board.writes, [("erase", 512)])
            self.assertEqual(board.cleanup, ["release", "close", "free", "exit"])

    def test_full_and_partial_pages_both_models(self):
        for model, size in (("standard", 764), ("cu", 768), ("standard", 1024)):
            self.loader.return_value = board = MockUSB()
            board.rom = bytearray(image(model, 1024, 8))
            original = bytes(board.rom)
            data = image(model, size)
            self.release(data, model)
            self.confirm.return_value = f"FLASH {flash.TARGETS[model].pid:04X}"
            self.assertEqual(flash.main(["flash", model]), 0)
            self.assertEqual(board.opened, 1)
            self.assertEqual(board.rom, data + original[size:])
            wanted = [(cmd, p) for p in reversed(range(0, size, 256)) for cmd in ("erase", "program")]
            self.assertEqual(board.writes, wanted + [("reset",)])
            self.assertEqual(board.cleanup, ["release", "close", "free", "exit"])

    def test_unchanged_pages_are_skipped(self):
        self.usb.rom = bytearray(image(size=1024))
        self.assertEqual(flash.main(["flash", "standard"]), 0)
        self.assertEqual(self.usb.writes, [("reset",)])
        self.assertEqual(self.usb.reads, 16)


if __name__ == "__main__":
    unittest.main()
