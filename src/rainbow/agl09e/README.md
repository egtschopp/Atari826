# AtariGL — AGL-05F: Scanline rendering and buffering

Portable C89 reference extends 05E; previous APIs remain unchanged.

## Scanline contract
- agl_scanline_render(list,width,height,y,background,output,capacity,work,work_capacity) produces exactly width packed little-endian RGB555 pixels for display line y. Positive display dimensions/endpoints representable in long, y within height, valid RGB555 background, capacity >= width*2 (overflow checked). No output row padding touched.
- AGLScanSpan is caller-owned scratch metadata: object pointer, source row pointer, source x, clipped screen left and width. Filter object list once per line using 05B clip: ignore objects outside screen/current line. One work entry per active clipped object, in original list order. Capacity in spans; NULL/0 valid if no objects intersect. Too few spans returns AGL_INSUFFICIENT_STORAGE; scratch may change on failure, output does not. No allocation, sorting or full composited frame required.
- Reverse priority traversal and later-entry ties as in 05E. Test horizontal span and priority before pixel fetch; raw key before palette lookup; winner resolved through 05D or explicit background if absent. Missing winning palette fails (hidden/keyed missing palette allowed). Preflight line colors before writing, then render, to preserve output on error with stable inputs. Deliberately sequential two-pass correctness model, not real-time hardware timing. Screen dimensions, active spans, output storage and list sizes are logical software resources, not register ABI.
- Caller guarantees live initialized objects/surfaces, truthful counts/capacities, stable scene throughout call, scratch and destination disjoint from each other and all scene inputs. Source/output same pixel base explicitly rejected; general partial aliases not detected portably. Work scratch is not frame or output pixel RAM.

## Ping-pong contract
- AGLLineBuffers holds two distinct caller-owned byte pointers, width, height, common capacity (both at least that many bytes), next_y (published-line count), front index, ready flag. agl_line_buffers_init starts new frame with front index 0 but no published line, next_y=0, ready=0, no writes to payload.
- agl_line_buffers_prepare renders next_y into non-front buffer, sets ready only on success. Does not alter current line or publish. Already-ready -> AGL_BUSY; after publishing all height lines -> AGL_END_OF_FRAME. Failure preserves state and both buffer payloads; work may change. Both buffers must be disjoint from each other and all scene/work storage. Same source base as either buffer rejected. agl_line_buffers_swap publishes only prepared line, flips front and increments next_y, clears ready. No copying. If not ready -> AGL_NOT_READY without changes (current line remains published); actual hardware underrun/repeat/blanking policy not decided.
- agl_line_buffers_current returns borrowed const byte pointer and y=next_y-1, valid until next successful swap or fresh init. Before first swap AGL_NOT_READY and unchanged outputs. Caller must consume current before swap and keep scene stable across preparation calls for coherent frame. No threads, interrupts, DMA, synchronization fences or actual video output; AGL-07 presentation still pending. New result codes appended without renumbering prior ones.
- 320x240 RGB555 output payload: one line 640 bytes, two lines 1,280 bytes, vs full frame 153,600 bytes (120x less output storage). 8-bit indexed final line pair 640 bytes only if compatible shared palette mapping and no direct-color requirements; not implemented here. Asset RAM, descriptor/list/work scratch, palette RAM, buffering control and physical implementation extra. No timing, throughput or ASIC/BOM commitment. AGL-05G capability and bandwidth evaluation next.

## Run
```sh
for f in test_*.c; do
  gcc -O2 -std=c89 -pedantic -Wall -Wextra -Werror atarigl.c "$f" -o "${f%.c}" && "./${f%.c}" || exit 1
done
gcc -g -O1 -std=c89 -pedantic -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all atarigl.c test_agl05f.c -o test_agl05f_ubsan && ./test_agl05f_ubsan
```

All fourteen earlier suites plus new suite passed, new UBSan passed. 14,336 scenes, 71,680 scanlines, 358,400 pixel positions: standalone and alternating buffers match full-frame 05E and independent forward-order enumeration oracle byte for byte. Tests cover clipped mixed-format objects sharing art, banks, priorities/ties, transparency, odd source x and padded storage. Current front bytes unchanged during prepare; alternating buffer identity, untouched guards/extra bytes, initial empty, busy, not-ready, frame completion/restart, missing palette and insufficient work failures retaining front, no-scratch empty line, invalid args and same-base rejection. Host only.

## AGL-05G — scanline bandwidth model (2026-12-28)

`agl_estimate_scanline(list,width,height,y,&profile,&demand)` is a
host-side planning tool, not a hardware capability query or measured
rendering time. Counts each clipped visible source row, including
underlying/transparent objects, and optional separately fetched active
descriptors. No framebuffer writes, pixel reads, allocation, or palette
fetch. RGB555 = 2 bytes/pixel; INDEX4 accounts for both nibble edges.
Bus accesses round outward to whole words. For each independent run,
one random access per physical page crossed, then page cycles for the
remaining words. Source bases assumed page-aligned; descriptor runs
independently aligned. No cross-run page reuse. Checks all counters and
products for unsigned long overflow; size_t values must fit unsigned long
(flat reference host contract). Output unchanged on errors. Budget/count
misses return AGL_OK with independent false flags.

Candidate profiles: bus 1/2/4 bytes; 512 words/page; random 150 ns,
page 50 ns (assumed), graphics budget 31,750 ns shared or 47,625 ns
dedicated of 63,500 ns television line; progressive 640x480/60
31,750 ns approximate line, 23,812 ns dedicated fetch budget. Optional
16-byte aligned descriptor per active object per line versus cached
descriptors (zero per-line external fetch). Illustrative active limits
16 Lite, 32 full, not silicon commitments. Actual device choice, DRAM
refresh/arbitration, memory page geometry, tile-map lookups, blit traffic,
CPU stalls, VRAM serial transfers and pixel/priority processing unqualified.
Reservations are illustrative, not guarantees; pixel output assumed
on-chip ping-pong buffers, palette on-chip. Conventional VRAM serial
scanout can make a flat bitmap mode different from our random-port
composition path and needs separate qualification.

1991 TI MOS Memory Data Book TMS44C256-80: 80 ns access, 150 ns minimum
random read/write cycle; page-mode timing, dedicated VRAM timing and
bus organization are not verified against selected parts.
https://bitsavers.trailing-edge.com/components/ti/_dataBooks/1991_TI_MOS_Memory_Data_Book.pdf#page=64

Candidate memory bus organizations, not new BOM decisions: two
256Kx4 DRAM = 256 KiB at 8 bits; two 128Kx8 VRAM = 256 KiB at 16 bits;
four 128Kx8 = 512 KiB at 32 bits, eight can form two 32-bit banks
for 1 MiB. 816 native registers do not make the external bus 16-bit.
No price changes. Width/capacity may trade off against affordability.

Run all 16 suites:
```sh
for f in test_*.c; do
  gcc -O2 -std=c89 -pedantic -Wall -Wextra -Werror atarigl.c "$f" -o "${f%.c}" &&
  "./${f%.c}" || exit 1
done
gcc -O1 -g -std=c89 -pedantic -Wall -Wextra -Werror -fsanitize=undefined \
  -fno-sanitize-recover=all atarigl.c test_agl05g.c -o test_agl05g_ubsan
./test_agl05g_ubsan
```
198,288 independent byte-walk cases test formats, odd INDEX4 spans,
padded stride, clipping, bus alignment and page crossing. Also tests
empty line, exact budget boundary, descriptor reload, count limits
and overflow rejection. All 16 suites and new UBSan passed.
Printed scenario table shows line-zero aligned cases, not worst-case
over every line. 640 monitor scenarios on 8-bit path are only
hypothetical, not a console feature. Next: AGL-06 layer/tilemap/scrolling
design; AGL-09 formal capabilities and hardware qualification.

## AGL-06A — background layers and tilemaps

AGLTileset borrows an initialized AGLSurface atlas. Positive equal-sized
tiles form an integral rectangular grid; tile numbering row-major, zero
based, up to 4096 tiles in this format. Any positive tile size supported
by the host geometry, not just 8x8 or 16x16. AGLTileMap borrows a tileset
and caller-owned writable packed bytes. Two bytes per cell, low 12 bits
tile ID, high 4 bits explicit INDEX4 bank; INDEX8 and RGB555 require bank
zero. Little-endian independent of native C int width, no hardware ABI
commitment. Zero stride selects 2*columns, padded/odd strides supported.
Initialization verifies dimensions, storage and extent arithmetic; does
not initialize or validate entry contents. Populate all sampled cells.
Set/get validate tile ID/bank and bounds; errors leave outputs/storage
unchanged. Invalid externally supplied cells are rejected when read.

