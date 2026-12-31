# Native four-entry map-fetch qualification — candidate 001

2026-12-30 (Mountain time). Tested commit `4f0c9ec786caec16a69f8127d1f6b6feb5616902`.
[Actions run 52911783702](https://github.com/egtschopp/Atari8x6/actions/runs/52911783702),
[job 163810720290](https://github.com/egtschopp/Atari8x6/actions/runs/52911783702/job/163810720290),
[per-window and summary CSV artifact](https://github.com/egtschopp/Atari8x6/actions/runs/52911783702/artifacts/18307063258).
Icarus Verilog 12.0. See [summary.csv](summary.csv).
Prior behavioral batch-4 replay at ffee1f4c29ac4104a9cbb1efb380528cb2f7d82e.
No change to main or qualified controller.

## Correctness

PASS: directed cache hazards (same-slot/stale hit, independent misses,
full ledger, simultaneous pop/push, split cache, ordered hits, invalidation).
PASS: invalid tile ID, address overflow, zero count and invalid clip.
PASS: all 1,022 native windows, including 14 directed short-batch/8/16 tile
clipping cases; all late transactions drained/checked, exact reference
request/prefix counts. Separate graphics lookahead regression passed.
Initial run 52911552794 passed directed tests but failed on an Icarus
$fscanf computed array index; corrected in tested commit (testbench only).
Local C fixture generator independently compared all 1,008 pre-existing
reference request sequences with the batch-4 trace generator.

## Deadline results

Two backgrounds, 128B split cache, 20MHz and 57.15us guard, Mode 2,
cold start at periodic refresh, same synthetic CPU load. "Pass" means
all graphics words consumed within the window, not functional correctness.

| Content | CPU period | Prior replay pass | Native pass | Native sprite words on time | Native worst successful time |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeat, BG only | 400ns | 144/144 | 144/144 | — | 43.90us |
| Repeat, 8 x 16 | 400ns | 144/144 | 144/144 | 4608/4608 | 53.25us |
| Repeat, 16 x 16 | 400ns | 138/144 | 48/144 | 7849/9216 | 51.75us |
| Repeat, 20 x 16 | 400ns | 48/144 | 48/144 | 8617/11520 | 52.55us |
| Repeat, 32 x 8 | 400ns | 128/144 | 48/144 | 7758/9216 | 48.85us |
| Distinct, 20 x 16 | 400ns | 0/144 | 0/144 | 0/11520 | — |
| Repeat, 20 x 16 | 800ns | 144/144 | 144/144 | 11520/11520 | 55.65us |

Native BG-only incurs 5.50us more worst-case time than trace replay;
8 x 16 incurs 4.05us more. Different completion sample edges plus native
setup, map decode dependency, batch transitions and ordered cache
retirement introduce overhead; exact attribution requires profiling.
Worst successful time cannot be compared as a worst-case bound across
failed windows. Under CPU400, 143 CPU completions per window minimum,
peak observed CPU latency 1150ns across workloads; under CPU800, 72,
900ns. No pending CPU age at cutoff; eligible chains checked, refresh
overrun prohibited. Distinct scene still not feasible under this policy.

## Disposition

Functionally verified candidate, not a new performance-qualified baseline.
Keep `main` unchanged. No change to external RAM, data-cache capacity,
20MHz clock, bus width, 1992 historical constraints or $169 console target.
Added 40 bits of ordered miss metadata plus sequencer and cache tag logic;
physical area/timing and die cost are not qualified. Do not infer an actual
zero BOM increment from the absence of new external parts.
Future optimization within this same candidate: profile map-to-art and
art-to-next-map transition bubbles and dependency stalls, attempt overlap
without a new pixel-data FIFO, then replay identical workloads. Full
line-buffer/composition and real CPU bridge remain outside this candidate.
