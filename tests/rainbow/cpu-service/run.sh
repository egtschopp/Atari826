#!/bin/sh
set -eu
cd "$(dirname "$0")"
command -v iverilog >/dev/null && command -v vvp >/dev/null || { echo "BLOCKED: Icarus required";exit 77; }
layout=2;warm="${1:-1}";opt="${2:-7}";policy="${3:-1}";out="profile-${warm}-${opt}-${policy}";mkdir -p "$out"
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
admission="$base/bg-admission/rtl"
iverilog -g2012 -Wall -s tb_gfx_admission -o "$tmp/adm" "$admission/rb_gfx_admission.v" "$admission/tb_gfx_admission.v"
vvp "$tmp/adm"
service="$base/cpu-service/rtl"
for pair in 0:0 "$opt:$policy";do
    o=${pair%:*};p=${pair#*:}
    iverilog -g2012 -Wall -s tb_cpu_replay -P "tb_cpu_replay.LAYOUT=2" -P "tb_cpu_replay.WARM=$warm" -P "tb_cpu_replay.OPT=$o" -P "tb_cpu_replay.POLICY=$p" -o "$tmp/sim" \
        "$base/dram-handoff/rtl/rb_handoff_arbiter.v" "$base/dram-handoff/rtl/rb_dram_handoff.v" \
        "$base/dram-handoff/rtl/rb_memory_handoff.v" "$base/dram-handoff/rtl/fpm_dram_model.v" \
        "$admission/rb_gfx_admission.v" "$retain_rtl/rb_split_cache_retain.v" \
        "$admission/rb_bg_fetch_admission.v" "$page/rb_page_layout.v" "$service/tb_cpu_replay.v"
    vvp "$tmp/sim" "+TRACE=$tmp/trace" "+OUT=$out/lines-$o-$p.csv" "+CPU=$out/cpu-$o-$p.csv" "+EVENT=$out/event-$o-$p.csv"
done
python3 summarize.py "$out" "$warm" "$opt" "$policy" > "$out/summary.csv"
echo "PASS: service contract replay (service and graphics gates reported separately)"
cat "$out/summary.csv"
