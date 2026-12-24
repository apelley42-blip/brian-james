#!/bin/sh
# Builds and runs every host test of the standalone with gcc. Device-only sources are left out:
# main_fm1.c, topo_fm1_audio.c, topo_fm1_start.c and topo_fm1_timer.c need the FM-1 BSP.
# test_topo_fast_exp includes topo_voices.c itself, so that test is built without it.
set -u
cd "$(dirname "$0")/.."
S=firmware/src
# fastmath.h comes from fm1-base (include/): set FASTMATH_DIR to that folder
FM_INC=${FASTMATH_DIR:?set FASTMATH_DIR to the fm1-base include folder (it holds fastmath.h)}
OUT=${TMPDIR:-/tmp}/topo-host-tests
mkdir -p "$OUT"
HOST=$(ls $S/*.c | grep -v -E 'main_fm1|topo_fm1_audio|topo_fm1_start|topo_fm1_timer')
pass=0; fail=0
for t in tests/test_*.c; do
    n=$(basename "$t" .c)
    if [ "$n" = test_topo_fast_exp ]; then
        SRCS=$(echo "$HOST" | grep -v topo_voices)
    else
        SRCS=$HOST
    fi
    if ! gcc -std=c11 -O1 -I$S -I"$FM_INC" $SRCS "$t" -lm -o "$OUT/$n" 2>"$OUT/$n.err"; then
        fail=$((fail + 1)); echo "BUILD FAIL $n: $(grep -m1 error "$OUT/$n.err")"; continue
    fi
    if timeout 120 "$OUT/$n" >"$OUT/$n.out" 2>&1; then
        pass=$((pass + 1)); echo "PASS $n"
    else
        fail=$((fail + 1)); echo "FAIL $n: $(tail -1 "$OUT/$n.out")"
    fi
done
echo "host tests: $pass passed, $fail failed"
[ "$fail" -eq 0 ]
