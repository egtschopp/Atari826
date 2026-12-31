#!/bin/sh
set -eu
cd "$(dirname "$0")"
command -v iverilog >/dev/null && command -v vvp >/dev/null || { echo "BLOCKED: Icarus required";exit 77; }
layout=2;warm="${1:-1}";opt="${2:-7}";out="profile-${warm}-${opt}";mkdir -p "$out"
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT HUP INT TERM
gcc -std=c89 -pedantic -Wall -Wextra -Werror -O2 ../rsg09b/atarigl.c ../rsg09b/rsg09a.c ../rsg09b/rsg09b.c gen.c -o "$tmp/gen"
"$tmp/gen" "$layout" > "$tmp/trace"
base=../../../rtl/rainbow
native="$base/bg-distinct/rtl"
retain_rtl="$base/bg-retain/rtl"
cache="$base/bg-overlap/rtl"
page="$base/bg-page/rtl"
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
bubble="$base/bg-bubble/rtl"
iverilog -g2012 -Wall -s tb_bubble_errors -o "$tmp/buberrors" "$bubble/rb_bg_fetch_bubble.v" "$bubble/tb_bubble_errors.v"
vvp "$tmp/buberrors"
for o in 0 "$opt";do
    iverilog -g2012 -Wall -s tb_bubble -P "tb_bubble.LAYOUT=2" -P "tb_bubble.WARM=$warm" -P "tb_bubble.OPT=$o" -o "$tmp/sim" \
        "$base/dram-handoff/rtl/rb_handoff_arbiter.v" "$base/dram-handoff/rtl/rb_dram_handoff.v" \
        "$base/dram-handoff/rtl/rb_memory_handoff.v" "$base/dram-handoff/rtl/fpm_dram_model.v" \
        "$base/gfx-lookahead/rtl/rb_gfx_lookahead.v" "$retain_rtl/rb_split_cache_retain.v" \
        "$bubble/rb_bg_fetch_bubble.v" "$page/rb_page_layout.v" "$bubble/tb_bubble.v"
    vvp "$tmp/sim" "+TRACE=$tmp/trace" "+OUT=$out/lines-$o.csv" "+CPU=$out/cpu-$o.csv"
done
python3 summarize.py "$out" "$warm" "$opt" > "$out/summary.csv"
echo "PASS: bubble bypass exact sequence and paired functional qualification"
cat "$out/summary.csv"
