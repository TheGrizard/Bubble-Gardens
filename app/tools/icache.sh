#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# How much of the first core's code is fetched from the flash again and again: the FM-1's instruction cache holds 32 KB, an instruction count
# doesn't show what falls out of it. The engine built with clang as the device's is (-O2), run under callgrind with a cache of that size:
# 32-byte lines missed a control step (0.73 ms) in engine_block_patch. v2.10: FIZZ 156-195, SWAMP 146, TEMPLE 131 (70-80 % on the device, no
# drops); DIMENSIONS, ENTITY 187-383 (89 %, drops). v2.11: 105-122 the lot. Usage: tools/icache.sh PERS:SEED ... (needs clang and valgrind)
cd "$(dirname "$0")" && t=$(mktemp -d)
clang -O2 -g -w -fno-vectorize -fno-slp-vectorize -fno-unroll-loops -ffp-contract=off -fno-asynchronous-unwind-tables -I.. -I../dsp -I../../base/include \
    -o "$t/r" render.c ../dsp/engine.c ../dsp/fx.c ../dsp/patch.c ../dsp/seq.c ../dsp/dsp_init.c -lm || exit 1
for x in "$@"; do
    PERS=${x%:*} ACT=60 valgrind --tool=callgrind --cache-sim=yes --I1=32768,8,32 --D1=32768,8,32 --LL=4194304,16,64 --callgrind-out-file="$t/o" "$t/r" "${x#*:}" 2 "$t/o.wav" >/dev/null 2>&1
    callgrind_annotate --inclusive=yes --show=Ir,I1mr --threshold=100 "$t/o" | python3 -c '
import re, sys
for l in sys.stdin:
    m = re.match(r"\s*([\d,]+) \([ \d.]+%\)\s+([\d,.]+)(?: \([ \d.]+%\))?\s+\S*?:(engine_block_patch)\b", l)
    if m: print(sys.argv[1], "%.0f M instructions a second, %.0f lines missed a step" % (int(m[1].replace(",", "")) / 2e6, int(re.sub(r"[,.]", "", m[2])) / 2 / 1378)); break' "$x"
done
rm -rf "$t"
