# 25-tick CPU completion qualification — 2026-12-31

Source: 50597ed53f4b36d190ce60ce062ddedfd6637e42
Actions: https://github.com/egtschopp/Atari8x6/actions/runs/53035343547
All four study jobs passed. Recommendation: retain age=8 and Candidate
009 OPT2 policy 3, select retirement-edge CPU response adapter for
continued Atari 826 integration; do not select age=7.

## Exact reachable witness and derived bound

See [contract 0.2 study](../../../docs/hardware/atari826/specifications/CPU-service-contract-0.2-study.md).
No forced/internal deposited state: run startup, wait for actual refresh
counter 147, alternating graphics row misses and one CPU request. The
last nonurgent graphics grant coincides with epoch rollover. Measured
both read and write:

| CPU age threshold | CPU grant | CPU retirement | Registered done observed |
|---|---:|---:|---:|
| 8 (unchanged) | 20 | 25 | 26 |
| 7 (test only) | 19 | 24 | 25 |

Ticks counted from first sampled visible request. The witness reaches
the case-split upper bound. Thus original registered completion cannot
be guaranteed in 25 ticks at age=8; retirement can. The 25-tick
contract is specifically completion **sampled on the retirement edge**,
not post-edge registered-done notification. This is a conditional
digital bound, not a formal proof of analog timing.

## Retirement adapter bridge

Existing optimized bridge response register captures selected raw DRAM
byte from dq on complete_now && owner[0], the same edge as the
controller captures rdata. No change to arbiter, refresh, DRAM state,
graphics admission, existing graphics response interface, storage or
external parts. All 10,280 transactions passed, 5,136 reads and 5,144
writes. Four offsets each, real Mode 2 and synthetic completion at tick
25. All 160 observed refresh bins per offset, aggregated over operations
and patterns; not exhaustive async histories. Maximum 12 PHI2 cycles,
0 beyond 12, zero functional failures. Real controller maximum 25
retirement ticks; synthetic endpoint exactly 25. 28.57 ns ideal
write-response sampling margin; physical CDC, setup/hold, raw DQ
fanout, period-specific DRAM and CPU timing, and ASIC implementation
remain open. Pad/BE/MLB/abort/other address map integration remains
outside this qualification.

## Matched Candidate 009 replay

2,360 windows, 255,688 CPU transactions across two settings and two
cache modes, complete drain. Age 8 replay matches all archived
Candidate 009 CPU and graphics aggregate checks exactly. Prior
CPU400/800 deadline gates: zero late CPU transactions and zero due
deadline misses at both ages; age 7 has some fewer completions at
cutoff and substantial graphics regressions.

| Distinct CPU800 | Age 8 | Age 7 |
|---|---:|---:|
| Cold BG pairs | 72/144 | 0/144 |
| Cold sprite words | 1032 | 0 |
| Warm BG pairs | 135/144 | 0/144 |
| Warm sprite words | 2565 | 0 |

Age 7 also reduces repeat CPU400 sprites (cold -144, warm -18),
and distinct CPU400 BG words (cold -2160, warm -2727).
The earlier age threshold is unacceptable; leave priority intact.
Age 8 maintains the 12.65% warm distinct CPU800 improvement over
Candidate 005 (2565 vs 2277). Fixed-input replay uses existing
registered-done testbench and unchanged controller, so the adapter
cannot perturb its schedule; future full CPU execution may change
arrival timings and must be evaluated independently. No claim of
continuous full-frame composition or arbitrary-program sprite count.

Result CSVs: [summary.csv](summary.csv), [comparison.csv](comparison.csv),
[bridge-and-witness.log](bridge-and-witness.log). All historical
qualification preserved. No main merge, external BOM change, faster
clock/memory, or added storage proposed. Same $169 and $20 allowance;
physical area, yield, pad/routing and timing/cost signoff not claimed.
