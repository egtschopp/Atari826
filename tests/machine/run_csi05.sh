#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
root=$PWD
out=${1:-"$root/csi05-output"}
mkdir -p "$out"
out=$(cd "$out" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -I"$root/src/machine" \
  "$root/tests/machine/first_light.c" \
  "$root/src/machine/atari826_clock.c" "$root/src/machine/atari826_bus.c" \
  "$root/src/machine/atari826_cpu816.c" "$root/src/machine/atari826_rainbow.c" \
  "$root/src/machine/atari826_video.c" -o "$tmp/first-light"
python3 "$root/tests/rainbow/cpu-program/make_program.py" > "$tmp/program.hex"
"$tmp/first-light" "$tmp/program.hex" 0 "$out/Atari826-First-Light.ppm" > "$out/phase0.txt"
"$tmp/first-light" "$tmp/program.hex" 19 "$tmp/phase19.ppm" > "$out/phase19.txt"
cat "$out/phase0.txt" "$out/phase19.txt"
cmp "$out/Atari826-First-Light.ppm" "$tmp/phase19.ppm"
(cd "$out"; printf '%s  %s\n' d7f6fe161982cd3f85b81a935d404b4382c295fd128f3de8baa2e475b48d7111 Atari826-First-Light.ppm | sha256sum -c -)
