#!/bin/sh
set -eu
cd "$(dirname "$0")"
command -v iverilog >/dev/null && command -v vvp >/dev/null || { echo "BLOCKED: Icarus required";exit 77; }
warm="${1:-1}";burst="${2:-4}";budget="${3:-16}";out="profile-${warm}-${burst}-${budget}";mkdir -p "$out"
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT HUP INT TERM
gcc -std=c89 -pedantic -Wall -Wextra -Werror -O2 ../rsg09b/atarigl.c ../rsg09b/rsg09a.c ../rsg09b/rsg09b.c gen.c -o "$tmp/gen"
"$tmp/gen" 2 > "$tmp/trace-2"
"$tmp/gen" 4 > "$tmp/trace-4"
base=../../../rtl/rainbow
native="$base/bg-distinct/rtl"
retain_rtl="$base/bg-retain/rtl"
cache="$base/bg-overlap/rtl"
page="$base/bg-page/rtl"
sched="$base/bg-deadline/rtl"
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
iverilog -g2012 -Wall -s tb_fetch_deadline -o "$tmp/schedtest" "$sched/rb_fetch_deadline.v" "$sched/tb_fetch_deadline.v"
vvp "$tmp/schedtest"
for pair in 2:0 4:0 "4:$burst";do
    layout=${pair%:*};b=${pair#*:}
    iverilog -g2012 -Wall -s tb_deadline -P "tb_deadline.LAYOUT=$layout" -P "tb_deadline.WARM=$warm" -P "tb_deadline.BURST=$b" -P "tb_deadline.TILE_TICKS=$budget" -o "$tmp/sim" \
        "$base/dram-handoff/rtl/rb_handoff_arbiter.v" "$base/dram-handoff/rtl/rb_dram_handoff.v" \
        "$base/dram-handoff/rtl/rb_memory_handoff.v" "$base/dram-handoff/rtl/fpm_dram_model.v" \
        "$base/gfx-lookahead/rtl/rb_gfx_lookahead.v" "$retain_rtl/rb_split_cache_retain.v" "$sched/rb_bg_fetch_deadline.v" \
        "$page/rb_page_layout.v" "$sched/rb_fetch_deadline.v" "$sched/tb_deadline.v"
    vvp "$tmp/sim" "+TRACE=$tmp/trace-$layout" "+OUT=$out/lines-$layout-$b.csv" "+CPU=$out/cpu-$layout-$b.csv"
done
python3 summarize.py "$out" "$warm" "$burst" "$budget" > "$out/summary.csv"
echo "PASS: deadline scheduler functional replay and paired comparison (performance gate reported separately)"
cat "$out/summary.csv"
