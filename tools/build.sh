#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
. tools/env.sh
python3 -B tools/prepare.py
cd build/qmk
for board in nut65 nut65cu; do
    make -rR -j6 -f builddefs/build_keyboard.mk SKIP_GIT=yes SKIP_VERSION=yes SILENT=false COLOR=false KEYBOARD="leku/$board" KEYMAP=default
    file="leku_${board}_default.bin"
    [ -s "$file" ] && [ "$(wc -c < "$file")" -le 131072 ] || exit 1
    cp "$file" "../$board.bin"
done
python3 -B ../../tests/check_artifacts.py
cd ..
wc -c nut65.bin nut65cu.bin
shasum -a 256 nut65.bin nut65cu.bin > SHA256SUMS
cat SHA256SUMS
