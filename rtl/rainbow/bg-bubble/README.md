# Candidate 008 — fetch-engine transition bypasses (experimental)
Preferred baseline candidate 005, branch head prior to this candidate
40be01b86033c328f43975435789b7865a9bc8a2. No changes to main.
Existing layout2, 20MHz, 512KiB, 16-bit, 128-byte cache, Mode 2,
refresh and CPU arbitration. No sprite preemption or relocation.

Three independent build-time options:
1. Offer the first map request on the valid descriptor start edge
   rather than the next edge, handling a same-edge cache hit.
2. Offer first art word of a batch after all map prefetches are
   accepted if the first tile map entry is already safely readable;
   reuse the ordered early-request flag and descriptor clip offset.
3. Offer first map word of next batch once final artwork is issued;
   preserve the request through stalls and carry acceptance into
   the next PRE state via the existing early flag.
OPT=1/2/4 respectively, OPT=7 all, OPT=0 original. Existing same-batch
lookahead stays enabled. No extra data words, state registers, or cache
ports; added mux/comparators and combinational paths not ASIC-qualified.
No claim that each early accept equals a recovered clock. No speculative
cross-layer map-context change or sprite-suffix routing; start bypass
also applies to layer 1. Sprite source remains ordered fixture.

Same 590-window workload, cache cutoff and historical checks as 005.
Each option paired with OPT0: compare exact logical and physical
requests/data/palettes, handshakes, refresh, cutoff and individual CPU
transaction completion times. Record bus idle ticks with background
active and no graphics/CPU/refresh request (not a complete pipeline
stall attribution), and paired BG finish delta for lines both completed.
No late credit; verify all late responses. Strict non-sacrifice gate
requires no BG/sprite prefix loss, no worse CPU count, pending age,
latency or individual corresponding completion time, positive sprite
throughput across both cold/warm. Per-subset flags diagnostic. Not
continuous frame proof or production CPU bridge. No external BOM line
added; actual ASIC timing/area/cost unqualified. No baseline promotion
until performance gates and hardware qualification.

[Measured qualification report](../../../tests/rainbow/bg-bubble/RESULTS.md): functional passes; CPU service gate not met; keep 005 preferred.
