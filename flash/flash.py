#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""NUT65 Open v1.0. Offline image check and interactive WB32 USB update.

Independent implementation of Westberry's USB boot protocol v1.0, §4.2.1–5.
See FLASH.md for the protocol, reference CLI and tested scope.
"""
import argparse
from contextlib import contextmanager, ExitStack
import ctypes as c
from hashlib import sha256
from pathlib import Path
from struct import pack, unpack, unpack_from
import sys
from typing import NamedTuple

ROOT = Path(__file__).resolve().parent
BASE, PAGE, MAX_IMAGE = 0x08000000, 256, 128 * 1024


class Target(NamedTuple):
    filename: str
    pid: int
    model: int


TARGETS = {
    "standard": Target("NUT65-Standard-E51A.bin", 0xE51A, 1),
    "cu": Target("NUT65-CU-E545.bin", 0xE545, 2),
}


class Stop(Exception):
    """An unsafe condition or an unexpected device response."""


def validate_app(data, target, ram):
    stack, entry = unpack_from("<II", data)
    if (not 0x20000000 < stack <= 0x20000000 + ram or stack % 4
            or not BASE + 8 <= entry < BASE + len(data) or not entry & 1):
        raise Stop("Invalid application vectors.")
    # Descriptor offset need not be word-aligned. Reject conflicting models.
    ids = set()
    pos = data.find(b"\x12\x01")
    while 0 <= pos <= len(data) - 18:
        vid, pid = unpack_from("<HH", data, pos + 8)
        if vid == 0x342D and data[pos + 7] in (8, 16, 32, 64) and data[pos + 17]:
            ids.add(pid)
        pos = data.find(b"\x12\x01", pos + 1)
    if ids != {target.pid}:
        raise Stop(f"Missing or conflicting USB model. Expected 342D:{target.pid:04X}.")


def load_image(target):
    name = f"firmware/{target.filename}"
    for path in (ROOT / "SHA256SUMS", ROOT / "firmware", ROOT / name):
        if path.is_symlink():
            raise Stop(f"Unexpected symbolic link at {path}.")
    lines = (ROOT / "SHA256SUMS").read_text(encoding="utf-8").splitlines()
    digests = [line[:64] for line in lines if line[64:] == "  " + name]
    with (ROOT / name).open("rb") as stream:
        data = stream.read(MAX_IMAGE + 1)
    if not 512 <= len(data) <= MAX_IMAGE or digests != [sha256(data).hexdigest()]:
        raise Stop("Check the image size, SHA-256 and unique manifest entry.")
    validate_app(data, target, 256 * 1024)
    # Same pinned ARM build signature as tests/check_artifacts.py.
    signature = bytes.fromhex(f"4e23 a370 3623 e370 {target.model:02x}23 2371 0923 6371")
    if signature not in data:
        raise Stop("The expected v1.0 VIA version response was not found.")
    print(f"{name} | {len(data)} bytes | VIA 4E36{target.model:02X}09 | SHA-256 {digests[0]}")
    return data


def load_usb():
    # Use the documented package locations, never search the unpacked directory.
    if sys.platform == "darwin":
        paths = [Path(p) / "opt/libusb/lib/libusb-1.0.dylib" for p in ("/opt/homebrew", "/usr/local")]
        loader = c.CDLL
    elif sys.platform == "win32" and c.sizeof(c.c_void_p) == 8:
        paths = [Path("C:/msys64/ucrt64/bin/libusb-1.0.dll")]
        loader = c.WinDLL
    else:
        raise Stop("Use macOS or Windows x64 with 64-bit Python.")
    library = next((path for path in paths if path.is_file()), None)
    if library is None:
        raise Stop("libusb not found. Follow the setup steps in FLASH.md.")
    usb = loader(str(library))
    ptr, integer, byte = c.c_void_p, c.c_int, c.c_ubyte
    signatures = {
        "init_context": (integer, c.POINTER(ptr), ptr, integer),
        "exit": (None, ptr),
        "get_device_list": (c.c_ssize_t, ptr, c.POINTER(c.POINTER(ptr))),
        "free_device_list": (None, c.POINTER(ptr), integer),
        "get_device_descriptor": (integer, ptr, ptr),
        "open": (integer, ptr, c.POINTER(ptr)),
        "close": (None, ptr),
        "get_string_descriptor_ascii": (integer, ptr, byte, ptr, integer),
        "claim_interface": (integer, ptr, integer),
        "release_interface": (integer, ptr, integer),
        "bulk_transfer": (integer, ptr, byte, ptr, integer, c.POINTER(integer), c.c_uint),
    }
    for name, (result, *args) in signatures.items():
        function = getattr(usb, "libusb_" + name, None)
        if function is None:
            raise Stop("Incomplete libusb installation. See FLASH.md.")
        function.restype, function.argtypes = result, args
    return usb


def checked(result, action):
    if result < 0:
        raise Stop(f"libusb error {result} during {action}. See FLASH.md.")
    return result


@contextmanager
def open_dfu():
    usb = load_usb()
    context = c.c_void_p()
    devices = c.POINTER(c.c_void_p)()
    handle = c.c_void_p()
    with ExitStack() as cleanup:
        checked(usb.libusb_init_context(c.byref(context), None, 0), "initialization")
        cleanup.callback(usb.libusb_exit, context)
        count = checked(usb.libusb_get_device_list(context, c.byref(devices)), "enumeration")
        cleanup.callback(usb.libusb_free_device_list, devices, 1)
        found = []
        for i in range(count):
            desc = c.create_string_buffer(18)
            checked(usb.libusb_get_device_descriptor(devices[i], desc), "descriptor read")
            vid, pid = unpack_from("=HH", desc, 8)
            if vid != 0x342D:
                continue
            if pid in (0xE51A, 0xE545):
                raise Stop("Disconnect receivers and other NUT65 boards. Enter wired DFU.")
            if pid == 0xDFA0:
                found.append((devices[i], desc.raw[7]))
        if len(found) != 1:
            raise Stop(f"Expected one 342D:DFA0 device. Found {len(found)}.")
        device, packet_size = found[0]
        if packet_size not in (8, 16, 32, 64):
            raise Stop("Unexpected endpoint packet size.")
        checked(usb.libusb_open(device, c.byref(handle)), "opening WB32")
        cleanup.callback(usb.libusb_close, handle)
        for index, name in enumerate((b"Westberry Tech.", b"WB Device in DFU Mode"), 1):
            buf = c.create_string_buffer(256)
            n = checked(usb.libusb_get_string_descriptor_ascii(handle, index, buf, 256), "DFU name")
            if buf.raw[:n] != name:
                raise Stop("Unexpected DFU identification.")
        checked(usb.libusb_claim_interface(handle, 0), "claiming DFU interface")
        cleanup.callback(usb.libusb_release_interface, handle, 0)

        def bulk(ep, data, length):
            n = c.c_int()
            checked(usb.libusb_bulk_transfer(handle, ep, data, length, c.byref(n), 5000), "transfer")
            return n.value

        def command(request, expected=0):
            if bulk(0x01, request, len(request)) != len(request):
                raise Stop("Short USB write.")
            if len(request) % packet_size == 0 and bulk(0x01, None, 0) != 0:
                raise Stop("Bad USB packet terminator.")
            response = c.create_string_buffer(1024)
            n = bulk(0x81, response, 1024)
            raw = response.raw[:n]
            if n < 2 or raw[0] != request[0]:
                raise Stop("Short or unexpected WB32 reply.")
            if raw[1] == 0x1A:
                raise Stop("Read protection active. Protection unchanged.")
            if raw[1] or n != expected + 2:
                raise Stop(f"WB32 command 0x{request[0]:02X} returned status 0x{raw[1]:02X}, {n} bytes.")
            return raw[2:]

        yield command


def update(command, target, image):
    length, boot, chip, size, ram = unpack("<BBIII", command(b"\x01\x00", 14))
    if (length != 13 or chip & 0x3FFF != 0x2980 or size % PAGE
            or not len(image) <= size <= 256 * 1024 or not 0 < ram <= 256 * 1024):
        raise Stop("Unexpected WB32 chip or memory geometry.")
    validate_app(image, target, ram)
    print(f"WB32 boot {boot >> 4:X}.{boot & 15:X} | chip {chip:08X} | flash {size} | SRAM {ram}")

    def read(pos):
        return command(pack("<B3xIH", 0x72, BASE + pos, PAGE), PAGE)

    def snapshot():
        return b"".join(read(pos) for pos in range(0, size, PAGE))

    print("Checking two full reads of the installed application...", flush=True)
    before = snapshot()
    if before != snapshot():
        raise Stop("Unstable reads before flashing.")
    validate_app(before, target, ram)
    print(f"Installed application reports 342D:{target.pid:04X}. Confirm your physical PCB.")
    print("Have a compatible recovery image, a verified DFU entry method and a settings backup ready.")
    phrase = f"FLASH {target.pid:04X}"
    if input(f"Type {phrase} to replace the application and reset the board.\n> ") != phrase:
        raise Stop("Cancelled before writing.")

    # Keep all bytes beyond the new image, including the partial last page.
    # Only changed application pages are erased. Write the vector page last.
    expected = image + before[len(image):]
    print("Updating and verifying pages. Keep the cable connected.", flush=True)
    for pos in reversed(range(0, len(image), PAGE)):
        original = before[pos:pos + PAGE]
        page = expected[pos:pos + PAGE]
        if page == original:
            continue
        addr = BASE + pos
        if read(pos) != original:
            raise Stop(f"Contents changed at 0x{addr:08X}.")
        command(pack("<B3xII", 0x5E, addr, 1))
        command(pack("<B3xII", 0x6A, addr, PAGE) + page)
        if read(pos) != page:
            raise Stop(f"Page verification failed at 0x{addr:08X}.")
    if snapshot() != expected or snapshot() != expected:
        raise Stop("Full readback failed. Keep the board in DFU.")
    print("Two matching full readbacks. Requesting reset.", flush=True)
    command(pack("<B3xI", 0x83, 1000))
    print("Reset accepted. Verify the firmware version in NUT65.html.")


def main(args=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("check", "flash"))
    parser.add_argument("model", choices=TARGETS)
    options = parser.parse_args(args)
    target = TARGETS[options.model]
    try:
        image = load_image(target)
        if options.action == "check":
            print("Offline check passed. No USB access.")
            return 0
        if not sys.stdin.isatty():
            raise Stop("Flashing requires an interactive terminal.")
        with open_dfu() as command:
            update(command, target, image)
        return 0
    except (Stop, OSError, UnicodeError, EOFError, KeyboardInterrupt) as err:
        print(f"Stopped. {str(err) or 'Interrupted.'} See FLASH.md before retrying.", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
