#!/bin/sh
set -eu
cd "$(dirname "$0")"
if ! command -v iverilog >/dev/null || ! command -v vvp >/dev/null; then
  echo "BLOCKED: install Icarus Verilog (iverilog and vvp) to run RTL qualification."
  exit 77
fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cp rtl/arbiter-vectors.txt "$tmp/"
iverilog -g2012 -Wall -s tb_rb_arbiter -o "$tmp/sim" rtl/rb_arbiter.v rtl/tb_rb_arbiter.v
(cd "$tmp" && vvp ./sim)