AGLBackgroundLayer borrows a map and holds logical priority 0..255
(metadata only here). agl_layer_sample(layer,x,y,&sample) converts a
nonnegative map-local pixel to tile coordinates and local pixel, uses
the tile ID to find the corresponding atlas pixel, and returns tile,
bank and raw color. agl_layer_get_rgb555 samples and resolves using the
atlas's live palette, per-cell bank overrides atlas surface bank for
INDEX4; RGB555 ignores reserved bit 15. Missing indexed palette fails
resolved query only. Zero is opaque. No implicit drawing, scrolling,
screen clipping, wrap, transparency or layer/object composition yet.
No allocation, art copies or pixel writes. Caller owns and maintains
all borrowed descriptors and backing storage, stable geometry during
use, disjoint mutable outputs and scene storage. Live pixel/palette and
map entry edits visible to all referencing layers on later calls.

Illustrative 320x240 INDEX4 scene: 40x30 map (2,400 B) plus 256
8x8 tiles (8,192 B) = 10,592 B vs 38,400 B for flat bitmap; one
512 B shared palette additional to either. Two maps sharing one tileset
= 12,992 B. A 128x128 map covers 1024x1024 pixels, 32 KiB map plus 8 KiB
atlas vs 512 KiB flat. AGL-05G contiguous line fetch model cannot be
applied unchanged: 40 separate 4 B tile-row runs at 150 ns random /
50 ns page assumed 12 us and 80 B contiguous map data 4.1 us per
aligned line, vs 8.1 us contiguous bitmap row on shared 8-bit bus.
Two uncached layers 32.2 us exceeds the illustrative 31.75 us shared
fetch budget before sprites. Cache a map row across eight raster lines
and investigate tile-row reuse, page crossings, prefetch and memory
layout. No guaranteed timing or physical hardware capability.

All seventeen strict GCC C89 suites passed; new suite UBSan passed.
36,000 independent coordinate/raw/resolved comparisons; all 65,536
packed tile/bank words checked, odd tiles/strides, live shared artwork,
per-cell palettes, direct RGB555, missing palette, invalid entries,
bounds, guards, overflow and no mutation on failure. Next AGL-06B
scrolling positions and map edges; later layer compositing and
tilemap-aware bandwidth. No BOM/price changes.

## AGL-06B — independent viewport scrolling

AGLBackgroundLayer adds signed long scroll_x/y and per-axis
AGLEdgeMode. Initialization/rebinding sets offsets to zero and both
edges EMPTY; existing map/priority semantics unchanged. A scroll value
is the map-space coordinate under viewport-local pixel (0,0). Positive
scroll moves the view right/down (scenery left/up). Pixel granularity,
not tile granularity. agl_layer_set_scroll accepts all signed long
values, including negative and off-map origins. agl_layer_set_edges
validates both axes before updating either; error preserves state.

Direct agl_layer_sample/get_rgb555 remain 06A map-local queries,
independent of scroll and edges. New agl_layer_view_sample and
agl_layer_view_get_rgb555 map caller-bounded nonnegative viewport
coordinates through scroll and edge policy, then reuse 06A sampling
and resolution. Viewport extent/origin on actual display supplied by
later compositor/caller; no separate viewport allocation or screen
clipping. EMPTY: outside extent -> AGL_NO_PIXEL and unchanged outputs.
WRAP: use mathematical modulo over full map pixel extent, including
negative origins and non-power-of-two extents. CLAMP: repeat nearest
edge pixel, NOT clamping camera position; if the entire view should
stay in a finite world, application can restrict scroll to 0..max(0,
map extent - viewport extent). Modes can be mixed horizontally and
vertically. No contribution is distinct from opaque raw index zero
and from malformed map data (AGL_OUT_OF_BOUNDS). No palette required
for raw sample; resolved indexed sample needs palette. All errors/no
pixel preserve outputs. No source pixel or map writes, allocation,
copying, or implied real hardware execution. Same reference contract
of initialized live stable geometry, size_t fits unsigned long,
disjoint mutable outputs. Unsigned magnitude and reduced modular
addition/subtraction avoid LONG_MIN negation and addition overflow,
including extreme size_t viewport coordinates. No signed negative
modulo dependence.

Example: 1024x1024 map, 320x240 viewport wholly inside camera scroll
0..704 and 0..784. At scroll 13 with 8px tiles, first tile column 1,
fine x 5. A 320px aligned view spans 40 tile columns; any nonzero
fine x spans 41 (82 map-entry bytes) before edge behavior. Separate
map-row caches and prefetch peaks for coarse/fine scrolling matter;
06D will model traffic, not inferred from per-pixel host runtime.
Independent layer offsets allow parallax with the same shared artwork.

All 18 strict GCC C89 suites passed, new 06B UBSan passed.
1,162,512 independent bounded viewport coordinate/sample/color
comparisons across 3 formats, 9 edge-policy pairs, 299 offset pairs,
144 viewport points. Extreme LONG_MIN/LONG_MAX and size_t cases
against bitwise modulo oracle, one-pixel extent wrap, malformed map,
missing palette, unchanged outputs, old map-local semantics, reinit,
independent shared layers and immutable artwork/map guards tested.
Next 06C layer priority, transparency and scanline composition;
RSG-02 compositing research may inform later optional alpha support.
No physical hardware or BOM commitment.

## AGL-06C — mixed layer/object composition and fixed-opacity research

Layer adds key_enabled/key, initialized disabled/zero; setter validates
enabled 0/1 and raw key range (INDEX4 0..15, INDEX8 0..255, RGB555
0..32767). Direct and viewport sampling semantics unchanged; scene
composition applies key before palette resolution. Opaque raw zero
distinct from no pixel (including EMPTY map edge).

AGLScene borrows array of AGLSceneEntry {layer,object,opacity};
exactly one pointer, logical per-instance opacity 0..4 (quarters).
0 skips source sampling entirely; 4 opaque, 1/2/3 optionally blend.
Priority from referenced live descriptor, high in front; ties later
scene entry wins across types. Stable insertion sort into caller
scratch AGLSceneWork (one per entry; not an object slot or ASIC size).
For each pixel, traverse front to back until first opaque contributor,
storing only nearer translucent samples. Keyed and uncovered entries
fall through. Hidden pixel data/palette behind opaque cutoff not read.
Resolve contributing colors then blend nearer samples back to front
over that opaque contributor (or opaque RGB555 background). This is
a restricted source-over-inspired operation, not full Porter-Duff
operator set, no stored alpha channel or premultiplied RGBA. Each
5-bit component independently round nearest, ties up:
(src*opacity + dst*(4-opacity) + 2)/4, quantize per composition step.
Never blend raw palette indices or packed RGB555 as whole words.
agl_rgb555_blend independently available; rejects >15-bit colors and
opacity >4. Reference fixed-quarter semantics optional native support.
Porter & Duff, Compositing Digital Images, SIGGRAPH 1984 pp. 253–259:
https://doi.org/10.1145/964965.808606 (previously reviewed RSG-02).
No code imported from external sources.

agl_scene_get_rgb555 point query in caller-bounded nonnegative display
coordinates (must fit long; size_t fits unsigned long by host contract).
agl_scene_scanline_render validates screen layout/y, scratch capacity,
scene references and identical pixel/map-entry output bases then
preflights whole line; second pass writes packed little-endian RGB555.
No output mutation on error, scratch may change. All borrowed scene
descriptors, map/atlas/art/palette and input storage stable throughout;
output/scratch disjoint from all scene inputs and each other. No
arbitrary alias detection. agl_scene_line_buffers_prepare reuses
05F line buffers, current/swap, busy/end/error semantics, checks both
buffer bases for pixel/map alias. Old object-only API preserved.
This host reference samples per-pixel unlike 05F cached object spans;
no actual per-line memory throughput or native DMA claim. No
allocation or full-frame output required. 320px RGB555 scanline pair
1280 bytes excluding scratch, descriptors, palette, artwork. Opaque
mode can stop at first visible contribution; partial blending may
need multiple fetches and arithmetic, cache and priority resource
qualification deferred. 06D evaluates tile/descriptor/cache bandwidth
including additional blended contributors; no silicon/price/BOM
commitment. RSG-02 first host subset tested, advanced RGBA/variable
alpha/other operators still open.

