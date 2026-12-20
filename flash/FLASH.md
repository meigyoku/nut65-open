# Flash NUT65 Open V9 RC1 over USB

[简体中文](FLASH.zh-CN.md)

**Release candidate.** The updater has passed simulated USB tests. A physical V9 update, recovery and subsequent operation still need verification on both models and both operating systems. Use a spare board with a known recovery path. Keep another keyboard or the on-screen keyboard available for confirmation.

The RC1.1 tools package contains the original Open V9 RC1 images. See `docs/AI-GUIDE.md` in the package for an offline host check and a separate optional interface check after manual DFU entry. Only you should start and confirm the write.

## 1. Identify the board and back up

| PCB | Argument | Application USB ID | Image in `firmware/` | Expected V9 ID |
| --- | --- | --- | --- | --- |
| Standard | `standard` | `342D:E51A` | `NUT65-Standard-E51A.bin` | `4E360109` |
| CU | `cu` | `342D:E545` | `NUT65-CU-E545.bin` | `4E360209` |

Both bootloaders identify as `342D:DFA0`. The installed application supplies its own USB ID. **Confirm the physical PCB independently.** Stop if the revision or model is uncertain.

- Save the current keymap, macros and settings privately with the matching configurator **before entering DFU**. The [public board implementation](https://github.com/hangshengkeji/qmk_firmware/blob/3164abd395cd9396c54d6a7df4a03af3db45b8e2/keyboards/leku/nut65/nut65.c#L987-L992) invalidates settings when entering DFU. First installation may initialize new defaults.
- Obtain a known-good application image, matching recovery tool and documented hardware bootloader entry for this exact PCB. Settings exports and VIA definitions cannot restore firmware. This updater keeps its reads in memory and saves no backup.
- Extract the entire **release package** from a trusted source. Open a terminal in the folder containing `flash.py`, `SHA256SUMS`, `firmware/` and `NUT65.html`. The manifest checks file integrity. Verify the package source separately.

## 2. Prepare the host and check the image offline

Use Python 3.11+ and [libusb](https://libusb.info/) 1.0.27+. No Python packages, compiler or external flashing CLI are needed. The examples below use Standard. For CU replace the final argument `standard` with `cu` in both commands. Run only the commands for your host and PCB.

### macOS

Use a native [Python](https://www.python.org/downloads/macos/) and [Homebrew libusb](https://formulae.brew.sh/formula/libusb) under `/opt/homebrew` or `/usr/local`.

```sh
brew install libusb
python3 -I -B flash.py check standard
```

### Windows x64

Install [64-bit Python](https://www.python.org/downloads/windows/) and [MSYS2](https://www.msys2.org/) at `C:\msys64`. In the **MSYS2 UCRT64** terminal install the [libusb runtime](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-libusb).

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-libusb
```

The updater looks for `C:\msys64\ucrt64\bin\libusb-1.0.dll`. In **PowerShell** in the extracted release folder run the offline check.

```powershell
py -3 -I -B flash.py check standard
```

For DFU, Windows needs [WinUSB for 342D:DFA0](https://github.com/qmk/qmk_firmware/blob/master/util/drivers.txt). If missing, use the [QMK Toolbox](https://github.com/qmk/qmk_toolbox) driver installer with Auto-Flash off, then close Toolbox. Leave keyboard and receiver HID drivers untouched.

The `check` command never opens USB. It verifies the chosen file's SHA-256, size, vector table, application model and V9 version response in the pinned ARM build. Continue only after `Offline check passed`.

## 3. Enter DFU and flash one board

1. Close Studio, VIA and other USB tools. Remove the receiver, other NUT65 boards and other DFU devices. Connect the target directly with a data cable. Keep the host awake and on reliable power.
2. On a supported custom default keymap, select USB with **Fn + T**. Hold **Fn**, then hold **right Shift**, tap **Esc**, then release. **Holding Fn + Esc alone resets settings.** With retail or remapped firmware, follow the installed firmware's documented DFU procedure. Do not assume holding Esc while connecting works.
3. Run the appropriate command in the same terminal.

| Host | Physical model | User-run command only |
| --- | --- | --- |
| macOS | Standard | `python3 -I -B flash.py flash standard` |
| macOS | CU | `python3 -I -B flash.py flash cu` |
| Windows PowerShell | Standard | `py -3 -I -B flash.py flash standard` |
| Windows PowerShell | CU | `py -3 -I -B flash.py flash cu` |

4. Review the image, PCB and reported USB ID. The tool requires a single WB32 DFU device, validates the chip and compares two full reads of the installed application. Type **`FLASH E51A`** for Standard or **`FLASH E545`** for CU only if all checks agree. Any other input cancels before writing.
5. Keep the cable connected. The tool updates only changed 256-byte pages starting at `0x08000000`, preserves the final page's unused bytes and verifies each write. It checks two complete flash readbacks including untouched bytes before requesting reset. It never disables protection, erases the entire chip or updates the receiver or radio.
6. After `Reset accepted`, wait for USB to reconnect. Open `NUT65.html` in desktop Chrome or Edge. Connect and check the version in device information against the table, then check keys and settings before restoring compatible data.

## If something goes wrong

- **Before writing** — Stop for protection, conflicting IDs, unstable reads, missing recovery material or an unknown image. Check the cable, DFU device count, driver and board. Never bypass a model or protection check.
- **During writing or verification** — Keep power connected and stay in DFU. Save the error. After identifying the cause, retry the same verified package only if the installed vectors and model still pass. A partial write can invalidate them. Use the board maker's recovery procedure and matching application image if validation fails. Seek manufacturer assistance if DFU is unavailable.
- **After verification** — A reset error can mean the device disconnected before acknowledging. Check USB enumeration and Studio first. If the board is still in DFU, use the documented reset procedure for that PCB. Never flash the other model or a full-chip dump.

The bundled [updater](flash.py) is an independent implementation of Westberry's [USB boot protocol v1.0, sections 4.2.1–4.2.5](https://github.com/WestberryTech/wb32-dfu-updater/tree/1.0.0/docs). The [vendor CLI](https://github.com/WestberryTech/wb32-dfu-updater/blob/1.0.0/src_common/dfufwdevice.c#L137-L208) may change read protection after a countdown. The bundled tool stops on that response.
