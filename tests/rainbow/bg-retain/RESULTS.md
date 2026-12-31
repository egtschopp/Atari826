# Consecutive-scanline map retention qualification — candidate 004

2026-12-31 Mountain time. Tested commit `deffce6e6727c70fdb40b5e95a8f9583eb3733f7`.
[Actions run 53016969670](https://github.com/egtschopp/Atari8x6/actions/runs/53016969670).
All six Icarus jobs passed 590 windows each (3,540 total); 14 directed
clip/tail windows per job, separate cache, error and two retention
policy suites. The direct-map cold control exactly reproduced
candidate-003 batch32 aggregate counts for the three previously
qualified comparable workloads. No modifications to previous suites
or main. New lighter-CPU distinct case added to isolate bandwidth.

| Batch-retained-warm | Job | Per-line artifact | Summary |
| --- | --- | --- | --- |
| 16-16-1 | [164160438032](https://github.com/egtschopp/Atari8x6/actions/runs/53016969670/job/164160438032) | [Lines](https://github.com/egtschopp/Atari8x6/actions/runs/53016969670/artifacts/18351635644) | [CSV](profile-16-16-1.csv) |
| 32-0-1 | [164160438344](https://github.com/egtschopp/Atari8x6/actions/runs/53016969670/job/164160438344) | [Lines](https://github.com/egtschopp/Atari8x6/actions/runs/53016969670/artifacts/18350562773) | [CSV](profile-32-0-1.csv) |
| 8-24-1 | [164160438423](https://github.com/egtschopp/Atari8x6/actions/runs/53016969670/job/164160438423) | [Lines](https://github.com/egtschopp/Atari8x6/actions/runs/53016969670/artifacts/18351611716) | [CSV](profile-8-24-1.csv) |
| 8-24-0 | [164160438556](https://github.com/egtschopp/Atari8x6/actions/runs/53016969670/job/164160438556) | [Lines](https://github.com/egtschopp/Atari8x6/actions/runs/53016969670/artifacts/18351985211) | [CSV](profile-8-24-0.csv) |
| 16-16-0 | [164160438578](https://github.com/egtschopp/Atari8x6/actions/runs/53016969670/job/164160438578) | [Lines](https://github.com/egtschopp/Atari8x6/actions/runs/53016969670/artifacts/18350692908) | [CSV](profile-16-16-0.csv) |
| 32-0-0 | [164160438580](https://github.com/egtschopp/Atari8x6/actions/runs/53016969670/job/164160438580) | [Lines](https://github.com/egtschopp/Atari8x6/actions/runs/53016969670/artifacts/18350832725) | [CSV](profile-32-0-0.csv) |

## Method

72 eight-line scenes (18 per workload). Each stable tilemap has fixed
IDs and palette banks; artwork changes row. Art bank cold each line.
Warm carries only map data valid at preceding cutoff: full late drain
is checked independent of deadline, then **qualification-only** map
state restored to the cutoff (no late fill may seed the next line).
This is a bounded consecutive-line cache reuse experiment, NOT a
continuous real-time rendering guarantee. No physical snapshot storage.
Cold invalidates both banks. First-touch hits mean actual cache hits on
first access to a map address in that line, not logical duplicate
consumes. Full new scene invalidation before fixture writes. Directed
tests protect retained entries from scratch conflicts, validate two
layers and unaligned map bases, art-only invalidate, tag mismatch and
full invalidation/rewrite. Stable layer/base while pending.

## Fully distinct backgrounds and distinct 20 x 16 sprite suffix

144 lines/case, 18 cold scene-first and 126 following raster rows.
Guard 57.15us; same geometry, art requests, CPU, physical pin checks,
controller timing, refresh, 128B cache and $169 target.
All 144 lines, CPU400:

| Batch-retained-warm | Logical background completed / 46512 | First-touch map hits | Background pairs on time | Sprite words on time / 11520 |
| --- | ---: | ---: | ---: | ---: |
| 32-0-0 | 34165 | 0 | 0 | 0 |
| 32-0-1 | 34165 | 0 | 0 | 0 |
| 16-16-0 | 33657 | 0 | 0 | 0 |
| 16-16-1 | 36226 | 2016 | 0 | 0 |
| 8-24-0 | 33800 | 0 | 0 | 0 |
| 8-24-1 | 37681 | 3024 | 0 | 0 |

Unmodified warm direct map thrashes: 32 words valid at warm start,
but zero first touches hit. Retaining 24 map entries yields
3024/126=24 first-touch hits per following line on average.
24-retained warm improves logical BG progress 10.29% over prior 32/0,
11.48% over its own cold counterpart, and for following lines
33456/40698=82.21% vs 29897/40698=73.46% in direct map,
11.90% improvement; matched 24 cold 29575 -> 33456 (+13.12%).
Still no sprite credit at CPU400; no background pair reaches cutoff.

All 144 lines, distinct CPU800:

| Batch-retained-warm | Background pairs on time | Sprite words on time / 11520 | Full line passes |
| --- | ---: | ---: | ---: |
| 32-0-0 | 60 | 0 | 0 |
| 32-0-1 | 60 | 0 | 0 |
| 16-16-0 | 62 | 62 | 0 |
| 16-16-1 | 122 | 432 | 0 |
| 8-24-0 | 66 | 945 | 0 |
| 8-24-1 | 126 | 1873 | 0 |

24-retained warm gives 98.20% more on-time sprite words than same
cold policy (945 -> 1873); on the 126 following lines 833 -> 1761
(+111.40%), 17.47% of demanded sprite data vs 8.26%.
118/126 following background pairs meet deadline, compared to 58/126
matched cold and 54/126 original direct-map. No full distinct 20-sprite
line meets deadline. CPU800 minimum 71/72 completions, max pending
age 350ns in distinct groups (same as direct-map control); actual
CPU bridge and sustained frame qualification still deferred. CPU400
143 completions minimum and zero pending age. Distinct 24-retained
warm max completed CPU latency 1100ns (CPU400), 900ns (CPU800).
No relaxation of arbitration or refresh.

## Repeated-art controls

All 144 lines, CPU400 20 x 16:
32-0-0 and 32-0-1 87/144; 16-16-0 96/144, 16-16-1 138/144;
8-24-0 and 8-24-1 144/144. 8-24-1 repeated BG-only prefix
worst completion 33.45us vs 35.05us same cold, 36.15us old direct.
CPU800 all six 144/144. Compare full qualification CSVs for actual
success/failure distribution and on-time words; worst-success bounds
are not comparable if coverage differs.

## Disposition

Recommend 24-retained/8-stream as the next distinct-art investigation
candidate; keep earlier four-entry early-only configuration for
independent comparison. Build-time parameters, no runtime selection
assumed. Map cache capacity unchanged 32 words; art bank 32 words.
No new external components or BOM line item, no capacity, bus or clock
increase. 64 extra internal tag bits (map 13->15 bits), slot mapping,
comparison and invalidate logic require physical timing/area/cost
qualification. No guarantee of zero ASIC cost. Atari 826 512KiB and
$169 product constraint unchanged, no change to verified main.
Next logical experiment: co-locate map and artwork by DRAM page (while
preserving map coherency, content and capacity), to reduce page changes
and make room for distinct sprite fetches. Keep cold and warm tests,
do not add unrelated workstreams.
