# Build and check V9 RC1

## Source layout

The small Git repository contains custom source, ordered patches, Studio, two manual sources, the flasher and tests. Generated files belong in `build/` and `output/`. Keep local checkouts, toolchains and user backups out of commits. Use **NUT65-Open-V9-rc1.1-source.zip** for an offline source snapshot. Extract the whole archive including the hidden `.upstream/` directory. It includes the selected WB32 source trees and individual licenses. Compilers and Python/Node runtimes are external.

The build host used for this candidate is macOS arm64 with Git, Xcode command line tools, GNU Make 3.81, Python 3.12, QMK CLI 1.2.0, milc 2.1.0 and [Arm GNU Toolchain 13.3.Rel1](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads/13-3-rel1). Put the bare-metal `arm-none-eabi` executables on PATH. Use a checkout path without spaces. Windows users can flash the same prebuilt images from [PowerShell](../flash/FLASH.md). The firmware build scripts target a POSIX host.

## Prepare a checkout

Run from the repository root. For a Git checkout the first command fetches the two locked sources and five submodules. It validates existing sources and the Git-free release snapshot without updating them. A fresh virtual environment is optional if these packages are already installed.

```sh
python3 -B tools/upstream.py
python3 -m venv .venv
. .venv/bin/activate
python3 -m pip install -r tools/requirements.txt
sh tools/build.sh
```

[tools/upstream.py](../tools/upstream.py) pins Hangsheng `3164abd3`, Colorfulshadow `a3a02cc1` and the QMK gitlinks for ChibiOS, ChibiOS-Contrib, LUFA, printf and V-USB. [prepare.py](../tools/prepare.py) applies the patches in order, ending with [open.patch](../firmware/open.patch). It regenerates both keyboard trees and the VIA JSONs. Local logic lives in [firmware](../firmware). `SKIP_VERSION=yes` removes the generated version timestamp. The build checks linked ARM instructions, VID/PID, version replies, 1 ms USB descriptors, all 450 default keycodes, SPI control and heap headroom. Inspect `build/SHA256SUMS`, `build/nut65.bin` and `build/nut65cu.bin`.

## Run checks

```sh
sh tests/run.sh
sh tests/run.sh --sanitize
python3 -B tests/compare.py
cmp docs/debounce.csv build/debounce.csv
python3 -B tests/test_flash.py
python3 -I -B tests/test_doctor.py
python3 -I -B tests/test_release.py
node tests/keycodes.cjs
node tests/macros.cjs
```

The host simulations use real prepared functions and mocked hardware. Test names such as v6 and v8 identify the generation that introduced a regression test. All run against the current tree. The optional [Mac probe](../tools/nut65_probe.c) is separate from automated checks. It only reads V9 settings and mapping information. It does not access macro contents or change a device.

## Studio, manuals and packaging

The reference environment uses Node 24, Playwright 1.62.1, desktop Chrome, and system fonts including Simplified Chinese. Make `require('playwright')` resolvable. For a fresh setup install the matching Playwright runtime separately, for example with `npm install --no-save --no-package-lock --prefix build/browser playwright@1.62.1` and `export NODE_PATH="$PWD/build/browser/node_modules"`. Set `CHROME` to the executable if it is outside the standard macOS location. Browser tests use simulated WebHID only.

```sh
node tools/print_manual.cjs
python3 -B tools/pack_driver.py
python3 -B tests/check.py
node tests/v5-studio.cjs
node tests/via-studio.cjs
node tests/studio.cjs
node tests/open-studio.cjs
python3 -B tools/package.py
node tests/pages.cjs
(cd output && shasum -a 256 -c SHA256SUMS)
```

After setup, `sh tools/verify.sh` runs the full build and release sequence. Packaging compares the embedded PDFs and VIA definitions byte for byte, validates both archives and runs both offline image checks after extraction. ZIP timestamps and PDF metadata can vary. For repeatability compare the two ARM binaries, not container timestamps.

The [Nocturne artwork](nocturne.png) uses the same physical layout as the English manual. Run `node tools/cover.cjs` to render it. The Studio screenshots come from `build/driver/en-1440.png` and `build/driver/desktop.png` after browser tests.

Publish the user and source ZIPs, standalone Studio, both PDF guides and SHA256SUMS from the top level of `output/`. The standalone files match the contents of the user ZIP. Use the [bilingual release notes](RELEASE.md). Keep the RC label until the [hardware acceptance tests](COMPARISON.md) have been run. The Host checks workflow runs tests and mocks on pushes and pull requests. It never publishes or flashes hardware.

## Guided setup and release pins

V9 RC1.1 is a packaging revision. Its firmware, USB updater, Studio, VIA files and manuals match the original V9 RC1 bytes. Use the original Studio and PDF artifacts when reproducing this revision. Reprinting a PDF can change its metadata and therefore the embedded HTML and archive hashes.

Both ZIPs include the root instructions, doctor and English and Chinese setup guides. Only the source tree carries the downloader. It contains the reviewed user ZIP digest and its inner SHA256SUMS digest. For a new release, update the tag, file list, links and package names. Review the user ZIP first. Set both pins from that exact final ZIP, then generate the corresponding source archive. Never infer the pins from a network response at download time. Keep the release assets and tags immutable. A local rebuild with different bytes must fail the public downloader’s check.

## Studio on GitHub Pages

[Publish verified Studio](../.github/workflows/pages.yml) is a manual workflow restricted to this repository’s main branch. It fetches the public RC1 HTML directly, compares its embedded workflow SHA-256 and uploads only site/index.html. It does not publish the repository or run a build from a pull request. Only the deployment job gets Pages write access. Keep HTTPS enabled and review any other content served on the same origin.

For an update, review the intended HTML and its checksum, change both constants in the workflow and run the local tests. Dispatch from main after CI passes. Compare the HTTPS response byte for byte and run `node tests/pages.cjs --live` with matching release assets under output/. To roll back, restore the previous approved URL and digest, review and dispatch again. Never point Pages at a moving latest release.
