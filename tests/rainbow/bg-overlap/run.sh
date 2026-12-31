#!/bin/sh
set -eu
cd "$(dirname "$0")"
command -v iverilog >/dev/null && command -v vvp >/dev/null || { echo "BLOCKED: Icarus required";exit 77; }
out="${1:-overlap-output}";mkdir -p "$out"
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT HUP INT TERM
gcc -std=c89 -pedantic -Wall -Wextra -Werror -O2 ../rsg09b/atarigl.c ../rsg09b/rsg09a.c ../rsg09b/rsg09b.c ../bg-native/gen.c -o "$tmp/gen"
"$tmp/gen" > "$tmp/trace"
base=../../../rtl/rainbow
native="$base/bg-overlap/rtl"
iverilog -g2012 -Wall -s tb_overlap_dependencies -o "$tmp/deps" "$native/rb_split_cache_overlap.v" "$native/tb_overlap_dependencies.v"
vvp "$tmp/deps"
iverilog -g2012 -Wall -s tb_overlap_errors -o "$tmp/errors" "$native/rb_bg_fetch4_overlap.v" "$native/tb_overlap_errors.v"
vvp "$tmp/errors"
iverilog -g2012 -Wall -s tb_overlap -o "$tmp/sim" \
    "$base/dram-handoff/rtl/rb_handoff_arbiter.v" "$base/dram-handoff/rtl/rb_dram_handoff.v" \
    "$base/dram-handoff/rtl/rb_memory_handoff.v" "$base/dram-handoff/rtl/fpm_dram_model.v" \
    "$base/gfx-lookahead/rtl/rb_gfx_lookahead.v" "$native/rb_split_cache_overlap.v" "$native/rb_bg_fetch4_overlap.v" "$native/tb_overlap.v"
vvp "$tmp/sim" "+TRACE=$tmp/trace" "+OUT=$out/lines.csv"
python3 summarize.py "$out/lines.csv" > "$out/summary.csv"
echo "PASS: overlap sequencer exact workload/prefix counts"
cat "$out/summary.csv"
