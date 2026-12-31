#!/bin/sh
set -eu
cd "$(dirname "$0")"
command -v iverilog >/dev/null && command -v vvp >/dev/null || {
    echo "BLOCKED: install Icarus Verilog"; exit 77; }
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
base=../dram-handoff/rtl
for mode in 0 1 2; do
    iverilog -g2012 -Wall -s tb_rb_gfx_lookahead -P tb_rb_gfx_lookahead.MODE="$mode" \
        -o "$tmp/sim" "$base/rb_handoff_arbiter.v" "$base/rb_dram_handoff.v" \
        "$base/rb_memory_handoff.v" "$base/fpm_dram_model.v" \
        rtl/rb_gfx_lookahead.v rtl/tb_rb_gfx_lookahead.v
    vvp "$tmp/sim"
done
vvp "$tmp/sim" +WAVE
echo "Waveform: rainbow_lookahead.vcd (MODE 2)"
