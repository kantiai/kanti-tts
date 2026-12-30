#!/bin/sh
# Compare prices with their spoken forms on both sides of the $1,000 boundary.
set -eu
dir=$(mktemp -d)
trap 'rm -f "$dir/price.wav" "$dir/words.wav"; rmdir "$dir"' EXIT

check() {
    ./kanti "The total is $1." "$dir/price.wav" >/dev/null
    ./kanti "The total is $2." "$dir/words.wav" >/dev/null
    cmp "$dir/price.wav" "$dir/words.wav" || { echo "Mismatch for $1" >&2; exit 1; }
}

check '$1,000.01' 'one thousand dollars and one cent'
check '$1000.00' 'one thousand dollars'
check '$999.01' 'nine hundred ninety nine dollars and one cent'
check '€2.01' 'two euros and one cent'
check '£1.01' 'one pound and one penny'
check '£2.50' 'two pounds and fifty pence'
check '$2.01 million' 'two point zero one million dollars'
