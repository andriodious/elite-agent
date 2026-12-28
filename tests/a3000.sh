#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# Use the same compiled-in Interceptor as the device. No host weight files.
flags="-std=gnu11 -O2 -fsanitize=undefined -fno-sanitize-recover=undefined"
cc $flags -DAPP_LOADED=1 -c cplayer/wsp_pilot.c -o "$tmp/wsp.o"
for test in equipment alignment basis chase roles tune preview vector explorer chart flourish; do
    cc $flags -DR39W_FLIGHT_TEST -Ipresto/app/trio/api "tests/a3000_$test.c" "$tmp/wsp.o" -lm -o "$tmp/$test"
    "$tmp/$test"
done
