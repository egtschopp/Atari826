#!/bin/sh
set -eu
cd "$(dirname "$0")"
base=../../../rtl/rainbow
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
iverilog -g2012 -Wall -s tb_cpu_contract -o "$tmp/sim" \
    "$base/dram-handoff/rtl/rb_handoff_arbiter.v" "$base/dram-handoff/rtl/rb_dram_handoff.v" \
    "$base/dram-handoff/rtl/rb_memory_handoff.v" "$base/dram-handoff/rtl/fpm_dram_model.v" \
    "$base/cpu-service/rtl/tb_cpu_contract.v"
vvp "$tmp/sim"
python3 screen.py > screen.csv
cat screen.csv
