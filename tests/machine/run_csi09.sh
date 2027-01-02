#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
root=$PWD
out=${1:-"$root/csi09-output"}
mkdir -p "$out"
out=$(cd "$out" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
src=$root/src/machine
for test in test_machine_irq test_machine_api; do
    cc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -I"$src" \
        "$root/tests/machine/$test.c" "$src"/atari826_*.c -o "$tmp/$test"
done
make atari826-headless
runner=$root/build/atari826-headless
# Preserve and independently re-execute the previous dispatcher.
sh tests/machine/run_csi08.sh "$tmp/reference"
python3 tests/machine/make_csi08_program.py > "$tmp/guest.hex"
"$tmp/test_machine_irq" "$tmp/guest.hex" "$tmp/fixture.bin"
"$tmp/test_machine_api" "$tmp/fixture.bin" > "$out/api.txt"
cat "$out/api.txt"
gzip -dc "$tmp/reference/Atari826-IRQ-Animation.rgb.gz" > "$tmp/reference.rgb"
for phase in 0 7 19 33; do
    "$tmp/test_machine_irq" "$tmp/guest.hex" "$phase" "$tmp/phase$phase.rgb" > "$out/phase$phase.txt"
    cmp "$tmp/reference/phase$phase.txt" "$out/phase$phase.txt"
    cmp "$tmp/reference.rgb" "$tmp/phase$phase.rgb"
    cat "$out/phase$phase.txt"
done
echo 'PASS all four CSI-08 phase reports and complete captures byte-identical'
"$runner" "$tmp/fixture.bin" 61 > "$tmp/headless.rgb" 2> "$out/headless.txt"
cat "$out/headless.txt"
python3 - "$tmp/headless.rgb" "$tmp/reference.rgb" <<'PY'
import sys,pathlib,hashlib
stream=pathlib.Path(sys.argv[1]).read_bytes()
ref=pathlib.Path(sys.argv[2]).read_bytes()
assert len(stream)==61*320*200*3
assert stream[:192000]==bytes(192000)
assert stream[192000:]==ref
assert hashlib.sha256(stream).hexdigest()=="0c7bcbb4d07e2d921f2ad8456876d70d9b0b7686851086cc5276aff0d31b0a8d"
print("PASS headless raw scanout: blank boot frame plus 60 golden frames")
PY
# Fail closed on malformed preload, CLI count/phase, and unsupported CPU opcode.
head -c 524287 "$tmp/fixture.bin" > "$tmp/short.bin"
cp "$tmp/fixture.bin" "$tmp/long.bin"; printf x >> "$tmp/long.bin"
dd if=/dev/zero of="$tmp/blank.bin" bs=524288 count=1 2>/dev/null
for image in short long blank; do
    if "$runner" "$tmp/$image.bin" 1 > "$tmp/reject.rgb" 2> "$tmp/reject.txt"; then exit 1; fi
    test ! -s "$tmp/reject.rgb"
done
for count in 0 -1 3601 1x 999999999999999; do
    if "$runner" "$tmp/fixture.bin" "$count" > "$tmp/reject.rgb" 2> "$tmp/reject.txt"; then exit 1; fi
    test ! -s "$tmp/reject.rgb"
done
if "$runner" "$tmp/fixture.bin" 1 143 > "$tmp/reject.rgb" 2> "$tmp/reject.txt"; then exit 1; fi
test ! -s "$tmp/reject.rgb"
echo 'PASS headless CLI rejects invalid image/arguments and reports unsupported opcode'
gzip -n -c "$tmp/fixture.bin" > "$out/Atari826-CSI08-RAM.bin.gz"
gzip -n -c "$tmp/headless.rgb" > "$out/Atari826-CSI09-Scanout.rgb.gz"
sha256sum "$tmp/fixture.bin" "$tmp/headless.rgb" | sed "s|$tmp/||" > "$out/sha256.txt"
cp "$tmp/reference/irq-unit.txt" "$tmp/reference/guest.asm.txt" "$out/"
