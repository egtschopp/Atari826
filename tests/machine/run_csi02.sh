#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
root=$PWD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
base=$root/rtl/rainbow
test=$root/tests/machine
src=$root/src/machine
cc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -I"$src" \
    "$test/compare_csi02.c" "$src/atari826_bus.c" "$src/atari826_clock.c" -o "$tmp/compare"
cd "$tmp"
mode=$1
offset=${2:-0}
case "$mode" in
    memory) top=tb_rb_memory_handoff; original=$base/dram-handoff/rtl/$top.v; param="-P$top.MODE=2";;
    witness) top=tb_cpu_envelope; original=$base/cpu-envelope/rtl/$top.v; param="-P$top.WR=$offset";;
    bridge|boundary) top=tb_cpu_retire_bridge; original=$base/cpu-envelope/rtl/$top.v
        boundary=0; [ "$mode" != boundary ] || boundary=1
        param="-P$top.OFFSET=$offset -P$top.BOUNDARY=$boundary";;
    *) exit 2;;
esac
python3 "$test/instrument_csi02.py" "$mode" "$original" tracebench.v
# param intentionally split into argument words.
iverilog -g2012 -Wall -s "$top" $param -o sim \
    "$base/dram-handoff/rtl/rb_handoff_arbiter.v" \
    "$base/dram-handoff/rtl/rb_dram_handoff.v" \
    "$base/dram-handoff/rtl/rb_memory_handoff.v" \
    "$base/dram-handoff/rtl/fpm_dram_model.v" \
    "$base/cpu-bridge/rtl/rb_cpu_bridge.v" \
    "$base/cpu-envelope/rtl/rb_cpu_retire_adapter.v" tracebench.v
vvp sim
"$tmp/compare" "$mode" trace.txt "$offset"
