# RAINBOW four-entry map-fetch sequencer — candidate 001

2026-12-30 Mountain time. Active Atari 826/RSG-09 follow-up from
[background fetch study](../../../tests/rainbow/bg-fetch) at
ffee1f4c29ac4104a9cbb1efb380528cb2f7d82e. Unchanged qualified Mode 2,
lookahead latch, independent FPM pin checker and historical requirements.

## Implementation

rb_bg_fetch4: one layer-row command; word map base, precalculated atlas
row base, atlas tile limit, visible tile count, 8/16 tile width and
first/last visible word. Four contiguous map reads, wait for returns,
consume each cached map entry, decode 12-bit tile ID and 4-bit INDEX4
palette bank (AtariGL logical representation, candidate physical
packing; not final RAINBOW register ABI). Compute art word address =
row base + tile ID * (2 or 4) + word index. Shift/add, no multiplier
for tile index. Two or four packed INDEX4 words per full tile row.
Pass tile position/ID/bank/word/data to always-ready consumer. Partial
last batches, first/last word clipping and invalid tile/address/count
checked. Pixel/nibble clipping, transparency, line buffer, composition,
full map wrap/scroll/base calculation and descriptor registers outside
this candidate. Precomputed row base is supplied by layer setup,
not a predecoded art request.

rb_split_cache: existing 64x16 data words (32 maps, 32 art =128B).
Direct tags 13 bits per word plus valid flag, part of candidate cache
metadata, not additional payload. Two ordered 19-bit miss identities
and 2-bit occupancy (40 bits), independent of existing 19-bit latch;
metadata compaction is an area option, not assumed. Never allow a
pending fill to be bypassed by stale hit or another request to its
slot. Returning fill supersedes old tag in lookup. New independent
miss can be accepted on same edge as return, ledger pop/push verified.
In-order hits behind older misses deliberately wait; no hit/result FIFO
and no response backpressure. Read-only coherent scope: host must
quiesce producer, drain and invalidate before writes/reuse, including
CPU writes to cached art/map. No snooper; invalidation while busy
unsupported. Output consumes all valid data each tick.

No increased cache data, external RAM, BOM line item, clock or bus width.
Unlike behavioral study, data/tag arrays, counters and decode are real
synthesizable RTL. Additional metadata/sequencing/array port/reset logic
not physically synthesized or cost/timing qualified. Generic simulation
does not prove 20MHz timing on 1992 ASIC, nor zero increment in die cost.

## Qualification

`sh tests/rainbow/bg-native/run.sh` uses Icarus. Directed dependency
tests: same-slot fill conflict incl stale hit, two independent misses,
full ledger, simultaneous pop/push, split map/art, invalidation.
Descriptor/tile error rejection. Main integration: genuine decoded
map fixtures (16-bit entries plus varied palette banks) in independent
DRAM model, precomputed atlas row base, actual data checks on every
ordered cache response and decoded art result. Independently generated
reference sequence reuses frozen RSG-09B generator and four map prefetch
order. No art addresses fed to the sequencer; sprite suffix still an
external predecoded testbench producer. 7 workload groups x144 lines,
14 additional directed short rows 8/16 tiles incl 1..7 tiles plus partial
first/last words. CPU periodic reads 400ns/800ns and 57.15us guarded
window, starts aligned to actual periodic refresh, cold cache invalidated
when idle. Fixture map data loaded only at quiescent boundary, no real
writes in these traces; previous controller separately qualified writes.
All late responses drained and checked (no deadline credit; stop
new CPU arrivals at cutoff). Physical pin checks, request/response order,
data, palette bank, cache hold/dependency, eligible chains and exact
reference counts. Deadline measured at native consumer edge, not
behavioral half-cycle lookup; distinguish successful verification
from all-scanline deadline success. Compare actual RTL with previous
batch4 trace-only measurements. No extra engineering workstream.

Measured results: [qualification report](../../../tests/rainbow/bg-native/RESULTS.md).
