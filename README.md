![Nocturne · NUT65 Open v1.2 for Standard and CU](docs/nocturne.png)

<p align="center">
  <b>English</b>　·　<a href="README.zh-CN.md">简体中文</a>　·　<a href="https://github.com/meigyoku/nut65-open/releases/tag/v1.2.1">Release notes</a>　·　<a href="docs/COMPARISON.md">Test results</a>　·　<a href="docs/BUILD.md">Build from source</a>
</p>

# NUT65 Open · Nocturne v1.2.1

**Nocturne** is open-source QMK firmware for the **Weikav NUT65 Standard and NUT65 CU**. Tune how your switches register, set separate wireless sleep timers and remap all five layers in your browser or one offline HTML file.

**[Launch Studio](https://meigyoku.github.io/nut65-open/#en)**　·　[AI-assisted setup](docs/AI-GUIDE.md)　·　[USB installation](flash/FLASH.md)

**[Download v1.2.1 package](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/NUT65-Open-v1.2.1.zip)**　·　[Offline Studio](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/NUT65.html)　·　[English guide (PDF)](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/NUT65-Open-en.pdf)　·　[中文手册 (PDF)](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/NUT65-Open-zh.pdf)

> [!IMPORTANT]
> **Before flashing** · Check the physical PCB, back up your settings and prepare a recovery image. Both models have passed host simulations. Physical flashing, recovery, radio and power checks are still pending. [USB installation guide](flash/FLASH.md)

## New in v1.2.1

**Only Studio changed. The firmware is identical to v1.2, so there is no need to flash again.** Full backups now save what is on the keyboard instead of the draft. Messages stay in view, the page no longer shifts under the pointer, and lost replies are requested again. Studio asks before closing with unapplied edits. Checked with simulated keyboards only. [Full list](https://github.com/meigyoku/nut65-open/releases/tag/v1.2.1)

## New in v1.2 firmware

- **Settings survive a power cut.** v1.1 could lock its settings storage for good if power failed while it was tidying saved settings. v1.2 checks a backup copy first and finishes the job at the next start.
- **First keys after a long break.** If the computer went to sleep before the keyboard, v1.1 dropped the keys that woke the link. v1.2 holds them for up to 8 seconds while it reconnects.
- **Wireless recovery.** Missed disconnect notices and failed channel changes are detected and retried. Tap the current channel shortcut to reconnect. Old key presses are discarded instead of typed late.
- **Keys and shortcuts.** Keys held while you start or stop light recording no longer stick. Cut, Copy, Paste and Find use ⌘ in Mac mode. Fn Lock leaves custom keys alone on both systems.
- **Wireless diagnostics.** Studio can read the channel, queue and retry counters. It never reads what you type.

Upgrading from v1.0 or v1.1 keeps valid settings, keymaps and macros. [What was tested, and known limits](docs/COMPARISON.md#v12-against-v11)

## Try Studio first

[Open Studio in desktop Chrome or Edge](https://meigyoku.github.io/nut65-open/#en). Preview all 67 keys without connecting. When you choose and authorize a supported keyboard, Studio reads its keymap, macros and settings into the browser. This build processes those locally. No sign-in is needed. The offline HTML is identical. Export drafts before switching languages, which reloads the page.

## AI-assisted setup

Unzip the release or download the repository and open the folder containing [AGENTS.md](AGENTS.md) in your assistant. From source, the helper can fetch and verify the pinned user package. See the [walkthrough and troubleshooting guide](docs/AI-GUIDE.md).

> Read AGENTS.md and the English guide. Take one step at a time. First decide whether I need configuration or installation. For installation, check the host first. Do not access USB without consent. Never start the write or type the confirmation for me.

![Studio in English showing the Windows Fn layer, Bluetooth slots and key library](docs/studio.png)

## What you can tune

| Feature | How it works |
| --- | --- |
| **N-key rollover** | NKRO stays on. If a USB host requests Boot protocol, reports temporarily use six ordinary key slots plus modifiers. Wireless rollover still needs hardware testing. |
| **Per-key debounce** | A second key never restarts the first key’s timer. Choose separate press and release thresholds for the whole keyboard from **0 to 8 ms in 0.1 ms steps**. Both default to 4 ms. |
| **Optional SOCD** | The last input wins independently for A/D and W/S. Hold A, press D, then release D to resume A. Off by default. |
| **2.4 GHz configuration** | Read the keymap and adjust settings through a compatible receiver. See [receiver support and test status](#receiver-support). |
| **Two-stage sleep** | Choose light sleep from 5–240 seconds and deep sleep from 1–30 minutes using presets, or disable either stage. Set 2.4 GHz and Bluetooth separately. Normal idle keeps the wireless channel selected. |
| **Automatic USB switching** | Connecting to a computer selects USB once it recognizes the keyboard. Unplug to return to the previous wireless device. Charging alone leaves wireless typing active. |
| **Lighting on demand** | Turn off RGB and exit music mode to cut LED and boost power between indicators. Hold **Fn + Space** to see the battery bar, even with RGB off. |
| **Windows and Mac** | The two systems remember Fn Lock independently. Map Spotlight, Mission Control, Globe and Dictation alongside ordinary shortcuts. |
| **Keymaps and backups** | Edit five layers and 32 macros sharing 2,382 bytes. Export a backup, review changes and apply. Studio reads the result back for verification. |

## Choose your board

| Model | LEDs | Application USB ID | Firmware ID | Image inside the package |
| --- | --- | --- | --- | --- |
| Standard | 71 key LEDs + 80 strip LEDs | `342D:E51A` | `4E36010D` | `NUT65-Standard-E51A.bin` |
| CU | 8 indicators + 80 strip LEDs | `342D:E545` | `4E36020D` | `NUT65-CU-E545.bin` |

**Never cross-flash.** Both bootloaders identify as `342D:DFA0`. Check the physical board before entering DFU. The updater writes only the keyboard’s main controller.

1. Save your existing keymap, macros and settings using the matching configurator **before entering DFU**. First installation can initialize storage. Keep backups private.
2. Extract the entire [release package](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/NUT65-Open-v1.2.1.zip). Follow the [macOS or Windows x64 guide](flash/FLASH.md) to check the image offline and flash over wired USB. A matching recovery image and a way back into DFU are essential.
3. Reconnect by cable. In Studio’s **Test** tab, check the firmware ID against the table. Verify key assignments and settings. Unsupported firmware may allow only limited key inspection.

## Receiver support

Press **Fn + R** with a paired 2.4 GHz receiver that exposes the VIA interface. In Studio click **Connect**, choose the receiver and verify the model. If the first read times out, reload and try **Read VIA**. Use USB if the receiver is unavailable. Firmware updates always require a data cable.

Receiver configuration depends on the receiver’s VIA interface. **Hardware verification is pending for both models.**

## Everyday shortcuts

**Fn + N** is available for your own shortcut on both Windows and Mac. Existing custom assignments still work. The three retired rollover actions act as disabled keys. Studio preserves original backup files and adapts the draft when you connect a keyboard running v1.1 or later. Installing Studio alone does not change the firmware on a keyboard.

| Shortcut | Action |
| --- | --- |
| **Fn + Q / W / E** · **Fn + R** · **Fn + T** | Bluetooth 1–3, 2.4 GHz, USB. Hold a wireless shortcut for three seconds to pair. |
| **Fn + M** · **Fn + right Alt position** | Hold M with Fn for three seconds to switch OS. Use the right Alt position with Fn to toggle Fn Lock. |
| **Fn + Space** | Hold to check the battery. Holding Fn alone changes layers. |
| **Fn + Esc** | **Holding for over five seconds erases settings.** Read the [DFU instructions](flash/FLASH.md) before installation. |

Light and deep sleep count from the last input. Defaults are 30 seconds and 10 minutes for 2.4 GHz, and 15 seconds and 15 minutes shared by all three Bluetooth slots.

## What we measured

- **Overlapping keys.** At 8 ms, the per-key filter kept both keystrokes in **128/128** synthetic traces. The supplier’s public QMK code and the tested Nut65CU revision each kept both in **92/128**. Single-key confirmation took 8 ms in all three. [Method, raw data and limits](docs/COMPARISON.md)
- **Keymap writes.** Studio groups up to 14 adjacent changes per request. In a [simulated write](tests/open-studio.cjs), it sent **33 write requests** for 450 changed positions. Editing a single position takes one write.

These checks measure debounce behavior and packet counts. End-to-end latency and battery life need physical measurements.

[Build and tests](docs/BUILD.md) · [Matching source archive](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/NUT65-Open-v1.2.1-source.zip) · [Checksums](https://github.com/meigyoku/nut65-open/releases/download/v1.2.1/SHA256SUMS) · [Licenses and credits](NOTICE.md) · [Report a problem](https://github.com/meigyoku/nut65-open/issues)
