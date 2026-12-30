# Atari826

An independent, GPL-licensed C and Verilog research project exploring historically plausible Atari computer designs in an alternate timeline. The primary target is a hypothetical 1992 Atari 826 (65C816 and RAINBOW Lite); a hypothetical 1985 Atari 816 machine configuration may follow. This is not an official Atari product or a historical reconstruction of a shipped machine.

## Status

Initial repository scaffold only. No CPU, graphics engine, ROM, emulator or RTL implementation is included yet. Earlier project research and validated experiments remain in their existing archives until deliberately imported with provenance and tests.

## Architecture

- Plain C functional reference, with explicit machine, bus, CPU and memory state.
- RAINBOW graphics and AtariGL capabilities are separate from the CPU instruction set.
- Native 826 graphics use RAINBOW Lite; legacy compatibility is optional via KERI.
- The 826 and 816 may share CPU, memory, I/O and audio components, while keeping machine-specific timing and graphics separate.
- Reuse Atari800 components only when their behavior, dependencies and license fit. Keep the existing Atari800 fork as an independent reference.
- Use Verilog and shared test vectors where useful; functional test success does not establish physical silicon timing or performance.

## Layout

| Path | Purpose |
| --- | --- |
| `src/cpu/` | Processor core |
| `src/bus/` | Address decoding, arbitration and bus timing |
| `src/memory/` | Memory devices and controllers |
| `src/rainbow/` | Graphics and AtariGL reference integration |
| `src/audio/` | Audio devices and mixing |
| `src/io/` | Input, storage and host I/O |
| `src/keri/` | Optional legacy compatibility interfaces |
| `src/machine/` | Machine configuration and initialization |
| `rtl/` | Verilog candidates and simulation |
| `tests/` | Functional tests and shared test vectors |
| `docs/` | Design notes and references |

## Getting started

Use GNU Make and a C compiler for future C work; Icarus Verilog and GTKWave are intended for RTL experiments. For now, `make check` verifies the scaffold and `make` prints the available targets. There is no runnable emulator yet.

## License and attribution

New project code and documentation are offered under **GPL-2.0-or-later**, unless explicitly noted otherwise. See [LICENSE](LICENSE), [COPYRIGHT.md](COPYRIGHT.md), [CREDITS.md](CREDITS.md) and [THIRD_PARTY.md](THIRD_PARTY.md). Historical sources are linked in [docs/REFERENCES.md](docs/REFERENCES.md); links and acknowledgements do not grant rights in third-party work.

No proprietary ROMs, firmware, game assets or historical chip-design files are distributed by this initial repository. Atari names are historical/project identifiers, not a claim of endorsement.
