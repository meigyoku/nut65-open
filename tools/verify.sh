#!/bin/sh
# Rebuild and check the full release without a keyboard.
set -eu
cd "$(dirname "$0")/.."
. tools/env.sh
sh tools/build.sh
sh tests/run.sh
sh tests/run.sh --sanitize
python3 -B tests/compare.py
cmp docs/debounce.csv build/debounce.csv
python3 -B tests/test_flash.py
python3 -I -B tests/test_doctor.py
python3 -I -B tests/test_release.py
node tests/keycodes.cjs
node tests/macros.cjs
node tools/print_manual.cjs
python3 -B tools/pack_driver.py
python3 -B tests/check.py
node tests/v5-studio.cjs
node tests/via-studio.cjs
node tests/studio.cjs
node tests/open-studio.cjs
node tests/page-studio.cjs
python3 -B tools/package.py
node tests/pages.cjs
