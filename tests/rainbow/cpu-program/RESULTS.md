# Candidate 009 + PHI2/RDY bridge executable diagnostic — 2026-12-31

Source commit: da91cada6db9c19865526295f3e49668191c9a03
Actions: https://github.com/egtschopp/Atari8x6/actions/runs/53037114086
All four qualification jobs passed. Same Mode 2 memory controller,
8-tick CPU age, optimized early-read bridge and retirement adapter
for both Candidate 005 (OPT0 policy0) and Candidate 009 (OPT2 policy3).

## CPU results

1,208 matched window pairs, 2,416 total windows, 162,462 byte
transactions including instruction-boundary drain (81,258 control,
81,204 candidate). All instructions are fetched from shared DRAM
and executed by the qualification-only subset model, not a
prerecorded access trace. Each completed loop verifies native 16-bit
bank-two reads/writes and XOR signature. All 2,416 final memory
signatures passed. 1,456 completed loops per configuration including
drain; 1,432 per configuration at the cutoff.

| At scanline cutoff | Candidate 005 | Candidate 009 |
|---|---:|---:|
| Instructions | 20,146 | 20,138 |
| Diagnostic loops | 1,432 | 1,432 |
| Worst PHI2 clocks per completed byte cycle (including drain) | 11 | 11 |
| Worst controller grant ticks (including drain) | 17 | 17 |
| Worst controller retirement ticks (including drain) | 22 | 22 |
| Violations of 20/25/12 bounds | 0 | 0 |

Aggregate CPU instruction progress -8 (-0.0397%); 12 distinct
windows had fewer retired instructions, some directed windows
gained instructions. Not strict per-window CPU throughput equality.
At 20 MHz, observed max grant 850 ns and retirement 1,100 ns.
The prior 25-tick conditional bound and 12-clock bridge budget are
unchanged; no claim that observed 22 ticks or 11 clocks is universal.

## Graphics results

Two independent initial clock offsets (0/19 ns), 288 matched windows
per cache mode per repeated/distinct scene. Each scanline has 20
requested 16px sprites, two background layers; historical CPU400/800
case names are fixture IDs only. No periodic CPU requests generated.

| Distinct workload | Candidate 005 | Candidate 009 |
|---|---:|---:|
| Cold sprite words | 1,082 | 1,834 |
| Warm sprite words | 5,674 | 6,497 |
| Cold complete BG pairs | 159/288 | 231/288 |
| Warm complete BG pairs | 273/288 | 287/288 |

Cold +69.50%; warm +14.50%; combined 6,756 -> 8,331 (+23.31%).
All 576 repeated-scene windows per configuration fetched both
backgrounds and every requested sprite word (46,080 words);
all 56 directed windows per configuration completed. No line lost
BG prefix; 31 of 576 distinct matched windows lost sprite prefix,
while aggregate sprite throughput improved. No fully distinct
20-sprite stress window completed all requested graphics in either
configuration. All requested graphics were checked through drain.
Do not equate total words with guaranteed count of fully drawn
sprites, or assume exact same CPU arrival stream when RDY timing
changes. Existing fixed-input Candidate 009 qualification remains
unchanged and is not replaced by the program benchmark.

## Disposition

Retain Candidate 009 and retirement-edge CPU bridge for next Atari
826 emulator integration. This is first executable subset integration,
not a complete 65C816 emulator or continuous native frame run.
Program state restarts per fixture window; after cutoff CPU finishes
the current instruction, graphics drain, then fixture changes.
No instruction progress credited after cutoff. Reset vectors,
interrupts, arbitrary opcodes/address modes, full-frame compositor,
coherence with CPU writes into artwork, real physical CDC and timing,
ASIC cost/area/pad qualification remain open. No changes to product
BOM, controller/clock parameters, graphics storage, or main branch.
The source and qualification report preserve all previous results.

[Raw summary](summary.csv) | [Execution totals](execution.log)
