#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""NUT65 Open diagnostics. Default mode never enumerates USB devices.

Only --dfu opens one matching DFU interface. No HID events, flash commands,
directory scans, permission changes, package installation, or downloads.
"""
from contextlib import ExitStack
import ctypes as c
from pathlib import Path
import platform
import struct
import subprocess
import sys


class Stop(Exception):
    """Diagnostic could not confirm a prerequisite."""


def check_host():
    arch = platform.machine().lower()
    bits = c.sizeof(c.c_void_p) * 8
    if sys.version_info[:2] < (3, 11) or bits != 64:
        raise Stop("Use 64-bit Python 3.11 or later.")
    if sys.platform == "darwin" and arch in ("arm64", "x86_64"):
        host = "macOS"
    elif sys.platform == "win32" and arch in ("amd64", "x86_64"):
        host = "Windows"
    else:
        raise Stop("Supported hosts are macOS arm64/x86_64 and Windows x64.")
    print(f"HOST={host} ARCH={arch} PYTHON={sys.version_info.major}.{sys.version_info.minor}")


def load_usb():
    # Match the updater's search order exactly. Never execute a local flash.py.
    if sys.platform == "darwin":
        paths = [Path(p) / "opt/libusb/lib/libusb-1.0.dylib" for p in ("/opt/homebrew", "/usr/local")]
        load = c.CDLL
    else:
        paths = [Path("C:/msys64/ucrt64/bin/libusb-1.0.dll")]
        load = c.WinDLL
    library = next((p for p in paths if p.is_file()), None)
    if not library:
        raise Stop("libusb missing. Follow the host setup in FLASH.md or FLASH.zh-CN.md.")
    try:
        usb = load(str(library))
    except OSError:
        raise Stop("Cannot load libusb. Check its architecture and dependencies in FLASH.md.") from None

    ptr, number = c.c_void_p, c.c_int
    signatures = {
        "get_version": (c.POINTER(c.c_uint16),),
        "init_context": (number, c.POINTER(ptr), ptr, number),
        "exit": (None, ptr),
        "get_device_list": (c.c_ssize_t, ptr, c.POINTER(c.POINTER(ptr))),
        "free_device_list": (None, c.POINTER(ptr), number),
        "get_device_descriptor": (number, ptr, ptr),
        "open": (number, ptr, c.POINTER(ptr)),
        "close": (None, ptr),
        "get_string_descriptor_ascii": (number, ptr, c.c_ubyte, ptr, number),
        "claim_interface": (number, ptr, number),
        "release_interface": (number, ptr, number),
    }
    for name, (result, *args) in signatures.items():
        func = getattr(usb, "libusb_" + name, None)
        if func is None:
            raise Stop("Missing libusb symbol. Use libusb 1.0.27 or later.")
        func.restype, func.argtypes = result, args
    # Check the updater's last dependency by name only. Never issue transfers.
    if not hasattr(usb, "libusb_bulk_transfer"):
        raise Stop("Incomplete libusb runtime.")
    # The version structure begins with uint16_t major, minor and micro.
    version = usb.libusb_get_version()
    if not version or tuple(version[:3]) < (1, 0, 27):
        raise Stop("Use libusb 1.0.27 or later.")
    print("LIBUSB=" + ".".join(map(str, version[:3])))
    return usb


def check_winusb():
    # Ask the local PnP manager for current devices, excluding stale entries.
    # No shell, user profile, user input, device path or serial in the output.
    system = c.create_unicode_buffer(32768)
    if not 0 < c.windll.kernel32.GetSystemDirectoryW(system, len(system)) < len(system):
        raise Stop("Could not locate Windows PowerShell.")
    exe = Path(system.value) / "WindowsPowerShell/v1.0/powershell.exe"
    script = r"""
