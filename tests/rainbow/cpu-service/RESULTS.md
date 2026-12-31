# CPU service contract 0.1 — Candidate 009 reevaluation

2026-12-31 Mountain time. [Contract](../../../docs/hardware/atari826/specifications/CPU-service-contract-0.1.md).
Tested commit `917c4032974f3814ad8e9da85fb51874d98dd83c`, [Actions run 53031380121](https://github.com/egtschopp/Atari8x6/actions/runs/53031380121).
All seven jobs passed. No change to candidate RTL, physical specs or main.
Historical Candidate 005 and 009 strict-equivalence results remain intact.

## Serial controller-level stress

[Job 164208385288](https://github.com/egtschopp/Atari8x6/actions/runs/53031380121/job/164208385288).
Mode 2, unchanged RSG-09A arbiter and FPM model. 160 refresh-counter
phases x four graphics patterns x read/write, alternating lanes, single
held CPU request. Separate from 7 MHz PHI2/RDY bridge, no analog proof.
1,280 serial transactions (640 reads, 640 writes); 47,718 graphics chains.
Max grant 20 ticks (1000 ns), read completion 24 ticks (1200 ns), write
completion 25 ticks (1250 ns). All within conditional grant 22 ticks
(1100 ns) and completion 28 ticks (1400 ns). No data/byte lane,
held-request or refresh overrun failure. Finite stress, not formal
exhaustion of every possible traffic history.

## Archived screen and full replay

[Cutoff-only screen](screen.csv): reexamined all 18 previous profile
summaries with fixed service caps, no per-window CPU count loss or
BG/sprite prefix loss. Only isolated OPT2 policies 2/3/4 pass screening
in both cold and warm cache. Policy1 fails cold; combined OPT7 does not
pass both. Rerun those six survivor profiles. 590 windows per baseline
and candidate, 7080 windows total (including repeated controls, 168
directed cases). Every case logs every grant/completion including late
drain, same canonical graphics/CPU data checks and matching historical
cutoff counters. 63,922 complete CPU transactions per replay,
767,064 including repeated controls. No hard-bound violation, no
synthetic replay latency violation, no missed due cutoff, no CPU
completion count loss, no background or sprite prefix loss in any of
six surviving profiles, either cache mode or any workload. No earlier
strict equivalence threshold changed retroactively.

| Cache | OPT / policy | BG pairs | BG words | Sprite words | Max CPU visible grant | Max CPU full latency | Later CPU timestamps allowed? | Job / CSV |
|---|---|---:|---:|---:|---:|---:|---|---|
| cold 005 | 0 / 0 | 72 | 45423 | 1032 | 650 ns | 900 ns | reference | — |
| cold | 2 / 2 | 72 | 45558 | 1032 | 650 ns | 900 ns | yes, within bound | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53031380121/job/164208385804) / [CSV](profile-0-2-2.csv) |
| cold | 2 / 3 | 72 | 45558 | 1032 | 650 ns | 900 ns | yes, within bound | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53031380121/job/164208385751) / [CSV](profile-0-2-3.csv) |
| cold | 2 / 4 | 72 | 45423 | 1032 | 650 ns | 900 ns | yes, within bound | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53031380121/job/164208385779) / [CSV](profile-0-2-4.csv) |
| warm 005 | 0 / 0 | 135 | 46305 | 2277 | 650 ns | 900 ns | reference | — |
| warm | 2 / 2 | 135 | 46332 | 2565 | 650 ns | 900 ns | yes, within bound | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53031380121/job/164208385778) / [CSV](profile-1-2-2.csv) |
| warm | 2 / 3 | 135 | 46332 | 2565 | 650 ns | 900 ns | yes, within bound | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53031380121/job/164208385841) / [CSV](profile-1-2-3.csv) |
| warm | 2 / 4 | 135 | 46305 | 2277 | 650 ns | 900 ns | yes, within bound | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53031380121/job/164208385692) / [CSV](profile-1-2-4.csv) |

Table distinct CPU800, 144 windows/cache. OPT2 policies2/3 equal in
these cases: warm 2565 vs 2277 sprite words (+288, +12.65%), 36/144
windows with sprite improvement, no line loses background or sprite
prefix. Cold equal sprite counts, +135 BG logical words. CPU minima
unchanged (71/72 by cutoff distinct CPU800, 72 repeated). Max full
latency includes all arrivals even after cutoff: 900ns at 800ns,
1050ns cold and 1100ns warm at 400ns interval (repeated 1050ns).
All requests complete. Zero sprite words in heavier distinct CPU400;
all repeated workloads complete, all distinct full 20-sprite
scanline deadline misses remain. Budget 57.15us unchanged. Policy4
preparation only is no-gain control. Prior strict-equivalence
45 warm distinct lines / 903 later transactions still real;
no deadline violation under defined service contract. Earlier CPU
completions are not required to be identical; emulator must reproduce
actual selected policy's timing.

## Recommendation and boundaries

Candidate 009 OPT2 / policy3 (isolated map-to-art, same-page graphics
owner, no pending CPU/refresh) is preferred **for continued engineering
under the proposed controller contract**. Policy2 gives equal results,
policy3 is narrower admission permission. Keep Candidate 005 frozen
as historical comparator, no change to main or baseline spec 0.1.
The fixed latency and count envelopes, not exact comparator timestamps,
are the new branch-level service gate. No retroactive alteration of
prior results or user-facing guarantee of physical CPU operation.
Real PHI2/RDY bridge and period-specific pin timing, read/write/MLB
integration and CDC must qualify the 12-CPU-cycle pin budget
independently. Controller conditional analytical bound plus RTL stress
is not formal all-states verification. No extra external parts, keep
$169 retail target, two internal state bits/logic still require ASIC
timing/area/cost qualification. No complete-frame or new native sprite
capacity sign-off.