All nineteen strict GCC C89 suites passed; new UBSan passed.
576,000 mixed-scene pixel positions checked against independent
back-to-front oracle (six entry permutations, eight priority
combinations, eight key combinations, 125 opacity combinations,
12 points; compares point and scanline result). Three formats,
scrolled/wrapped/empty layers and sprite coverage. 5,120 RGB555
blend cases cover every pair of component values and opacity levels.
Additional missing-palette/hidden-malformed-entry, no-pixel,
raw inspection, opaque cutoff, zero opacity, error atomicity,
same-base rejection, scratch insufficiency, empty scene and buffer
publish checks. Host-only. Next AGL-06D.

## AGL-06D — memory traffic and regional locality (RSG-03)

The mixed scene renderer remains unchanged. This independent planning model
counts external reads, not pixels drawn. Caller-owned FIFO tag caches model
two distinct payloads: map entries (2 bytes each) and complete tile pixel rows
(exact packed bytes, including any partial edge byte). The keys are map/row/col
and atlas/source-x/source-y/width, respectively; palette bank does not change
raw artwork. Hits cost no external reads in this model. Map validation still
reads the host map; this is a tag simulation, not a real data cache.
The caller must reset after mutation or a failed estimate. Zero slots disables
a cache; no allocations; use stable initialized descriptors and disjoint tags.
A map request is one contiguous visible tile-cell segment. Adjacent misses are
coalesced into map-prefetch runs; each art miss and sprite span starts a new run.
All scene entries with nonzero opacity and geometric coverage are counted,
irrespective of priority, color key or blend. Descriptor bytes apply per
active layer or sprite; max_active applies only to sprites. Cache lookup,
palette reads, blending, refresh, bus turnaround, writes, and simultaneous
CPU access are not timed. Page-aligned source bases and the AGL-05G timing
assumptions apply. A cache miss is not an error, nor is a missed budget.
Output is unchanged on error; reset cache after errors.

Example: 320 px, 2 INDEX4 8x8 backgrounds, 8 INDEX4 16px sprites, no external
descriptor reload, 150ns random/50ns page, 512 words/page. Eight tile-row
slots and 82 map-entry slots, shared between layers. On aligned line 0
both maps are cold; line 1 has map hits but new tile rows. Distinct scene
uses 80 different rows; repeated scene uses 8. Times in microseconds:

| Bus | Diverse cold/warm | Repeated cold/warm |
|---|---|---|
| 8-bit | 36.2 / 28.0 | 14.6 / 6.4 |
| 16-bit | 22.6 / 18.4 | 8.2 / 4.0 |
| 32-bit | 15.8 / 13.6 | 5.0 / 2.8 |

Fine scroll +1 px: 82 map cells rather than 80; 8-bit cold 37.0 / 14.8 us
(diverse/repeated). 16-byte external descriptor reload per active entry adds
9 us on 8-bit bus. All are model predictions, not hardware measurements.
No real prefetch deadline scheduler implemented. Investigate double-buffered
current/next map rows (up to 328 bytes payload for two fine-scrolled layers),
vblank priming and distributed refill; never equate average cost with worst-line
cost. Cache sizes in slots are not ASIC specifications. RSG-03 adaptation of
locality/pipeline organization, not a claim that Pixel-Planes 5 used these caches.

Build all test suites:
```sh
for f in test_*.c; do
  gcc -std=c89 -pedantic -Wall -Wextra -Werror atarigl.c "$f" -o "/tmp/${f%.c}" || exit
  "/tmp/${f%.c}" || exit
done
gcc -std=c89 -pedantic -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all atarigl.c test_agl06d.c -o /tmp/test06d_ubsan
/tmp/test06d_ubsan
```

## AGL-07 — frame presentation and synchronization

One current and one pending borrowed source descriptor (bitmap or scene).
An initial ID-zero black display begins idle. Submit copies only the descriptor,
returns a nonzero monotonic ID, and does not change current display state.
One-slot queue; full returns AGL_BUSY, no silent drop. All data reachable
from accepted descriptor (art, maps, sprites, scroll descriptors, palette,
etc.) must remain stable until its token is retired; sharing read-only art
between tokens is allowed but do not write until all references retire.
No actual data snapshot, lock, async DMA, CPU interrupt, thread safety or
automatic wait. Caller must arrange synchronization and disjoint buffers.

Explicit VBLANK leading-edge event latches the pending frame (if any), retires
the prior ID, resets scanline buffers and records previous underruns/unserviced
lines. With no pending frame it repeats current; duplicate blank rejected.
Submissions after the leading edge wait for the next edge. Preparing line zero
during blank primes the scanline pair. Active event enables scanout; each tick
advances precisely one scanline. A missing ready line becomes black and increments
underruns (host policy, not ASIC decision); not a whole-frame repeat. End of
frame requires next VBLANK. VBLANK reports abandoned lines separately from
underrun ticks. Status distinguishes pending, displayed (latched, not necessarily
fully scanned), retired. Zero ID invalid for status; ID exhaustion returns
AGL_OVERFLOW; vblank count wraps unsigned. Reinit releases logical ownership,
requires physical driver stopped in a real implementation. Actual interrupt
acknowledgement, fences, scheduling, field parity/interlace, mode timing and
cache invalidation/coherence need hardware qualification. Do not confuse
frame state/presentation queue with 05F two scanline buffers. Bitmap source
must match dimensions and indexed palette valid; scene metadata checked on
submit, pixel-level errors may still arise while preparing. No source copies,
line buffers output RGB555; host not scanout hardware.

Test: all prior suites plus 46,656 event sequences (279,936 oracle transitions)
and directed indexed bitmap, mixed scene, token lifetime, late submission,
repeat, underrun, unserviced, invalid/overflow and line-error cases.

```sh
for f in test_*.c; do
  gcc -std=c89 -pedantic -Wall -Wextra -Werror atarigl.c "$f" -o "/tmp/${f%.c}" || exit
  "/tmp/${f%.c}" || exit
done
gcc -std=c89 -pedantic -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all atarigl.c test_agl07.c -o /tmp/test_agl07_ubsan
/tmp/test_agl07_ubsan
```

## AGL-08A — exact integer scaling (RSG-04)

