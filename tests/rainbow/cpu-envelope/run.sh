#!/bin/sh
set -eu
cd "$(dirname "$0")"
age=${1:-8};warm=${2:-0};base=../../../rtl/rainbow
out="age-$age-warm-$warm";mkdir -p "$out"
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT HUP INT TERM
# Test-only parameter specialization. Never edit the tracked production arbiter.
sed "s/CPU_AGE_TICKS = 4'd8/CPU_AGE_TICKS = 4'd$age/" "$base/dram-handoff/rtl/rb_handoff_arbiter.v" > "$tmp/arb.v"
native="$base/bg-distinct/rtl";retain="$base/bg-retain/rtl";page="$base/bg-page/rtl";admission="$base/bg-admission/rtl";service="$base/cpu-service/rtl"
for wr in 0 1;do
    iverilog -g2012 -Wall -s tb_cpu_envelope -Ptb_cpu_envelope.AGE="$age" -Ptb_cpu_envelope.WR="$wr" -o "$tmp/witness" \
        "$tmp/arb.v" "$base/dram-handoff/rtl/rb_dram_handoff.v" "$base/dram-handoff/rtl/rb_memory_handoff.v" "$base/dram-handoff/rtl/fpm_dram_model.v" "$base/cpu-envelope/rtl/tb_cpu_envelope.v"
    vvp "$tmp/witness" > "$out/witness-$wr.log" || { cat "$out/witness-$wr.log"; exit 1; }; cat "$out/witness-$wr.log"
done
gcc -std=c89 -pedantic -Wall -Wextra -Werror -O2 ../rsg09b/atarigl.c ../rsg09b/rsg09a.c ../rsg09b/rsg09b.c ../cpu-service/gen.c -o "$tmp/gen"
"$tmp/gen" 2 > "$tmp/trace"
iverilog -g2012 -Wall -s tb_cpu_replay -Ptb_cpu_replay.LAYOUT=2 -Ptb_cpu_replay.WARM="$warm" -Ptb_cpu_replay.OPT=2 -Ptb_cpu_replay.POLICY=3 -o "$tmp/sim" \
        "$tmp/arb.v" "$base/dram-handoff/rtl/rb_dram_handoff.v" "$base/dram-handoff/rtl/rb_memory_handoff.v" "$base/dram-handoff/rtl/fpm_dram_model.v" \
        "$admission/rb_gfx_admission.v" "$retain/rb_split_cache_retain.v" "$admission/rb_bg_fetch_admission.v" "$page/rb_page_layout.v" "$service/tb_cpu_replay.v"
vvp "$tmp/sim" "+TRACE=$tmp/trace" "+OUT=$out/lines.csv" "+CPU=$out/cpu.csv" "+EVENT=$out/events.csv"
python3 summarize.py "$out" "$age" "$warm" > "$out/summary.csv"
cat "$out/summary.csv"
