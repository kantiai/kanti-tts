#!/bin/sh
# The small build for microcontrollers (-DKT_CHIP) leaves out some reading rules, so "make test" does not cover it.
# Here it speaks each line of chip-lines.txt and its spelled out form (after the |). Both must give the same samples.
set -eu
dir=$(mktemp -d "${TMPDIR:-/tmp}/kanti-chip.XXXXXX")
trap 'rm -f "$dir/a.txt" "$dir/b.txt" "$dir/a" "$dir/b"; rmdir "$dir"' EXIT
cut -d'|' -f1 test/chip-lines.txt > "$dir/a.txt"
cut -d'|' -f2 test/chip-lines.txt > "$dir/b.txt"
./kanti-chip --lines "$dir/a.txt" > "$dir/a"
./kanti-chip --lines "$dir/b.txt" > "$dir/b"
n=$(wc -l < test/chip-lines.txt | tr -d ' ')
[ "$n" -gt 0 ] && [ "$(wc -l < "$dir/a" | tr -d ' ')" = "$n" ]
if ! cmp -s "$dir/a" "$dir/b"; then
    echo "The chip build reads these lines wrong:" >&2
    paste -d'|' "$dir/a" "$dir/b" test/chip-lines.txt | awk -F'|' '$1 != $2 { print "  " $3 }' >&2
    exit 1
fi
echo "$n of $n short lines read right by the chip build"
