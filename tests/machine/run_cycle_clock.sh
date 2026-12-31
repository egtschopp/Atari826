#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT HUP INT TERM
"${CC:-cc}" -std=c99 -pedantic -Wall -Wextra -Werror -O2 -Isrc/machine \
    src/machine/atari826_clock.c tests/machine/test_atari826_clock.c -o "$tmp/test_clock"
"$tmp/test_clock"
