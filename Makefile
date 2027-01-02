# SPDX-License-Identifier: GPL-2.0-or-later
.PHONY: help check test atari826-headless test-csi09

help:
	@printf '%s\n' 'Atari8x6: repository layout and scaffold checks' 'make check - verify the initial layout' 'make test  - run scaffold checks' 'make atari826-headless - build the CSI-09 trial emulator' 'make test-csi09 - qualify the headless emulator and CSI-08 controls'

check:
	@set -e; for file in README.md LICENSE COPYRIGHT.md CREDITS.md THIRD_PARTY.md docs/REFERENCES.md; do test -s "$$file"; done
	@set -e; for dir in src/cpu src/bus src/memory src/rainbow src/audio src/io src/keri src/machine rtl tests docs; do test -d "$$dir"; done
	@printf '%s\n' 'PASS: initial repository layout and documentation'

test: check

MACHINE_SOURCES := $(wildcard src/machine/atari826_*.c)
MACHINE_HEADERS := $(wildcard src/machine/atari826_*.h)
atari826-headless: build/atari826-headless
build/atari826-headless: tools/atari826-headless.c $(MACHINE_SOURCES) $(MACHINE_HEADERS)
	mkdir -p build
	$(CC) -std=c99 -Wall -Wextra -Werror -pedantic -O2 -Isrc/machine tools/atari826-headless.c $(MACHINE_SOURCES) -o $@

test-csi09:
	sh tests/machine/run_csi09.sh
