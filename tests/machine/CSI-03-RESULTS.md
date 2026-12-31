# CSI-03 qualification results

**PASS — 8/8 CSI-03 differential jobs.** Source commit `c85bd8ced63abebe487e70e7671df3e0c517d22f`.
[GitHub Actions run 53049480558](https://github.com/egtschopp/Atari8x6/actions/runs/53049480558).
CSI-01 and CSI-02 also reran successfully on this source commit.
Original RAINBOW program RTL, tests, data and historical results unchanged.

## Nominal C-only gate

Same 34-byte assembled diagnostic in caller-owned RAM, nominal 7 MHz
CPU / 20 MHz bus, no graphics contention. Executed 31 instructions,
3 completed diagnostic loops, 118 exactly-once byte transactions,
max 6 PHI2 clocks; memory signatures 1234 / B76E. No host CPU memory bypass.

## Original contended diagnostic replay

All eight profiles: cold/warm × 0/19 ns phase × control 005 / Candidate 009.
Each uses all 302 windows (144 repeated, 144 distinct, 14 directed).
C independently executes from the same program and fixture RAM inputs;
graphics requests are exogenous RTL stimulus, not a C graphics implementation.
Original graphics data/order/prefix and CPU assertions remain enabled.
2,416 cutoff snapshots and matching drained-window snapshots,
5,586,652 edge samples including reset,
172,622 retired microcycles including internal cycles,
162,462 exactly-once CPU byte transactions (including drain;
144,834 reads, 17,628 writes).
Zero compared-field mismatches; all 2,416 signatures match 1234/B76E.
40,284 instructions and 2,864 loops at cutoff; 42,700 instructions and 2,912 loops including drain.
Per-window cutoff checks include PC, A, E/M/X/C/Z/N flags, counters,
max CPU-cycle length, max grant/retire and completed transactions;
drain additionally checks both RAM signatures. Original fixture +1ps
falling commit event matches retired microcycle identity and latency.
No unknown reset-time state treated as qualified behavior.

| Metric | Historical gate | C/RTL observed |
|---|---:|---:|
| First visible CPU request to grant | <=20 controller ticks | 17 |
| First visible request to same-edge retirement | <=25 controller ticks | 22 |
| Total CPU microcycle length | <=12 PHI2 clocks | 11 |

| Profile | Windows | Cutoff instructions | Cutoff loops | Byte transactions incl. drain |
|---|---:|---:|---:|---:|
| 005 (control) | 1208 | 20146 | 1432 | 81258 |
| 009 (selected) | 1208 | 20138 | 1432 | 81204 |
These reproduce prior RTL results, not a performance optimization.
Candidate 009 still has the previously documented per-window losses
despite aggregate sprite gains; no new sprite throughput claim.

## Detailed per-run results

| Warm | Offset ns | OPT/policy | Edges | Microcycles | Byte accesses | Cutoff instructions | Cutoff loops |
|---:|---:|---|---:|---:|---:|---:|---:|
| 0 | 19 | 0/0 | 699971 | 21349 | 20079 | 4978 | 354 |
| 1 | 0 | 2/3 | 695536 | 21850 | 20580 | 5106 | 363 |
| 0 | 0 | 0/0 | 699888 | 21328 | 20058 | 4973 | 353 |
| 1 | 0 | 0/0 | 696624 | 21853 | 20583 | 5106 | 363 |
| 0 | 0 | 2/3 | 699888 | 21277 | 20007 | 4965 | 353 |
| 0 | 19 | 2/3 | 699971 | 21349 | 20079 | 4978 | 354 |
| 1 | 19 | 0/0 | 696163 | 21808 | 20538 | 5089 | 362 |
| 1 | 19 | 2/3 | 698611 | 21808 | 20538 | 5089 | 362 |

```text
PROGRAM_TOTAL warm=0 opt=0 policy=0 offset=19 windows=302 instructions=4978 loops=354 reads=16814 writes=2156 max_cpu_cycles=11 max_grant_ticks=17 max_retire_ticks=22 drain_instructions=5280 drain_loops=364 drain_reads=17917 drain_writes=2162
CSI03_PASS offset=19 windows=302 edge_samples=699971 microcycles=21349 byte_transactions=20079 cutoff_ins=4978 cutoff_loops=354 cutoff_reads=16814 cutoff_writes=2156 cutoff_phi2=120665 lifetime_ins=5280 lifetime_loops=364 lifetime_reads=17917 lifetime_writes=2162 max_grant=17 max_retire=22 max_phi2=11
PROGRAM_TOTAL warm=1 opt=2 policy=3 offset=0 windows=302 instructions=5106 loops=363 reads=17360 writes=2152 max_cpu_cycles=11 max_grant_ticks=17 max_retire_ticks=22 drain_instructions=5408 drain_loops=364 drain_reads=18334 drain_writes=2246
CSI03_PASS offset=0 windows=302 edge_samples=695536 microcycles=21850 byte_transactions=20580 cutoff_ins=5106 cutoff_loops=363 cutoff_reads=17360 cutoff_writes=2152 cutoff_phi2=120602 lifetime_ins=5408 lifetime_loops=364 lifetime_reads=18334 lifetime_writes=2246 max_grant=17 max_retire=22 max_phi2=11
PROGRAM_TOTAL warm=0 opt=0 policy=0 offset=0 windows=302 instructions=4973 loops=353 reads=16766 writes=2154 max_cpu_cycles=11 max_grant_ticks=17 max_retire_ticks=22 drain_instructions=5275 drain_loops=364 drain_reads=17898 drain_writes=2160
CSI03_PASS offset=0 windows=302 edge_samples=699888 microcycles=21328 byte_transactions=20058 cutoff_ins=4973 cutoff_loops=353 cutoff_reads=16766 cutoff_writes=2154 cutoff_phi2=120616 lifetime_ins=5275 lifetime_loops=364 lifetime_reads=17898 lifetime_writes=2160 max_grant=17 max_retire=22 max_phi2=11
PROGRAM_TOTAL warm=1 opt=0 policy=0 offset=0 windows=302 instructions=5106 loops=363 reads=17453 writes=2154 max_cpu_cycles=11 max_grant_ticks=17 max_retire_ticks=22 drain_instructions=5408 drain_loops=364 drain_reads=18339 drain_writes=2244
CSI03_PASS offset=0 windows=302 edge_samples=696624 microcycles=21853 byte_transactions=20583 cutoff_ins=5106 cutoff_loops=363 cutoff_reads=17453 cutoff_writes=2154 cutoff_phi2=120603 lifetime_ins=5408 lifetime_loops=364 lifetime_reads=18339 lifetime_writes=2244 max_grant=17 max_retire=22 max_phi2=11
PROGRAM_TOTAL warm=0 opt=2 policy=3 offset=0 windows=302 instructions=4965 loops=353 reads=16664 writes=2144 max_cpu_cycles=11 max_grant_ticks=17 max_retire_ticks=22 drain_instructions=5267 drain_loops=364 drain_reads=17845 drain_writes=2162
CSI03_PASS offset=0 windows=302 edge_samples=699888 microcycles=21277 byte_transactions=20007 cutoff_ins=4965 cutoff_loops=353 cutoff_reads=16664 cutoff_writes=2144 cutoff_phi2=120616 lifetime_ins=5267 lifetime_loops=364 lifetime_reads=17845 lifetime_writes=2162 max_grant=17 max_retire=22 max_phi2=11
PROGRAM_TOTAL warm=0 opt=2 policy=3 offset=19 windows=302 instructions=4978 loops=354 reads=16729 writes=2156 max_cpu_cycles=11 max_grant_ticks=17 max_retire_ticks=22 drain_instructions=5280 drain_loops=364 drain_reads=17917 drain_writes=2162
CSI03_PASS offset=19 windows=302 edge_samples=699971 microcycles=21349 byte_transactions=20079 cutoff_ins=4978 cutoff_loops=354 cutoff_reads=16729 cutoff_writes=2156 cutoff_phi2=120665 lifetime_ins=5280 lifetime_loops=364 lifetime_reads=17917 lifetime_writes=2162 max_grant=17 max_retire=22 max_phi2=11
PROGRAM_TOTAL warm=1 opt=0 policy=0 offset=19 windows=302 instructions=5089 loops=362 reads=17444 writes=2156 max_cpu_cycles=11 max_grant_ticks=17 max_retire_ticks=22 drain_instructions=5391 drain_loops=364 drain_reads=18292 drain_writes=2246
CSI03_PASS offset=19 windows=302 edge_samples=696163 microcycles=21808 byte_transactions=20538 cutoff_ins=5089 cutoff_loops=362 cutoff_reads=17444 cutoff_writes=2156 cutoff_phi2=120635 lifetime_ins=5391 lifetime_loops=364 lifetime_reads=18292 lifetime_writes=2246 max_grant=17 max_retire=22 max_phi2=11
PROGRAM_TOTAL warm=1 opt=2 policy=3 offset=19 windows=302 instructions=5089 loops=362 reads=17310 writes=2156 max_cpu_cycles=11 max_grant_ticks=17 max_retire_ticks=22 drain_instructions=5391 drain_loops=364 drain_reads=18292 drain_writes=2246
CSI03_PASS offset=19 windows=302 edge_samples=698611 microcycles=21808 byte_transactions=20538 cutoff_ins=5089 cutoff_loops=362 cutoff_reads=17310 cutoff_writes=2156 cutoff_phi2=120636 lifetime_ins=5391 lifetime_loops=364 lifetime_reads=18292 lifetime_writes=2246 max_grant=17 max_retire=22 max_phi2=11
```

## Limits and next step

Diagnostic subset only, no reset vectors, interrupts, arbitrary address
modes, stack, WAI/STP, full CPU core, IO, ROM decode or general programs.
Independent CPU execution and C memory path; gfx request replay only at
controller edges. Fixture writes and architectural restarts are explicit
test operations, not guest hardware behavior. Pin drive is compared at
sample edges, not as an analog waveform; no physical CDC/STA signoff.
No changes to main, external BOM, $169 target or historical requirements.
CSI-04: port selected Candidate 009 graphics fetch/admission/cache to C,
replay fixed and executable fixture profiles and compare per-line
prefixes and deadlines. CSI-05 remains continuous video integration.
