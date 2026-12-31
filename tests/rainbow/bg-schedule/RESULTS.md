# Page-aware fetch scheduling qualification — candidate 006

2026-12-31 Mountain time. Tested commit `5ecf0299cdebb6b715a8d915d6fa729e97ad8dd1`.
[Actions run 53022627888](https://github.com/egtschopp/Atari8x6/actions/runs/53022627888).
All seven paired Icarus jobs passed: 590 control + 590 candidate
windows per job, 8,260 functional windows (including repeated
controls and 196 directed tail/clip windows). Separate directed
cache, descriptor, placement, scheduler and retention tests pass.
Layout2 background-first control exactly matches candidate 005.
No transfer of authority or merge; candidate 005 remains preferred.
Local strict C cross-layout comparison verifies every canonical
request, map and sprite sequence, stable injective layout through
each scene, no CPU overlap. Bounded warm cutoff model, not a
continuous real-time frame. No late credit; all late data checked.

| Layout-warm-burst | Job | Artifact | Summary |
| --- | --- | --- | --- |
| 4-1-16 | [164179305950](https://github.com/egtschopp/Atari8x6/actions/runs/53022627888/job/164179305950) | [Paired lines](https://github.com/egtschopp/Atari8x6/actions/runs/53022627888/artifacts/18352733169) | [CSV](profile-4-1-16.csv) |
| 4-0-8 | [164179306243](https://github.com/egtschopp/Atari8x6/actions/runs/53022627888/job/164179306243) | [Paired lines](https://github.com/egtschopp/Atari8x6/actions/runs/53022627888/artifacts/18351894742) | [CSV](profile-4-0-8.csv) |
| 2-1-8 | [164179306261](https://github.com/egtschopp/Atari8x6/actions/runs/53022627888/job/164179306261) | [Paired lines](https://github.com/egtschopp/Atari8x6/actions/runs/53022627888/artifacts/18352329769) | [CSV](profile-2-1-8.csv) |
| 4-1-4 | [164179306315](https://github.com/egtschopp/Atari8x6/actions/runs/53022627888/job/164179306315) | [Paired lines](https://github.com/egtschopp/Atari8x6/actions/runs/53022627888/artifacts/18353660949) | [CSV](profile-4-1-4.csv) |
| 4-1-8 | [164179306324](https://github.com/egtschopp/Atari8x6/actions/runs/53022627888/job/164179306324) | [Paired lines](https://github.com/egtschopp/Atari8x6/actions/runs/53022627888/artifacts/18353697079) | [CSV](profile-4-1-8.csv) |
| 4-0-16 | [164179306430](https://github.com/egtschopp/Atari8x6/actions/runs/53022627888/job/164179306430) | [Paired lines](https://github.com/egtschopp/Atari8x6/actions/runs/53022627888/artifacts/18352099514) | [CSV](profile-4-0-16.csv) |
| 4-0-4 | [164179306455](https://github.com/egtschopp/Atari8x6/actions/runs/53022627888/job/164179306455) | [Paired lines](https://github.com/egtschopp/Atari8x6/actions/runs/53022627888/artifacts/18354170195) | [CSV](profile-4-0-4.csv) |

## Warm distinct, CPU800: paired comparisons

Two backgrounds, 20 distinct 16px sprites, 144 windows, demand
46,512 logical BG accesses + 11,520 sprite words. Layout4 places
two groups in background tail pages. Layout4 BURST0 produces 2271
sprite words vs 2277 for layout2 (nearly identical placement control).
All candidate full-line passes zero.

| Layout/burst | BG pairs on time | BG logical words | Sprite words on time | BG pairs lost vs paired control | CPU fewer completions lines | CPU pending age worse lines | Joint gains* |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 2/0 or 2/8 | 135 | 46305 | 2277 | 0 | 0 | 0 | 0 |
| 4/0 | 135 | 46305 | 2271 | — | — | — | — |
| 4/4 | 90 | 46089 | 2028 | 45 | 36 | 36 | 0 |
| 4/8 | 90 | 45117 | 2748 | 45 | 18 | 18 | 0 |
| 4/16 | 108 | 45675 | 2766 | 27 | 18 | 18 | 18 |

*Joint gain = sprite words increase, background prefix does not
decrease, CPU completion count is not lower, max CPU latency and
pending age are not worse on the same line. Not universal or a
runtime-selectable guarantee. Burst16 yields +495 sprite words
(+21.80%) over its own control, 1296 early sprite words, but loses
630 background accesses and 27 completed background pairs. 18
windows have strict joint gains, 18 have fewer CPU completions and
increased pending age. Minimum CPU completed count is 71 and max
observed completed latency 900ns, max pending age 350ns for both
control and candidate; aggregates alone conceal the per-line CPU
service loss. No relaxation of historical arbitration or refresh.

## Warm distinct, CPU400

| Layout/burst | BG logical words | Sprite words on time | BG prefix-loss lines | CPU completion loss lines |
| --- | ---: | ---: | ---: | ---: |
| 2/0 or 2/8 | 37746 | 0 | 0 | 0 |
| 4/0 | 37746 | 0 | — | — |
| 4/4 | 35964 | 936 | 54 | 0 |
| 4/8 | 35964 | 1296 | 54 | 0 |
| 4/16 | 35946 | 1296 | 54 | 0 |

No complete BG pair at CPU400; all active burst profiles move work
from backgrounds to sprites, zero joint-gain lines. CPU minimum
143 and max completed latency 1100ns and zero pending age unchanged
on warm CPU400. Layout2 has no page-hit opportunities at the safe
batch boundary (zero early bursts), identical timing to baseline.

## Cold and repeated controls

Layout4 cold CPU400: 33840 baseline BG requests, 32958/32562/32814
for burst4/8/16; sprite words 0 -> 648/1008/1008. 54 background
prefix-loss windows each; peak completed CPU latency 1050->1100ns.
Cold CPU800: baseline 72 BG pairs/984 sprite words, candidates
45/1623, 45/1911, 45/1911. Each loses 27 BG pairs, 54 prefix-loss
lines, 9 lines of CPU completion/pending regression. No strict
joint gains. All repeated controls 144/144 full passes, no early
bursts, identical CPU and timing, at both loads and cold/warm.

## Decision

**No positive scheduler configuration qualifies as a non-sacrificing
improvement under the given workloads.** Do not enable early
interleave in the preferred production candidate; preserve previous
layout2 background-first policy and all tested RTL/results in Git.
Page match alone is insufficient evidence of spare service time:
same-page fetches still consume bus cycles, and pausing/draining
the producer creates overhead. 16-word burst is the strongest
unconstrained warm sprite gain but cannot be described as a valid
win under CPU/background requirements. Keep each paired result.

No new external BOM items, memory capacity, data/cache metadata,
clock, bus width or controller changes. Proposed scheduler 16
internal state bits plus mux/control (not physical ASIC cost/timing
qualified); layout4 saves one 512-word reservation for distinct
sprite allocation by sharing background tail-page space. No extra
RAM chips; 512KiB and $169 target unchanged. Optional placement
is host-computable and still a candidate, not automatically adopted.

Next incremental improvement should prioritize reducing physical
traffic and same-page handoff cost, or investigate a conservative
deadline admission budget at a batch boundary with independent
lookahead/response routing. Must demonstrate no paired background
or CPU service regression, not simply increase early sprite words.
No additional engineering workstream.
