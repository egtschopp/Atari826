# RAINBOW Lite map retention — candidate 004

Baseline candidate 003 at f4b7de337c1d8d63f664b0e6eb3b3414f783da53.
Preserve existing cold qualification and main. Same 512KiB, 16-bit bus,
20MHz, Mode 2 controller, refresh, arbiter, graphics latch, 128B cache
payload, $169 Atari 826 target. No extra external components or data
storage. The prior cross-tile early sequencer is unchanged.

## RTL cache policy

Existing 32 map and 32 art words are retained. Map bank policies:
* RETAIN=0: original direct-mapped 32 words; batch32.
* RETAIN=16: first 8 visible map words per layer have private slots;
  remaining 16 slots stream successive groups of 16.
* RETAIN=24: first 16 layer-0 words and first 8 layer-1 words get private
  slots; remaining 8 slots stream in groups of 8. Asymmetry intentionally
  preserves power-of-two indexing rather than associative lookup.

Map slot remapping depends on layer/base and offset, then low address
bits; all physical indices still encode the lower three address bits.
Map tags grow from 13 to 15 bits in the new policies (64 extra tag bits,
no added payload), art tags and 40-bit ordered miss ledger unchanged.
One map and one art read address as before. Separate art-only invalidation
preserves map entries. Full invalidation required on host map/art writes
or scene map changes; producer must be quiescent, ledger drained before
invalidation or layer/base changes. No snoop or CPU bridge. Extra
comparators/mux/tag bits require area, physical timing and cost
qualification before claiming zero die-cost increment.

## Measurement

Same historical 20 x 16 sprite traces with repeated or fully distinct
backgrounds at CPU400/800. 18 scenes x 8 successive raster rows per
case, 4 cases (576) plus 14 short/clip cases. Tile IDs and palette banks
are stable within each 8-line scene; changing atlas row still comes
from native sequencer. Map fixtures written only after full invalidate
at a new scene. Warm cases invalidate ART each line, not MAP. Cold
control invalidates both. First-touch hits on separate map addresses
count actual reuse rather than duplicated logical map consumes.
Independent C fixture comparison: same map data, background address
multisets and ordered sprite addresses for every window across batch
8/16/32. Original cold batch32 comparable groups must reproduce all
frozen candidate-003 counts (palette changes have no timing effect).

Each measured line starts at refresh as previously and uses the 57.15us
guard, full independent address/data/palette/CPU/order and deadline
checks. Even late data are drained and checked, but strictly no late
credit: a **testbench-only** snapshot of the map bank at cutoff is
restored once drain finishes, so no late fills or evictions contaminate
the next warm window. This models bounded carry-over of actual map state
from preceding scanline, NOT a continuous real-time frame or a product
state snapshot. No extra hardware storage. Art always cold to isolate
map benefit. A failed preceding line remains a failure; cannot infer
that a whole frame rendered correctly. Full real-time abort/drain and
coherency require later integration. Directed tests exercise unaligned
bases, two layers, aliasing scratch slots, tag mismatch, selective
invalidate and scene update. Six matched cold/warm configs.

Run sh tests/rainbow/bg-retain/run.sh 32 0 0 (batch retained warm),
or 32 0 1, 16 16 0/1, 8 24 0/1. Results include total, scene-first
and following-seven subsets. Preserve original cold-trace suite
independently.

Measured results: [qualification report](../../../tests/rainbow/bg-retain/RESULTS.md).
