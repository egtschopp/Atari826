#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
root=$PWD
out=${1:-"$root/csi08-output"}
mkdir -p "$out"
out=$(cd "$out" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
src=$root/src/machine
for test in test_atari826_irq guest_irq_animation; do
    cc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -I"$src" \
        "$root/tests/machine/$test.c" "$src"/atari826_clock.c "$src"/atari826_bus.c "$src"/atari826_cpu816.c "$src"/atari826_rainbow.c "$src"/atari826_video.c "$src"/atari826_video_regs.c -o "$tmp/$test"
done
"$tmp/test_atari826_irq" > "$out/irq-unit.txt"
cat "$out/irq-unit.txt"
python3 "$root/tests/machine/make_csi08_program.py" > "$tmp/guest.hex"
python3 "$root/tests/machine/make_csi08_program.py" --asm > "$out/guest.asm.txt"
for phase in 0 7 19 33; do
    "$tmp/guest_irq_animation" "$tmp/guest.hex" "$phase" "$tmp/animation$phase.rgb" > "$out/phase$phase.txt"
    cat "$out/phase$phase.txt"
    cmp "$tmp/animation0.rgb" "$tmp/animation$phase.rgb"
done
test "$(wc -c < "$tmp/animation0.rgb")" -eq 11520000
(cd "$tmp"; printf '%s  %s\n' 5b9b411cbfdd20a4f0a36eaebb97e7dbbd41600c2b0aa12d04229dee107ba78e animation0.rgb | sha256sum -c -)
gzip -n -c "$tmp/animation0.rgb" > "$out/Atari826-IRQ-Animation.rgb.gz"
