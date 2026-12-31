# CSI-04 — RAINBOW Lite graphics fetch in C, v0.1

Active 826 engineering branch; Candidate 009 OPT2/policy3, Mode 2,
RETAIN24 and eight-entry prefetch batch. Candidate 005 OPT0/policy0
is the frozen comparison. No other policy implemented. The CSI-01
clock, CSI-02 bus and CSI-03 executable diagnostic remain unchanged.

## Native engine

atari826_rainbow.h/.c implements the page layout and sprite address
helpers, tilemap prefetch / ordered decode / artwork row sequencer,
borrowed map port, separate 32-word map and 32-word artwork stores,
map retention (16 layer-0, 8 layer-1, 8 scratch), two ordered miss
identities, and a single pending preparation/address latch.
The 128-byte data payload and all RTL state/behavior are retained.
The C struct is a software representation, not a silicon area estimate.
Only OPT2 prefetch-art transition preparation is enabled in 009,
with policy3 same-page graphics-owner-only admission when no visible
CPU or refresh request. Release follows the original delayed boundary.
No bypass of the selected arbiter candidate or stale/different-owner
response. Tile IDs and palette banks decode directly from the map word.

a826_rainbow_eval computes pending physical eligibility from pre-edge
state and CPU request, evaluates the bus, then uses grant and registered
completion to resolve cache/producer handshakes. a826_rainbow_edge
commits from those pre-edge results. Only active valid response and
request payloads are meaningful. Host drives scene descriptors and
sprite source, not the DRAM requests; receiver consumes each valid word.
CPU writes into cached artwork, final composition, raster timing, IO
and actual guest-visible register ABI remain unqualified.
External scene setup/invalidation must respect cache drain.

## Qualification

Strict C99 one-tile native unit test plus original Verilog fixed
request and executable program testbenches (instrumented temporary
copies, unchanged assertions). C computes page and sprite addresses
from layout inputs; fixture supplies layer starts, map context,
invalidation, sprite IDs/rows/words, and RAM patch content at quiescent
boundaries. No RTL graphics requests, grants, responses, cache data or
CPU results drive C. Synthetic fixed CPU arrivals are independently
generated from original period; executable CPU pins are generated
by CSI-03. The original per-window stimulus driver still determines
layer launch / sprite source selection and cutoff/drain boundaries;
C outputs are compared at every edge, not just at cutoff. C takes
its own map snapshot at cutoff and restores its own contents after drain.
These snapshot/restart operations are qualification-only, not product
hardware or continuous frame scheduling.

Compare graphics request, valid data and address, cache and pending
state, producer offers, borrowed map response, dependency stall,
art tile/bank/position/word, all memory arbitration and CPU edges,
ordered accepted/retired counts, measured sprite/background prefix,
cache hits/misses/chains/overlaps, occupancy and CPU service. Execute
the original 590 fixed windows cold/warm and original 302 executable
windows cold/warm and 0/19ns per profile (005 and 009). Preserve
the 20/25/12 service contract (fixed synthetic arrivals have separate
arrival-vs-visible latency) and historical throughput results. No
new BOM, clock, memory capacity or physical timing signoff.
CSI-05 continuous scanline and compositor work remains deferred until
this gate passes; no extra workstreams.
