# RAINBOW baseline migration verification — revision 64

**Verified migration baseline.** Git main is authoritative for the migrated engineering scope. The handoff candidate initially lacked RTL simulation, but the unchanged imported baseline has now passed the functional qualification gate in GitHub Actions. No changed hardware capability, timeline, cost or production performance commitment.

- Source: Atari-1992-Product-BOM-Baseline-001.md, revision 64, 2026-12-29.
- Specification candidate: [RAINBOW baseline 0.1](../../hardware/atari826/specifications/RAINBOW-baseline-0.1.md).
- [Historical qualification evidence](qualification-history.md) preserves reported desktop and modeled evidence separately.
- [Import manifest](import-manifest.json) records original archive, member, SHA-256 and Git path. Original seven archives were retrieved at current Library version 0, and ZIP integrity and byte identity with prior local packages confirmed. No source RTL/C/test/vector modifications. Large historical CSVs are losslessly gzip-compressed, not recomputed or replaced; the supplier README excludes commercial negotiation planning, which remains in Library. Repository copies of older C controls and RTL are frozen benchmark snapshots, not separately maintained implementations. New work must not change those controls.
- Raw C result log: [host migration run](host-migration-run.log). GCC 14.2.0 Linux, strict C89, -O2, -pedantic -Wall -Wextra -Werror. Fresh execution of all 31 AGL tests, RSG-09A and RSG-09B unit tests passed. AGL-09E 16,384 arbitration vectors regenerated exactly. AGL-09E timing and cost CSVs, RSG-09A qualification CSV, RSG-09B qualification and prefetch CSVs, DRAM supplier timing CSV regenerated and matched exact archived bytes. UBSan not rerun; prior evidence retained. No hardware or performance sign-off.
- All four original shell RTL runners checked with sh -n. All return exit 77 here because iverilog/vvp are unavailable. Original desktop pass records (16,384 baseline arbiter, 49+16,384 page-aware, original integrated DRAM 15 directed checks + 2 clients + 400 reads + 512 rows twice, 200/350 ns acceptance) remain valid evidence for unchanged source. The handoff candidate predicted 200/150/100 ns same-row modes remains unverified. These statements describe the historical import-time environment and evidence; the following Actions result supersedes the pending simulation status.

## Reproduce from repository root

```sh
bash tests/rainbow/verify-c.sh
sh src/rainbow/agl09e/run_rtl.sh
sh rtl/rainbow/page-arbitration/run_rtl.sh
sh rtl/rainbow/dram-controller/run_rtl.sh
sh rtl/rainbow/dram-handoff/run_rtl.sh
```

Original runner locations and relative paths are retained. Run from a clean checkout with GCC, Python 3, gzip, Icarus Verilog and vvp. GTKWave is optional. The existing root Makefile remains the project scaffold; the commands above exercise actual imported engineering code. Do not claim make test alone exercises RAINBOW. GitHub Actions now runs these unchanged scripts; no emulator machine profile, component or engineering workstream has been created.

The verified handoff transfers only the migrated engineering sections/packages; the full product BOM, unmigrated research and corporate planning remain in Library. Preserve original historical results and do not treat later physical/ASIC/BOM gates as passed.

## GitHub Actions qualification — 2026-12-30

[Run 52799520538](https://github.com/egtschopp/Atari8x6/actions/runs/52799520538), job 163433104149, attempt 1, successful on Ubuntu 24.04 with GCC 13.3.0 and Icarus Verilog 12.0 (stable). Exact tested commit: [`8e3875a93122b4eeeb7f70aa1a5b76a7f5522fc9`](https://github.com/egtschopp/Atari8x6/commit/8e3875a93122b4eeeb7f70aa1a5b76a7f5522fc9). [Selected original log lines](actions-52799520538-results.log) preserve the observed results; full logs remain in the linked run. All 31 C suites, original vectors, RSG studies and archived CSV reproduction passed. Original arbiter 16,384 vectors; page-aware 49 directed + 16,384 random comparisons; original integrated DRAM startup, 15 checks + 2 clients, 400 reads, 512 rows twice and 200/350 ns directed min/max acceptance spacing reproduced.

| Mode | Queued same-row read interval | Handshake overhead | Peak sequential 16-bit payload (derived) | Chained grants in full bench |
|---|---:|---:|---:|---:|
| 0 | 200 ns | 100 ns | 10 MB/s | 0 |
| 1 | 150 ns | 50 ns | 13.33 MB/s | 0 |
| 2 | 100 ns | 0 ns | 20 MB/s | 8 |

Each mode passed 8 queued reads, turnaround/page change, cross-owner completion tags and byte read, 21 serial checks plus 2 contending clients, 400 reads across refresh, and two visits to each of 512 rows. Max observed row gap 4.09635 ms for all modes vs 8 ms limit. Mode 2 directed VCD generated; no waveform artifact was uploaded in this run. Icarus timescale warning on historical arbiter and checkout Node warning were non-fatal. No failures. The 100 ns result is same-row read chaining, not universal bus spacing; peak payload is arithmetic excluding competing traffic, refresh and rendering. Physical DRAM electrical timing, ASIC synthesis/STA/area/power/yield, historical component availability, CPU bridge/CDC, full pipeline deadlines and commercial cost remain open. Update the C bandwidth model against actual acceptance spacing before native throughput claims.

Qualification workflow remains available in GitHub Actions with the original branch push trigger and manual dispatch. The handoff documentation commit changes no engineering implementation, test or archived report bytes.
