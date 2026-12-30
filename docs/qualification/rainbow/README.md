# RAINBOW baseline migration verification — revision 64

**Staging only. Library is authoritative until the complete applicable regression and explicit handoff.** No changed hardware capability, timeline, cost or performance commitment. In particular the handoff candidate has never passed RTL simulation at the time of import.

- Source: Atari-1992-Product-BOM-Baseline-001.md, revision 64, 2026-12-29.
- Specification candidate: [RAINBOW baseline 0.1](../../hardware/atari826/specifications/RAINBOW-baseline-0.1.md).
- [Historical qualification evidence](qualification-history.md) preserves reported desktop and modeled evidence separately.
- [Import manifest](import-manifest.json) records original archive, member, SHA-256 and Git path. Original seven archives were retrieved at current Library version 0, and ZIP integrity and byte identity with prior local packages confirmed. No source RTL/C/test/vector modifications. Large historical CSVs are losslessly gzip-compressed, not recomputed or replaced; the supplier README excludes commercial negotiation planning, which remains in Library. Repository copies of older C controls and RTL are frozen benchmark snapshots, not separately maintained implementations. New work must not change those controls.
- Raw C result log: [host migration run](host-migration-run.log). GCC 14.2.0 Linux, strict C89, -O2, -pedantic -Wall -Wextra -Werror. Fresh execution of all 31 AGL tests, RSG-09A and RSG-09B unit tests passed. AGL-09E 16,384 arbitration vectors regenerated exactly. AGL-09E timing and cost CSVs, RSG-09A qualification CSV, RSG-09B qualification and prefetch CSVs, DRAM supplier timing CSV regenerated and matched exact archived bytes. UBSan not rerun; prior evidence retained. No hardware or performance sign-off.
- All four original shell RTL runners checked with sh -n. All return exit 77 here because iverilog/vvp are unavailable. Original desktop pass records (16,384 baseline arbiter, 49+16,384 page-aware, original integrated DRAM 15 directed checks + 2 clients + 400 reads + 512 rows twice, 200/350 ns acceptance) remain valid evidence for unchanged source. The handoff candidate predicted 200/150/100 ns same-row modes remains unverified. Must not transfer RTL authority until these checks are reproduced or discrepancies resolved.

## Reproduce from repository root

```sh
bash tests/rainbow/verify-c.sh
sh src/rainbow/agl09e/run_rtl.sh
sh rtl/rainbow/page-arbitration/run_rtl.sh
sh rtl/rainbow/dram-controller/run_rtl.sh
sh rtl/rainbow/dram-handoff/run_rtl.sh
```

Original runner locations and relative paths are retained. Run from a clean checkout with GCC, Python 3, gzip, Icarus Verilog and vvp. GTKWave is optional. The existing root Makefile remains the project scaffold; the commands above exercise actual imported engineering code. Do not claim make test alone exercises RAINBOW. No new CI, emulator machine profile, component or engineering workstream has been created.

After all applicable regressions, record the exact verified Git commit and transfer only the migrated sections/packages in the Library checkpoint. Never delete the original historical results or treat later physical/ASIC/BOM gates as passed.
