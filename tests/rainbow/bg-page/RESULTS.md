# Page-aware DRAM placement qualification — candidate 005

2026-12-31 Mountain time. Tested commit `e9fc9ad3bb7aa5712ad12e5537ff2dd3a7614b1e`.
[Actions run 53019716020](https://github.com/egtschopp/Atari8x6/actions/runs/53019716020).
All eight Icarus jobs passed 590 windows each (4,720 total), plus
cache/decode/retention suites and page descriptor/sprite address
qualification (2,560 distinct addresses tested across both sprite
layouts). No change to main or candidate 004. Layout0 matched frozen
cold and warm aggregates for every subset. New layouts keep identical
canonical address sequence, map values and data (independent C
generator and RTL address/content check). Local comparison proves
no alias across each stable eight-line scene or CPU-region overlap.
Physical relocation intentionally removes old within-row misalignment;
this comparison measures the combined alignment and co-location effect,
not a causal isolation of the two. Real DRAM model, 57.15us cutoff,
same synthetic CPU arrivals, refresh, arbitration and 128B data cache.
Warm-state cutoff model (no late cache priming), NOT continuous frame
qualification. Sprites still supplied by predecoded logical producer.

| Layout-warm | Job | Per-line artifact | Summary |
| --- | --- | --- | --- |
| 3-1 | [164169625799](https://github.com/egtschopp/Atari8x6/actions/runs/53019716020/job/164169625799) | [Lines](https://github.com/egtschopp/Atari8x6/actions/runs/53019716020/artifacts/18352501551) | [CSV](profile-3-1.csv) |
| 0-1 | [164169626011](https://github.com/egtschopp/Atari8x6/actions/runs/53019716020/job/164169626011) | [Lines](https://github.com/egtschopp/Atari8x6/actions/runs/53019716020/artifacts/18351949300) | [CSV](profile-0-1.csv) |
| 2-1 | [164169626139](https://github.com/egtschopp/Atari8x6/actions/runs/53019716020/job/164169626139) | [Lines](https://github.com/egtschopp/Atari8x6/actions/runs/53019716020/artifacts/18352268384) | [CSV](profile-2-1.csv) |
| 1-1 | [164169626167](https://github.com/egtschopp/Atari8x6/actions/runs/53019716020/job/164169626167) | [Lines](https://github.com/egtschopp/Atari8x6/actions/runs/53019716020/artifacts/18352905977) | [CSV](profile-1-1.csv) |
| 2-0 | [164169626184](https://github.com/egtschopp/Atari8x6/actions/runs/53019716020/job/164169626184) | [Lines](https://github.com/egtschopp/Atari8x6/actions/runs/53019716020/artifacts/18351168525) | [CSV](profile-2-0.csv) |
| 0-0 | [164169626191](https://github.com/egtschopp/Atari8x6/actions/runs/53019716020/job/164169626191) | [Lines](https://github.com/egtschopp/Atari8x6/actions/runs/53019716020/artifacts/18351004740) | [CSV](profile-0-0.csv) |
| 3-0 | [164169626246](https://github.com/egtschopp/Atari8x6/actions/runs/53019716020/job/164169626246) | [Lines](https://github.com/egtschopp/Atari8x6/actions/runs/53019716020/artifacts/18352363153) | [CSV](profile-3-0.csv) |
| 1-0 | [164169626330](https://github.com/egtschopp/Atari8x6/actions/runs/53019716020/job/164169626330) | [Lines](https://github.com/egtschopp/Atari8x6/actions/runs/53019716020/artifacts/18351314066) | [CSV](profile-1-0.csv) |

## Warm map, cold art, fully distinct backgrounds and 20 x 16 sprites

144 lines / 11,520 sprite words demanded; 46,512 logical background
requests. All 144 line windows include 18 cold first rows and 126
following rows. Full distinct 20-sprite line deadline passes remain
zero across all four layouts and both CPU loads.

CPU800:
| Layout | BG pairs on time | Sprite words on time | Gfx page-opening grants total | Gfx physical miss retirements* |
| --- | ---: | ---: | ---: | ---: |
| 0 old dispersed | 126/144 | 1873 | 7413 | 33581 |
| 1 packed BG only | 135/144 | 2263 | 7149 | 33943 |
| 2 packed BG + aligned group4 sprites | 135/144 | 2277 | 7146 | 33957 |
| 3 packed BG + row-major sprites | 135/144 | 2223 | 7170 | 33903 |

*Map misses + art misses, not logical map consume count.

Layout 2: 404 more on-time sprite words (+21.57% over candidate 004
warm baseline), 267 fewer page-opening grants (-3.60%) while processing
more physical reads, 135/144 background pairs (93.75%) vs 126/144
(87.50%). Sprite words 19.77% of demand vs 16.26%. Following rows only:
126/126 background pairs vs 118/126 baseline; 2148/10080 sprites vs
1761/10080 (+21.98%). Compared to 24-retained layout2's own cold result
1032/11520, warm 2277/11520 (+120.64%). Combined alignment and map
retention are worthwhile; existing group4 layout2 slightly beats
row-major layout3 here, not a universal atlas choice.

CPU400: old warm 37681/46512 logical BG words vs 37746/46512 packed
(all three variants), +65 (+0.17%). All 0/144 background pairs complete
and sprite suffix gets zero credit. Page-opening grants 7254 -> 7218.
No change in heavy all-distinct sprite capability; the main limitation
is still time for physical accesses and CPU/graphics arbitration.

## Cold controls

Distinct CPU800: layouts 0/1/2/3 respectively have 66/72/72/72
background pairs, 945/1025/1032/1005 on-time sprite words.
Logical BG completions + sprite words aggregate can be lower despite
more full BG pairs because failed lines have different completion
prefixes: total 46989/46448/46455/46428 respectively. Do not claim
universal cold improvement. CPU400 logical BG progress 33800 -> 33840,
no sprites. Prior cold requirements preserved, not replaced.

## Repeated-art controls

All 144/144 scanlines with both backgrounds + 20 x 16 sprites pass
every layout warm/cold at both CPU schedules.
Warm CPU400 worst complete line 55.45us -> 54.35us (22 cycles),
warm CPU800 52.55us -> 51.35us (24 cycles), layout2.
Minimum CPU completions 143 (400ns); distinct CPU800 71/72 with
350ns max pending age, same as baseline; repeated CPU800 72.
Layout2 warm max completed CPU latency 1100ns heavy distinct,
900ns lighter distinct, 1050ns heavy repeat. No relaxation in
refresh or CPU policy.

## Disposition

Keep layout2 as best measured candidate for this workload, not a
hardware guarantee; retain all profiles and prior main. No changes to
512KiB, controller timing, bus width, 128B data cache, cache metadata,
arbitration or external BOM. Optional Verilog pointer setup/address
resolver can be replaced by host-prepared existing pointers; no
mandatory new datapath, ASIC area/timing/cost still unqualified.
Dedicated page reservation for two 41-tile atlases/maps and 20 sprites
leaves 1820 bytes unused (327 words per BG, 256 sprite words, map
41 entries each); may be safely reused with software allocator,
otherwise consumes ~0.35% of existing 512KiB. Addresses are not new RAM.
No duplicate maps or art. Retain $169 target and historical constraints.
Next within same workstream: profile actual page-switch causes (CPU
handoff vs map/art transitions), evaluate bounded scanline scheduling
with sprite deadlines rather than a strictly background-first suffix,
without trading away required background completion or CPU service.
No additional engineering workstreams or merge.
