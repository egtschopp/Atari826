#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
root=$PWD;src=$root/src/machine;test=$root/tests/machine;base=$root/rtl/rainbow
warm=$1;offset=$2;opt=$3;policy=$4
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -I"$src" \
  "$test/test_atari826_cpu816.c" "$src/atari826_cpu816.c" "$src/atari826_bus.c" "$src/atari826_clock.c" -o "$tmp/unit"
cc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -I"$src" \
  "$test/compare_csi03.c" "$src/atari826_cpu816.c" "$src/atari826_bus.c" "$src/atari826_clock.c" -o "$tmp/compare"
cd "$root/tests/rainbow/cpu-program"
python3 make_program.py > "$tmp/program.hex"
"$tmp/unit" "$tmp/program.hex"
gcc -std=c89 -pedantic -Wall -Wextra -Werror -O2 ../rsg09b/atarigl.c ../rsg09b/rsg09a.c ../rsg09b/rsg09b.c ../cpu-service/gen.c -o "$tmp/gen"
"$tmp/gen" 2 > "$tmp/trace"
python3 "$test/instrument_csi03.py" "$base/cpu-program/rtl/tb_cpu_program.v" "$base/cpu-program/rtl/cpu816_diag_bfm.v" "$tmp/tb.v" "$tmp/bfm.v"
cd "$tmp"
iverilog -g2012 -Wall -s tb_cpu_program -Ptb_cpu_program.LAYOUT=2 -Ptb_cpu_program.WARM="$warm" -Ptb_cpu_program.OPT="$opt" -Ptb_cpu_program.POLICY="$policy" -Ptb_cpu_program.OFFSET="$offset" -o sim \
    "$base/dram-handoff/rtl/rb_handoff_arbiter.v" "$base/dram-handoff/rtl/rb_dram_handoff.v" "$base/dram-handoff/rtl/rb_memory_handoff.v" "$base/dram-handoff/rtl/fpm_dram_model.v" \
    "$base/bg-admission/rtl/rb_gfx_admission.v" "$base/bg-retain/rtl/rb_split_cache_retain.v" "$base/bg-admission/rtl/rb_bg_fetch_admission.v" "$base/bg-page/rtl/rb_page_layout.v" \
    "$base/cpu-bridge/rtl/rb_cpu_bridge.v" "$base/cpu-envelope/rtl/rb_cpu_retire_adapter.v" bfm.v tb.v
vvp sim "+TRACE=$tmp/trace" "+OUT=$tmp/lines.csv" "+PROGRAM=$tmp/program.hex"
"$tmp/compare" csi03.trace program.hex "$offset"
