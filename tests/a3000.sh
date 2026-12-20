#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for test in equipment alignment basis chase roles tune preview; do
    cc -std=c11 -DR39W_FLIGHT_TEST -Ipresto/app/trio/api -O2 -fsanitize=undefined -fno-sanitize-recover=undefined "tests/a3000_$test.c" -o "$tmp/$test"
    "$tmp/$test"
done