AGLScaledObject borrows an initialized AGLObject for source rectangle, raw
key and palette selection. Its own signed display position (initially copied
from the source object's x/y) and positive destination width/height can be
changed independently. Source geometry/art/key/palette remain live and must
be stable during sampling. No rewritten artwork, allocation or hidden surface.
Setters validate endpoint overflow and preserve state on errors.

For destination-local coordinates (dx,dy), use the exact left/top-edge
point-sampling convention floor(dx*source_width/destination_width),
floor(dy*source_height/destination_height). This is not centered sampling
or filtering; minification can skip pixels. No floating-point math. The
internal rational DDA has integer quotient, remainder, whole step and
fractional step. Setup performs binary multiply/divide without forming an
overflowing product, so clipped offsets and LONG_MIN/MAX positions work.
The inner horizontal loop advances with addition, comparison and conditional
subtraction only. Coordinate setup is not a hardware timing estimate.

agl_scaled_object_sample returns the existing AGLObjectPixel referring to the
original object for resolution, or NULL/0 on raw key/no coverage. Negative
display query coordinates rejected. agl_scaled_scanline_render clips to display,
sets explicit RGB555 background, and uses two passes for error atomicity;
missing palette only errors for contributing samples. Output packed
little-endian RGB555, rounded only by palette lookups (no interpolation).
Same-base output/source rejected, caller must ensure arbitrary disjoint storage.
No integration into AGLScene/AGLPresentation or bandwidth model yet; existing
unscaled interfaces unchanged. RSG-04 adapts historical Catmull/Smith 1980
scanline transformation principles rather than implementing their algorithm.
Mirroring/rotation, general affine mapping, filtering and scene integration
are subsequent planned investigations; native fixed-point format, area and
fetch performance remain unqualified.

Tests: 1,428,840 independently calculated point and scanline positions across
all three formats, cropped source, bank override, raw key, clipped output,
noninteger resizing and padded strides, guards, unchanged source. Also
extreme-coordinate/product-overflow, identity size, missing palette, keyed
pixels, output/error atomicity and independent display position.

## AGL-08B — mirroring and quarter-turn rotation (RSG-04)

AGLScaledObject now carries AGLQuarterTurn (0/90/180/270 clockwise, screen
Y increases downward) and two flip flags AGL_FLIP_X and AGL_FLIP_Y.
Initialization resets identity. agl_scaled_object_set_orientation validates
all values, preserves state on error and leaves explicit display dimensions,
position, source rectangle, art and palette unchanged. agl_scaled_object_oriented_size
returns natural pre-scale extent (width/height exchanged on quarter turns);
caller sets destination dimensions independently. No auto resize or center pivot.

Logical transform order: rotate the source rectangle clockwise, reflect
along oriented axes, then sample that oriented grid at destination-local
floor(dx*oriented_width/dst_width), likewise Y. Inverse mapping reflects
u/v first, then selects/reverses original source axes. For W,H source and
oriented (u,v) after undoing flips:
    0   : (u,v)
    90  : (v,H-1-u)
    180 : (W-1-u,H-1-v)
    270 : (W-1-v,u)
Flips are in oriented axes, before scaling; for noninteger scales this
is not always the same as reflecting an already sampled destination.
16 flag/turn combinations describe 8 distinct rigid rectangle orientations.
Same raw key, palette bank, clipped phase, exact rational scaling
and output atomicity as 08A. Source remains unchanged. Existing initialized
08A calls preserve identity orientation; C struct layout grew, no frozen ABI.
No arbitrary rotation, filtering or scene/presentation integration yet.
Coordinate operations are subtract/select, no trig; memory accesses may not
be cheap: a 90/270-degree turn walks source columns rather than rows.
Investigate tile-local cache/transposed layout and hardware fetch scheduler
in 08E / RSG-03/08; no native capability, hardware register or BOM commitment.

Tests: 2,073,600 independent comparisons with a forward-materialized
oriented-grid oracle, all formats, 16 flag combinations, non-square source,
scaled widths/heights, cropped padded source, key, palette bank, clipping,
unchanged source, reserved RGB555 bit, guards, invalid flags/orientation,
no palette atomicity, extreme offsets, natural size, and explicit unchanged
destination dimensions. All previous 08A identity tests retained.

## AGL-08C — general affine point sampling (RSG-04)

AGLAffineObject is a separate borrowed source instance with explicit signed
display x/y, positive rectangle width/height and six inverse-map parameters
copied by value in AGLAffineMap {u0,v0,ux,vx,uy,vy}. Source rectangle, raw key,
palette bank and pixels borrowed from the original AGLObject, independent of
its display position. Init, position and mapping setters atomic on errors.
Caller supplies bounds, inverse coefficients and initial source coordinates;
no automatic forward-matrix inversion, bounding box, pivot calculation or trig.
Singular maps intentionally legal for constant/line sampling. Logical coefficients
and source coordinates are signed 32-bit 16.16 in portable C89 long storage;
AGL_FIXED_ONE=65536L, range -2147483648..2147483647 encoded, limit source rectangle
width/height to 32768 texels. No assumption of host long width. Fixed point
range checked including individual products and origin+X term intermediate at
all rectangle corners: conservatively reject cancellation cases that require
wider intermediates, even if final coordinate fits. Destination endpoints must
fit long. No saturation or wrap.

At local destination (dx,dy), u=u0+dx*ux+dy*uy, v=v0+dx*vx+dy*vy.
Sample floor of nonnegative u,v, outside source/no geometry/key returns NULL/0.
Negative fractional coordinates are outside, not truncation toward zero.
To align pixel centers instead of edge-based sampling include offsets in u0,v0.
At scanline start evaluate the clipped local coordinates; validated rectangle
corners guarantee safe additions throughout. For each subsequent covered pixel
advance u+=ux; v+=vx, no coordinate multiply, divide, trig or floating point in
the loop. Resolve original raw sample with existing palette logic. Output
standalone opaque-background RGB555 line, two passes so errors preserve bytes,
same-base source/output rejected, all mutable output disjoint, no allocation,
art changes or data copies. Source and descriptors stable during call.
Does not integrate affine or scaled objects into AGLScene/AGLPresentation or
AGL-06D traffic estimator yet; 08A/B exact ratio/turn behavior remains intact.
No filtering, perspective, native timing or ASIC commitment.

Tests: all prior suites plus 1,728,720 independent point/scanline comparisons
(3 formats, 7^4 coefficient combinations, 2 origins, 4 positions, 30 pixels).
Includes exact 90-degree mapping, quantized 45-degree coefficients, shear,
negative/fractional/singular maps, source crop/key/bank, reserved bit, padding,
unchanged art, clipping, missing palette/no contribution, logical overflow,
extreme offsets, invalid values, guard bytes and atomic errors.

Build:
```sh
for f in test_*.c; do
    gcc -std=c89 -pedantic -Wall -Wextra -Werror atarigl.c "$f" -o "/tmp/${f%.c}" || exit
    "/tmp/${f%.c}" || exit
done
gcc -std=c89 -pedantic -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all atarigl.c test_agl08c.c -o /tmp/test_agl08c_ubsan
/tmp/test_agl08c_ubsan
```

## AGL-08D: filtering and image quality

Explicit AGL_FILTER_POINT / AGL_FILTER_BILINEAR, not a change to 08C
raw point interface. agl_affine_filter_sample returns premultiplied RGB5
weighted channel sums and coverage (0..65536 inclusive). Coordinates use
existing 16.16 inverse map, integer coordinates hit exact texels; upper
eight fractional bits per axis discarded lower eight. Four weights
(256-fx)*(256-fy), fx*(256-fy), (256-fx)*fy, fx*fy sum to 65536;
skip zero-weight taps, clamp neighbour to crop (possibly repeated reads).
Outside crop contributes nothing; no polygon edge antialiasing.
Raw key BEFORE resolving each contributing tap through source/bank palette.
Never interpolate palette indices. Transparent taps add zero coverage and
zero channel sums; composite weighted color with (65536-coverage)*opaque
background, round once to nearest RGB5, ties up. Accumulators fit 32-bit
unsigned long (max 31*65536=2031616), no floating point. RGB555 uses
encoded channel values, not linear-light/gamma-correct interpolation.
No new alpha format. Filtered standalone line shares 08C phase, clipping,
two additions per subsequent pixel, stable disjoint storage and two-pass
error atomicity; POINT delegates existing renderer. No scene integration
or physical bus traffic model yet. At most four logical tap reads per output
pixel per pass, not equivalent to four physical transactions.

agl_mip_level_rgb555: offline 2x2 box reduction from opaque cropped INDEX4,
INDEX8 or RGB555 to preallocated RGB555 ceil(W/2) x ceil(H/2), averaging
only existing texels on odd edges, rounding nearest ties up. Keyed source
rejected (coverage-aware mipmaps deferred); source unchanged, padding
untouched, disjoint stable storage, two passes. No automatic selection,
reindexing/quantization or trilinear filtering. Same-format power-of-two
square mip chain ~33% extra; RGB555 output from indexed sources costs
more unless separately reindexed offline. Bilinear is not a general
minification solution. See existing RSG-04 historical references and
Williams 1983 Pyramidal Parametrics.

Tests: 393216 independent fractional weight/composite oracle checks across
three formats, both key modes, all 256x256 fractional pairs including
discarded low bits. Directed cropped edge clamping, negative coordinate,
rotated/sheared clipped lines, point compatibility, palette bank/key,
reserved bit, no palette errors, invalid filter/sample, guard/padding,
unchanged source, opaque and keyed mip policy, odd mip sizes.
Build all test_*.c as above; UBSan command uses test_agl08d.c.
Host semantics only. Proposed Lite point and offline prefilter; full
bilinear candidate subject to 08E scene integration and bus/timing/cost
qualification. No native capability guarantee or BOM change.

## AGL-08E: extended scene integration and fetch qualification

AGLSceneExEntry is opt-in, exactly one of layer/object/scaled/affine;
opacity 0..4; filter POINT except affine may select BILINEAR. The
existing AGLSceneEntry and APIs remain unchanged; priority comes from
layer or original source object (not its position), later list entry
wins ties. Stable insertion order. Sample front to back until a fully
opaque, fully covered pixel hides lower data, then composite retained
contributions back to front. For each channel, output = round((op*S +
(4*65536-op*coverage)*bg)/(4*65536)), where S is the premultiplied RGB5
weighted sum from 08D; op=0..4. No premature unpremultiply/rounding;
32-bit unsigned long sufficient (31*262144 max). No gamma correction.
Legacy samples have either full or zero coverage, so this agrees with
06C semantics. Reference compositor deliberately calls existing point
sampling routines; no claim of optimal per-pixel software performance.
Two-pass scanline preflight, stable/disjoint input/output/scratch,
caller-owned work, no art copy. Error output and buffer state preserved,
scratch may change. Same-base input/output rejected; partial overlap
prohibited by contract. Initializing a new AGLPresentation is required
as before; struct adds current_ex/pending_ex pointers. New submit_ex,
prepare_ex connect extended scene to existing line buffers, vblank,
status, retirement and scanout. Legacy prepare rejects extended current
frame rather than painting black. prepare_ex delegates bitmap/initial
black to old prepare; for old scene use old prepare with old scratch.
Frame borrows immutable source graph until retired; no native ABI.

Traffic: agl_estimate_scene_ex_scanline retains 06D layer map/tile
cache and ordinary sprite burst model; transformed screen rect clipped,
08A/B exact rational stepping and inverse orientation or 08C affine
increments; eight-bit fractional weights, clamp and zero-weight taps
as 08D. Tap counts include duplicate addressed taps and ignore key/
occlusion. New tag-only FIFO uses (surface identity, aligned bus word);
same word can service multiple INDEX4/8 pixels, RGB555 can span words
on odd stride. No cross-surface alias credit; cache persists over
lines; reset both caches on mutation, profile change or error. Zero
capacity disables cache. Every transformed word miss costs one
random cycle; no open-page credit (conservative for contiguous reads).
Legacy burst costs unchanged. The transformed contribution to
scene.bus.source_bytes counts complete missed bus words, not logical
packed texel payload; word_bytes separately reported. Word request
count includes each word of a spanning texel. Candidate pixel counts
count clipped destination rectangles, even outside source; taps only
in-crop nonzero weight. All nonzero-opacity elements estimated without
occlusion/key optimization. No output line-buffer writes, scanout,
palette refills, CPU/setup, refresh, compositor or geometry arithmetic,
contention beyond reserved budget, cache tag/data SRAM area or silicon
timing included. Budget fit is fetch-only, not guaranteed real time.
Descriptor allowance identical for all active entries (0 cached, 16
or 40 bytes stress); no actual transform descriptor layout.

qualify_agl08e.c generates qualification.csv (70 cases, 240 lines each):
320x240, two fine-scrolled diverse 8x8 INDEX4 tile layers, eight 16x16
sprites at y48, optionally four 48x48 transformed 32x32 INDEX4 objects
at y40, shared versus distinct source crop; optionally extra fullscreen
256x256 INDEX8 source affine bilinear on shared four-sprite workload.
82 map and 82 tile-row tags, 0/32/128 transformed bus-word tags; cold
start and carry across lines. Transparent/raw data immaterial to fetch
model. 512 words/page, 150ns random/50ns page, 16-bit shared 31.75us &
16 slots versus 32-bit dedicated 47.625us & 32 slots of 63.5us TV line.
128-word cache payload would be 256B Lite /512B full, plus tags and
control; FIFO abstract, not an SRAM cost estimate. Host-only.

16-byte descriptors, 128-word cache: peak us Lite/full; over-budget
lines in parentheses:
legacy 28.10/19.20 (0/0); shared scaling 31.00/22.00 (0/0);
shared affine point 31.00/20.85 (0/0); shared bilinear 30.25/20.55
(0/0); distinct scaled 37.80/28.90 (5/0); distinct bilinear
35.70/26.60 (1/0); additional full-screen bilinear 71.90/45.10
(240/0). Full-screen full profile at 40-byte descriptor load
49.60us, 14 over-budget lines; at zero 40.60us. Shared bilinear
no word cache 120.20/114.90us. Same scanline arithmetic workload
varies with source coverage and locality; not evidence bilinear
inherently cheaper than point. 960 candidate pixels in crowded
scene = 15.12M/s during line, 1280 with screen = 20.16M/s, without
occlusion credit. At 7MHz only ~444 CPU clocks per 63.5us, so custom
graphics datapath is essential. Candidate Lite point with row/prefetch
optimization, descriptor residency, explicit capability limits and
offline filtered assets; full filtered sprites/promising affine
backgrounds only after geometry/compositor/datapath timing, bandwidth
and cost validation. Full-screen stress not a baseline promise.
No hardware selection, retail/BOM changes or unsupported fallback
performance implied. Next AGL-09 capability discovery and qualification
including concrete register/driver design, arbitration/Verilog,
period-correct part evaluation, workload limits and cost.

Build all test_*.c with previous strict C89 commands; new test suite
124416 independent four-type composition oracle comparisons with
eight list orders, sixteen priority sets and 81 opacity sets, plus
directed partial coverage/hidden missing palette, error output/alias,
two-pass line, AGL07 extended submit/prepare/retire/legacy transition,
word FIFO cold/warm/disabled, INDEX4 nibble sharing, RGB555 odd-stride
crossing, zero weights and budget/error checks. New UBSan passes.
Run reproducible workload:
```sh
gcc -std=c89 -pedantic -Wall -Wextra -Werror -O2 atarigl.c qualify_agl08e.c -o /tmp/qual08e
/tmp/qual08e > qualification.csv
```

## AGL-09A: capability discovery (portable reference, schema 1.0)

AGLCapDeviceInfo describes evidence (REFERENCE, PLANNING, DRIVER),
memory topology and optional nominal managed graphics pool capacity
(not free memory). No chip IDs/registers or physical probing yet.
Driver owns immutable mode table; AGLCapDevice borrows it, copies info.
Unique nonzero 32-bit logical mode IDs local to table, mode width/height,
logical presentation format (not DAC signal), frame refresh in mHz
(zero unknown), virtual/planned/interlaced flags. Query copies mode or
limit to caller, no heap allocation, stable snapshot; reinitialize and
re-query on mode/device/driver change. Exact schema 1.0 required for this
reference, no raw struct wire/register ABI or cross-ISA binary promises.
No mode setting/device enumeration or native dispatch implemented here.

Each mode reports native/software rendering-mode status independently,
and separate paths for INDEX4, INDEX8, RGB555 sources. Two unsigned long
feature masks per path: known and supported (supported subset of known).
Unknown is not false; known absent is unavailable. Features: bitmap,
blit (existing same-format operation, not implied format conversion),
raw color key, objects, tilemap, scale, orient, affine, bilinear, opacity,
palette, banks, mixed scene, line presentation, framebuffer page flip.
Native/soft availability not mutually exclusive; validate known bits,
supported subset, dependencies (bilinear -> affine, orient -> scale,
banks -> palette and INDEX4, RGB555 no palette). Source-format query
does not imply blit to display format; individual operation arguments
still have their own requirements. Mode unavailable cannot assert
supported features. Unknown native mode gates even known features.
Profile status DRIVER means reported by a driver, not verified by C.

agl_caps_query: require nonzero known-schema mask, mode ID and source
format. For each path, any requested known-absent feature or unavailable
mode dominates unknown. All required supported and mode available
=> available, otherwise unknown. Never union disjoint path flags.
Native preferred. NATIVE_ONLY excludes software; ALLOW_SOFTWARE
may choose software when native unknown or absent. If no allowed
available path, NO_DECISION when any allowed route unknown, otherwise
REJECTED. Both route statuses returned regardless of policy. A successful
query (AGL_OK) is NOT necessarily a supported path; check decision.
Planning descriptions always NO_DECISION, cannot claim available modes,
supported features or known numeric limits. Explicit unknowns preserve
research uncertainty; planned mode geometry is a target, not a usable
mode. Reject inconsistent descriptor, invalid enum/mask, duplicate IDs,
unknown schema, out-of-range lookup; preserve result on API errors.
Mode tables immutable/disjoint from output; init revalidates entire table.

Numeric limit known flag and 32-bit unsigned value, unknown canonical
zero, known zero literal none. Per mode/source/path: simultaneous
layers, active objects per scanline, affine source extent (each axis),
palette entries/banks/entries per bank, max priority, fetch budget ns.
These are reports, not automatic admission control; numeric limits
do not guarantee simultaneous maxima or combination/throughput fit.
No assumed cap for unknown; no hardware capability assumed from CPU.
Query individual flags together to find candidate common path, then
validate concrete operation/mode and resource/performance needs.
No automatic software fallbacks or rendering dispatch in this milestone.

agl_caps_reference_init builds one virtual 320x240 RGB555 presentation
mode, refresh unknown, virtual memory pool unknown; native unavailable,
software operations from AGL-01..08E. INDEX4 256 palette entries /
16 banks x16; INDEX8 flat 256 with 0 selectable banks; RGB555 zero palette
entries/banks. Affine source extent 32768 and priority 255 known;
layer/object and fetch limits unknown (caller storage and host dependent).
Physical framebuffer page flip unavailable in this reference, line
presentation available (AGL-07 event model). Host evidence only; not
a hardware or target software throughput claim. Snapshot reports are
for setup/mode changes, not per-pixel queries. C89 logical field widths,
16-bit CPU compilation/ABI not yet verified.

Tests: 161448 independent route comparisons across all three source
formats, mode statuses, valid known/supported combinations of three
independent features, subsets and both policies. Directed virtual
reference modes and feature flags, known-zero vs unknown limits, mode
and source separation, native/soft fallback, prohibit merging routes,
schema/mask/dependency/format validation, bad IDs and duplicate modes,
atomic outputs, planning rejects speculative claims. All previous
test suites unchanged, new UBSan passed. Next AGL-09B register and
command interface design, hardware identification/revision and native
driver boundary; mode setting and dispatch later. No BOM or release
changes. Prior AGL-08E model values are provisional, not driver promises.

## AGL-09B: proposed RAINBOW byte register/command interface (v1.0)

64 byte relative aperture, no absolute CPU/MMIO addresses or physical
bus timing committed. Canonical byte accesses and little-endian logical
multi-byte fields (explicit shifts/masks, not C struct overlay). Future
65C816 adapter issues byte transactions; MIPS/other bridge must map byte
lanes/endian and ordering; no guarantee word/longword writes supported.
Driver uses hardware ID/version/revision to select validated AGL-09A
profile. Model init borrows immutable DRIVER profile with known positive
graphics pool capacity; REFERENCE/PLANNING cannot impersonate hardware.
Tests use fictional driver reports; no physical probing or native claims.

Offset | access | register (hex)
00..03 RO ASCII RNBW (52 4e 42 57)
04..05 RO interface version 01 00
06..07 RO 16-bit hardware revision
08 RO live status (pending 01, display-enabled current 02, VBLANK 04,
    masked IRQ asserted 08, sticky error 10, active phase 20)
09 RW IRQ mask (VBLANK 01, latch 02, error 04, underrun 08)
0a R/W1C IRQ pending (mask only affects external assertion, not capture)
0b RO first sticky error code (0 none, 1 access, 2 command, 3 busy,
    4 unsupported mode, 5 range, 6 format, 7 sequence exhaustion)
0c WO command doorbell (reads zero), 1 SUBMIT, 2 SNAPSHOT
0d..0f reserved read zero, writes rejected
10..13 RW staged mode ID
14..17 RW staged list address
18..1b RW staged list byte length
1c..1f RW staged palette address
20..23 RW staged palette byte length
24..25 RW staged RGB555 background (reserved bit 15 rejected)
26 RW staged flags (bit0 display enable, other bits zero)
27 reserved read zero
28..2b RO snapshot last issued ID
2c..2f RO snapshot current ID
30..33 RO snapshot pending ID (0 none)
34..37 RO snapshot VBLANK count, modulo 2^32
38..3b RO snapshot last retired ID (0 none)
3c RO snapshot status; 3d IRQ pending; 3e error; 3f mask

A single byte SUBMIT validates/captures 23 bytes of staged frame envelope
to a one-deep pending slot; subsequent staged writes do not change it.
All pool addresses are unsigned 32-bit byte offsets (not host pointers);
zero valid. Enabled envelope requires an advertised native, nonvirtual,
nonplanned mode; 4-aligned list start, >=4 byte length multiple of 4;
optional palette 2-aligned and even length 2..512 bytes (existing 256
RGB555 entry palette), or addr=length=0 for absent. Check ranges without
addr+length wrapping: addr<=pool and len<=pool-addr. Disabled blank
envelope all fields zero. This validates envelope only, NOT content,
referenced object ranges, palette sufficiency or rendering workload.
No actual list parser, palette DMA, operation execution, mode switch,
or video output; display flags/underrun are simulated events. No raw
struct ABI; display-list wire records and datapath deferred to 09C.

Pending occupied rejects with BUSY, no ID allocated or envelope changed.
Accepted ID increments 1..0xffffffff, then reject until controlled
reinitialization, no wrap. VBLANK leading edge moves pending to current,
retiring previous current; repeat current if none, last retired ID
retained. Submit during VBLANK waits for next leading edge; repeated
VBLANK requires active transition first. Blank frame uses same queue
and retirement. No art/palette/list data copies; CPU/driver must ensure
pending and current referenced contents stable until retirement. Same
region may be retained by multiple live envelopes; only reuse when ALL
owners retired. Serialize register writes across CPU/IRQ contexts and
ensure writes/cache flushes to graphics memory visible before doorbell;
actual barriers, cache coherency, arbitration and clock synchronization
unqualified. Example 23 staged bytes + 1 doorbell =24 register-byte
writes per submission (1440 bytes/s at 60 submissions/s), excluding
snapshots/interrupts/status and actual memory traffic.

SNAPSHOT command captures counters, IDs and status/IRQ/error/mask in
24 bytes at one model event. Multi-byte reads stable until next snapshot
even across VBLANK; live status independent. No read-to-clear races.
W1C pending IRQ mask acknowledges only specified bits, error ack clears
sticky first error. Mask gates IRQ signal only. Repeated occurrences
coalesce; no event count guarantee from IRQ bit. Use snap VBLANK count/
IDs to observe progress. Event and command ordering serialized in host
model, simultaneous set/ack RTL policy deferred. Active/VBLANK mutually
exclusive, IRQ assertion derived from pending&mask. UNDERRUN event
accepted only active enabled frame. Invalid write may set error and IRQ
but preserve staging/queue otherwise; read/event rejection has no side
effect. Host AGLResult returns useful test status; real MMIO driver
would inspect ERROR/status and coherent issued IDs, not receive a C
result from a register store.

Tests: all earlier tests unchanged, 163840 independent event transitions
(32768 five-event schedules from eight actions): submit, leading VBLANK,
active, partial address write, snapshot, mask, W1C, underrun. Directed
identification bytes/LE, reserved writes, first error sticky, masking,
partial staged address isolation, busy, snapshot across latch, late
submit, blank/repeat/retire, bounds/alignment/palette length/format,
unavailable mode, wrapping VBLANK and exhausted 32-bit sequence.
Strict GCC C89, new UBSan pass, no native RTL or target ABI/timing.
Next AGL-09C display-list record design and pipeline/datapath, then
09D arbitration/cache and 09E native qualification/cost. No BOM changes.

## AGL-09C: proposed rendering datapath and display-list wire version 1

One common little-endian graphics-pool-relative descriptor format for Lite/full
and 65C816/MIPS/Hercules, not a frozen silicon ABI. No host pointers or raw
C struct serialization. The 09B envelope retains immutable ownership rules.
The 8-byte list header is ASCII RDL, version 1, u16 count, two reserved zeros.
Records have byte kind, byte length, byte AGLFormat, byte flags (key=1,
bilinear=2). Unknown bits/records, incorrect lengths/trailing bytes rejected.

| Kind | Value | Bytes |
|---|---:|---:|
| Object | 1 | 32 |
| Scaled | 2 | 40 |
| Affine | 3 | 60 |
| Tile layer | 4 | 44 |

Common fields at decimal offsets: 4 u32 art address, 8 u16 art stride,
10 u16 width, 12 u16 height. Object/scaled/affine: 14/16/18/20 u16
crop x/y/w/h; 22/24 i16 screen x/y; 26 priority byte, 27 opacity byte
(0..4), 28 u16 raw key, 30 bank byte, 31 reserved zero.
Scaled adds 32/34 u16 destination w/h, 36 quarter-turn byte, 37 flips byte,
38..39 zero. Affine adds 32/34 u16 destination w/h and offsets 36..59 six
i32 signed 16.16 coefficients u0,v0,ux,vx,uy,vy. Layer uses 14/16 u16 tile
w/h, 18/20 u16 map cols/rows, 22 u16 map stride, 24 u32 map offset,
28/32 i32 scroll x/y, 36 priority, 37 opacity, 38 u16 key,
40/41 edge mode x/y, 42/43 zero. Signed values explicitly decoded.
Refer to header/source for exact validation and enum values.

agl_rb_decode_current reads the latched 09B envelope and validates pool
bounds, record lengths/fields, art/map/transform, palette requirements and
native capability route per requested format (fictional DRIVER test profile).
Enabled list requires at least 8 bytes, indexed entries require complete
512-byte RGB555 palette; optional direct-only palette absent or 512 bytes.
Palette copied to caller scratch; art/map references borrow pool. This host
decoder validates all tile cells, not an assertion of hardware decode cost.
Blank current yields empty scene. Caller maintains stable, disjoint pool,
scratch and output state; scene descriptor unchanged on failure, scratch may
change. No numeric aggregate capacity admission, physical DMA or timing.
Artwork/palette/list immutable until all live owners retire. Test mutation
of live bytes is isolated deliberate decoder fault injection, not valid
production submission.

One abstract lane: coordinate generation, raw source fetch, raw key and
palette resolution, filtering, RGB555 compositing. Pixel job names an entry,
destination coordinate, underneath RGB555 pixel and tag. Five valid slots,
tail-to-head tick transfer, each job moves at most one stage per tick.
Output reported from pre-tick stage 4, held stable when output not ready.
Input accepted iff stage 0 available after advancement. Nonempty valid fetch
bundles wait for memory_ready; no-tap and error tokens bypass fetch wait.
Each bundle is up to four taps, not four guaranteed physical memory ports.
Errors ordered with tags; caller handles them. Point or bilinear uses same
08D coverage/rounding/order semantics; scaled rational coordinate setup
recomputed per job here, not proposed incremental physical inner loop.
Tile map lookup occurs in coordinate stage; its memory timing not modeled.
No scene scheduler, priority sorter, per-pixel read-after-write hazard
handling, real scanline writer or scanout. Caller supplies ordered entry
passes and correct underlying color. Palette access is functional only.

Arithmetic candidates: signed 32-bit 16.16 affine values, 8 fraction bits,
9-bit axis weights (0..256), 17-bit combined weight/coverage (0..65536),
5-bit color components, 21-bit weighted component sum (<=31*65536),
23-bit composite numerator including rounding, 15-bit RGB555 result packed
in 16 bits. Host arithmetic may be wider, not RTL resource estimates.
At 63.5 us/line, 960 candidate samples demand 15.12M/s; ideal 16 MHz lane
1016 ticks/line before fill and stalls, not a shipping frequency.
Two ideal 12 MHz lanes offer 1524 candidate slots before fill/stalls,
subject to memory, compositing hazards and physical timing. Lite candidate
single point lane, full candidate parallel lanes/filter; no commitments.
09D will add arbitration, real transfer/cache model and schedule/deadlines;
09E RTL/part/timing/cost qualification. No retail/BOM changes.

All 29 strict GCC C89 suites passed, new UBSan passed. 38,592 ordered
pipeline outputs matched 08E compositor: mixed decoded four-type list,
indexed bank and direct formats, key/opacity, point/bilinear, negative
coordinates, 16 deterministic stalls. Directed malformed/unsupported
list, palette, tile/map range, scratch, native capability, output held
under backpressure, no palette error and offscreen no-tap bypass. No
native throughput or independent physical datapath qualification.

Run all:
```sh
for f in test_*.c; do
  gcc -O2 -std=c89 -pedantic -Wall -Wextra -Werror atarigl.c "$f" -o "${f%.c}" && "./${f%.c}" || exit 1
done
gcc -O1 -std=c89 -pedantic -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all atarigl.c test_agl09c.c -o test_agl09c_ubsan && ./test_agl09c_ubsan
```

## AGL-09D: memory arbitration and cache service model (2026-12-29)

New agl_rb_mem_simulate in atarigl.c/h is an independent deterministic
C89 transaction model. It consumes a caller-supplied ordered byte-address
request trace; each request represents the containing aligned bus word.
Multiword data requires all touched words in trace; caller may coalesce
same word within a tap bundle. No real data reads, DMA, CPU emulation,
scene scheduler, or coupling to the 09C pipeline clock. Cache tags only,
cold at each invocation, data capacity = words * bus_bytes, excludes
tags, valid bits, descriptors, palette, buffers, ports/control.

One tick represents an arbitrary time quantum (50 ns in qualification).
Bus bytes 1/2/4; one open physical page of configurable byte size, random
and page timing in ticks, no bank interleaving or turnaround overhead.
Request arbitration is non-preemptive. Refresh requested at zero and
period multiples; highest priority on free bus, closes open page.
CPU requests at zero and each cpu_period ticks (zero disables CPU on
graphics bus), sequential over 256 aligned words in separate region.
CPU/graphics round robin when both pending; when only one waits it wins.
Last grant initial CPU so first contest after refresh goes to graphics.
No unconditional latency guarantee under overloaded profiles; report
max completed CPU latency and oldest pending age separately. No new
graphics transaction during outstanding miss; one cache hit per tick
may proceed while CPU or refresh service occupies external bus. Cache
direct mapped by word modulo capacity, optional nonempty map/art
partitions. Test candidate capacities powers of two (partition half).
Miss installs tag only on completion. Frame immutability and explicit
invalidation on scene/pool changes required; no CPU write snooping.
Model resets per line; resident descriptors option assumes separate decoded
storage loaded before line, not included in cache capacity or fill cost.

Stop at deadline tick; gfx_done/hits/misses are completed requests,
gfx_finish is 0 for incomplete or empty, deadline_met distinguishes.
CPU/refresh arrived/done count, latencies measured arrival to completion.
Bus occupied tick counters include unfinished operations and sum with
idle ticks to deadline. Max latency for completed requests not a bound
for uncompleted requests. Caller supplies stable trace and truthful count.
Invalid inputs leave report untouched; bounded count/deadline/period to
1,000,000, 32-bit byte addresses. All time/requests use unsigned long.
Trace model does not predict whole pipeline completion or actual video
underrun; physical timing, CPU bridge, line scheduling and refresh
geometry TBD. Dedicated CPU-period=0 results only assume no CPU traffic
on graphics bus during this line; uploads/commands must be scheduled
outside this model or included later.

qualify_agl09d.c generates 360 candidate cases, writes memory-qualification.csv.
5 synthetic 320-pixel scanline workloads, 16/32-bit buses, CPU arrivals
8/16 ticks or none, refetched/resident descriptors, 0/1/64/256 cache words,
unified vs even map/art split for 64/256. Each layer 40 map entries (two
bytes each) and 320 INDEX4 pixel requests, tile row 4B; sprites 16 or 8
16-pixel active rows, repeated or distinct offsets. Affine scenario
320 INDEX8 candidate pixels sampling four neighboring texels, deduplicate
words within each tap bundle; synthetic address trace (not exact scene
geometry export from 09C). Always 1024B open page, random 150 ns, page
50 ns, refresh every 8 us for 150 ns, total window 63.5 us. Deliberately
includes cold cache, no overlap with computation modeled. CPU traffic
illustrative, not whole CPU performance. Descriptor fetch case counts
full list header/records each line, resident case excludes all descriptor
traffic (must preload elsewhere). Existing qualification.csv remains
08E baseline, not 09D measurements.

Selected results with resident descriptors:
- one repeated BG, 16-bit shared (CPU period 400 ns): zero cache 61.95 us
  (360 misses), one-word 34.10 us, unified 64-word 24.90 us
  (307 hits / 53 misses). 128B data plus tags; 59.8% lower service time.
- one repeated BG + eight 16px sprites: 16-bit shared/64 unified
  37.65 us (403 hits, 85 misses). All 159 CPU requests complete,
  max completed latency 450 ns under this stimulus, not a guarantee.
- 2 BG + 16 sprites, 32-bit 256 words 128 map/128 art, repeated art:
  shared 54.90 us; dedicated 50.65 us. Distinct art: shared misses
  window (941/976 requests), dedicated 58.05 us.
- affine bilinear, same 32-bit 256-word split: shared misses window
  (795/800), dedicated 45.80 us. 16-bit 64-word direct mapped
  pathological row-stride collisions; evaluate two-way/set hashing or
  separate row buffers, not assume caching always helps.
- 16-bit Lite candidate 64 words unified (128B payload) and 32-bit full
  256 words (1024B data, split optional), descriptors retained in local
  working store, not frozen product specs. Dedicated bandwidth candidate
  for full; compare cost against split banks or improved fetch scheduler.
  Avoid arbitrary allocation commitments; 09E evaluate real timing and BOM.
- 320 RGB555 ping-pong scanline buffers 1280B, palette 512B, and above
  cache data give 1920B Lite / 2816B full raw payload before descriptor
  storage, tags, other RAM, SRAM ports and control. Not physical area.

Tests: 61,440 independent single-page cache/timing oracle comparisons
and 11,520 contention/accounting schedules, directed page switches,
refresh and CPU tie arbitration, split collision, deadline, invalid
inputs, empty trace and maximum byte address. New UBSan passes.
All 30 suites strict C89. Next 09E native timing/Verilog and cost;
no BOM/price changes.

Run:
```sh
gcc -O2 -std=c89 -pedantic -Wall -Wextra -Werror atarigl.c test_agl09d.c -o test_agl09d && ./test_agl09d
gcc -O2 -std=c89 -pedantic -Wall -Wextra -Werror atarigl.c qualify_agl09d.c -o qualify_agl09d && ./qualify_agl09d > memory-qualification.csv
```

## AGL-09E: preliminary hardware timing and economics (2026-12-29)

**Status:** clocked C arbiter reference and timing/cost sensitivity tested;
candidate Verilog RTL and vector bench delivered but NOT simulated here
(iverilog/vvp unavailable, installation denied by local package permissions).
No synthesis, gate-level simulation, physical design, STA, device-grade
sign-off, native rendering certification or supplier pricing. AGL-09E
preliminary/partial, open physical qualification gates. All 31 strict C89
suites and new C UBSan passed. No specification or BOM change.

### Timing reference and physical memory organization

1989 NEC Product Selection Guide p.2-8 lists µPD424256-80 (256Kx4)
80ns access and 160ns cycle; 1989 TI MOS Memory Data Book TMS44C256-10
specs specify 190ns read cycle and 55ns page cycle. These are historical
device examples, not supplier selection; actual RAS/CAS timing, precharge,
write/read turnaround, page boundaries, refresh interval, margins and
clock rounding must be qualified against each SKU's precise datasheet.
Sources:
- https://bitsavers.trailing-edge.com/components/nec/_dataBooks/1989_NEC_Product_Selection_Guide.pdf#page=23
- https://bitsavers.computerhistory.org/components/ti/_dataBooks/1989_TI_MOS_Memory_Data_Book.pdf#page=186
- 1991 Toshiba DRAM/VRAM catalog, 128Kx8 devices:
  https://www.bitsavers.org/components/toshiba/_dataBook/1991_Toshiba_1M_DRAM_1M_VRAM.pdf#page=7

65C816 external bus byte-wide even native 16-bit registers; memory
controller can serve graphics with independent wider word fetches and
CPU byte-lane selection, not yet designed. 2x256Kx4 DRAM = 256KiB/8-bit;
4x256Kx4 = 512KiB/16-bit. 2x128Kx8 VRAM = 256KiB/16-bit, 4x = 512KiB/32-bit,
8x = 1MiB/32-bit with two banks. Do not silently use four 256Kx4 chips while
charging for two. Console may require other geometry or consider four
chips/512KiB as a future trade (not approved). Prior checkpoint 1992
ad-based $3/256Kx4 means two vs four illustrative +$6 memory delta, not
new vendor quote, and not proof of console's existing exact RAM line.
Home 256KiB dedicated and MIPS 512KiB/1MiB dedicated unchanged.

qualify_agl09e.c includes 09D trace generator and runs 400 synthetic
cases (6 scenarios, 5 bus/memory profiles, 4 timing profiles, two budgets,
optional packed-run coalescing for tile/sprite scenes). Timing profiles
random/page/refresh ns: 150/50/150, 200/50/200, 200/100/200, 250/100/250.
Tick 50ns; 512 words/open page (byte geometry varies by bus); refresh
every 8us; CPU synthetic read every 400ns shared, none dedicated bus.
Cache Lite 128 words on 8-bit /64 words on 16-bit =128B; full 256 words
32-bit split map/art =1024B. Cold per line; descriptor preloading not
charged in active line. Stop 63.5us or 57.15us (90% window); 640 INDEX4
linear fetch 31.75us or 28.55us (rounded down). Not a full productivity
mode or video port qualification. Sequential same-word packed-run
coalescing uses local latch to suppress duplicate adjacent same-type
requests; no compute scheduling, pipeline/DRAM overlap guarantee or
scanout modeled. Dedicated case excludes concurrent host uploads.

Selected guarded results (57.15us): Lite8 shared one BG 50.00us,
one BG+8 sprites fails (434/528 before cutoff); Lite16 shared 41.55us,
dedicated 30.85us for BG+8 sprites. Full32 dedicated two BG+16 sprites
repeated 53.30us, distinct fails (830/976); bilinear affine 52.15us.
Packed-run variant Lite16 shared BG+8 sprites 34.80us (152 requests);
Lite8 shared same still fails (273/304), Full32 dedicated distinct
two BG+16 sprites 26.20us (192 requests); repeated 13.90us. These are
memory service times only; cache lookup, pixel pipeline throughput,
hazards and arbitration latency cannot be assumed free. Lite16 dedicated
640 INDEX4 linear read guarded 16.90us within 28.55us; not qualification
of 640x480 scanout, font rendering or compositor. Shared CPU request
completion/latency columns report workload effects, not universal limits.

### Candidate RTL arbiter

rtl/rb_arbiter.v: synchronous clock/reset, req one-hot-able bitmap
CPU/GFX/refresh, ready, done. priority refresh then last CPU/GFX
round robin (first tie graphics), combinational one-hot grant on free
bus when ready; acceptance rising edge, owner held until done, no
same-edge regrant on completion (bubble). Requests held until grant;
unqualified CDC, physical DRAM timing/controller, service deadlines,
read/write, timeout and error recovery. This arbiter is deliberately
different timing abstraction from 09D no explicit grant bubble model.
test_agl09e.c independent priority-table oracle: 512 legal state/input
transitions +16,384 generated test vector transitions =16,896 C passes.
Vector file rtl/arbiter-vectors.txt, bench checks pre-edge grant and
post-edge owner. run_rtl.sh returns exit 77 if simulator absent. Run on
desktop with Icarus (iverilog/vvp already used in prior KERI project):
```sh
./run_rtl.sh
```
C model passed; RTL compile/run not verified. Do not equate RTL functional
pass even when available with timing closure. Need physical PVT corners
and constraints, SRAM access/port budgeting, 65C816 byte-lane handshake,
MIPS bridge/CDC, grant-bubble and row timing accounted in integrated model.

### Recurring cost sensitivity

Near-era source, *Microprocessor Report*, 2 August 1993, estimates $1300
to process a 150mm 0.8um three-metal CMOS wafer (not 1992 Atari procurement):
https://www.cecs.uci.edu/~papers/mpr/MPR/ARTICLES/071004.pdf#page=2
Dataquest Jan 1992 gate-array production/NRE data at 10k units/year illustrates
different process/package/quantity assumptions; not substitute for
custom ASIC volume quote:
https://archive.computerhistory.org/resources/access/text/2013/04/102723262-05-01-acc.pdf#page=263

cost_agl09e.py outputs 54 illustrative sensitivity cases. Die area is
an independent hypothesis NOT area estimated from gates, RTL or SRAM.
Approx circular wafer gross dies = floor(pi*75^2/A - pi*150/sqrt(2*A));
simple Poisson yield exp(-D*A/100), D defects/cm2. $1000/1300/1800
wafer and D=.5/1/2, package & test $3.50 Lite/$5.50 full, final yield
95%, purchase overhead multiplier 1.25 (assumptions). Full $2 extra
graphics video support; Lite integrated POKEY/memory control, no separate
video/VRAM support duplication. Packaged recurring cost =
((wafer/(gross*die_yield)+pack_test)/.95)*1.25+support.
Excludes design NRE (already separately allocated in checkpoint), VRAM,
main RAM, system PCB and full geometry accelerator. Gross die estimate
ignores scribe streets, redundant repair, actual aspect ratio and edge
exclusion; yield formula purely illustrative. No die size, vendor quote,
purchase commitment or guaranteed margin. Local payload 1920B/2816B from
09D excludes tags/descriptors/ports; true size needs macro/layout study.
Base $1300/D1: Lite 40/60/80mm2 $11.17/$17.02/$25.41; Full 60/80/100mm2
$21.65/$30.04/$41.75. Largest integer mm2 meeting $20 Lite=67mm2,
$25 Full=68mm2; Lite console target $17.88 to recover $2.12 gap implies
62mm2 under this model only. (Area is mm2, not currency.)
600k NRE/100k units=$6, /500k=$1.20, /1M=$0.60 illustrative; reconcile
existing development allocation rather than double count.

Existing allocated product totals $96/$205.90/$233.30/$464.60 at
$169/$369.95/$429/$849. At 1.8x max allocated $93.89/$205.53/$238.33/$471.67,
remaining gap -$2.12/-$0.38 and headroom $5.03/$7.06 with conservative
cent rounding. Lite 60mm2 base hypothetical savings $2.98 if every other
cost fixed -> $93.02/$202.92 allocated; if 16-bit bus needs extra two
$3 DRAMs, console becomes $99.02 allocated. Full 80mm2 base +$5.04
would narrowly exceed console $5.03 headroom; computer still within
illustrative threshold. No automatic changes, no savings claimed.
Next: 09E follow-through RTL bench on desktop, real device timing,
integrated trace/pipeline scheduling, SRAM and CMOS process quotation,
ASIC die area, yield/test/packaging, and then verified BOM. No new
AGL-09 capability driver promises until qualified.

Regenerate:
```sh
gcc -O2 -std=c89 -pedantic -Wall -Wextra -Werror atarigl.c qualify_agl09e.c -o qualify_agl09e
./qualify_agl09e > timing-qualification.csv
python3 cost_agl09e.py > cost-qualification.csv
gcc -O2 -std=c89 -pedantic -Wall -Wextra -Werror test_agl09e.c -o test_agl09e
./test_agl09e rtl/arbiter-vectors.txt
./run_rtl.sh
```
