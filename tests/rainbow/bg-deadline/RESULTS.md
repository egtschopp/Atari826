# Candidate 007 — deadline-aware scheduling qualification

2026-12-31 (Mountain time). Verified implementation commit `87ceca7954015341e9002c2256912db81dd1a980`.
[Actions run 53023932974](https://github.com/egtschopp/Atari8x6/actions/runs/53023932974).
All ten jobs passed functional checks, 17,700 workload windows
(590 x three replays x ten jobs, including repeated controls and 420
directed windows). Historical preferred candidate 005 layout2 counters
matched. No profile passes the non-sacrifice throughput qualification.

## CPU800 distinct two-background workload (144 windows per profile)

Reference is candidate 005 layout2 background-first; warm reference
135 complete BG pairs, 46,305 logical BG words, 2,277 sprite words;
cold reference 72 complete pairs, 45,423 BG words, 1,032 sprite words.
All distinct full-line passes remain zero. CPU clock/service arrival interval
800 ns; 57.15 us deadline; each profile retains the earlier cache and
refresh requirements. "Later CPU" means any corresponding CPU completion
in a line later than the baseline, including a missing completion.

| Cache | Burst words | Ticks/tile | Sprite words | BG pairs | BG prefix lost lines | Later CPU lines | Later CPU requests | Admissions | Job / CSV |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| cold | 4 | 12 | 1092 | 72 | 27 | 51 | 618 | 27 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53023932974/job/164183663881) / [CSV](profile-0-4-12.csv) |
| cold | 4 | 16 | 984 | 72 | 0 | 24 | 24 | 0 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53023932974/job/164183663874) / [CSV](profile-0-4-16.csv) |
| cold | 4 | 24 | 984 | 72 | 0 | 24 | 24 | 0 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53023932974/job/164183663814) / [CSV](profile-0-4-24.csv) |
| cold | 8 | 12 | 1164 | 72 | 27 | 51 | 726 | 27 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53023932974/job/164183663868) / [CSV](profile-0-8-12.csv) |
| cold | 8 | 16 | 984 | 72 | 0 | 24 | 24 | 0 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53023932974/job/164183663864) / [CSV](profile-0-8-16.csv) |
| warm | 4 | 12 | 2415 | 108 | 27 | 105 | 1392 | 99 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53023932974/job/164183664098) / [CSV](profile-1-4-12.csv) |
| warm | 4 | 16 | 2271 | 135 | 0 | 78 | 132 | 0 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53023932974/job/164183663780) / [CSV](profile-1-4-16.csv) |
| warm | 4 | 24 | 2271 | 135 | 0 | 78 | 132 | 0 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53023932974/job/164183663937) / [CSV](profile-1-4-24.csv) |
| warm | 8 | 12 | 2325 | 108 | 27 | 105 | 1392 | 99 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53023932974/job/164183663277) / [CSV](profile-1-8-12.csv) |
| warm | 8 | 16 | 2271 | 135 | 0 | 78 | 132 | 0 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53023932974/job/164183663842) / [CSV](profile-1-8-16.csv) |

Best warm gross increase +138 words (+6.06% vs candidate 005,
+144 / +6.34% vs same placement control), 4-word bursts at 12 ticks/tile.
27 fewer completed BG pairs; 468 fewer BG logical words; CPU service
worse on 105 lines (1,392 later individual completions), including 42
lines with fewer CPU completions and worse pending age. Relative to
layout4 control, 54 lines with later CPU completions (1,278 requests),
27 lines with fewer completions. Aggregate CPU maximum 900 ns masks
these effects. Best cold gross increase +132 words (+12.79% vs candidate
005, +180 / +18.29% vs placement control), 8-word bursts at 12 ticks/tile;
BG pair count unchanged but 729 fewer BG words and 51 lines with later
CPU completion (726 requests). No line shows a strict joint improvement
against either reference under the per-transaction CPU criterion.

The 16/24 tick budgets admit no early bursts; layout4 placement alone
changes CPU timing and yields slightly fewer sprite words than layout2.
This is not a safe throughput improvement. CPU400 distinct: all profiles
admit zero bursts; warm 37,746 BG logical words, cold 33,840, zero sprite
words (exact baseline counts and CPU times). Repeated-art workloads
complete all 144/144 windows and have unchanged CPU timestamps.

## Disposition

Candidate 005 remains preferred, candidate 007 is preserved as negative
research. The empirical admission bound cannot guarantee service under
different request timing. Existing arbiter unchanged; layout2 preferred.
No new external component line, no additional cache RAM; extra internal
combinational gating/remaining count arithmetic and candidate 006 state
are not physically cost/timing qualified. Raster countdown and two-layer
descriptor integration are modeled, not product-qualified. No $169 BOM
change authorized. No merge to main. Next incremental investigation
should target actual idle cycles/producer transition bubbles rather
than allocating bus time away from unfinished background work.
