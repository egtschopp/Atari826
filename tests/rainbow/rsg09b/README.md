# RSG-09B — Sprite atlas and graphics cache optimization
2026-12-29 — Alternate-history Atari 1992, preliminary host model.

## Layout
Equal-sized packed INDEX4 images, even width, positive height. Three useful
layouts: conventional object-major (group 1), row strips (groups 4 or 8),
and a full row-major atlas (group count). Last partial strip tightly packed.
All store exactly count*width*height/2 bytes of pixel payload; no duplicate
pixels. For group start f=floor(i/g)*g, group size k=min(g,count-f),
row bytes s=width/2, byte offset =
f*height*s + (y*k + i-f)*s + floor(x/2).
Asset tool can emit sprite base and pitch once; hardware pitch support,
address computation, metadata overhead, alignment holes and storage
allocator behavior unqualified. Source palette indices/order unchanged.
No promise of native layout format or hardware registers.

## Cache
RSG-09A C arbiter and existing AGL files included unchanged. Isolated
RSG-09B derivative retains exactly 64 16-bit data words (128 B). Compare:
0 = direct mapped (modulo number of slots);
1 = XOR-fold direct mapped (fold word-address chunks of log2(slots);
    power-of-two partitions with >=2 slots); full tags retain identity;
2 = two-way LRU, adjacent two slots/set, one replacement bit/set,
    full address tags, invalid preferred before victim.
Optional split 32 map / 32 art words (64B each); otherwise unified.
XOR logic, tag comparators/mux and LRU state may add ASIC cost. No added
external memory or payload capacity. No hardware implementation or timing.
Cache state can be retained per caller across lines of immutable art/maps;
invalidate on any writes, mode/geometry/pool/address reuse, display list
change as necessary. No snooper or correctness guarantee for stale state.
Warm tests carry only cache contents; CPU/refresh/open-page state resets
each line, not a continuously timed frame. Even missed lines carry whatever
completed fetches they installed (not evidence a missed line rendered).

## Full sweep
41,472 groups x 8 scanlines = 331,776 simulated lines. Each layout,
cache organization and mode evaluated on 18 combinations (3 source-row
phases including reordered distinct images, 3 even byte base offsets
0/120/1000, scroll 0 or tile_width-1), eight rows y=0..7.
One/two BGs, 8x8/16x16 tiles, 4 repeated IDs per BG vs distinct IDs;
sprites 16x16, 20x16, or 32x8 (counts x row width), 4 repeated images or
distinct, identical/staggered/varied source rows. BG atlas conventional
or full; sprite conventional, groups 4, 8, full. Map row fixed across
8-line window; distinct permutation multiplied by 2 modulo 41 or 21
(unique). All sprite rows fully visible, no occlusion/priority credit.
64 unified or split cache, 3 cache modes, cold or warm. Packed read
requests, same 09A 400ns age, 4 CPU-drain cap, 400ns synthetic CPU arrival,
16-bit 1KiB DRAM page, 200/100/200ns random/page/refresh, 8us refresh,
50ns ticks, 57.15us deadline. 55,296 cold direct control lines compared
all old report fields and page counters exactly against 09A. Bus/request
accounting asserted. All tests passed strict GCC C89; directed tests
passed UBSan. 2,112 atlas geometry/group configurations tested against
independently walked byte layout and bijection; directed conflicting
words, warm/reset, two-way LRU and partition checks.

For each fixed candidate, results aggregated across 144 sample lines.
Max finish excludes missed deadlines (0 if all miss). Counts not game
benchmarks; metadata assumed resident, no actual pixel pipeline,
line-buffer traffic, CPU instruction stalls or bus turnaround measured.

| Workload, cold | Conventional unified direct | Full sprite atlas unified direct, conventional BG | 4-image strip + full BG atlas split direct |
|---|---|---|---|
| 2 x 8x8 BG +20x16 repeated |144/144 57.00us|144/144 56.50us|144/144 53.80us|
| 2 x 8x8 BG +32x8 repeated |144/144 54.50us|144/144 53.20us|144/144 51.80us|
| 2 x 8x8 BG +20x16 distinct |0/144|0/144|0/144|
| 1 x 8x8 BG +20x16 distinct |144/144 52.60us|144/144 52.70us|144/144 52.60us|

