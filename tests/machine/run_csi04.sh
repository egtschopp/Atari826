#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
root=$PWD;src=$root/src/machine;test=$root/tests/machine;base=$root/rtl/rainbow
mode=$1;warm=$2;offset=$3;opt=$4;policy=$5
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -I"$src" \
  "$test/test_atari826_rainbow.c" "$src/atari826_rainbow.c" "$src/atari826_bus.c" "$src/atari826_clock.c" -o "$tmp/unit"
"$tmp/unit"
cc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -I"$src" \
  "$test/compare_csi04.c" "$src/atari826_rainbow.c" "$src/atari826_cpu816.c" "$src/atari826_bus.c" "$src/atari826_clock.c" -o "$tmp/compare"
cd "$root/tests/rainbow/cpu-program"
python3 make_program.py > "$tmp/program.hex"
gcc -std=c89 -pedantic -Wall -Wextra -Werror -O2 ../rsg09b/atarigl.c ../rsg09b/rsg09a.c ../rsg09b/rsg09b.c ../cpu-service/gen.c -o "$tmp/gen"
"$tmp/gen" 2 > "$tmp/trace"
if [ "$mode" = program ];then top=tb_cpu_program;orig="$base/cpu-program/rtl/$top.v";params="-P$top.OFFSET=$offset"
else top=tb_cpu_replay;orig="$base/cpu-service/rtl/$top.v";params="";fi
python3 "$test/instrument_csi04.py" "$mode" "$orig" "$base/cpu-program/rtl/cpu816_diag_bfm.v" "$tmp/tb.v" "$tmp/bfm.v"
cd "$tmp"
if [ "$mode" = program ];then bfm=bfm.v;else bfm=;fi
iverilog -g2012 -Wall -s "$top" -P"$top.LAYOUT=2" -P"$top.WARM=$warm" -P"$top.OPT=$opt" -P"$top.POLICY=$policy" $params -o sim \
    "$base/dram-handoff/rtl/rb_handoff_arbiter.v" "$base/dram-handoff/rtl/rb_dram_handoff.v" "$base/dram-handoff/rtl/rb_memory_handoff.v" "$base/dram-handoff/rtl/fpm_dram_model.v" \
    "$base/bg-admission/rtl/rb_gfx_admission.v" "$base/bg-retain/rtl/rb_split_cache_retain.v" "$base/bg-admission/rtl/rb_bg_fetch_admission.v" "$base/bg-page/rtl/rb_page_layout.v" \
    "$base/cpu-bridge/rtl/rb_cpu_bridge.v" "$base/cpu-envelope/rtl/rb_cpu_retire_adapter.v" $bfm tb.v
vvp sim "+TRACE=$tmp/trace" "+OUT=$tmp/lines.csv" "+PROGRAM=$tmp/program.hex" "+CPU=$tmp/cpu.csv" "+EVENT=$tmp/events.csv"
"$tmp/compare" csi04.trace program.hex "$offset" "$mode" "$opt" "$policy"
