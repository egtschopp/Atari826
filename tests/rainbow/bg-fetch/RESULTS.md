# Two-background fetch scheduling — qualification record 001

2026-12-30 Mountain time. Source commit
`df7b9b2425a68768a844ef62bc30e9b6c5c6b8bb`, candidate branch
rainbow-lookahead. [GitHub Actions run 52905224892](https://github.com/egtschopp/Atari8x6/actions/runs/52905224892)
job 163789345491: pass. Exact C screening CSV reproduced (169 groups,
24,336 line simulations), 3,600 selected RTL windows passed all
pin/data/order and accounting checks. Four shared original RTL baseline
groups reproduced exact completions and pass counts. Prior controller,
lookahead and C timing model also passed [run 52905224830](https://github.com/egtschopp/Atari8x6/actions/runs/52905224830).
No old tests/RTL modified. A passed test execution does not mean every
scene met deadline; report all failures.

[screening.csv](screening.csv) is the complete local/CI-reproduced C
screen. [summary.csv](summary.csv) is exact aggregate printed in the
passing CI log. Full reported per-window results and CSV in
[artifact 18305736164](https://github.com/egtschopp/Atari8x6/actions/runs/52905224892/artifacts/18305736164)
SHA-256 cb00af8576191d19270672d5d95a9ce723857861191c892304d75cccee7b8972
(expires March 2027), reproducible with runner/source.

## Why batching works

Illustrative isolated background-only cold-cache diagnostic, ignoring
CPU/refresh and deadline: walk the original and reorganized packed
background prefixes, use direct split cache index word%32 + kind*32,
count complete miss stream transitions (including initial row opening,
row = word/512). Across 144 repeated two-BG +20x16 samples both
baseline and batch4 have 13,968 external BG misses when all requests
finish; batch4 adds 11,664 map-cache lookup requests (80/82 per line).
DRAM row openings 2,880 -> 1,164 (-59.6%). Batch32 gives 882 openings
but actual CPU arbitration/cache timing produces worse deadline
results than batch4. This diagnostic is an isolated ordered-cache
walk, **not** a count of actual controller RAS pulses with CPU and
refresh. Grouping map reads provides useful queued sequential bursts
and fewer art/map page transitions, and changes CPU service scheduling.
No original request omitted and no external memory payload increase
for map batching; prefetch reads explicitly charged.

## Actual RTL, same 400ns CPU requirement, repeated 8x8 BGs

All groups 144 line windows, Mode2 queued. Finish time only maximum
of successful lines (no value when zero pass).

| Sprite rows (count x width) | Original order passes | Batch4 passes | Batch32 passes | Batch4 sprite words completed / required | Batch4 worst successful finish |
|---|---:|---:|---:|---:|---:|
| No sprites | 0 | 144 | 144 | n/a | 38.40us |
| 8 x16 | 0 | 144 | 144 | 4,608/4,608 | 49.20us |
| 16 x16 | 0 | 138 | 96 | 9,204/9,216 | 55.60us |
| 20 x16 | 0 | 48 | 48 | 10,187/11,520 | 47.05us |
| 32 x8 | 0 | 128 | 89 | 9,119/9,216 | 55.60us |

Original order reaches **no sprite words** for these two-BG groups.
Batch4 reaches 99.87% of sprite words for 16 medium, 88.43% for 20
medium, 98.95% for 32 small. 138/144 and 128/144 are not universal
passes. All 143 synthetic CPU requests per line complete in batch4;
max completed CPU latency 1.15us (old baseline 0.9us); no pending CPU
at cutoff. Compare only like denominators, not increased total
requests due to duplicate map lookups. C best for batch4 predicted
144/144 16 medium and 140/144 32 small; real RTL falls short by 6/12
samples. C 20 medium predicted 11,096 words; real 10,187. No sprite
engine or complete frame guarantee.

Distinct 2BG+20x16: all three schedules 0/144, no sprite words.
Batch4/32 complete more combined request work (including extra map
reads) but do not solve high unique-art traffic. Do not generalize
repeated-atlas benefit to arbitrary scenes.

## Page packing and CPU800 sensitivity

Repeated map/atlas same-page sensitivity **does not justify added
storage or band-control complexity** here: pagepack-b0 0 passes,
no sprite words for 20 medium or 32 small. Pagepack-b4 48/144 with
9,998 words (vs normal 10,187) and 126/144 with 9,088 words (vs normal
128/144 and 9,119). Extra physical footprint estimated in README
for 30 map rows; not approved.

CPU800 sensitivity (not replacing CPU400 qualification): two
repeated BG+20x16 original 48/144 and 6,723/11,520 sprite words;
batch4 144/144 and 11,520/11,520, +71.35% words, worst 52.30us
(4.85us guarded slack), all 72 CPU requests served, max 900ns.
Batch32 also 144/144 but 55.40us worst (1.75us slack).

## Disposition

Recommend fixed four-entry map batches as next RSG-09 producer
candidate, subject to true map decode and cache consistency, complete
tile/line-buffer integration and physical cost/timing. No extra
external memory, chips, cache payload, bus width or clock. Requires
small fetch-phase/address sequencing control; actual gate count,
area and historical device timing unqualified. Keep 512KiB, 128B,
57.15us, $169 and all existing stress requirements. Keep existing
Mode2/lookahead on candidate branch, main unchanged. No new
engineering workstream. Focus next on remaining missed cases with
same two-layer trace/CPU requirement, not arbitrary higher specs.
