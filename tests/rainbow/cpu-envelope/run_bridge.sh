#!/bin/sh
set -eu
cd "$(dirname "$0")"
boundary=${1:-0}
base=../../../rtl/rainbow
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT HUP INT TERM
for offset in 0 7 19 33; do
    iverilog -g2012 -Wall -s tb_cpu_retire_bridge -Ptb_cpu_retire_bridge.OFFSET="$offset" -Ptb_cpu_retire_bridge.BOUNDARY="$boundary" -o "$tmp/sim" \
      "$base/dram-handoff/rtl/rb_handoff_arbiter.v" "$base/dram-handoff/rtl/rb_dram_handoff.v" \
      "$base/dram-handoff/rtl/rb_memory_handoff.v" "$base/dram-handoff/rtl/fpm_dram_model.v" \
      "$base/cpu-bridge/rtl/rb_cpu_bridge.v" "$base/cpu-envelope/rtl/rb_cpu_retire_adapter.v" "$base/cpu-envelope/rtl/tb_cpu_retire_bridge.v"
    vvp "$tmp/sim"
done
