# RSG-09 — two-background map-fetch scheduling study 001

2026-12-30 Mountain time. Follow-up to the qualified
[original trace replay](../rtl-replay) on candidate branch rainbow-lookahead
at 5049ef5482a8d4bf8bec266aad3ea6e7c4e8d162. No change to prior RTL,
graphics lookahead, cache size, original traces, historical requirements,
BOM or product specifications.

## Why it matters

The original two 8x8 BG trace interleaves a map word and art words for
each tile. Map and art generally reside in different 1 KiB DRAM rows.
Even a cache-hit art read consumes time; repeated page switches and
CPU contention starve sprite requests. Prior RTL control, repeated BG
+20 medium sprites, completed 30,744 of 46,368 packed words across
144 samples and zero sprite words.

## Candidate schedules

1. **Baseline** (b0): same frozen trace order, split direct cache 32 map
   +32 art words, full BG atlas, 4-image sprite strip, 4 repeated IDs per
   layer or all distinct. Same 3 phases, 3 byte alignments, 2 scroll
   offsets, 8 rows. Cold cache per line; no warm/blank bandwidth credit.
2. **Map batching**: fetch B contiguous 16-bit map entries into the
   existing 32-word map partition; then consume each original map entry
   and art sequence in original tile order. Repeat. B=2/3/4/5/6/7/8/
   10/12/16/24/32 screened. Every prefetched map word is charged
   explicitly, including original re-read (cache hit if resident).
   Contiguous distinct map addresses cannot collide inside this block
   since B<=32. No separate map FIFO, new data storage, skipped original
   art access or stale descriptor assumption. Generator asserts the
   exact original sequence after removing only labeled extra map reads.
   One small batch counter/phase control and address generation needed;
   storage uses existing cache. Must qualify actual map data decode,
   prefetch completion and native pipeline stalls before choosing gates.
3. **Conditional page packing** (repeat only): repeated 4-tile full
   atlas uses 128 bytes, placed at start of a DRAM page; map row at
   byte 128+row*82, sample row positions 0/4/8. 41 entries max (82
   bytes), ten such rows fit with atlas, no overlap. Different page
   per BG; sprite placement unchanged. This is a physical layout
   change in same 512 KiB, not a claim original placements unchanged.
   One 240px screen has 30 eight-pixel tile rows (31 if vertically
   scrolled). With 30 rows, 3 page bands/layer require 3,072 bytes
   versus 2,588 bytes tightly packed (30*82+128), +484 bytes/layer
   including two extra 128-byte art copies and alignment. Total +968
   bytes for two layers, no added memory chip. 31 rows need 4 bands,
   increased footprint. Requires band-specific map/art base selection,
   duplicate immutable tiles/coherency and address/control scheduling;
   no unqualified assumption of native per-band pointer hardware.
   Not applicable to arbitrary distinct art. Compare as a conditional
   sensitivity, not preferred if simple batching suffices.

Seven scenes including two repeated BG only, 8/16/20 medium sprites,
32 small sprites, distinct 20, and repeat 20 CPU800 sensitivity.
400 ns synthetic CPU arrival and 57.15us deadline remain the stress
requirement. 169 C groups x144 =24,336 line simulations (corrected
timing model). Select baseline, batch4 and batch32 for every scene,
plus pagepack b0/b4 for repeated 20 medium and 32 small CPU400:
25 x144=3,600 RTL windows at Mode2 queued. Existing pin-checked replay
bench unchanged. Compare actual RTL baseline to prior matching control.
Same C and RTL cache model limitations: trace generator knows map/atlas
addresses, not a functional map decoder; pin-level read data uses a
fixture, not actual tilemap contents; behavior assumes source can
generate independent miss in half ideal cycle and paired cache lookup,
not synthesized cache hardware. No descriptor, compositing, line-buffer
write/scanout bandwidth or CPU bridge. Added map reads count toward
all requests, sprites counted only after entire background prefix.
Never compare requests totals across batch sizes as pixel throughput
(the schedule adds reads); compare same sprite-word denominator, full
deadline success, CPU service and worst finish for successful lines.
No increased payload capacity, DRAM clock or added external parts
proposed; physical area/timing/yield and actual pipeline cost unqualified.

## Reproducibility

`sh tests/rainbow/bg-fetch/run.sh` builds strict C, compares exact
screening.csv, generates traces and replays through unchanged RTL.
One result row per group. GitHub Actions background fetch workflow.
Measurements pending run; screening is preliminary C only.

**Measured results:** [RESULTS.md](RESULTS.md), [summary.csv](summary.csv)
record passing source commit and actual RTL metrics. Four-entry batch
recommended as candidate, not native hardware or universal pass.
