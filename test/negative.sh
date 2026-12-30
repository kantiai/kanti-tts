#!/bin/sh
# A missing minus reverses the sign of a spoken reading.
set -eu
dir=$(mktemp -d)
trap 'rm -f "$dir/words.wav" "$dir/number.wav"; rmdir "$dir"' EXIT

check() {
    ./kanti "$1" "$dir/words.wav" >/dev/null
    shift
    for text in "$@"; do
        ./kanti "$text" "$dir/number.wav" >/dev/null
        cmp "$dir/words.wav" "$dir/number.wav" || { echo "Mismatch for $text" >&2; exit 1; }
    done
}

# U+2212 (minus sign), ASCII hyphen-minus, and an en dash in a range.
check "It is minus five degrees Celsius." "It is −5°C." "It is -5°C."
check "Minus three degrees Fahrenheit." "−3°F."
check "The temperature is minus twelve point five degrees Celsius." \
    "The temperature is (-12.5°C)." "The temperature is (−12.5°C)."
check "The limit is five to ten kilograms." "The limit is 5-10 kg." "The limit is 5–10 kg."
