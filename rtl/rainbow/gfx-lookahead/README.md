# RSG-09 graphics request lookahead — RTL candidate 001

2026-12-30 (Mountain time). Scope: active 1992 Atari 826 / RAINBOW Lite;
follow-up to the [RTL timing reconciliation](../../../tests/rainbow/rtl-timing)
on main at 156a62de7ef078340cd549eb5f7da8d9129ab52c. The
[verified handoff controller](../dram-handoff) and historical qualification
controls are unchanged.

## Contract
Word addresses (18 bits, 512 KiB 16-bit DRAM). One pending independently
predecoded read, one DRAM transaction in flight, separate registered
completion in the existing controller. The producer must hold src_valid
and src_addr until src_ready is sampled high. The pending address is held
until graphics grant, and may be replaced on that same edge.
There is no combinational bypass of an empty latch. No extra data FIFO,
no speculative read of a dependent address, no response backpressure,
no change to arbitration or priority. Consumer must accept every rsp_valid
beat (ordered); use its own existing in-flight cache/descriptor metadata,
not current pending address, for the response. Completion signal uses
the controller's registered completed_owner, never the new owner.
Reset flushes the latch; system reset flushes the controller and consumers.

Physical implementation candidate has 19 state bits (18 address + 1
valid) and simple control/mux; no new external parts, pins, clock, RAM,
cache capacity or recurring BOM line item proposed. Gate/area/timing and
actual incremental die/yield cost not qualified. Not an assertion of
zero silicon cost. Producer/consumer integration must show address generation,
cache fill visibility, data dependencies, invalidation and response capacity;
this test supplies independent misses, not actual tile/sprite pipeline.
No guaranteed sprite-throughput change or new product limit yet.

## Qualification
Use GitHub Actions workflow "RAINBOW graphics lookahead qualification"
on candidate branch rainbow-lookahead. Local Icarus command:
```sh
sh rtl/rainbow/gfx-lookahead/run_rtl.sh
```
The workflow reruns the frozen handoff tests and reconciled C model,
then tests candidate modes 0/1/2 and archives a short mode-2 VCD.

Bench uses actual existing pin sequencer, arbiter and independent FPM
behavioral pin checker; preload all data through real CPU writes.
Check stable held requests, consecutive refill, ordering and data,
one pending address / one outstanding transaction (plus registered
response), exact steady grant spacing (expected 200/150/100 ns) for
12 independent same-row reads; mode 2 serial source control
(expected 200 ns with this registered adapter and response-dependent
producer). Compare same-row successor eligible grants/chains, never
chain across refresh or different row. Long 512-read alternating
row-block stream crosses refresh; 1,024 mixed-row reads contend with
CPU reads and separate-word writes. Checks distinguish eligible
graphics-to-graphics chains from CPU/GFX owner transitions; includes
backpressure through arbitration. No physical timing signoff,
real CPU bridge, full line engine or complete frame replay.

Until Actions passes, all anticipated timings and coverage are
qualification requirements, not measured results.

**Functional verification:** see [measured results and provenance](RESULTS.md)
for the passing candidate source commit. Physical qualification remains open.