$ErrorActionPreference = 'Stop'
$env:PSModulePath = "$PSHOME\Modules"
$devices = @(Get-PnpDevice -PresentOnly | Where-Object { $_.InstanceId -like 'USB\VID_342D&PID_DFA0\*' })
if ($devices.Count -ne 1) { exit 2 }
if ($devices[0].Service -ne 'WinUSB' -or $devices[0].Status -ne 'OK') { exit 3 }
exit 0
"""
    result = subprocess.run([str(exe), "-NoProfile", "-NonInteractive", "-Command", script],
                            stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                            stderr=subprocess.DEVNULL, timeout=20)
    if result.returncode == 2:
        raise Stop("Windows must see exactly one connected 342D:DFA0 device.")
    if result.returncode == 3:
        raise Stop("Check WinUSB for 342D:DFA0 in FLASH.md. Leave HID drivers unchanged.")
    if result.returncode:
        raise Stop("Could not verify the active Windows DFU driver.")
    print("DFU_DRIVER=WinUSB")


def checked(value, action):
    if value < 0:
        raise Stop(f"USB {action} failed ({value}). Check driver and close other USB tools.")
    return value


def check_dfu(usb):
    if sys.platform == "win32":
        check_winusb()
    ctx, handle = c.c_void_p(), c.c_void_p()
    devices = c.POINTER(c.c_void_p)()
    with ExitStack() as cleanup:
        checked(usb.libusb_init_context(c.byref(ctx), None, 0), "initialization")
        cleanup.callback(usb.libusb_exit, ctx)
        n = checked(usb.libusb_get_device_list(ctx, c.byref(devices)), "enumeration")
        cleanup.callback(usb.libusb_free_device_list, devices, 1)
        targets = []
        for i in range(n):
            desc = c.create_string_buffer(18)
            checked(usb.libusb_get_device_descriptor(devices[i], desc), "descriptor read")
            vid, pid = struct.unpack_from("=HH", desc, 8)
            if vid != 0x342D:
                continue
            if pid in (0xE51A, 0xE545):
                raise Stop("Keyboard or receiver still present. Isolate a single wired DFU board.")
            if pid == 0xDFA0:
                if desc.raw[7] not in (8, 16, 32, 64):
                    raise Stop("Unexpected DFU packet size.")
                targets.append(devices[i])
        if len(targets) != 1:
            raise Stop(f"Expected one 342D:DFA0 device. Found {len(targets)}.")
        checked(usb.libusb_open(targets[0], c.byref(handle)), "open")
        cleanup.callback(usb.libusb_close, handle)
        for index, expected in enumerate((b"Westberry Tech.", b"WB Device in DFU Mode"), 1):
            buf = c.create_string_buffer(256)
            count = checked(usb.libusb_get_string_descriptor_ascii(handle, index, buf, 256), "DFU name")
            if buf.raw[:count] != expected:
                raise Stop("Unexpected DFU descriptor.")
        checked(usb.libusb_claim_interface(handle, 0), "interface claim")
        checked(usb.libusb_release_interface(handle, 0), "interface release")
    print("DFU=342D:DFA0 COUNT=1 INTERFACE=accessible")


def main(argv=None):
    args = sys.argv[1:] if argv is None else argv
    try:
        if args not in ([], ["--dfu"]):
            raise Stop("Usage: doctor.py [--dfu]. Only use --dfu after entering wired DFU.")
        print("STAGE=DFU" if args else "STAGE=HOST")
        print("Read-only. No PCB identification, image verification or write authorization.")
        check_host()
        usb = load_usb()
        if args:
            check_dfu(usb)
        else:
            print("USB=not_checked DRIVER=not_checked")
    except Stop as error:
        print(error)
    except (OSError, subprocess.SubprocessError, c.ArgumentError, KeyboardInterrupt):
        print("Diagnostic unavailable or interrupted. Check the local setup guide.")
    else:
        print("RESULT=PASS")
        return 0
    print("RESULT=STOP")
    return 1


if __name__ == "__main__":
    sys.exit(main())
