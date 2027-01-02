#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
root=$PWD
out=${1:-"$root/csi15-output"}
mkdir -p "$out"
out=$(cd "$out" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
src=$root/src/machine
cc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -I"$src" \
    "$root/tests/machine/test_machine_highscore.c" "$src"/atari826_*.c -o "$tmp/joytest"
make atari826-headless
python3 tests/machine/make_csi15_program.py > "$tmp/guest.hex"
python3 tests/machine/make_csi15_program.py --edge > "$tmp/edge.hex"
python3 tests/machine/make_csi15_program.py --asm > "$out/guest.asm.txt"
"$tmp/joytest" "$tmp/guest.hex" "$tmp/fixture.bin"
"$tmp/joytest" "$tmp/guest.hex" > "$out/contacts.bin"
for phase in 0 7 19 33; do
    "$tmp/joytest" "$tmp/guest.hex" "$phase" "$tmp/phase$phase.rgb" > "$out/phase$phase.txt"
    cat "$out/phase$phase.txt"
    cmp "$tmp/phase0.rgb" "$tmp/phase$phase.rgb"
done
"$tmp/joytest" "$tmp/edge.hex" 0 "$tmp/edge.rgb" edge > "$out/edge.txt"
cat "$out/edge.txt"
(cd "$tmp"; printf '%s  %s\n' 84ad7cbd8ece3d50c6bab058638e93a5b77401eb7902d8ac19c2d9e12b63bd17 phase0.rgb 52ea818f10bf273e0febc94ec3f75b3b3dfee083fe66322bd1515e49ad426cc9 edge.rgb | sha256sum -c -)
PYTHONDONTWRITEBYTECODE=1 python3 tests/machine/test_joystick_protocol.py \
    "$root/build/atari826-headless" "$tmp/fixture.bin" "$out/contacts.bin" "$tmp/phase0.rgb" "$tmp/headless.rgb" \
    "$root/tools/atari826-play.py" > "$out/protocol.txt" 2>&1
cat "$out/protocol.txt"
(cd "$tmp"; printf '%s  %s\n' 8e026e0a57d8ce1456136d775f65e8944f23733214de46bbad7d1da305ca2634 headless.rgb 6562dd0c38f9db16120ef21324549c8c5ba332d2010c5bb5abea4fb77ec0a336 fixture.bin | sha256sum -c -)
(cd "$out"; printf '%s  %s\n' 52a56054a133d5ed2b3ff618e8f3a5438dd15ba7dc7f7594ea6a3d4e4e8e800b contacts.bin | sha256sum -c -)
gzip -n -c "$tmp/fixture.bin" > "$out/Atari826-CSI15-RAM.bin.gz"
gzip -n -c "$tmp/headless.rgb" > "$out/Atari826-CSI15-Scanout.rgb.gz"
(cd "$tmp"; sha256sum fixture.bin headless.rgb phase0.rgb edge.rgb) > "$out/sha256.txt"
(cd "$out"; sha256sum contacts.bin) >> "$out/sha256.txt"
# Actual committed game-over and restart rasters (stream index includes boot).
for pair in GameOver:44 Restart:54; do
    name=${pair%:*}; frame=${pair#*:}
    printf 'P6\n320 200\n255\n' > "$out/Atari826-CSI15-$name.ppm"
    dd if="$tmp/headless.rgb" bs=192000 skip="$frame" count=1 status=none >> "$out/Atari826-CSI15-$name.ppm"
done
