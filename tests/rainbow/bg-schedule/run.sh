#!/bin/sh
set -eu
cd "$(dirname "$0")"
command -v iverilog >/dev/null && command -v vvp >/dev/null || { echo "BLOCKED: Icarus required";exit 77; }
layout="${1:-4}";warm="${2:-1}";burst="${3:-8}";out="profile-${layout}-${warm}-${burst}";mkdir -p "$out"
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT HUP INT TERM
gcc -std=c89 -pedantic -Wall -Wextra -Werror -O2 ../rsg09b/atarigl.c ../rsg09b/rsg09a.c ../rsg09b/rsg09b.c gen.c -o "$tmp/gen"
"$tmp/gen" "$layout" > "$tmp/trace"
base=../../../rtl/rainbow
native="$base/bg-distinct/rtl"
retain_rtl="$base/bg-retain/rtl"
cache="$base/bg-overlap/rtl"
page="$base/bg-page/rtl"
sched="$base/bg-schedule/rtl"
iverilog -g2012 -Wall -s tb_overlap_dependencies -o "$tmp/deps" "$cache/rb_split_cache_overlap.v" "$cache/tb_overlap_dependencies.v"
vvp "$tmp/deps"
iverilog -g2012 -Wall -s tb_distinct_errors -o "$tmp/errors" "$native/rb_bg_fetch_distinct.v" "$native/tb_distinct_errors.v"
vvp "$tmp/errors"
for p in 16 24;do
    iverilog -g2012 -Wall -s tb_retain_policy -P "tb_retain_policy.RETAIN=$p" -o "$tmp/policy" \
        "$retain_rtl/rb_split_cache_retain.v" "$retain_rtl/tb_retain_policy.v"
    vvp "$tmp/policy"
done
iverilog -g2012 -Wall -s tb_page_layout -o "$tmp/layout" "$page/rb_page_layout.v" "$page/tb_page_layout.v"
vvp "$tmp/layout"
iverilog -g2012 -Wall -s tb_fetch_schedule -o "$tmp/schedtest" "$sched/rb_fetch_schedule.v" "$sched/tb_fetch_schedule.v"
vvp "$tmp/schedtest"
for b in 0 "$burst";do
    iverilog -g2012 -Wall -s tb_schedule -P "tb_schedule.LAYOUT=$layout" -P "tb_schedule.WARM=$warm" -P "tb_schedule.BURST=$b" -o "$tmp/sim" \
        "$base/dram-handoff/rtl/rb_handoff_arbiter.v" "$base/dram-handoff/rtl/rb_dram_handoff.v" \
        "$base/dram-handoff/rtl/rb_memory_handoff.v" "$base/dram-handoff/rtl/fpm_dram_model.v" \
        "$base/gfx-lookahead/rtl/rb_gfx_lookahead.v" "$retain_rtl/rb_split_cache_retain.v" "$sched/rb_bg_fetch_scheduled.v" \
        "$page/rb_page_layout.v" "$sched/rb_fetch_schedule.v" "$sched/tb_schedule.v"
    vvp "$tmp/sim" "+TRACE=$tmp/trace" "+OUT=$out/lines-$b.csv"
done
python3 summarize.py "$out/lines-0.csv" "$out/lines-$burst.csv" "$layout" "$warm" "$burst" > "$out/summary.csv"
echo "PASS: scheduled sequencer exact workload/prefix counts and paired comparison"
cat "$out/summary.csv"
