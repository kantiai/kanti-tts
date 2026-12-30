#!/bin/sh
# A line sounds the same with and without its full stop, and ends in 56 ms of silence after any mark.
set -eu
dir=$(mktemp -d)
trap 'rm -f "$dir/stop.wav" "$dir/none.wav"; rmdir "$dir"' EXIT

check() {
    ./kanti "$1" "$dir/stop.wav" >/dev/null
    shift
    for text in "$@"; do
        ./kanti "$text" "$dir/none.wav" >/dev/null
        cmp "$dir/stop.wav" "$dir/none.wav" || { echo "Mismatch for $text" >&2; exit 1; }
    done
    [ "$(tail -c 2688 "$dir/stop.wav" | tr -d '\000' | wc -c)" -eq 0 ] || { echo "Noise after: $text" >&2; exit 1; }
}

check "Your coffee is ready." "Your coffee is ready" " Your coffee is ready "
check "Is it late?" "Is it late? "
check "Hello!" '"Hello!"'
check "First the coffee," "First the coffee, "
check "Please call the Dr." "Please call the Dr"

# 341 copies of "I" fill 1,022 phoneme slots, including the spaces between words.
# If even one more word would be lost, keep the previous recording instead.
full=$(awk 'BEGIN { for (i = 1; i <= 341; i++) printf "I " }')
./kanti "$full" "$dir/stop.wav" >/dev/null
./kanti "${full}." "$dir/none.wav" >/dev/null
cmp "$dir/stop.wav" "$dir/none.wav"
if ./kanti "${full}stop" "$dir/none.wav" >/dev/null 2>&1; then
    echo "Accepted a line with a missing last word" >&2
    exit 1
fi
cmp "$dir/stop.wav" "$dir/none.wav"
