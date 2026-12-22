#!/bin/bash
# Build the two linked images and one web-installable BBC package.
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
TOP="$(cd "$HERE/../../.." && pwd)"
OUT="$HERE/../build/dual"
mkdir -p "$OUT"
export ELITE_VERSION=${ELITE_VERSION:-bbc-auto-20261215}
export API_DIR="$TOP/presto/api"
# Keep protothread line numbers identical to the two tested source trees.
cp "$HERE/auto_start.h" "$OUT/"
for machine in master beeb; do
    target="$OUT/$machine"
    mkdir -p "$target/cplayer" "$target/presto"
    cp "$TOP"/cplayer/*.[ch] "$target/cplayer/"
    cp "$TOP/presto/elite_presto.c" "$TOP/presto/viewer.h" "$target/presto/"
    patchname=master
    if [ "$machine" = beeb ]; then patchname=model-b; fi
    (cd "$target" && patch -s -F 0 -p1 < "$HERE/$patchname.patch")
done
PAIR_MACHINE=master PAIR_OFFSET=4096 bash "$HERE/../build.sh" --out="$OUT/master"
size=$(wc -c < "$OUT/master/elite-agent.bin")
PAIR_MACHINE=beeb PAIR_OFFSET=$((4096 + (size + 4095) / 4096 * 4096)) \
    bash "$HERE/../build.sh" --out="$OUT/beeb"
python3 "$HERE/pair.py" "$OUT" "$ELITE_VERSION"
