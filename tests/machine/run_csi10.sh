#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
root=$PWD
out=${1:-"$root/csi10-output"}
mkdir -p "$out"
out=$(cd "$out" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
src=$root/src/machine
cc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -I"$src" \
    "$root/tests/machine/test_machine_joystick.c" "$src"/atari826_*.c -o "$tmp/joytest"
make atari826-headless
python3 tests/machine/make_csi10_program.py > "$tmp/guest.hex"
python3 tests/machine/make_csi10_program.py --asm > "$out/guest.asm.txt"
"$tmp/joytest" "$tmp/guest.hex" "$tmp/fixture.bin"
"$tmp/joytest" "$tmp/guest.hex" > "$out/contacts.bin"
for phase in 0 7 19 33; do
    "$tmp/joytest" "$tmp/guest.hex" "$phase" "$tmp/phase$phase.rgb" > "$out/phase$phase.txt"
    cat "$out/phase$phase.txt"
    cmp "$tmp/phase0.rgb" "$tmp/phase$phase.rgb"
done
(cd "$tmp"; printf '%s  %s\n' c54ded42830d762597d90c6724673aac1af845b9fa2236d4627a60224f643f0e phase0.rgb | sha256sum -c -)
PYTHONDONTWRITEBYTECODE=1 python3 tests/machine/test_joystick_protocol.py \
    "$root/build/atari826-headless" "$tmp/fixture.bin" "$out/contacts.bin" "$tmp/phase0.rgb" "$tmp/headless.rgb" \
    "$root/tools/atari826-play.py" > "$out/protocol.txt" 2>&1
cat "$out/protocol.txt"
(cd "$tmp"; printf '%s  %s\n' d0dc1a690649383eb17e4e52be1bc6c972a11a6aae4325fec89039346b57c78c headless.rgb | sha256sum -c -)
gzip -n -c "$tmp/fixture.bin" > "$out/Atari826-CSI10-RAM.bin.gz"
gzip -n -c "$tmp/headless.rgb" > "$out/Atari826-CSI10-Scanout.rgb.gz"
(cd "$tmp"; sha256sum fixture.bin headless.rgb phase0.rgb) > "$out/sha256.txt"
(cd "$out"; sha256sum contacts.bin) >> "$out/sha256.txt"
