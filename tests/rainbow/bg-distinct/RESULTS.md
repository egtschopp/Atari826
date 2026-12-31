# Distinct-art bandwidth qualification — candidate 003

2026-12-31 (Mountain time). Tested commit `3e007f156faa763ce6e57e8d9efe393990973964`.
[GitHub Actions run 53013830577](https://github.com/egtschopp/Atari8x6/actions/runs/53013830577).
Four matrix jobs passed (Icarus Verilog); each checked 1,022 windows,
including 14 tail/clip cases plus directed cache and invalid descriptor
tests. No alteration to qualified main or historical baseline.
Baseline 4/0 reproduced every frozen candidate-002 summary count
(pass, finish, logical completions, sprite completions, misses, chains).
Generator local strict-C comparison: byte-identical for batch4;
batch16 and batch32 preserve every map fixture, background address/kind
multiset, and ordered sprite stream for all 1,022 windows.

| Batch, EARLY | Job | Artifact | CSV |
| --- | --- | --- | --- |
| 4, 0 | [164149961484](https://github.com/egtschopp/Atari8x6/actions/runs/53013830577/job/164149961484) | [Lines](https://github.com/egtschopp/Atari8x6/actions/runs/53013830577/artifacts/18350441554) | [4-0](profile-4-0.csv) |
| 4, 1 | [164149961328](https://github.com/egtschopp/Atari8x6/actions/runs/53013830577/job/164149961328) | [Lines](https://github.com/egtschopp/Atari8x6/actions/runs/53013830577/artifacts/18350220943) | [4-1](profile-4-1.csv) |
| 16, 1 | [164149961397](https://github.com/egtschopp/Atari8x6/actions/runs/53013830577/job/164149961397) | [Lines](https://github.com/egtschopp/Atari8x6/actions/runs/53013830577/artifacts/18349427457) | [16-1](profile-16-1.csv) |
| 32, 1 | [164149961121](https://github.com/egtschopp/Atari8x6/actions/runs/53013830577/job/164149961121) | [Lines](https://github.com/egtschopp/Atari8x6/actions/runs/53013830577/artifacts/18350152598) | [32-1](profile-32-1.csv) |

## Distinct two backgrounds plus 20 sprites, CPU400

All windows cold cache, aligned to refresh, 57.15us guard. 46,512
logical background accesses + 11,520 sprite words total, 144 windows.
Map consumes are counted logically even when borrowed from the map bank.
Physical miss retirements are recorded separately.

| Configuration | BG logical words on time | BG fraction | Gfx page-opening grants/line (mean) | Gfx->gfx chains/line (mean) | Sprite words on time |
| --- | ---: | ---: | ---: | ---: | ---: |
| 4/0 | 25056 | 53.87% | 67.00 | 64.00 | 0/11520 |
| 4/1 | 28289 | 60.82% | 59.51 | 74.29 | 0/11520 |
| 16/1 | 33657 | 72.36% | 51.25 | 102.08 | 0/11520 |
| 32/1 | 34165 | 73.45% | 50.16 | 108.26 | 0/11520 |

32/1 improves logical BG progress by 36.35% (9,109 accesses); graphics page-opening grants decrease about 25.1%.
No background pair completes before cutoff in any configuration, so
the sprite suffix remains unserved. This is a real improvement to
background service, NOT a distinct-sprite throughput improvement.
No late credit; all late data checked after cutoff.

Owner allocation cycles across 144 x 1143 ticks (excludes the endpoint
retirement sample at tick 1143, as documented):
| Configuration | Graphics | CPU | Refresh | Unallocated |
| --- | ---: | ---: | ---: | ---: |
| 4/0 | 75960 (46.15%) | 80568 (48.95%) | 8064 (4.90%) | 0 |
| 4/1 | 78351 (47.60%) | 78177 (47.50%) | 8064 (4.90%) | 0 |
| 16/1 | 84076 (51.08%) | 72452 (44.02%) | 8064 (4.90%) | 0 |
| 32/1 | 84032 (51.05%) | 72496 (44.05%) | 8064 (4.90%) | 0 |

These are allocated controller cycles, not CAS pulse widths. All
four are fully allocated; page setup and handoff cost still limit
bandwidth. 32/1 retires 26,115 physical misses (10,440 map and
15,675 art) versus baseline 18,720 (6,408 map and 12,312 art).
CPU minimum remains 143 completions (72 for CPU800), no remaining
queued CPU age at cutoff. Distinct observed peak CPU completed latency
900/1250/1200/1100ns respectively. Across all groups 32/1 max 1150ns.
Do not equate observed latency with a proven native CPU bridge bound.

## Repeated-art workloads

Deadline coverage, all 144 lines per configuration.
| CPU period / workload | 4/0 | 4/1 | 16/1 | 32/1 |
| --- | ---: | ---: | ---: | ---: |
| 400ns BG only | 144 | 144 | 144 | 144 |
| 400ns 8 x 16 | 144 | 144 | 144 | 144 |
| 400ns 16 x 16 | 144 | 144 | 144 | 144 |
| 400ns 20 x 16 | 89 | 144 | 96 | 87 |
| 400ns 32 x 8 | 138 | 144 | 142 | 144 |
| 800ns 20 x 16 | 144 | 144 | 144 | 144 |

Four-entry early-only version is strongest for the repeated heavy CPU
20-sprite workload: 11520/11520 sprite words vs 10947/11520,
worst completion 55.45us, 1.70us guard margin. BG-only worst
38.20 -> 34.65us (71 cycles). 32/1 gives 11418/11520 on-time words
for 20 x 16 despite only 87 complete lines; 32 x 8 fully passes.
Longer batches are not universally superior; CPU arbitration and
cache-hit distribution alter phasing. These are build-time
parameters, not a runtime selectable policy.

## Decision and constraints

Keep candidate 002 as comparison and main unchanged. Recommend
4/1 as a repeated-art candidate and 32/1 as the distinct-art research
configuration, not a universal setting or performance-qualified
production claim. No change to cache payload (128B), 512KiB DRAM,
16-bit bus, 20MHz, refresh, arbitration, or external BOM; the $169
target is unchanged. Added early flag and wider batch counters,
mux/control and address path still require ASIC area/timing/cost
qualification. No claim of zero silicon increment. No new engineering
workstream.

Next incremental qualification should examine reducing *physical*
map traffic across consecutive scanlines of the same tile row
(e.g. retaining a bounded subset of map entries with scratch slots),
and page-coherent map/art atlas layout without changing visible
content. Preserve the cold-cache stress test; add a realistic
warm-cache comparison with explicit host write/invalidation policy.
Do not trade away CPU service limits, two background layers, sprite
deadline, or historical constraints to claim a win.
