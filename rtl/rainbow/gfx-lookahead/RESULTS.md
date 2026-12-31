# Lookahead candidate 001 — functional qualification record

2026-12-30 Mountain time (Actions UTC timestamps 2026-12-31).
Qualified source commit `f307180b33f4844dc1665ffe22947515451997ac`,
branch `rainbow-lookahead`.
[GitHub Actions run 52902244306](https://github.com/egtschopp/Atari8x6/actions/runs/52902244306)
job 163779542254: success, all steps. The existing integrated controller,
all three handoff modes, and exact C reconciliation CSVs reproduced.
Frozen controller tests covered 100us startup, 8 RAS-only initialization,
400 reads under refresh and all 512 rows twice, 4,096,350ns maximum
row interval. New lookahead bench reused the independent digital pin model.
No existing RTL or original controls modified.

## Direct sequential read qualification

| Mode | Producer | Reads | Steady grant interval (ns) | GFX->GFX chains | Simultaneous refill |
|---|---|---:|---:|---:|---:|
| 0 | queued | 12 | 200 | 0/11 | 11 |
| 1 | queued | 12 | 150 | 0/11 | 11 |
| 2 | queued | 12 | 100 | 11/11 | 11 |
| 2 | response-dependent serial | 12 | 200 | 0/11 | 0 |

Steady spacing excludes first row-opening latency. Serial control is
the same registered latch, with next source valid driven by the prior
registered response; not a claim that all serial interfaces take 200ns.
Measured 2x peak same-row full-word acceptance rate versus this serial
control (10 -> 20 MB/s decimal), independent of external chip changes.

## Stress runs (from Actions log)

| Mode | Pattern | GFX reads | GFX->GFX chains/eligible | CPU->GFX | GFX->CPU | Ordinary GFX grants | Stall edges | Refresh grants | CPU grants | First-to-last GFX grant span (ns) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 0 | row blocks | 512 | 0/0 | 0 | 0 | 512 | 1777 | 14 | 0 | 114400 |
| 1 | row blocks | 512 | 0/0 | 0 | 0 | 512 | 1197 | 11 | 0 | 85400 |
| 2 | row blocks | 512 | 473/473 | 0 | 0 | 39 | 716 | 8 | 0 | 61350 |
| 0 | mixed row + CPU | 1024 | 0/0 | 0 | 0 | 1024 | 10145 | 70 | 838 | 558100 |
| 1 | mixed row + CPU | 1024 | 0/0 | 0 | 0 | 1024 | 7162 | 51 | 513 | 409050 |
| 2 | mixed row + CPU | 1024 | 309/309 | 115 | 9 | 600 | 5867 | 43 | 365 | 344250 |

All 4,656 graphics reads in the three main mode runs (12+512+1024 per
mode plus mode-2 serial 12) checked ordered address/data, no lost or
duplicated requests, stable pending address and response tags. Short
waveform repeats another 24 mode-2 directed reads. No synthetic
eligible opportunities invented: 11+473+309 = 793 observed mode-2
graphics-to-graphics chain opportunities in the main tests, all taken.
Chaining excluded at refresh and row-change boundaries; pin checker
enforced RAS/CAS and WE/OE timing, including CPU writes. The test's
eligible counter is defined by controller chain_ok and arbiter candidate;
it is not all possible theoretical same-row pairs. No overrun.

Row block stream: mode 2 reduces first-to-last grant span by 46.4%
vs mode 0 (1.865x rate), 28.2% vs mode 1 (1.392x). Mixed contention:
38.3% shorter span vs mode 0, 15.8% vs mode 1. These are elapsed
graphics-grant span measurements, not end-to-end sprite or machine
benchmarks. The serial CPU task issues 900 CPU operations per mixed
test; fewer fall inside the shorter graphics interval in faster modes,
so the mixed-mode comparisons do not hold CPU arrival rate constant.
No CPU latency guarantee or new sprite/line throughput is inferred.

## Cost and disposition

The tested latch contains 19 state bits: one valid flag and one 18-bit
word address. Existing controller completion register and data path
reused. No extra external part, memory, bus, I/O or clock; no increase
in recurring BOM authorized. 512 KiB, candidate 128 B cache, guarded
line deadline and $169 console target unchanged. Physical netlist,
critical timing, reset fanout, area/yield and real integration remain
unqualified. No guarantee of unchanged ASIC price.

Independent address generator in this test is not real RAINBOW
tile/sprite/cache hardware. A dependent miss cannot be queued until
address and miss decision are known. In particular, simultaneous cache
fill, same-word reuse, cache coherency and any downstream descriptor
metadata/response path must be qualified. Keep the original RSG-09A/B
and the corrected C model intact. Next use actual predecoded miss
traces from those workloads and compare eligibility/deadline/CPU
contention before promoting Mode 2 throughput estimates. No new
engineering workstream or product feature.

Waveform:
[Actions artifact 18304112690](https://github.com/egtschopp/Atari8x6/actions/runs/52902244306/artifacts/18304112690)
(temporary retention through March 2027). Recreate any time with the
runner at the qualification commit. Inspect src_valid/src_ready,
gfx_req/gfx_addr, grant/owner/completed_owner, complete_now/chain_ok,
rsp_valid/rsp_data, CAS and RAS.
