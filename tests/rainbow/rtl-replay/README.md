# RSG-09A/B actual RTL request replay — candidate 001

Follow-up to the verified graphics lookahead and C RTL-timing reconciliation.
No change to the qualified handoff controller, lookahead RTL, original
C generators/reports, memory, deadline, product spec or BOM.

Selected original traces (exact packed request order): seven A cases,
8 samples each; fourteen B cases, 144 samples each, including zero-sprite
diagnostic, one/two BG repeated/distinct, layouts, warm and colored map
prefetch, CPU800 sensitivity. Four variants: modes 0 and 1 with the
same lookahead producer, mode 2 response-dependent serial and mode 2
with lookahead. 2,072 visible line windows per variant; plus 18 map
prefetch windows per variant. Not full exhaustive legacy sweeps.

The unchanged Verilog DRAM controller, arbiter and 19-bit lookahead latch
run at 50ns tick with independent FPM pin model. CPU synthetic arrivals
every 8/16 ticks to original separate word region 0x10000, held until
grant, queue in testbench; not actual CPU bridge or instruction trace.
Each 1,143-tick (57.15us) service window aligned with actual refresh
pending, controller runs continuously; CPU arrivals reset per window,
drain late transactions without counting them or filling warm cache,
then idle until next refresh. Warm cache persists only completed fills;
separate colored map prefetch window charged. Actual refresh/row age and
arbitration apply; no injected controller state. Data fixture initialized
in behavioral memory; all reads validated against that fixture and in
order. Physical data/timing checker unchanged (previous write/control
tests separately qualified).

Testbench models 64 direct-mapped words, split 32/32 for selected cases,
same kind/index as original model. Cache hit consumes one tick in order.
Source can prepare one next independent miss when its slot differs from
older pending/outstanding request; waits on same-slot dependency or hit
until prior completion. Cache tags update after registered return, no
speculation/queue beyond one latch and one active DRAM transaction.
Producer prepares at falling edge of the ideal clock; this is a
behavioral timing hypothesis, not native cache/predecode hardware or
proof of meeting half-cycle setup. The same queued producer used in
modes 0/1/2; serial mode 2 waits for prior response before enqueue.
Prior C model modes 0/1 used no graphics lookahead; compare cautiously.
At final edge no new arrivals/offer; already-held offers may drain,
only completions through deadline count. Finish=0 means incomplete.
No pixel composition, display scanout, descriptors, writes or real
CPU timing accounted. Chain eligible is RTL candidate/chain_ok only;
empty completion is diagnostic (may be hit, dependency, different row
or no eligible next miss), not automatically a lost legal chain.

Run: `sh tests/rainbow/rtl-replay/run.sh`.
CI builds strict C trace generators, Icarus replay all variants, checks
counts and sprite prefix against frozen C CSVs. Output per-window CSV
and aggregate summary CSV. Compare only pass-complete finish maxima
or completed packed words; never treat missed line as successful.
Candidate results pending Actions until verified. No new part, cache
capacity, clock or bus width proposed; physical area/timing and pipeline
integration remain unqualified.

**Measured qualification:** [RESULTS.md](RESULTS.md) and [summary.csv](summary.csv)
record the passing source commit, actual RTL measurements and material
differences from the earlier C estimates.
