# Atari8x6

An independent, GPL-licensed C and Verilog research project exploring historically plausible Atari computer designs in an alternate timeline. The primary target is a hypothetical 1992 Atari 826 (65C816 and RAINBOW Lite); a hypothetical 1985 Atari 816 machine configuration may follow. This is not an official Atari product or a historical reconstruction of a shipped machine.

## Status

The RAINBOW-first baseline has passed all migration qualification suites and is adopted on `main` as the single engineering source of truth for the imported RAINBOW scope. The original migration was prepared on `rainbow-baseline-r64` (formerly repository name Atari826). The C reference, functional RTL, and qualification evidence are present; a complete emulated machine is not yet runnable. See [engineering index](docs/INDEX.md) and [qualification status](docs/qualification/rainbow/README.md).

The immediate implementation target is the 1992 Atari 826 with native RAINBOW Lite. The 1985 Atari 816 profile, FPGA prototyping, MiSTer, Tankstick support and other future design considerations are deferred.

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

Use GCC, GNU Make, Python 3, gzip and Icarus Verilog (iverilog/vvp). GTKWave is optional. `make check` still verifies the scaffold only. From the repository root, run the actual imported qualification suites:

```sh
bash tests/rainbow/verify-c.sh
sh src/rainbow/agl09e/run_rtl.sh
sh rtl/rainbow/page-arbitration/run_rtl.sh
sh rtl/rainbow/dram-controller/run_rtl.sh
sh rtl/rainbow/dram-handoff/run_rtl.sh
```

These tests qualify models and functional RTL, not physical ASIC timing or a complete emulator. The historical commit IDs, product names and machine-specific paths remain unchanged.

## License and attribution

New project code and documentation are offered under **GPL-2.0-or-later**, unless explicitly noted otherwise. See [LICENSE](LICENSE), [COPYRIGHT.md](COPYRIGHT.md), [CREDITS.md](CREDITS.md) and [THIRD_PARTY.md](THIRD_PARTY.md). Historical sources are linked in [docs/REFERENCES.md](docs/REFERENCES.md); links and acknowledgements do not grant rights in third-party work.

No proprietary ROMs, firmware, game assets or historical chip-design files are distributed by this repository. Atari names are historical/project identifiers, not a claim of endorsement.
