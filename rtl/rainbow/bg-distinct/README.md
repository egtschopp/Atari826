# Distinct-art bandwidth experiments — candidate 003

Baseline candidate 002: b1dbad1ed1d00adf443b367e388ca88c41e09b70.
No change to qualified main, DRAM controller, arbiter, split cache, 19-bit
lookahead, data capacity, external parts, clock, CPU service policy, refresh
or scanline deadline. Same 512KiB, 16-bit bus, 20MHz, $169 target.

EARLY=1 enables a single early art request for the next tile in the
same map batch, once all current tile requests have been accepted.
The existing peek map port supplies the validated next tile address.
The existing miss ledger/graphics latch hold the request; only one flag
records that its first word has been accepted, until the current tile
finishes. The descriptor registers change only on the ordered final
response. Invalid peek, miss or same-slot dependency cannot result in
an invalid early art read. Art responses do not bypass the current tile.
No new pixel FIFO, data array or map read port.

BATCH_MAX=4 (baseline), 16 or 32. The 32-entry map bank can hold up to
32 successive words without a same-bank index collision. Widen existing
batch/sent/got counters from three to six bits (nine bits total in the
general implementation); this is proposed internal logic only, not
physical cost or timing qualification. No additional cache payload.
The generator changes only batch ordering; local strict-C comparisons
prove identical map fixtures, background request multiset, sprite stream
and geometry for all 1022 cases, with batch4 byte-identical to native.

Run sh tests/rainbow/bg-distinct/run.sh 4 0 (profile baseline), 4 1
(early only), 16 1 or 32 1 (early plus batching). Each run repeats all
1008 historical workloads + 14 directed tail/clipping cases, plus
cache dependency and invalid next-descriptor tests. Early request
admission reserves the logical map+art sequence in the scoreboard;
map consume is committed only after the preceding art response.
Measure controller owner cycles over the 1143 ticks [0,1142]:
owner if nonzero, otherwise new grant, otherwise idle. Idle with
pending CPU/graphics/refresh demand is a subset, not an additional
category. Counts are allocation cycles, not CAS-active time. Retirement
and deadline accounting also includes the existing tick-1143 endpoint,
as in native and overlap qualification. Count actual page-changing gfx
grants, map/art miss retirements, background completion, early admission,
CPU worst latency and sprite data. Do not grant any credit for late data.
Compare exact baseline aggregate with frozen candidate 002.

Measured results: [qualification report](../../../tests/rainbow/bg-distinct/RESULTS.md).
