#!/usr/bin/env bash
# Build the shared plugin with one splash, owned by the A3000 child.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
app="$(cd "$here/.." && pwd)"
top="$(cd "$app/../.." && pwd)"
export ELITE_VERSION=bbc-auto-20261215
: "${PICO_SDK_PATH:?Set PICO_SDK_PATH to Pico SDK 2.2.0}"
export LC_ALL=C
OUT="$app/build/trio"
mkdir -p "$OUT/reader"
CPU="-mcpu=cortex-m33 -mthumb -march=armv8-m.main+fp+dsp -mfloat-abi=softfp"
OBJS=
. "$app/sdk-math.sh"
flags="$CPU -Os -fwrapv -ffreestanding -fstack-usage -fcallgraph-info=su -DAPP_LOADED=1 -ffunction-sections -fdata-sections"
arm-none-eabi-gcc $flags -DR39W_FLIGHT_TEST -I"$here/api" -include "$here/abi.h" -DARC_SPLASH \
    -c "$here/pilot.c" -o "$OUT/pilot.o"
arm-none-eabi-gcc $flags -c "$top/cplayer/wsp_pilot.c" -o "$OUT/wsp_pilot.o"
arm-none-eabi-gcc $flags -I"$here/api" -c "$top/presto/elite_splash.c" -o "$OUT/splash.o"
b="$OUT/arc-child"
arm-none-eabi-gcc $CPU -nostdlib -nostartfiles -Wl,--gc-sections -T "$here/xip.ld" -Wl,-Map,"$b.map" $WRAP \
    -Wl,--defsym=APP_SLOT_XIP=0x10ea8000,--defsym=APP_RAM_BASE=0x11740000,--defsym=APP_RAM_SIZE=0x40000 \
    "$OUT/pilot.o" "$OUT/wsp_pilot.o" "$OUT/splash.o" "$OUT"/sdk_*.o -lm -lc -lgcc -o "$b.elf"
arm-none-eabi-objcopy -O binary "$b.elf" "$b.raw"
cp "$here"/reader/* "$OUT/reader/"
(
    cd "$OUT/reader"
    python3 icons.py
    arm-none-eabi-gcc -marm -march=armv4 -mabi=apcs-gnu -ffreestanding -fno-builtin -nostdlib \
        -Os -Ttext=0x8000 -Wl,-N start.s reader.c -o app.elf
    arm-none-eabi-objcopy -O binary app.elf Reader
    python3 embed.py ../arc-child.raw
)
python3 "$app/pack.py" "$b.raw" - "$b.bin"
bash "$app/dual/build.sh" --trio "$b.elf"
python3 "$here/trio.py" "$OUT/bbc/bbc-prefix.raw" "$b.bin" "$OUT/elite-agent.bin" "$@"
printf 'Install %s/elite-agent.bin through the web panel.\n' "$OUT"
