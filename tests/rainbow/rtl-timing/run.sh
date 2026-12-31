#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
for name in test compare_a compare_b; do
    gcc -O2 -std=c89 -pedantic -Wall -Wextra -Werror -I../rsg09b ../rsg09b/atarigl.c ../rsg09b/rsg09a.c ../rsg09b/rsg09b.c timing.c "$name.c" -o "$tmp/$name"
done
"$tmp/test"
gcc -O1 -std=c89 -pedantic -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all -I../rsg09b ../rsg09b/atarigl.c ../rsg09b/rsg09a.c ../rsg09b/rsg09b.c timing.c test.c -o "$tmp/ubsan"
"$tmp/ubsan"
for name in compare_a compare_b; do
    "$tmp/$name" > "$tmp/$name.csv"
    if [ "${1-}" = --generate ]; then
        cp "$tmp/$name.csv" "$name.csv"
    else
        cmp "$tmp/$name.csv" "$name.csv"
    fi
done
echo "PASS: RSG-09A/B timing comparison CSVs"
