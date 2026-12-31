#!/bin/sh
set -eu
cd "$(dirname "$0")"
command -v iverilog >/dev/null && command -v vvp >/dev/null || { echo "BLOCKED: Icarus Verilog required";exit 77; }
out="${1:-replay-output}"
mkdir -p "$out"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
gcc -O2 -std=c89 -pedantic -Wall -Wextra -Werror ../rsg09a/atarigl.c ../rsg09a/rsg09a.c gen_a.c -o "$tmp/gen_a"
gcc -O2 -std=c89 -pedantic -Wall -Wextra -Werror ../rsg09b/atarigl.c ../rsg09b/rsg09a.c ../rsg09b/rsg09b.c gen_b.c -o "$tmp/gen_b"
"$tmp/gen_a" >"$tmp/a.txt"
"$tmp/gen_b" >"$tmp/b.txt"
base=../../../rtl/rainbow
for pair in 0:1 1:1 2:0 2:1; do
    mode=${pair%:*};look=${pair#*:}
    iverilog -g2012 -Wall -s tb_replay -P tb_replay.MODE="$mode" -P tb_replay.LOOK="$look" -o "$tmp/sim" \
        "$base/dram-handoff/rtl/rb_handoff_arbiter.v" "$base/dram-handoff/rtl/rb_dram_handoff.v" \
        "$base/dram-handoff/rtl/rb_memory_handoff.v" "$base/dram-handoff/rtl/fpm_dram_model.v" \
        "$base/gfx-lookahead/rtl/rb_gfx_lookahead.v" tb_replay.v
    for study in a b; do
        vvp "$tmp/sim" "+TRACE=$tmp/$study.txt" "+OUT=$out/$study-$mode-$look.csv"
    done
done
python3 summarize.py "$out" >"$out/summary.csv"
echo "PASS: trace counts and sprite prefixes agree with frozen C results"
cat "$out/summary.csv"
