#!/bin/bash
set -euo pipefail
export LC_ALL=C
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
flags=(-std=c89 -pedantic -Wall -Wextra -Werror -O2)
cd "$ROOT/src/rainbow/agl09e"
gcc "${flags[@]}" -c atarigl.c -o "$tmp/agl.o"
for f in test_agl*.c; do
 gcc "${flags[@]}" "$tmp/agl.o" "$f" -o "$tmp/test"
 if [[ $f = test_agl09e.c ]]; then "$tmp/test" "$tmp/vectors.txt"; cmp "$tmp/vectors.txt" rtl/arbiter-vectors.txt; else "$tmp/test"; fi
 echo "PASS $f"
done
gcc "${flags[@]}" "$tmp/agl.o" qualify_agl09e.c -o "$tmp/qual"; "$tmp/qual" > "$tmp/timing.csv"; cmp "$tmp/timing.csv" timing-qualification.csv; echo "PASS AGL-09E timing CSV exact"
python3 cost_agl09e.py > "$tmp/cost.csv"; cmp cost-qualification.csv "$tmp/cost.csv"; echo "PASS AGL-09E cost CSV exact"
for study in rsg09a rsg09b dram-supplier; do
 cd "$ROOT/tests/rainbow/$study"
 if [[ $study = dram-supplier ]]; then
 gcc "${flags[@]}" atarigl.c qualify.c -o "$tmp/qual"; "$tmp/qual" > "$tmp/timing.csv"; cmp "$tmp/timing.csv" timing.csv; echo "PASS DRAM supplier timing CSV exact"; continue
 fi
 src=(atarigl.c rsg09a.c); [[ $study != rsg09b ]] || src+=(rsg09b.c)
 gcc "${flags[@]}" "${src[@]}" test.c -o "$tmp/test"; "$tmp/test"; echo "PASS $study tests"
 gcc "${flags[@]}" "${src[@]}" qualify.c -o "$tmp/qual"; "$tmp/qual" > "$tmp/q.csv"; gzip -dc qualification.csv.gz | cmp - "$tmp/q.csv"; echo "PASS $study qualification CSV exact"
 if [[ $study = rsg09b ]]; then gcc "${flags[@]}" "${src[@]}" prefetch.c -o "$tmp/prefetch"; "$tmp/prefetch" > "$tmp/p.csv"; cmp prefetch.csv "$tmp/p.csv"; echo "PASS $study prefetch CSV exact"; fi
done
