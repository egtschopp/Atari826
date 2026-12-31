#!/bin/sh
set -eu
cd "$(dirname "$0")"
command -v iverilog >/dev/null && command -v vvp >/dev/null || { echo "BLOCKED: Icarus Verilog required";exit 77; }
out="${1:-bg-output}"
mkdir -p "$out"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
gcc -std=c89 -pedantic -Wall -Wextra -Werror -O2 -I../rsg09b ../rsg09b/atarigl.c ../rsg09b/rsg09a.c ../rsg09b/rsg09b.c ../rtl-timing/timing.c study.c -o "$tmp/study"
"$tmp/study" > "$out/screening.csv"
cmp screening.csv "$out/screening.csv"
"$tmp/study" --trace > "$tmp/trace"
base=../../../rtl/rainbow
iverilog -g2012 -Wall -s tb_replay -P tb_replay.MODE=2 -P tb_replay.LOOK=1 -o "$tmp/sim" \
    "$base/dram-handoff/rtl/rb_handoff_arbiter.v" "$base/dram-handoff/rtl/rb_dram_handoff.v" \
    "$base/dram-handoff/rtl/rb_memory_handoff.v" "$base/dram-handoff/rtl/fpm_dram_model.v" \
    "$base/gfx-lookahead/rtl/rb_gfx_lookahead.v" ../rtl-replay/tb_replay.v
vvp "$tmp/sim" "+TRACE=$tmp/trace" "+OUT=$out/lines.csv"
python3 summarize.py "$out/lines.csv" > "$out/summary.csv"
echo "PASS: exact C screening and selected RTL trace/prefix counts"
cat "$out/summary.csv"