On repeated 2 BG+20 group, split direct + strip/full BG cut completed
cache misses 26070->22416 (14.0%) and completed all 143 synthetic CPU
requests each line, max CPU response 800ns. Unified two-way same layout
matched cold results and retained more art across lines (21424 misses
warm vs 22416 cold). XOR unified in that layout passed only 130/144 cold.
Not all workloads benefit; split cache can thrash if map/art layout not
matched. No winner across all workloads.

## Map cache coloring / prefetch (separate CSV)
Two distinct 16x16-tile BGs (40/42 map words total) with distinct sprites.
Map-only explicit prefetch all map entries into same 32-word partition
in separate blank service window; then first & seven following lines
with cache retention. Test layer-1 map base shifts 0/16/32/40/42/48/64
bytes, three cache variants, same 18 cases/profile as above. 63 profiles,
1,134 prefetches and 9,072 subsequent line simulations. Prefetch worst
9.30us; not free, not qualified HBLANK availability or new tile row
timing. Direct uncolored maps collide; shifting base by 32 bytes
moves map index by 16 words in existing 32-word partition (no silicon
change needed, allocator holes TBD). Best direct-colored and alternate
cache cases:

| Distinct workload | No prefetch, conventional cold | Prefetch split direct uncolored | Prefetch split direct +32B | Prefetch split XOR uncolored |
|---|---|---|---|---|
| 2 BG +16x16 |0/144|0/144|144/144 57.10us|144/144 57.10us|
| 2 BG +32x8 |0/144|0/144|144/144 57.10us|144/144 57.10us|
| 2 BG +20x16 |0/144|0/144|0/144|0/144|

Two-way split uncolored also passed same 144/144 for 16 medium or 32
small. Without explicit prefetch, split XOR and two-way uncolored
conventional warm pass 126/144 (first line of each strip missed).
Colored prefetch leaves just 50ns within guarded budget; not a product
guarantee. Distinct 20x16 (320 sprite pixels) still fails. Colored pass
groups max completed CPU latency 900ns, minimum CPU completion 142/143
for 16 sprites and 143/143 for 32. CPU pending/refresh/pipeline still
must qualify; prefetch does not solve CPU contention automatically.
No presumption of prefetch bandwidth available for every tile row or
while rendering previous line.

## Reproduce
```sh
gcc -O2 -std=c89 -pedantic -Wall -Wextra -Werror atarigl.c rsg09a.c rsg09b.c test.c -o test
./test
gcc -O1 -std=c89 -pedantic -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all atarigl.c rsg09a.c rsg09b.c test.c -o test_ubsan
./test_ubsan
gcc -O2 -std=c89 -pedantic -Wall -Wextra -Werror atarigl.c rsg09a.c rsg09b.c qualify.c -o qualify
./qualify > qualification.csv
gcc -O2 -std=c89 -pedantic -Wall -Wextra -Werror atarigl.c rsg09a.c rsg09b.c prefetch.c -o prefetch
./prefetch > prefetch.csv
```

## Recommendation
Favor software atlas strips and cache-colored map allocation, conventional
direct-mapped cache with optional map/art partition; investigate whether
partition can be mode-selectable at existing area and verified timing.
Keep two-way and XOR options subject to synthesis and comparative
workloads, not default extra gate cost. Asset compiler should select
layout per actual workload, not always one giant atlas. RSG-09C compact
active descriptors and per-line preparation, RSG-09D clipping/
occlusion, RSG-09E integrate prefetch scheduling with actual DRAM,
cache coherency, line FIFO and CPU. Proposed 32 active/320 pixel targets,
512KiB/16-bit memory and $169 price unchanged. No qualified BOM change.
