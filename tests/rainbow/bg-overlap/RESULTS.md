# Overlapped map decode qualification — candidate 002

2026-12-30 Mountain time. Tested commit `d40456c7b2fd0b99a0cb924776c952a2817d8c30`.
[Actions run 52918608099](https://github.com/egtschopp/Atari8x6/actions/runs/52918608099),
[job 163833069379](https://github.com/egtschopp/Atari8x6/actions/runs/52918608099/job/163833069379),
[per-window and aggregate CSV](https://github.com/egtschopp/Atari8x6/actions/runs/52918608099/artifacts/18309723481).
Icarus Verilog on Ubuntu 24.04. [Summary](summary.csv).
Compare [native candidate 001](../bg-native/RESULTS.md), tested
4f0c9ec786caec16a69f8127d1f6b6feb5616902 and its unchanged workload generator.
No changes to main.

## Functional verification

All directed tests and 1,022 integration windows passed. The cache tests
exercise prior hazards, simultaneous independent map/art reads,
map port exclusion and pending same-slot map fill suppression.
The decode error suite also checks an invalid next tile after two
valid art words from the first tile; no invalid tile art accesses.
Every ordered logical map/art access and output data/palette checked
including late responses, plus 14 short/clip tests. Prior Mode 2 DRAM,
refresh, arbitration and lookahead logic unchanged. Separate graphics
lookahead regression passed. Historical RSG-09 trace replay workflow
was still running when recorded.

## Timing

Two backgrounds, 128B split cache, 57.15us guard, 20MHz, 16-bit bus,
same CPU request schedule, actual DRAM refresh, cold-cache line windows,
same reference request sequence. Pass means deadline completion, not
functional correctness.

| Content | CPU period | Native pass | Overlap pass | Native sprite words | Overlap sprite words | Overlap worst successful time |
|---|---:|---:|---:|---:|---:|---:|
| Repeat BG only | 400ns | 144/144 | 144/144 | — | — | 38.20us |
| Repeat 8 x 16 | 400ns | 144/144 | 144/144 | 4608/4608 | 4608/4608 | 47.35us |
| Repeat 16 x 16 | 400ns | 48/144 | 144/144 | 7849/9216 | 9216/9216 | 55.65us |
| Repeat 20 x 16 | 400ns | 48/144 | 89/144 | 8617/11520 | 10947/11520 | 55.65us |
| Repeat 32 x 8 | 400ns | 48/144 | 138/144 | 7758/9216 | 9188/9216 | 55.70us |
| Distinct 20 x 16 | 400ns | 0/144 | 0/144 | 0/11520 | 0/11520 | — |
| Repeat 20 x 16 | 800ns | 144/144 | 144/144 | 11520/11520 | 11520/11520 | 51.55us |

All-pass comparable worst-window completion times:
* BG only: 43.90us -> 38.20us, 5.70us = **114 clocks** recovered.
  That exceeds the prior 110-clock gap to ideal replay (38.40us) by
  4 clocks. This is a difference of measured worst completion times,
  not a claim that every individual window recovered 114 cycles.
* 8 x 16, CPU400: 53.25us -> 47.35us, 118 clocks.
* 20 x 16, CPU800: 55.65us -> 51.55us, 82 clocks.

Repeated workloads have 11,520 overlapping map consumes per group
(80 per window); the distinct workload executes 6,264 before cutoff.
Overlap changes request scheduling and Mode 2 chain opportunities, so
net cycle recovery is not just the number of overlapped map consumes.
Worst-success deltas for partially completed groups are not comparable
as worst-case bounds: more difficult lines become successful. The
CSV retains these deltas for audit, not as regression claims.

At CPU400 minimum 143 CPU completions across all windows and maximum
observed CPU latency 1150ns across workload groups, no pending CPU age
at cutoff. CPU800 minimum 72 and max 900ns. No illegal chain or refresh
overrun. Distinct content still fails the deadline; it must not be
represented as a guaranteed hardware sprite capability.

## Disposition

Candidate functionally verified and improves deadline coverage.
No new external BOM item, data storage, miss ledger entry, DRAM,
clock or bus width; borrowed map read port is multiplexed, existing
tile/palette registers updated at ordered response boundary. Additional
mux/control and combinational path require physical area, setup/hold
and cost qualification before claiming zero silicon cost. Continue
with existing 512KiB and $169 console constraints, no baseline
authority transfer/merge. Native 001 remains independently reproducible.
The full pixel compositor, line buffer and real CPU bridge are not
implemented here. Next optimization within this workstream should
examine distinct-art locality and remaining 20-sprite/32-sprite
deadline misses, not increase the BOM.
