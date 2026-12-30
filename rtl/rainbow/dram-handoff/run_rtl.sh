#!/bin/sh
set -eu
cd "$(dirname "$0")"
if ! command -v iverilog >/dev/null || ! command -v vvp >/dev/null; then
  echo "BLOCKED: install Icarus Verilog (iverilog and vvp)."
  exit 77
fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
# Original verified baseline, preserved verbatim.
iverilog -g2012 -Wall -s tb_rb_memory_system -o "$tmp/old" \
  rtl/rb_page_arbiter.v rtl/rb_dram_page.v rtl/rb_memory_system.v \
  rtl/fpm_dram_model.v rtl/tb_rb_memory_system.v
vvp "$tmp/old"
for mode in 0 1 2; do
  iverilog -g2012 -Wall -s tb_rb_memory_handoff \
    -P tb_rb_memory_handoff.MODE="$mode" -o "$tmp/sim" \
    rtl/rb_handoff_arbiter.v rtl/rb_dram_handoff.v rtl/rb_memory_handoff.v \
    rtl/fpm_dram_model.v rtl/tb_rb_memory_handoff.v
  vvp "$tmp/sim"
done
vvp "$tmp/sim" +WAVE
echo "Waveform: rainbow_handoff.vcd (MODE 2)"
