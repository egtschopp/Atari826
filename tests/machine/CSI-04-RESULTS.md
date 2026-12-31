# CSI-04 qualification results

**PASS — 12/12 native graphics differential jobs.**
Source commit `6db8834bce8e66c99cba1a121d3a6b70b99041af`.
[GitHub Actions run 53057393150](https://github.com/egtschopp/Atari8x6/actions/runs/53057393150).
Original RTL and assertions were not modified; only temporary copies
instrumented. No changes to main or physical hardware/BOM.
 
## Scope and coverage

- 4,776 windows (2,360 synthetic fixed-request, 2,416 executable diagnostic), including both frozen control 005 and selected 009.
- 6,567,860 graphics controller-edge samples including reset; zero compared-field C/RTL mismatches.
- 1,863,288 ordered logical words including drain, 1,057,080 graphics DRAM grants, 2,739 admitted speculative grants.
- 418,150 CPU transactions including drain (255,688 fixed whole-word reads, 162,462 executable byte transactions). These are separate workloads, not a common byte-bandwidth measurement.
- Native standalone one-tile smoke test passed (map reuse, tile/palette decode, artwork, layout).
- Every measured line's background and sprite prefix, fetch accounting, occupancy, cache hit/miss/overlap, and chains matched. All original full-drain graphics data/order assertions remained active. Every program signature matched.

## Distinct CPU800 scene: measured sprite words, not late drain credit

| Workload | Cache | 005 | 009 | Change | Background-complete lines 005 / 009 |
|---|---|---:|---:|---:|---|
| fixed | Cold | 1032 | 1032 | 0.00% | 72/144 → 72/144 |
| fixed | Warm | 2277 | 2565 | 12.65% | 135/144 → 135/144 |
| program | Cold | 1082 | 1834 | 69.50% | 159/288 → 231/288 |
| program | Warm | 5674 | 6497 | 14.50% | 273/288 → 287/288 |
Executable distinct total 6,756 → 8,331 (+23.31%). Original fixed warm
distinct CPU800 2,277 → 2,565 (+12.65%). Fixed CPU400 distinct
still has zero sprite words. Each repeated scene remains complete;
all directed windows complete. No fully distinct stress window
completes; earlier documented 31 prefix-loss and 12 instruction-loss
windows in the paired program comparison remain historical evidence.
C equality is per-profile, not a claim that 009 beats 005 on every line.

## CPU service

| Gate | Fixed synthetic observed | Executable observed | Conditional budget |
|---|---:|---:|---:|
| Visible request → grant, controller ticks | 17 | 17 | 20 |
| Visible request → same-edge retirement, controller ticks | 22 | 22 | 25 |
| CPU byte microcycle, PHI2 clocks | N/A | 11 | 12 |

Fixed synthetic maximum arrival-to-retirement is 22 controller
ticks; separate arrival and visible-request contracts unchanged.
Executable instructions at cutoff 20,146 (005) / 20,138 (009),
1,432 loops each; all CSI-03 per-window CPU statistics reproduced.
No claim of exhaustive service proof or physical electrical signoff.

## Raw per-run summaries

```text
CSI04_PASS mode=program opt=0 policy=0 offset=0 windows=302 gfx_edges=411700 logical_drained=116586 physical_grants=69194 spec_grants=0 cpu_transactions=20058 max_grant=17 max_retire=22 max_phi2=11 max_arrival=0
CSI04_CASE case=0 lines=144 background_words=46512 sprite_words=11520 bg_pass=144 full_pass=144
CSI04_CASE case=3 lines=144 background_words=46338 sprite_words=612 bg_pass=77 full_pass=0
CSI04_CASE case=4 lines=14 background_words=522 sprite_words=0 bg_pass=14 full_pass=14
CSI03_PASS offset=0 windows=302 edge_samples=699888 microcycles=21328 byte_transactions=20058 cutoff_ins=4973 cutoff_loops=353 cutoff_reads=16766 cutoff_writes=2154 cutoff_phi2=120616 lifetime_ins=5275 lifetime_loops=364 lifetime_reads=17898 lifetime_writes=2160 max_grant=17 max_retire=22 max_phi2=11
CSI04_PASS mode=program opt=0 policy=0 offset=19 windows=302 gfx_edges=411749 logical_drained=116586 physical_grants=69194 spec_grants=0 cpu_transactions=20079 max_grant=17 max_retire=22 max_phi2=11 max_arrival=0
CSI04_CASE case=0 lines=144 background_words=46512 sprite_words=11520 bg_pass=144 full_pass=144
CSI04_CASE case=3 lines=144 background_words=46343 sprite_words=470 bg_pass=82 full_pass=0
CSI04_CASE case=4 lines=14 background_words=522 sprite_words=0 bg_pass=14 full_pass=14
CSI03_PASS offset=19 windows=302 edge_samples=699971 microcycles=21349 byte_transactions=20079 cutoff_ins=4978 cutoff_loops=354 cutoff_reads=16814 cutoff_writes=2156 cutoff_phi2=120665 lifetime_ins=5280 lifetime_loops=364 lifetime_reads=17917 lifetime_writes=2162 max_grant=17 max_retire=22 max_phi2=11
CSI04_PASS mode=program opt=0 policy=0 offset=19 windows=302 gfx_edges=409509 logical_drained=116586 physical_grants=63146 spec_grants=0 cpu_transactions=20538 max_grant=17 max_retire=22 max_phi2=11 max_arrival=0
CSI04_CASE case=0 lines=144 background_words=46512 sprite_words=11520 bg_pass=144 full_pass=144
CSI04_CASE case=3 lines=144 background_words=46498 sprite_words=2783 bg_pass=137 full_pass=0
CSI04_CASE case=4 lines=14 background_words=522 sprite_words=0 bg_pass=14 full_pass=14
CSI03_PASS offset=19 windows=302 edge_samples=696163 microcycles=21808 byte_transactions=20538 cutoff_ins=5089 cutoff_loops=362 cutoff_reads=17444 cutoff_writes=2156 cutoff_phi2=120635 lifetime_ins=5391 lifetime_loops=364 lifetime_reads=18292 lifetime_writes=2246 max_grant=17 max_retire=22 max_phi2=11
CSI04_PASS mode=program opt=2 policy=3 offset=19 windows=302 gfx_edges=411749 logical_drained=116586 physical_grants=69194 spec_grants=517 cpu_transactions=20079 max_grant=17 max_retire=22 max_phi2=11 max_arrival=0
CSI04_CASE case=0 lines=144 background_words=46512 sprite_words=11520 bg_pass=144 full_pass=144
CSI04_CASE case=3 lines=144 background_words=46413 sprite_words=904 bg_pass=117 full_pass=0
CSI04_CASE case=4 lines=14 background_words=522 sprite_words=0 bg_pass=14 full_pass=14
CSI03_PASS offset=19 windows=302 edge_samples=699971 microcycles=21349 byte_transactions=20079 cutoff_ins=4978 cutoff_loops=354 cutoff_reads=16729 cutoff_writes=2156 cutoff_phi2=120665 lifetime_ins=5280 lifetime_loops=364 lifetime_reads=17917 lifetime_writes=2162 max_grant=17 max_retire=22 max_phi2=11
CSI04_PASS mode=program opt=2 policy=3 offset=0 windows=302 gfx_edges=411700 logical_drained=116586 physical_grants=69194 spec_grants=559 cpu_transactions=20007 max_grant=17 max_retire=22 max_phi2=11 max_arrival=0
CSI04_CASE case=0 lines=144 background_words=46512 sprite_words=11520 bg_pass=144 full_pass=144
CSI04_CASE case=3 lines=144 background_words=46421 sprite_words=930 bg_pass=114 full_pass=0
CSI04_CASE case=4 lines=14 background_words=522 sprite_words=0 bg_pass=14 full_pass=14
CSI03_PASS offset=0 windows=302 edge_samples=699888 microcycles=21277 byte_transactions=20007 cutoff_ins=4965 cutoff_loops=353 cutoff_reads=16664 cutoff_writes=2144 cutoff_phi2=120616 lifetime_ins=5267 lifetime_loops=364 lifetime_reads=17845 lifetime_writes=2162 max_grant=17 max_retire=22 max_phi2=11
CSI04_PASS mode=program opt=2 policy=3 offset=19 windows=302 gfx_edges=410949 logical_drained=116586 physical_grants=63146 spec_grants=388 cpu_transactions=20538 max_grant=17 max_retire=22 max_phi2=11 max_arrival=0
CSI04_CASE case=0 lines=144 background_words=46512 sprite_words=11520 bg_pass=144 full_pass=144
CSI04_CASE case=3 lines=144 background_words=46512 sprite_words=3259 bg_pass=144 full_pass=0
CSI04_CASE case=4 lines=14 background_words=522 sprite_words=0 bg_pass=14 full_pass=14
CSI03_PASS offset=19 windows=302 edge_samples=698611 microcycles=21808 byte_transactions=20538 cutoff_ins=5089 cutoff_loops=362 cutoff_reads=17310 cutoff_writes=2156 cutoff_phi2=120636 lifetime_ins=5391 lifetime_loops=364 lifetime_reads=18292 lifetime_writes=2246 max_grant=17 max_retire=22 max_phi2=11
CSI04_PASS mode=program opt=0 policy=0 offset=0 windows=302 gfx_edges=409780 logical_drained=116586 physical_grants=63146 spec_grants=0 cpu_transactions=20583 max_grant=17 max_retire=22 max_phi2=11 max_arrival=0
CSI04_CASE case=0 lines=144 background_words=46512 sprite_words=11520 bg_pass=144 full_pass=144
CSI04_CASE case=3 lines=144 background_words=46494 sprite_words=2891 bg_pass=136 full_pass=0
CSI04_CASE case=4 lines=14 background_words=522 sprite_words=0 bg_pass=14 full_pass=14
CSI03_PASS offset=0 windows=302 edge_samples=696624 microcycles=21853 byte_transactions=20583 cutoff_ins=5106 cutoff_loops=363 cutoff_reads=17453 cutoff_writes=2154 cutoff_phi2=120603 lifetime_ins=5408 lifetime_loops=364 lifetime_reads=18339 lifetime_writes=2244 max_grant=17 max_retire=22 max_phi2=11
CSI04_PASS mode=fixed opt=2 policy=3 offset=0 windows=590 gfx_edges=826396 logical_drained=232650 physical_grants=137978 spec_grants=477 cpu_transactions=63922 max_grant=16 max_retire=21 max_phi2=0 max_arrival=21
CSI04_CASE case=0 lines=144 background_words=46512 sprite_words=11520 bg_pass=144 full_pass=144
CSI04_CASE case=1 lines=144 background_words=46512 sprite_words=11520 bg_pass=144 full_pass=144
CSI04_CASE case=2 lines=144 background_words=33840 sprite_words=0 bg_pass=0 full_pass=0
CSI04_CASE case=3 lines=144 background_words=45558 sprite_words=1032 bg_pass=72 full_pass=0
CSI04_CASE case=4 lines=14 background_words=522 sprite_words=0 bg_pass=14 full_pass=14
CSI04_PASS mode=fixed opt=2 policy=3 offset=0 windows=590 gfx_edges=812956 logical_drained=232650 physical_grants=125882 spec_grants=414 cpu_transactions=63922 max_grant=17 max_retire=22 max_phi2=0 max_arrival=22
CSI04_CASE case=0 lines=144 background_words=46512 sprite_words=11520 bg_pass=144 full_pass=144
CSI04_CASE case=1 lines=144 background_words=46512 sprite_words=11520 bg_pass=144 full_pass=144
CSI04_CASE case=2 lines=144 background_words=37746 sprite_words=0 bg_pass=0 full_pass=0
CSI04_CASE case=3 lines=144 background_words=46332 sprite_words=2565 bg_pass=135 full_pass=0
CSI04_CASE case=4 lines=14 background_words=522 sprite_words=0 bg_pass=14 full_pass=14
CSI04_PASS mode=fixed opt=0 policy=0 offset=0 windows=590 gfx_edges=813436 logical_drained=232650 physical_grants=125882 spec_grants=0 cpu_transactions=63922 max_grant=17 max_retire=22 max_phi2=0 max_arrival=22
CSI04_CASE case=0 lines=144 background_words=46512 sprite_words=11520 bg_pass=144 full_pass=144
CSI04_CASE case=1 lines=144 background_words=46512 sprite_words=11520 bg_pass=144 full_pass=144
CSI04_CASE case=2 lines=144 background_words=37746 sprite_words=0 bg_pass=0 full_pass=0
CSI04_CASE case=3 lines=144 background_words=46305 sprite_words=2277 bg_pass=135 full_pass=0
CSI04_CASE case=4 lines=14 background_words=522 sprite_words=0 bg_pass=14 full_pass=14
CSI04_PASS mode=fixed opt=0 policy=0 offset=0 windows=590 gfx_edges=828796 logical_drained=232650 physical_grants=137978 spec_grants=0 cpu_transactions=63922 max_grant=16 max_retire=21 max_phi2=0 max_arrival=21
CSI04_CASE case=0 lines=144 background_words=46512 sprite_words=11520 bg_pass=144 full_pass=144
CSI04_CASE case=1 lines=144 background_words=46512 sprite_words=11520 bg_pass=144 full_pass=144
CSI04_CASE case=2 lines=144 background_words=33840 sprite_words=0 bg_pass=0 full_pass=0
CSI04_CASE case=3 lines=144 background_words=45423 sprite_words=1032 bg_pass=72 full_pass=0
CSI04_CASE case=4 lines=14 background_words=522 sprite_words=0 bg_pass=14 full_pass=14
CSI04_PASS mode=program opt=2 policy=3 offset=0 windows=302 gfx_edges=409140 logical_drained=116586 physical_grants=63146 spec_grants=384 cpu_transactions=20580 max_grant=17 max_retire=22 max_phi2=11 max_arrival=0
CSI04_CASE case=0 lines=144 background_words=46512 sprite_words=11520 bg_pass=144 full_pass=144
CSI04_CASE case=3 lines=144 background_words=46511 sprite_words=3238 bg_pass=143 full_pass=0
CSI04_CASE case=4 lines=14 background_words=522 sprite_words=0 bg_pass=14 full_pass=14
CSI03_PASS offset=0 windows=302 edge_samples=695536 microcycles=21850 byte_transactions=20580 cutoff_ins=5106 cutoff_loops=363 cutoff_reads=17360 cutoff_writes=2152 cutoff_phi2=120602 lifetime_ins=5408 lifetime_loops=364 lifetime_reads=18334 lifetime_writes=2246 max_grant=17 max_retire=22 max_phi2=11
```

## Qualification boundary and next step

C independently evaluates and commits the graphics sequencer, cache,
admission, DRAM and arbiter. For executable profiles the C diagnostic
independently produces CPU bus cycles; fixed arrivals are also
independently generated. Original testbench supplies scene descriptors,
sprite IDs/rows/words, layer start/selection, invalidation and host RAM
patches. Those scene-driver inputs and map cutoff restoration are
fixture-only. The C engines, not recorded physical memory requests or
responses, produce the observed traffic. Comparisons are edge samples,
not analog pin waveforms. No guest-visible raster or full CPU, no
coherency or final register ABI, no new memory or physical BOM changes.
CSI-05 next: independent continuous scene/raster timing, composition
and first native frame after review of timing/map/coherency policy.
