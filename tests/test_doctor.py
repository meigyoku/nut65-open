# SPDX-License-Identifier: GPL-2.0-or-later
"""Isolated host tests. All platform, USB and Windows PnP calls are fakes."""
from contextlib import redirect_stdout
import ctypes as c
import importlib.util
from io import StringIO
from pathlib import Path
import struct
import subprocess
import sys
import unittest
from unittest.mock import Mock, patch

spec = importlib.util.spec_from_file_location("doctor", Path(__file__).resolve().parents[1] / "doctor.py")
doctor = importlib.util.module_from_spec(spec)
spec.loader.exec_module(doctor)


class DoctorTest(unittest.TestCase):
    def setUp(self):
        self.usb = Mock()
        self.usb.libusb_get_version.return_value = (c.c_uint16 * 4)(1, 0, 27, 0)
        self.load = Mock(return_value=self.usb)
        self.enterContext(patch.object(c, "CDLL", self.load))
        self.enterContext(patch.object(c, "WinDLL", self.load, create=True))
        self.enterContext(patch.object(sys, "platform", "darwin"))
        self.arch = self.enterContext(patch.object(doctor.platform, "machine", return_value="arm64"))
        self.file = self.enterContext(patch.object(Path, "is_file", return_value=True))
        self.powershell = self.enterContext(patch.object(subprocess, "run", return_value=Mock(returncode=0)))
        windll = self.enterContext(patch.object(c, "windll", create=True))
        def system_dir(buf, size):
            buf.value = "C:/Windows/System32"
            return len(buf.value)
        windll.kernel32.GetSystemDirectoryW.side_effect = system_dir
        self.usb.libusb_init_context.return_value = 0
        self.pids = [0xDFA0]

        def get_list(ctx, out):
            self.devs = (c.c_void_p * len(self.pids))(*range(1, len(self.pids) + 1))
            c.cast(out, c.POINTER(c.POINTER(c.c_void_p)))[0] = self.devs
            return len(self.pids)

        def descriptor(dev, buf):
            buf.raw = struct.pack("=7xBHH6x", 64, 0x342D, self.pids[dev - 1])
            return 0

        def get_string(handle, index, buf, size):
            self.assertIn(index, (1, 2))
            buf.value = self.names[index - 1]
            return len(buf.value)

        self.names = (b"Westberry Tech.", b"WB Device in DFU Mode")
        self.usb.libusb_get_device_list.side_effect = get_list
        self.usb.libusb_get_device_descriptor.side_effect = descriptor
        self.usb.libusb_open.return_value = 0
        self.usb.libusb_get_string_descriptor_ascii.side_effect = get_string
        self.usb.libusb_claim_interface.return_value = 0
        self.usb.libusb_release_interface.return_value = 0

    def invoke(self, *args, ok=False):
        output = StringIO()
        with redirect_stdout(output):
            result = doctor.main(list(args))
        self.assertEqual(result, 0 if ok else 1, output.getvalue())
        self.assertEqual(output.getvalue().splitlines()[-1], "RESULT=PASS" if ok else "RESULT=STOP")
        for call in self.usb.method_calls:
            self.assertIn(call[0], {
                "libusb_get_version", "libusb_init_context", "libusb_exit", "libusb_get_device_list",
                "libusb_free_device_list", "libusb_get_device_descriptor", "libusb_open", "libusb_close",
                "libusb_get_string_descriptor_ascii", "libusb_claim_interface", "libusb_release_interface",
            })
        return output.getvalue()

    def windows(self):
        sys.platform = "win32"
        self.arch.return_value = "AMD64"

    def test_host_only(self):
        for arch in ("arm64", "x86_64"):
            self.arch.return_value = arch
            self.assertIn("STAGE=HOST", self.invoke(ok=True))
        self.file.side_effect = lambda: not self.file.call_count % 2
        self.invoke(ok=True)
        self.load.assert_called_with(str(Path("/usr/local/opt/libusb/lib/libusb-1.0.dylib")))
        self.file.side_effect = None
        self.windows()
        self.assertIn("USB=not_checked", self.invoke(ok=True))
        self.load.assert_called_with(str(Path("C:/msys64/ucrt64/bin/libusb-1.0.dll")))
        self.usb.libusb_init_context.assert_not_called()
        self.powershell.assert_not_called()

    def test_host_errors_and_unrecognized_options_never_access_usb(self):
        for args in (("--df",), ("--dfu", "--dfu"), ("flash", "cu"), ("--dfu", "standard")):
            self.invoke(*args)
        self.windows()
        with patch.object(sys, "version_info", (3, 10)):
            self.invoke("--dfu")
        with patch.object(c, "sizeof", return_value=4):
            self.invoke("--dfu")
        self.arch.return_value = "ARM64"
        self.invoke("--dfu")
        sys.platform = "linux"
        self.invoke("--dfu")
        self.load.assert_not_called()
        self.powershell.assert_not_called()

    def test_library_errors(self):
        self.file.return_value = False
        self.invoke("--dfu")
        self.file.return_value = True
        self.load.side_effect = OSError("secret")
        self.assertNotIn("secret", self.invoke("--dfu"))
        self.load.side_effect = None
        for version in (None, (c.c_uint16 * 4)(1, 0, 26, 9)):
            self.usb.libusb_get_version.return_value = version
            self.invoke("--dfu")
        del self.usb.libusb_bulk_transfer
        self.assertIn("Incomplete", self.invoke("--dfu"))
        del self.usb.libusb_init_context
        self.assertIn("symbol", self.invoke("--dfu"))

    def test_dfu_only(self):
        self.assertIn("INTERFACE=accessible", self.invoke("--dfu", ok=True))
        self.usb.libusb_release_interface.assert_called_once()
        self.usb.libusb_close.assert_called_once()
        self.usb.libusb_exit.assert_called_once()
        self.powershell.assert_not_called()

    def test_no_match_multiple_and_conflicts(self):
        for pids in ([], [0xDFA0, 0xDFA0], [0xDFA0, 0xE545], [0xE51A, 0xDFA0]):
            self.pids = pids
            self.invoke("--dfu")
        self.usb.libusb_open.assert_not_called()
        self.assertEqual(self.usb.libusb_free_device_list.call_count, 4)
        self.assertEqual(self.usb.libusb_exit.call_count, 4)

    def test_descriptor_and_access_failures(self):
        self.names = (b"Westberry Tech.", b"private device name")
        self.assertNotIn("private", self.invoke("--dfu"))
        self.usb.libusb_claim_interface.assert_not_called()
        self.names = (b"Westberry Tech.", b"WB Device in DFU Mode")
        self.usb.libusb_open.return_value = -3
        self.invoke("--dfu")
        self.usb.libusb_open.return_value = 0
        self.usb.libusb_claim_interface.return_value = -6
        self.invoke("--dfu")
        self.usb.libusb_claim_interface.return_value = 0
        self.usb.libusb_release_interface.return_value = -4
        self.invoke("--dfu")
        self.assertEqual(self.usb.libusb_close.call_count, 3)
        self.assertEqual(self.usb.libusb_exit.call_count, 4)

    def test_windows_driver_required(self):
        self.windows()
        for code in (1, 2, 3):
            self.powershell.return_value.returncode = code
            self.invoke("--dfu")
        self.powershell.side_effect = subprocess.TimeoutExpired("hidden", 20)
        self.invoke("--dfu")
        self.usb.libusb_init_context.assert_not_called()
        self.powershell.side_effect = None
        self.powershell.return_value.returncode = 0
        self.assertIn("DFU_DRIVER=WinUSB", self.invoke("--dfu", ok=True))
        args = self.powershell.call_args.args[0]
        self.assertIn("-NoProfile", args)
        self.assertIn("-PresentOnly", args[-1])
        self.assertIn("VID_342D&PID_DFA0", args[-1])


if __name__ == "__main__":
    unittest.main()
