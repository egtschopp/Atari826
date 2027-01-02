#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
root=$PWD
out=${1:-"$root/csi18-output"}
mkdir -p "$out"
out=$(cd "$out" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
src=$root/src/machine
cc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -I"$src" \
    "$root/tests/machine/test_machine_mvn.c" "$src"/atari826_*.c -o "$tmp/joytest"
cc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -I"$src" "$root/tests/machine/test_cpu_mvn.c" "$src"/atari826_*.c -o "$tmp/mvntest"
"$tmp/mvntest" > "$out/mvn.txt"
cat "$out/mvn.txt"
make atari826-headless
python3 tests/machine/make_csi18_program.py > "$tmp/guest.hex"
python3 tests/machine/make_csi18_program.py --edge > "$tmp/edge.hex"
python3 tests/machine/make_csi18_program.py --asm > "$out/guest.asm.txt"
"$tmp/joytest" "$tmp/guest.hex" "$tmp/fixture.bin"
"$tmp/joytest" "$tmp/guest.hex" > "$out/contacts.bin"
for phase in 0 7 19 33; do
    "$tmp/joytest" "$tmp/guest.hex" "$phase" "$tmp/phase$phase.rgb" > "$out/phase$phase.txt"
    cat "$out/phase$phase.txt"
    cmp "$tmp/phase0.rgb" "$tmp/phase$phase.rgb"
done
"$tmp/joytest" "$tmp/edge.hex" 0 "$tmp/edge.rgb" edge > "$out/edge.txt"
cat "$out/edge.txt"
# CSI-16 full scanout goldens below must match despite fixture poisoning.
# CSI-15's 120 gameplay rasters after the six title rasters must also be byte exact.
tail -c 23040000 "$tmp/phase0.rgb" > "$tmp/csi15-gameplay.rgb"
tail -c 23040000 "$tmp/edge.rgb" > "$tmp/csi15-edge.rgb"
(cd "$tmp"; printf '%s  %s\n' 84ad7cbd8ece3d50c6bab058638e93a5b77401eb7902d8ac19c2d9e12b63bd17 csi15-gameplay.rgb 52ea818f10bf273e0febc94ec3f75b3b3dfee083fe66322bd1515e49ad426cc9 csi15-edge.rgb | sha256sum -c -)
tail -c 121 "$out/contacts.bin" > "$tmp/csi15-contacts.bin"
(cd "$tmp"; printf '%s  %s\n' 52a56054a133d5ed2b3ff618e8f3a5438dd15ba7dc7f7594ea6a3d4e4e8e800b csi15-contacts.bin | sha256sum -c -)
(cd "$tmp"; printf '%s  %s\n' 9ba53a99dfb9250b17482ace025cd3de64657a93cf4a5749d8f05596b4ce9520 phase0.rgb 7d4f6c52c1b5fd86c50ae19fb3e2b72cffa3b5f8fdb9e13e22b891a35fcfeda0 edge.rgb | sha256sum -c -)
PYTHONDONTWRITEBYTECODE=1 python3 tests/machine/test_joystick_protocol.py \
    "$root/build/atari826-headless" "$tmp/fixture.bin" "$out/contacts.bin" "$tmp/phase0.rgb" "$tmp/headless.rgb" \
    "$root/tools/atari826-play.py" > "$out/protocol.txt" 2>&1
cat "$out/protocol.txt"
(cd "$tmp"; printf '%s  %s\n' 85435387f553f354d30e63954ae97462feeb9a1a7fca012bc9835955a252c29c headless.rgb f55449c12e4345f13e771309e56e998457940c59f73d6568468fba710bcdc14f fixture.bin | sha256sum -c -)
(cd "$out"; printf '%s  %s\n' 0112eafb67fc0741aa87d3d6cd248a0260dd65dbb6937f6b3b805a13ca120494 contacts.bin | sha256sum -c -)
gzip -n -c "$tmp/fixture.bin" > "$out/Atari826-CSI18-RAM.bin.gz"
gzip -n -c "$tmp/headless.rgb" > "$out/Atari826-CSI18-Scanout.rgb.gz"
(cd "$tmp"; sha256sum fixture.bin headless.rgb phase0.rgb edge.rgb) > "$out/sha256.txt"
(cd "$out"; sha256sum contacts.bin) >> "$out/sha256.txt"
# Actual title, start, game-over and restart rasters (stream index includes boot).
for pair in Title:1 Start:7 GameOver:50 Restart:60; do
    name=${pair%:*}; frame=${pair#*:}
    printf 'P6\n320 200\n255\n' > "$out/Atari826-CSI18-$name.ppm"
    dd if="$tmp/headless.rgb" bs=192000 skip="$frame" count=1 status=none >> "$out/Atari826-CSI18-$name.ppm"
done
