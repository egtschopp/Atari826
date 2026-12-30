#!/bin/sh
set -eu
cd "$(dirname "$0")"
if ! command -v iverilog >/dev/null || ! command -v vvp >/dev/null; then
  echo "BLOCKED: install Icarus Verilog (iverilog and vvp)."
  exit 77
fi
# Vectors are included; Python only needed to regenerate them.
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
iverilog -g2012 -Wall -s tb_rb_page_arbiter -o "$tmp/sim" \
  rtl/rb_arbiter.v rtl/rb_page_arbiter.v rtl/tb_rb_page_arbiter.v
# VCD from only the directed tests remains in current directory.
vvp "$tmp/sim" +VECTORS=rtl/directed-vectors.txt +COUNT=49 +WAVE
vvp "$tmp/sim" +VECTORS=rtl/random-vectors.txt +COUNT=16384
echo "Waveform: rainbow_page_arbiter.vcd"
