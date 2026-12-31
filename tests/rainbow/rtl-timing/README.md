# RSG-09A/B — RTL-timing reconciliation 001

2026-12-30 (Mountain time). Active Atari 826 / RAINBOW Lite engineering.
Additive follow-up to the frozen RSG-09A and RSG-09B C studies. Git baseline
`4c5f2fec0bf151f42382f1ccb4d5b2752a7765d0`, qualified RTL commit
`8e3875a93122b4eeeb7f70aa1a5b76a7f5522fc9` and
[GitHub Actions run 52799520538](https://github.com/egtschopp/Atari8x6/actions/runs/52799520538).
See [handoff RTL](../../../rtl/rainbow/dram-handoff) and frozen
[RSG-09A](../rsg09a) / [RSG-09B](../rsg09b). No changes to RTL or original
qualification artifacts, BOM, machine specifications or product limits.

## Corrected timing basis

50 ns discrete event tick; random/page/refresh service 250/100/300 ns.
The old study used 200/100/200 ns with immediate next bus acceptance.
The integrated RTL's verified same-open-row queued read grant spacing:
 
| | Old abstract | Mode 0 | Mode 1 | Mode 2 chained |
|---|---:|---:|---:|---:|
| Same-row acceptance | 100 ns | 200 ns | 150 ns | 100 ns |
| Row-changing acceptance | 200 ns | 350 ns | 300 ns | 300 ns (ordinary) |
| Refresh service + ordinary handoff | 200 ns | 400 ns | 350 ns | 350 ns |
| Ideal full-word same-row rate | 20 MB/s | 10 MB/s | 13.33 MB/s | 20 MB/s |

MB/s decimal, no competition/refresh/cache effects. Service latency is
not grant spacing. No chain for refresh, write, different row, expired
page or a higher-priority ineligible candidate. This read-only model
uses the measured service and ordinary gaps, reset-on-grant denied-edge
CPU age and CPU drain limit as in RTL. It models an open-row age cutoff
of 150 ticks, refresh every 160 ticks (synthetic pending at t=0 for
continuity with old trace), same 1 KiB row and 512 KiB DRAM. The refresh
counter records conservatively if an outstanding *unaccepted* request
is present at an arrival; zero observed. It is not a pin simulator or
proof of physical refresh row age. The prior RTL run separately tested
actual refresh rows/initialization.

## Reproduce

    sh tests/rainbow/rtl-timing/run.sh

Strict C89 GCC, directed checks and UBSan, exact comparison CSVs.
Optional --generate regenerates both result files. Original trace
generators reused via inclusion with renamed main; old simulator called
without changes. Mode 0/1/2 share new scheduler. 'mode2_serial' permits
CPU requests already queued but not a new GFX request on the preceding
GFX completion edge. 'mode2_queued' hypothesizes next graphics miss
metadata available on that edge (including cache fill visibility); no
registered hardware predecode, extra queue or ability to sustain that
rate has been qualified. CPU queue is synthetic as in the old model;
CPU is modeled by sequential reads in a separate region, not actual
65C816 instruction mix or RDY stalls. Model differences from legacy
include age definition and row timeout as well as latency.

RSG-09A samples seven published groups, eight lines each, 5 variants.
RSG-09B samples original trace patterns 18 phase/alignment/scroll
combinations x eight rows, plus explicitly labeled 800 ns CPU sensitivity,
one-BG repeat and warm cases, zero-sprite diagnostics and extra counts.
70 groups x 5 variants x 144 lines = 50,400 B line runs; A = 280 lines.
Prefetch is charged a separate service window and map shift 32 bytes.
Cold cache reset per line except warm/prefetch groups; warm carries
only tags, not CPU/DRAM timing. Direct unified or split 32+32 only, same
128-byte payload, no extra cache, and no XOR/two-way cost assumed.
A and B retain 400 ns CPU arrivals unless name ends in cpu800; age 8
ticks, CPU cap 4, 57.15 us guarded deadline. Count x width refers to
fully visible sprite rows, not square geometry. No writes, pixel engine,
descriptor fetch, compositing throughput, scanout or real frame timing.
Sprite completion counts only packed words after background prefix;
not actual displayed sprites. Completed time excludes failures, zero
means no passes; never compare maxima across unequal success sets as a
speedup. CPU latency max covers completed transactions only; pending age
and minimum completions also reported. No claims of full frame qualification.

## Selected results

Pass counts / 144 for B, maximum completed time only when all pass.

| B workload | Legacy | Mode 0 | Mode 1 | Mode 2 serial | Mode 2 queued |
|---|---:|---:|---:|---:|---:|
| 1 repeated BG, strip/split, 8x16 | 144 | 0 | 144 | 144 | 144 (42.40 us) |
| 1 repeated BG, strip/split, 20x16 | 144 (35.50 us) | 0 | 48 | 48 | 144 (55.40 us) |
| 1 repeated BG, strip/split, 32x8 | 144 (33.30 us) | 0 | 48 | 48 | 144 (53.10 us) |
| 2 repeated BG, strip/split, 20x16 | 144 (53.80 us) | 0 | 0 | 0 | 0 |
| 2 repeated BG, strip/split, 32x8 | 144 (51.80 us) | 0 | 0 | 0 | 0 |
| 2 distinct 16x16 tile BG, colored prefetch, 16x16 | 144 (57.10 us) | 0 | 0 | 0 | 0 |
| 2 repeated BG, strip/split, 8x16, CPU800 | 144 | 0 | 143 | 144 | 144 (53.80 us) |
| 2 repeated BG, strip/split, 20x16, CPU800 | 144 | 0 | 48 | 48 | 48 |

In A, one repeated BG + 8x16 completes 8/8 in mode1 (53.10us),
mode2_serial (47.25us), mode2_queued (42.75us), vs 0/8 mode0 and 8/8
legacy (26.40us). All six heavier A groups miss in every RTL mode.
In B, one repeated BG +20x16 mode2_queued completes all 11,520
sprite packed requests vs 504 in mode0, 8,245 mode1 and 9,774 mode2_serial.
For two repeated BG +20x16 at CPU400, the total packed graphics prefix
completion rises 38.5% -> 66.3% from mode0 to mode2_queued (about 72%
relative gain), but **no sprite requests are reached**; even backgrounds
alone miss. At CPU800, 20x16 sprite words completed rise from 0 in mode0
to 7,189 (62.4%) mode1, 7,621 (66.2%) mode2_serial and 8,718 (75.7%)
mode2_queued; 48/144 pass. This is sensitivity, not a change to the stress
requirement. Colored prefetch itself costs up to 12 us in mode2_queued
(9.3 us legacy), outside the visible-line budget.

No refresh arrival overrun in the reported line runs; this does not
prove real continuous frame refresh compliance. For one repeated BG
+20x16 mode2_queued, all 143 CPU requests complete each line; max
completed latency 1.15 us, vs 0.8 us old, worst finish slack 1.75 us.
32x8 leaves 4.05 us. These are conditional model results, not guaranteed
hardware capabilities.

## Disposition

Retain old C outputs for history, use this addendum for evaluating
current bandwidth estimates. Do not advertise a two-BG 32-object/
320-pixel simultaneous guarantee. Current first bottleneck in heavy
scenes is the background fetch prefix under CPU contention, not the
sprite count. Retain mode2 as a candidate (positive RTL result), and
prioritize making a contiguous next read available from the existing
graphics pipeline and reducing map/art traffic through the already
planned descriptor/tile-cache work. Require integrated RTL trace replay,
real CPU bridge/load, complete line deadline, actual cache/coherency,
vendor timing and area/cost review before changing guaranteed limits.
512 KiB / 16-bit bus, existing BOM limits and $169 retail target unchanged;
no added silicon or recurring cost approved. Atari 826 emulator remains
the immediate goal; no additional workstream.
