# Use NUT65 Open with an AI assistant

[简体中文](AI-GUIDE.zh-CN.md) · [Assistant instructions](../AGENTS.md) · [Online Studio](https://meigyoku.github.io/nut65-open/#en)

## I want to change a setting

Open **Studio** in desktop Chrome or Edge. To try the editor, choose your board and a layer without connecting. To use the keyboard, connect by data cable and select **Connect**. Grant access only to your keyboard. With a supported receiver, you can also try **Fn + R** for configuration. Use USB if the receiver does not respond.

Choose **Downloads → Keyboard snapshot → Full backup** before changing settings. Keep the backup private. Select **Input** for debounce or SOCD and **Sleep** for timers. Release all keys, review the draft and choose **Apply** yourself. Read back and check. If the firmware is unsupported, stop and use its matching configurator. No flashing is required to preview the editor.

## I want help installing firmware

Use the [official RC1.1 package](https://github.com/meigyoku/nut65-open/releases/tag/v9-rc1.1) or a trusted copy of the project. The firmware is unchanged from V9 RC1. If you already use Open V9 RC1, you do not need to reflash for these tools.

Verify any manually downloaded release ZIP (including a source ZIP) against the matching published checksum before extraction. Already in DFU or interrupted during an update? Keep power and the cable connected and read the stop conditions first.

Open the **extracted folder** containing AGENTS.md as the assistant's workspace. Do not give it your backups or unrestricted control of your computer. Paste this prompt even if your assistant usually discovers instructions automatically.

> Read the entire AGENTS.md in this folder. Help me with NUT65 Open in English, one step at a time. First identify the folder and check the host. Do not access USB, install anything or start a firmware write. Stop on any uncertainty. I will confirm the physical board, make a backup, enter DFU and perform the final write myself.

### Which folder did I download?

| What you see | What to do |
| --- | --- |
| Repository ZIP or source archive with `tools/get_release.py` | Run the host check in AGENTS.md. The download helper fetches a fixed release over HTTPS, checks a pinned SHA-256, verifies all files and leaves a new folder named `NUT65-Open-V9-rc1.1`. It never executes the downloaded files. Change to that folder. |
| Release ZIP with `flash.py` beside `NUT65.html` | Check the ZIP against SHA256SUMS from the same release before extraction. Use this folder directly. Skip the download helper. |
| Only Studio, loose BIN files or an older package | Use Studio for configuration. For guided installation, get the complete RC1.1 package. Do not combine folders. |

For a manual download, compare all 64 hex digits for **NUT65-Open-V9-rc1.1.zip** with the [published checksums](https://github.com/meigyoku/nut65-open/releases/download/v9-rc1.1/SHA256SUMS). On macOS use `shasum -a 256 NUT65-Open-V9-rc1.1.zip`. In Windows PowerShell use `Get-FileHash .\NUT65-Open-V9-rc1.1.zip -Algorithm SHA256`. If the helper cannot get online, place that exact ZIP beside AGENTS.md in the source folder and rerun the source-only check. It checks the ZIP before extracting and refuses to replace a mismatched directory.

### What the checks mean

1. **Host** checks 64-bit Python 3.11+, OS, architecture and libusb 1.0.27+. It does not look for USB devices. For missing software see section 2 of `flash/FLASH.md` in source or `FLASH.md` in the user package.
2. **Image** checks one local image and the manifest. Choose the PCB by physical model. Standard expects `4E360109`, CU expects `4E360209`. In DFU both are `342D:DFA0`.
3. **Before DFU**, confirm a private backup, a compatible recovery image, recovery tool and known hardware entry method. Keep another keyboard or on-screen input ready. Close Studio and VIA and remove the receiver. Entering DFU can clear settings. Use the installed firmware's instructions. Holding Fn + Esc alone can reset settings.
4. **DFU** is optional for manual installation and required for this guided flow. After you enter DFU and authorize it, the diagnostic briefly claims and releases one interface. It checks WinUSB on Windows. No flash commands are sent.
5. **Write** only after all checks pass and you decide to proceed. Follow your row in section 3 of `FLASH.md` in your own interactive terminal. You type the confirmation. The assistant must never supply it. After two matching readbacks, reconnect over USB and verify the expected ID in **Test**, then check typing and settings.

## When to stop

| Symptom | Next safe action |
| --- | --- |
| No Chrome/Edge permission or more than one interface | Close other tools. Use one wired board. Select the correct device yourself. |
| Missing Python, library, WinUSB or inaccessible interface | Stop at the failed check. Use only section 2 for your OS. Never replace the keyboard HID driver. |
| Wrong package, checksum, multiple boards, protected device, mismatch or uncertain PCB | Stop. Recheck the official package and physical model. Do not override a check or try another model. |
| Write interrupted or verification failed | Keep the data cable and power connected. Stay in DFU. Consult the recovery section of FLASH.md and the board maker before any further action. |
| Reset response missing | Check whether USB already reconnected. Do not write again automatically. |

The assistant may see the stage, OS, model and a redacted error. Keep your macros, backup files and private identifiers off chat and issue trackers.
