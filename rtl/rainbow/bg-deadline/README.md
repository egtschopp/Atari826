# Candidate 007 — background deadline admission (experimental)
Predecessors: candidate 005 preferred page layout, candidate 006 negative
scheduling experiment at 1b343d79a2f71020d8042ff4d2938c553535143e.
No main changes. Same controller/arbiter, clock (20 MHz), 512 KiB,
16-bit bus, 128 B graphics cache, refresh, CPU arrivals, and $169 target.

At a safe completed map-batch boundary, estimate remaining BG time:
remaining tiles across both layers times a constant (12/16/24 ticks for
8px, double for 16px), plus eight ticks per proposed sprite word plus
24 ticks margin. Admit only if raster countdown covers this budget and
the page matches, no CPU request pending/urgent and no refresh pending.
Do not withdraw previously offered requests; drain before switching.
Final sprite suffix unaffected. This is an empirical estimate, NOT a
worst-case timing proof or hard real-time guarantee. CPU service is
unchanged structurally, not necessarily in observed latency.

Remaining tile count comes from sequencer position/count, second layer
descriptor, and assumes the same geometry for both layers in this
fixture; product integration would need sum of separate layer costs.
Countdown comes from testbench acting as raster timer (saturates at
zero); not a finalized product register or implemented raster counter.
No new data buffers or external parts. Remaining tile subtract/add,
constant shifts/add and compare are extra combinational logic atop
candidate 006 16 state bits. Actual area, timing and ASIC cost unqualified.

Three matched 590-window runs per profile: candidate 005 layout2 no
burst, layout4 no burst and layout4 admitted bursts. Historic layout2
counts asserted against candidate 005. Independent data and order
scoreboards, warm cutoff retention, all late data drained without
credit. Track every CPU completion timestamp, not only aggregate
latency; compare by window and CPU transaction index. Qualification
requires no BG prefix or sprite prefix reduction, no fewer CPU
completions, worse max latency, pending age or later individual CPU
completion, and positive sprite throughput, across both cold and warm
workloads versus preferred baseline. Per-subset flags are diagnostic,
not a global pass. No continuous-frame or production CPU bridge proof.
Historical tests preserved. See Actions results.

[Measured qualification report](../../../tests/rainbow/bg-deadline/RESULTS.md): negative performance result; retain candidate 005.
