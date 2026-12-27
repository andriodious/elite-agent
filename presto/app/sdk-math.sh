# Sourced by the BBC and A3000 builds with CPU, OUT and OBJS set.
# the SDK's maths: compiled with its headers (a stub for the two a configured build would make)
WRAP=
if [ -n "$PICO_SDK_PATH" ]; then
    S=$PICO_SDK_PATH/src; mkdir -p "$OUT/gen/pico"
    printf '#define PICO_RP2350 1\n#define PICO_ON_DEVICE 1\n#define PICO_NO_HARDWARE 0\n' > "$OUT/gen/pico/config_autogen.h"
    printf '#define PICO_SDK_VERSION_STRING "app"\n' > "$OUT/gen/pico/version.h"
    SDKINC="-I$OUT/gen"
    for d in common/pico_base_headers rp2350/pico_platform rp2350/hardware_regs rp2_common/hardware_base \
             rp2_common/pico_platform_compiler rp2_common/pico_platform_sections rp2_common/pico_platform_panic \
             rp2_common/pico_platform_common rp2_common/hardware_dcp rp2_common/hardware_rcp rp2_common/pico_double \
             rp2_common/pico_float rp2350/hardware_structs rp2_common/pico_bootrom rp2350/boot_stage2 \
             common/boot_picobin_headers common/boot_picoboot_headers; do SDKINC="$SDKINC -I$S/$d/include"; done
    SDKINC="$SDKINC -I$S/boards/include"
    for f in pico_double/double_aeabi_dcp.S pico_double/double_conv_m33.S pico_double/double_sci_m33.S \
             pico_double/double_fma_dcp.S pico_double/double_math.c pico_float/float_sci_m33_vfp.S \
             pico_float/float_conv32_vfp.S pico_float/float_common_m33.S pico_float/float_math.c; do
        o="$OUT/sdk_$(basename "$f").o"
        [ "$o" -nt "$S/rp2_common/$f" ] || arm-none-eabi-gcc $CPU -O2 -ffunction-sections -DLIB_PICO_DOUBLE_PICO=1 \
            -DLIB_PICO_FLOAT_PICO=1 -DLIB_PICO_FLOAT_PICO_VFP=1 $SDKINC -c "$S/rp2_common/$f" -o "$o"
        OBJS="$OBJS $o"
    done
    for w in $(arm-none-eabi-nm "$OUT"/sdk_*.o | sed -n 's/.* T __wrap_//p' | sort -u); do WRAP="$WRAP -Wl,--wrap=$w"; done
else
    echo "no PICO_SDK_PATH: libgcc's and newlib's maths, much slower"
fi
