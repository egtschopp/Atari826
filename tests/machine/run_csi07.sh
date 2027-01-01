#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
root=$PWD
out=${1:-"$root/csi07-output"}
mkdir -p "$out"
out=$(cd "$out" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
src=$root/src/machine
for test in test_atari826_positions guest_animation; do
    cc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -I"$src" \
        "$root/tests/machine/$test.c" "$src"/atari826_clock.c "$src"/atari826_bus.c "$src"/atari826_cpu816.c "$src"/atari826_rainbow.c "$src"/atari826_video.c "$src"/atari826_video_regs.c -o "$tmp/$test"
done
"$tmp/test_atari826_positions" > "$out/positions.txt"
cat "$out/positions.txt"
python3 "$root/tests/machine/make_csi07_program.py" > "$tmp/guest.hex"
python3 "$root/tests/machine/make_csi07_program.py" --asm > "$out/guest.asm.txt"
for phase in 0 7 19 33; do
    "$tmp/guest_animation" "$tmp/guest.hex" "$phase" "$tmp/animation$phase.rgb" > "$out/phase$phase.txt"
    cat "$out/phase$phase.txt"
    cmp "$tmp/animation0.rgb" "$tmp/animation$phase.rgb"
done
test "$(wc -c < "$tmp/animation0.rgb")" -eq 11520000
(cd "$tmp"; printf '%s  %s\n' 5b9b411cbfdd20a4f0a36eaebb97e7dbbd41600c2b0aa12d04229dee107ba78e animation0.rgb | sha256sum -c -)
{ printf 'P6\n320 200\n255\n'; head -c 192000 "$tmp/animation0.rgb"; } > "$out/first-frame.ppm"
(cd "$out"; printf '%s  %s\n' d7f6fe161982cd3f85b81a935d404b4382c295fd128f3de8baa2e475b48d7111 first-frame.ppm | sha256sum -c -)
gzip -n -c "$tmp/animation0.rgb" > "$out/Atari826-First-Animation.rgb.gz"
