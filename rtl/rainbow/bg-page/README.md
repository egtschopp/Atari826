# RAINBOW page-aware atlas placement — candidate 005

Baseline candidate 004 at 60fa9e4968af3487cfe6fafc15db0b465fba744e.
Same 512KiB DRAM, 512-word physical row, 20MHz, 16-bit bus, Mode 2,
refresh/arbitration/CPU schedule, 128B cache (24 retained map entries,
8 scratch, 32 art), and $169 target. No controller/renderer changes.

Four layout choices, matched cold/warm:
0 original dispersed map, row-major background art, group4 sprite atlas;
1 page-aligned per-layer map at word 0, art rows beginning at word 64,
  as many whole rows as fit, overflow rows in a second page, same sprites;
2 same BG, page-align existing group4 sprite atlas;
3 same BG, group all sprite art by raster row, pack six 80-word rows
  per page for 20 distinct 16px sprites, 16 rows of four sprites fit
  one page. No sprite renderer or compositor implemented: old ordered
  logical sprite suffix drives a Verilog address resolver.

For 41 distinct 8x8 tiles: 82 words per art row, first 5 rows share
map page (64+410=474 words); next 3 occupy 246 words in next page.
Map base unchanged over all raster rows; no redundant maps or art.
Host prepares first-row capacity and page-aligned allocation. Optional
Verilog layer setup helper resolves map and art-base pointers using
shift/add; software can supply existing descriptors instead, so it
need not be added to the silicon datapath. Verilog sprite resolver
uses fixed 4/20-slot fixture geometries, not final register ABI.
Additional internal logic only if implemented in hardware, not physically
qualified. Alignment consumes address space, not physical RAM chips:
dedicating 2 pages/layer to 41 map + 656 art words reserves 1024 words,
327 unused words/layer (654 bytes); 20-sprite 1280-word art atlas
reserves 1536 words, 256 spare (512 bytes). Spare addressed space may
be allocated safely by software if not overlapping live content; no
claim of zero software memory cost. No extra external BOM line item.

590 windows per configuration, same canonical request order, geometry,
palette and CPU schedule as retained candidate. Alignment variants move
the aligned allocation by page, rather than imposing deliberate
misalignment on the new policy. No CPU page colocation privilege.
Independent strict-C generator emits both logical original and relocated
addresses; local cross-layout check proved exact canonical trace equality
and one-to-one mapping within every scene, no CPU-region collision.
Actual DRAM model loaded with identical logical art values at quiescent
boundaries; map stable across eight rows, art bank cold every line.
Native sequencer decodes maps and uses RTL-computed art-base; independent
scoreboard checks every address, response, palette, word and logical art
value. Only sprite suffix still predecoded, but page sprite module
computes its actual relocated address. Warm cutoff snapshots in the
testbench exclude late fills as in candidate 004: not a continuous-frame
proof. Deadline and all late data checked, no late credit.
Directed tests exhaust 20x16x4 sprite words per layout, map page crossings,
16x16 exact-fit, bad range/alignment/overflow and retained-cache hazards.
Layout 0 must reproduce frozen candidate-004 matched counts.

Run sh tests/rainbow/bg-page/run.sh [layout 0..3] [warm 0/1].
Original historical qualifications preserved independently.

Measured results: [qualification report](../../../tests/rainbow/bg-page/RESULTS.md).
