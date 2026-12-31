# PHI2/RDY bridge qualification — 2026-12-31

Source commit: cd5583dadcc40f04417b90cad786a81df3ba9c69
Actions: https://github.com/egtschopp/Atari8x6/actions/runs/53034210814
All four functional simulation jobs passed; **12-clock hard service gate remains open**.

| Design | Endpoint | Transfers | Max CPU cycles | Over 12 |
|---|---|---:|---:|---:|
| Baseline (falling launch) | Real Mode 2 | 5140 | 13 | 1 |
| Early read | Real Mode 2 | 5140 | 12 | 0 |
| Baseline | Synthetic 28-tick completion | 5140 | 13 | 5140 |
| Early read | Synthetic 28-tick completion | 5140 | 13 | 5140 |

20,560 qualified transfers, 10,272 reads and 10,288 writes, zero
functional assertion failures in the final run. Actual controller:
four graphics request patterns, four initial CPU phase offsets, 160
target refresh phases per pattern/operation plus directed checks.
Early-read integrated test covered all 160 actual exposed-request
refresh counter bins per offset (aggregated over reads/writes/patterns);
baseline 116–117. No claim of all phase combinations or exhaustive
reachable histories. Max observed controller completion observation:
26 ticks (1300 ns) in real integration. All tested byte masks, bank
crossing, program/data validity, nonshared cycles, repeated identical
writes, held requests and exactly-once transactions pass. See
[results.csv](results.csv) for all runs. Graphics traffic is synthetic
legal streaming/alternating contention on the unchanged Mode 2
controller, not a full Candidate 009 scanline test or a new sprite
throughput claim; existing Candidate 009 qualification is unchanged.

Earlier exploratory runs 53033953880 (reserved SV identifier) and
53034024628 (testbench reset not held across both clock domains)
are retained in GitHub history; the latter also found one 13-cycle
baseline read before the reset issue. Final results use corrected
reset and compilation.

## Phase-aware composition target

For 12 CPU cycles counted from first rising edge, retirement is at the
12th falling edge, 1642.857 ns later. The response mailbox must be stable
before the 11th falling edge, 1500 ns after the first rising edge, so
the falling synchronizer can feed the rising RDY stage. Write launch is
at 71.429 ns, and synchronized request is first sampled by the
controller within 150 ns of launch in the ideal model. Thus a uniform
25-tick completion-observation contract (1250 ns) would place write
ack at or before 1471.429 ns, leaving 28.571 ns to that sampling edge.
Early read can use 26 ticks (1300 ns) with 50 ns left; 27 would leave
zero worst-case phase margin. These are planning budgets, not
demonstrated controller bounds or verified electrical margins.
Synchronizer metastability can add cycles; physical CDC/STA,
period-specific CPU setup/hold, pad and clock timing still needed.
The existing 28-tick controller contract is explicitly insufficient
for a 12-clock unconditional composition with either tested bridge.

Recommend EARLY_READ=1 as the functional bridge candidate on the
engineering branch, NOT pin service signoff. Next: sharpen/prove
controller observation bound to 25 ticks without altering Candidate
009 scheduling if possible; otherwise examine arbitration tradeoffs
and replay all prior CPU/background/sprite gates before acceptance.
No merge to main, unchanged external BOM, 20 MHz/7 MHz, no new memory
or external part. Early read adds one internal source bit and XOR to
the bridge; approximately 54 explicit state/data bits total before
synthesis. Existing $20 graphics and $169 retail constraints remain;
area, pad integration and physical timing/cost not yet signed off.
