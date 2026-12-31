# SPDX-License-Identifier: GPL-2.0-or-later
.PHONY: help check test

help:
	@printf '%s\n' 'Atari8x6: repository layout and scaffold checks' 'make check - verify the initial layout' 'make test  - run scaffold checks (no emulator tests yet)'

check:
	@set -e; for file in README.md LICENSE COPYRIGHT.md CREDITS.md THIRD_PARTY.md docs/REFERENCES.md; do test -s "$$file"; done
	@set -e; for dir in src/cpu src/bus src/memory src/rainbow src/audio src/io src/keri src/machine rtl tests docs; do test -d "$$dir"; done
	@printf '%s\n' 'PASS: initial repository layout and documentation'

test: check
