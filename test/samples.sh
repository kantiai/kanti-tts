#!/bin/sh
# Builds the engine with any compiler, in several ways, and checks the 50 sentences sample for sample.
#   CC="gcc" sh test/samples.sh
# FLAGS    more options for every build
# SPEAK    the builds that speak, one per line; BUILD: the ones that only have to compile
# RUN      a program in front of ours, such as qemu-riscv64
# FAST     1: the fast paths must be in, 0: they must not
set -eu
cd "$(dirname "$0")/.."
CC=${CC:-cc}; FLAGS=${FLAGS:-}; RUN=${RUN:-}; FAST=${FAST:-1}; BUILD=${BUILD:-}
SPEAK=${SPEAK--O3 -std=c99
-O3 -std=c99 -DKT_FAST_BASE
-O3 -std=c99 -DKT_NO_FAST
-O3 -march=native
-O2
-Os
-O1
-O0}
dir=$(mktemp -d); trap 'rm -rf "$dir"' EXIT
$CC --version > "$dir/version"; head -n 1 "$dir/version"
$CC $FLAGS -O3 -Iengine '-DKT_WEIGHTS="kt_weights.h"' -E -dM engine/kt.c > "$dir/macros"
has=0; if grep -q '^#define KT_FAST' "$dir/macros"; then has=1; fi
[ "$has" = "$FAST" ] || { echo "WRONG: fast paths $has, expected $FAST"; exit 1; }
build() { $CC $FLAGS "$@" -ffp-contract=off -Iengine '-DKT_WEIGHTS="kt_weights.h"' kanti.c engine/kt.c engine/g2p.c -o "$dir/kanti.exe" -lm; }
tr -d '\r' < test/expected.txt > "$dir/want"
echo "$SPEAK" | while read -r how; do
    [ -n "$how" ] || continue
    case $how in *-march=native*) $CC $FLAGS $how -E -x c /dev/null > /dev/null 2>&1 || { echo "this compiler does not know -march=native"; continue; } ;; esac
    build $how
    $RUN "$dir/kanti.exe" --lines "$PWD/test/sentences.txt" | tr -d '\r' > "$dir/got"
    cmp "$dir/got" "$dir/want"; echo "50 of 50 sentences match, sample for sample: $how"
done
echo "$BUILD" | while read -r how; do
    [ -n "$how" ] || continue
    build $how; echo "builds: $how"
done
