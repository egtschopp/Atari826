#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
root=$PWD
out=${1:-"$root/csi13-output"}
mkdir -p "$out"
out=$(cd "$out" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
src=$root/src/machine
cc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -I"$src" \
    "$root/tests/machine/test_machine_hud.c" "$src"/atari826_*.c -o "$tmp/joytest"
make atari826-headless
python3 tests/machine/make_csi13_program.py > "$tmp/guest.hex"
python3 tests/machine/make_csi13_program.py --asm > "$out/guest.asm.txt"
"$tmp/joytest" "$tmp/guest.hex" "$tmp/fixture.bin"
"$tmp/joytest" "$tmp/guest.hex" > "$out/contacts.bin"
for phase in 0 7 19 33; do
    "$tmp/joytest" "$tmp/guest.hex" "$phase" "$tmp/phase$phase.rgb" > "$out/phase$phase.txt"
    cat "$out/phase$phase.txt"
    cmp "$tmp/phase0.rgb" "$tmp/phase$phase.rgb"
done
(cd "$tmp"; printf '%s  %s\n' f8463dba2e4c110fb450ef0cdc6a821392d052936c5e58f311d490e059bbefe8 phase0.rgb | sha256sum -c -)
python3 tests/machine/make_csi13_program.py --edge > "$tmp/edge.hex"
"$tmp/joytest" "$tmp/edge.hex" 0 "$tmp/edge.rgb" edge > "$out/edge.txt"
cat "$out/edge.txt"
(cd "$tmp"; printf '%s  %s\n' 6ff79af2264726ac9979ee9df92186752caee042d5c28fde20d816de5ce2e01d edge.rgb | sha256sum -c -)
PYTHONDONTWRITEBYTECODE=1 python3 tests/machine/test_joystick_protocol.py \
    "$root/build/atari826-headless" "$tmp/fixture.bin" "$out/contacts.bin" "$tmp/phase0.rgb" "$tmp/headless.rgb" \
    "$root/tools/atari826-play.py" > "$out/protocol.txt" 2>&1
cat "$out/protocol.txt"
(cd "$tmp"; printf '%s  %s\n' c30c135d206c96e8052759ccff95e662eb9a4464df3db4aa5441562b2282192e headless.rgb 3d0fd7e1b3db7d4b7d3e8028094b4c00976765345ff1806d81c825e8bf33468d fixture.bin | sha256sum -c -)
(cd "$out"; printf '%s  %s\n' 08693a2a68ac5514dde5368a8d926e0a3b58fbdea18aefa93784eea1f368d6f8 contacts.bin | sha256sum -c -)
gzip -n -c "$tmp/fixture.bin" > "$out/Atari826-CSI13-RAM.bin.gz"
gzip -n -c "$tmp/headless.rgb" > "$out/Atari826-CSI13-Scanout.rgb.gz"
(cd "$tmp"; sha256sum fixture.bin headless.rgb phase0.rgb edge.rgb) > "$out/sha256.txt"
(cd "$out"; sha256sum contacts.bin) >> "$out/sha256.txt"
# Last native RGB raster, directly extracted from the verified scanout.
printf 'P6\n320 200\n255\n' > "$out/Atari826-CSI13-HUD.ppm"
tail -c 192000 "$tmp/headless.rgb" >> "$out/Atari826-CSI13-HUD.ppm"
