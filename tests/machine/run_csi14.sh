#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
root=$PWD
out=${1:-"$root/csi14-output"}
mkdir -p "$out"
out=$(cd "$out" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
src=$root/src/machine
cc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -I"$src" \
    "$root/tests/machine/test_machine_restart.c" "$src"/atari826_*.c -o "$tmp/joytest"
make atari826-headless
python3 tests/machine/make_csi14_program.py > "$tmp/guest.hex"
python3 tests/machine/make_csi14_program.py --asm > "$out/guest.asm.txt"
"$tmp/joytest" "$tmp/guest.hex" "$tmp/fixture.bin"
"$tmp/joytest" "$tmp/guest.hex" > "$out/contacts.bin"
for phase in 0 7 19 33; do
    "$tmp/joytest" "$tmp/guest.hex" "$phase" "$tmp/phase$phase.rgb" > "$out/phase$phase.txt"
    cat "$out/phase$phase.txt"
    cmp "$tmp/phase0.rgb" "$tmp/phase$phase.rgb"
done
(cd "$tmp"; printf '%s  %s\n' 463fc993196915156c04d8b48bb70dc4c76354dcffa4212b8f81d17fb452e977 phase0.rgb | sha256sum -c -)
PYTHONDONTWRITEBYTECODE=1 python3 tests/machine/test_joystick_protocol.py \
    "$root/build/atari826-headless" "$tmp/fixture.bin" "$out/contacts.bin" "$tmp/phase0.rgb" "$tmp/headless.rgb" \
    "$root/tools/atari826-play.py" > "$out/protocol.txt" 2>&1
cat "$out/protocol.txt"
(cd "$tmp"; printf '%s  %s\n' a908b72ea9134265ce36a6efc032f80e404acb3c58407985c1d0d4054a7d1fd6 headless.rgb cb46252b1b4bafd9b6f1345c198e443b91cadbc502677a88e6e325103718ca4f fixture.bin | sha256sum -c -)
(cd "$out"; printf '%s  %s\n' 52a56054a133d5ed2b3ff618e8f3a5438dd15ba7dc7f7594ea6a3d4e4e8e800b contacts.bin | sha256sum -c -)
gzip -n -c "$tmp/fixture.bin" > "$out/Atari826-CSI14-RAM.bin.gz"
gzip -n -c "$tmp/headless.rgb" > "$out/Atari826-CSI14-Scanout.rgb.gz"
(cd "$tmp"; sha256sum fixture.bin headless.rgb phase0.rgb) > "$out/sha256.txt"
(cd "$out"; sha256sum contacts.bin) >> "$out/sha256.txt"
# Actual committed game-over and restart rasters (stream index includes boot).
for pair in GameOver:44 Restart:54; do
    name=${pair%:*}; frame=${pair#*:}
    printf 'P6\n320 200\n255\n' > "$out/Atari826-CSI14-$name.ppm"
    dd if="$tmp/headless.rgb" bs=192000 skip="$frame" count=1 status=none >> "$out/Atari826-CSI14-$name.ppm"
done
