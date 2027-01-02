#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
root=$PWD
out=${1:-"$root/csi12-output"}
mkdir -p "$out"
out=$(cd "$out" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
src=$root/src/machine
cc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -I"$src" \
    "$root/tests/machine/test_machine_enemies.c" "$src"/atari826_*.c -o "$tmp/joytest"
make atari826-headless
python3 tests/machine/make_csi12_program.py > "$tmp/guest.hex"
python3 tests/machine/make_csi12_program.py --asm > "$out/guest.asm.txt"
"$tmp/joytest" "$tmp/guest.hex" "$tmp/fixture.bin"
"$tmp/joytest" "$tmp/guest.hex" > "$out/contacts.bin"
for phase in 0 7 19 33; do
    "$tmp/joytest" "$tmp/guest.hex" "$phase" "$tmp/phase$phase.rgb" > "$out/phase$phase.txt"
    cat "$out/phase$phase.txt"
    cmp "$tmp/phase0.rgb" "$tmp/phase$phase.rgb"
done
(cd "$tmp"; printf '%s  %s\n' f41c4057ed5f4bf51d7e91dce0d07ea395daa2b238bad5311e14df4102bcd6e9 phase0.rgb | sha256sum -c -)
PYTHONDONTWRITEBYTECODE=1 python3 tests/machine/test_joystick_protocol.py \
    "$root/build/atari826-headless" "$tmp/fixture.bin" "$out/contacts.bin" "$tmp/phase0.rgb" "$tmp/headless.rgb" \
    "$root/tools/atari826-play.py" > "$out/protocol.txt" 2>&1
cat "$out/protocol.txt"
(cd "$tmp"; printf '%s  %s\n' 9ce670bb880efc177753757aca9725f4ac0b364e63c4a50b6b48011d89a48979 headless.rgb f7ffce0f1a83d12902e92cbf54a06381f862afe5c6ed1890462a07cbaad3fe49 fixture.bin | sha256sum -c -)
(cd "$out"; printf '%s  %s\n' 08693a2a68ac5514dde5368a8d926e0a3b58fbdea18aefa93784eea1f368d6f8 contacts.bin | sha256sum -c -)
gzip -n -c "$tmp/fixture.bin" > "$out/Atari826-CSI12-RAM.bin.gz"
gzip -n -c "$tmp/headless.rgb" > "$out/Atari826-CSI12-Scanout.rgb.gz"
(cd "$tmp"; sha256sum fixture.bin headless.rgb phase0.rgb) > "$out/sha256.txt"
(cd "$out"; sha256sum contacts.bin) >> "$out/sha256.txt"
