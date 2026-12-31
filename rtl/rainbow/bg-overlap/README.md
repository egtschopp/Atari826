# RAINBOW Lite overlapped map decode — candidate 002

Follow-up to the native four-entry sequencer, tested at 4f0c9ec786caec16a69f8127d1f6b6feb5616902.
Preserve baseline modules, Mode 2, 20MHz, 16-bit bus, 512KiB system DRAM,
128B cache payload, $169 console target and original qualification workload.

The split map/art banks use one read address each. While art is fetched,
the unused map read address points at the next tile in the same batch.
On the final ordered art response edge, decode the cached entry into the
existing tile/palette registers and start the next art request. No extra
tile descriptor or pixel-data register/FIFO. The first entry of a batch
can similarly be decoded while the last prefetch response returns if its
map port is unused and the entry is valid. Otherwise use the old ordered
map request. A pending fill to the same map index, tag mismatch,
invalidation or active normal map request suppresses borrowing. No
speculative DRAM read and no cache coherency change. No change to
architectural tile format. The existing row-base descriptor is retained.
The map/art split is explicit in RTL; physical timing, gate area and die
cost are not qualified. No proposed extra external BOM line item.

Use sh tests/rainbow/bg-overlap/run.sh. Same 1008 reference workloads and
14 short/clip cases as native; ordered scoreboard treats a borrowed map
consume as the same logical map access at the preceding response edge,
checks data/address and verifies all art outputs including palette bank.
The cache miss ledger and physical DRAM controller remain unchanged.
No cutoff credit for late responses. A directed cache suite checks
parallel map/art reads, map-port exclusion and pending map-slot hazards.
Invalid next-tile decode must abort without issuing its art reads.
The original native qualification remains reproducible independently.

Measured results: [qualification report](../../../tests/rainbow/bg-overlap/RESULTS.md).
