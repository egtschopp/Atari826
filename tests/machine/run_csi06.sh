#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
root=$PWD
out=${1:-"$root/csi06-output"}
mkdir -p "$out"
out=$(cd "$out" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
src=$root/src/machine
for test in test_atari826_video_regs guest_video; do
    cc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -I"$src" \
        "$root/tests/machine/$test.c" "$src"/atari826_clock.c "$src"/atari826_bus.c "$src"/atari826_cpu816.c "$src"/atari826_rainbow.c "$src"/atari826_video.c "$src"/atari826_video_regs.c -o "$tmp/$test"
done
"$tmp/test_atari826_video_regs" > "$out/registers.txt"
cat "$out/registers.txt"
python3 "$root/tests/machine/make_csi06_program.py" > "$tmp/guest.hex"
python3 "$root/tests/machine/make_csi06_program.py" --asm > "$out/guest.asm.txt"
for phase in 0 7 19 33; do
    "$tmp/guest_video" "$tmp/guest.hex" "$phase" "$tmp/frame$phase.ppm" > "$out/phase$phase.txt"
    cat "$out/phase$phase.txt"
    cmp "$tmp/frame0.ppm" "$tmp/frame$phase.ppm"
done
cp "$tmp/frame0.ppm" "$out/Atari826-Guest-First-Light.ppm"
(cd "$out"; printf '%s  %s\n' d7f6fe161982cd3f85b81a935d404b4382c295fd128f3de8baa2e475b48d7111 Atari826-Guest-First-Light.ppm | sha256sum -c -)
