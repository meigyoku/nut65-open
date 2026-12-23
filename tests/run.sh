#!/bin/sh
# Run after tools/build.sh. Native C simulations only, no USB device access.
# The tests are independent: run them side by side, then print them in order.
set -eu
ulimit -c 0
cd "$(dirname "$0")/.."
. tools/env.sh
if [ "${1-}" = --sanitize ]; then
    export CFLAGS="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all"
    echo "Clang ASan + UBSan"
elif [ "$#" -gt 0 ]; then
    echo "Usage: sh tests/run.sh [--sanitize]" >&2
    exit 1
fi
tests="fixed_nkro firmware_test usb_test v6_keys v6_power_test v6_core v6_usb_test v6_rgb v7_clock v7_wake v8_boot_power v11_module v11_wake v11_idle v11_radio v12_flash v12_nkro v12_keys v12_lights v12_radio v13_storage v13_radio"
logs=$(mktemp -d)
trap 'rm -rf "$logs"' EXIT
export logs
printf '%s\n' $tests | xargs -P 5 -I{} sh -c '
    if python3 -B "tests/{}.py" >"$logs/{}" 2>&1; then :; else touch "$logs/{}.failed"; fi'
failed=0
for test in $tests; do
    echo "== $test =="
    cat "$logs/$test"
    if [ -e "$logs/$test.failed" ]; then echo "FAILED: $test"; failed=1; fi
done
[ "$failed" = 0 ]
echo "All firmware tests passed"
