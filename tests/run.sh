#!/bin/sh
# Run after tools/build.sh. Native C simulations only, no USB device access.
set -eu
cd "$(dirname "$0")/.."
. tools/env.sh
if [ "${1-}" = --sanitize ]; then
    export CFLAGS="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all"
    echo "Clang ASan + UBSan"
elif [ "$#" -gt 0 ]; then
    echo "Usage: sh tests/run.sh [--sanitize]" >&2
    exit 1
fi
for test in fixed_nkro firmware_test usb_test v6_keys v6_power_test v6_core v6_usb_test v6_rgb v7_clock v7_wake v8_boot_power; do
    echo "== $test =="
    python3 -B "tests/$test.py"
done
