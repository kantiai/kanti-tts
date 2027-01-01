#!/bin/sh
# Short lines for the full build (web, Python, phones, desktop): everything in chip-lines.txt and what only this build can read.
# It speaks each line and its spelled out form (after the |). Both must give the same samples.
set -eu
dir=$(mktemp -d "${TMPDIR:-/tmp}/kanti-full.XXXXXX")
trap 'rm -f "$dir/l.txt" "$dir/a.txt" "$dir/b.txt" "$dir/a" "$dir/b"; rmdir "$dir"' EXIT
cat test/chip-lines.txt test/full-lines.txt > "$dir/l.txt"
cut -d'|' -f1 "$dir/l.txt" > "$dir/a.txt"
cut -d'|' -f2 "$dir/l.txt" > "$dir/b.txt"
./kanti --lines "$dir/a.txt" > "$dir/a"
./kanti --lines "$dir/b.txt" > "$dir/b"
n=$(wc -l < "$dir/l.txt" | tr -d ' ')
[ "$n" -gt 0 ] && [ "$(wc -l < "$dir/a" | tr -d ' ')" = "$n" ]
if ! cmp -s "$dir/a" "$dir/b"; then
    echo "The full build reads these lines wrong:" >&2
    paste -d'|' "$dir/a" "$dir/b" "$dir/l.txt" | awk -F'|' '$1 != $2 { print "  " $3 }' >&2
    exit 1
fi
echo "$n of $n short lines read right by the full build"
