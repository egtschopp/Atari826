#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -Isrc/machine \
    tests/machine/test_atari826_bus.c src/machine/atari826_bus.c src/machine/atari826_clock.c -o "$tmp/test"
"$tmp/test"
