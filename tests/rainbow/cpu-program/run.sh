#!/bin/sh
set -eu
cd "$(dirname "$0")"
warm=${1:-1};offset=${2:-0};base=../../../rtl/rainbow
out="program-$warm-$offset";mkdir -p "$out"
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT HUP INT TERM
gcc -std=c89 -pedantic -Wall -Wextra -Werror -O2 ../rsg09b/atarigl.c ../rsg09b/rsg09a.c ../rsg09b/rsg09b.c ../cpu-service/gen.c -o "$tmp/gen"
"$tmp/gen" 2 > "$tmp/trace"
python3 make_program.py > "$tmp/program.hex"
cat "$tmp/program.hex"
for pair in 0:0 2:3;do
    opt=${pair%:*};policy=${pair#*:}
    iverilog -g2012 -Wall -s tb_cpu_program -Ptb_cpu_program.LAYOUT=2 -Ptb_cpu_program.WARM="$warm" -Ptb_cpu_program.OPT="$opt" -Ptb_cpu_program.POLICY="$policy" -Ptb_cpu_program.OFFSET="$offset" -o "$tmp/sim" \
        "$base/dram-handoff/rtl/rb_handoff_arbiter.v" "$base/dram-handoff/rtl/rb_dram_handoff.v" "$base/dram-handoff/rtl/rb_memory_handoff.v" "$base/dram-handoff/rtl/fpm_dram_model.v" \
        "$base/bg-admission/rtl/rb_gfx_admission.v" "$base/bg-retain/rtl/rb_split_cache_retain.v" "$base/bg-admission/rtl/rb_bg_fetch_admission.v" "$base/bg-page/rtl/rb_page_layout.v" \
        "$base/cpu-bridge/rtl/rb_cpu_bridge.v" "$base/cpu-envelope/rtl/rb_cpu_retire_adapter.v" "$base/cpu-program/rtl/cpu816_diag_bfm.v" "$base/cpu-program/rtl/tb_cpu_program.v"
    vvp "$tmp/sim" "+TRACE=$tmp/trace" "+OUT=$out/lines-$opt-$policy.csv" "+PROGRAM=$tmp/program.hex" > "$out/sim-$opt-$policy.log" || { tail -40 "$out/sim-$opt-$policy.log";exit 1; }
    cat "$out/sim-$opt-$policy.log"
done
python3 summarize.py "$out" "$warm" "$offset" > "$out/summary.csv"
cat "$out/summary.csv"
