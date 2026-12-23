#!/bin/sh
# Builds the standalone firmware image for the FM-1 from the repository's sources, with the FM-1 BSP and the
# pi32v2 toolchain. Stops before packaging: packaging needs the AC79 SDK files, and build.py checks their hashes.
#   FM1_BSP=/path/to/topo/firmware  TOOLCHAIN=$HOME/.jieli/toolchain/pi32v2  tools/build_device.sh
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
S="$ROOT/firmware/src"
BSP_FW=${FM1_BSP:?set FM1_BSP to a checkout of the Topo firmware folder (for bsp/ and app.ld)}
TC=${TOOLCHAIN:-$HOME/.jieli/toolchain/pi32v2}
OUT=${OUT:-$ROOT/build/device}
mkdir -p "$OUT"
CLANG="$TC/bin/clang"
LD="$TC/bin/ld"
CF="-target pi32v2 -Os -ffunction-sections -fno-builtin -Wall -Wno-unused-function"
INC="-I$S -I$BSP_FW/bsp/boards/fm1 -I$BSP_FW/bsp -I$BSP_FW/bsp/chip -I$TC/include"
HAL=$(dirname "$(find "$BSP_FW/bsp" -name crt0.S | head -1)")
# the BSP's chip helpers define the crash symbols in every unit that includes them: only the start-up unit defines them
for f in "$S"/*.c; do
    n=$(basename "$f" .c)
    def=0; [ "$n" = topo_fm1_start ] && def=1
    "$CLANG" $CF $INC -DFM1_IRQ_DEFS=$def -c "$f" -o "$OUT/$n.o"
done
"$CLANG" $CF $INC -c "$BSP_FW/bsp/chip/libc.c" -o "$OUT/bsp_libc.o"
for s in crt0 fm1_vec fm1_isr; do "$CLANG" -target pi32v2 -c "$HAL/$s.S" -o "$OUT/$s.o"; done
mine=$(ls "$OUT"/*.o | grep -v -E '/(crt0|fm1_vec|fm1_isr)\.o$')
"$LD" -T "$BSP_FW/app.ld" "$OUT/crt0.o" "$OUT/fm1_vec.o" "$OUT/fm1_isr.o" $mine -L"$TC/lib" -lm -lcompiler-rt -o "$OUT/felucca.elf"
"$TC/bin/objdump" -h "$OUT/felucca.elf" | grep -E '\.text|\.data|\.bss|\.pool'
echo "image: $OUT/felucca.elf (not packaged, not flashed)"
