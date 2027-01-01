# CSI-05 first light — provisional emulator raster and composition

Parent: CSI-04 qualified Candidate 009 native C graphics engine, commit
e933d36a13c0cdce32a5160ec87760757be050d8. No changes to qualified clock,
Mode 2, CPU bridge, arbiter, fetch/cache/admission or historical RTL results.

## Trial contract

- Nominal controller 20 MHz; nominal PHI2 7 MHz. Pixel clock controller / 3
  (6.6667 MHz). 424 total pixels by 262 total scanlines, 320x200 active at
  x=0..319, y=0..199; 1272 controller ticks/line (63.6 us), 333264/frame
  (16.6632 ms, about 60.012 Hz). Trial geometry, not NTSC waveform/connector
  specification or production video timing. The historical 1143-tick
  qualification window is retained and reported separately.
- Continuous scheduler: no artificial line drains, refresh resets, CPU
  resets or cache snapshot restoration. Prime line 0 on final blanking
  line. One producer fetches the following active line into back buffer.
  Publish only if complete before the next line's first edge. On a missed
  deadline output black for that entire line; never stall scanout or expose
  a partial/old line. An already active late producer drains normally,
  discards its result and skips conflicting launch; target includes frame
  identity. Completion becomes ready at the edge following final response.
- 640 bytes of indexed line storage (two 320-byte payloads); no new external
  DRAM, no second port or extra external components. Resident palette,
  descriptor/control and line-buffer state are modelled; actual silicon
  area, physical SRAM ports, logic timing and BOM qualification remain
  open. No change to 1992 approved BOM or price.
- BG0 opaque including raw index 0; BG1 raw index 0 transparent; sprites
  raw index 0 transparent, later entries overlay earlier, with clip and
  horizontal/vertical flip. Tilemap bank selects RGB555 palette group.
  Packed INDEX4 little-endian bytes, high nibble first within each byte.
  Four pixels per returned word, one word accepted per controller tick
  in this provisional compositor. Palette resolved at scanout. Host sink
  captures RGB888 expanded from RGB555; never guest framebuffer memory.
- Two 16x16 backgrounds, 20 tile instances per line, 12 atlas slots per
  tile row; page-aware immutable map/art layout, four sprite descriptors.
  Full invalidation at tile-row boundaries; art-only invalidation on
  intermediate lines. No guest write coherence or registered display ABI.
  Resident fixture descriptors/palette prepared before reset; no descriptor
  fetch bandwidth charged. No scrolling, dynamic priority, IRQs or
  general 65C816 implementation yet.

## Reproduce

Run `sh tests/machine/run_csi05.sh` from repository root. The original
CSI-03 diagnostic executes continuously through the bridge, while the
actual Candidate 009 C engine fetches scene words through the bus.
The procedural source art is an original test fixture, not a host-drawn
frame: every displayed index and RGB555 value is compared against a
separate direct scene oracle, and the captured PPM is assembled only
from native scanout. Two frames at each of two CPU phases, with
byte-identical output, and negative stale-frame/underrun/busy tests.
The benchmark counts one next-frame prefetch at end of two frames.

Local C99 strict build results:

| Metric | 0 ns | 19 ns |
|---|---:|---:|
| Active pixels checked | 128000 | 128000 |
| Active lines | 400 | 400 |
| Underruns / skipped / discarded | 0/0/0 | 0/0/0 |
| Longest line fetch (ticks) | 493 | 505 |
| Historical 1143-tick misses | 0 | 0 |
| Background words incl prefetch | 64160 | 64160 |
| Sprite words | 512 | 512 |
| Physical graphics grants | 18388 | 18388 |
| CPU grant / retire (ticks) | 17/22 | 17/22 |
| Maximum PHI2 cycles | 11 | 11 |
| CPU transactions retired | 54085 | 54249 |
| Diagnostic loops | 1461 | 1466 |
| DRAM refreshes | 4173 | 4173 |
| Max observed repeated row gap (ns) | 4096250 | 4096250 |

CPU signatures 1234/B76E; SHA256 raw PPM
d7f6fe161982cd3f85b81a935d404b4382c295fd128f3de8baa2e475b48d7111.
These are sparse original-scene fixture results, not a claim that the
historical distinct-sprite stress cases now pass or that all CPU phases
and workloads meet the physical contract. Earlier stress and qualification
requirements remain unchanged. Complete independent graphics RTL equivalence
is CSI-04; the new raster/compositor is C only.

## GitHub qualification

Implementation commit [`e4a1317d826295487903c776822d13612e57da9e`](https://github.com/egtschopp/Atari8x6/commit/e4a1317d826295487903c776822d13612e57da9e). [CSI-05 Actions run 53059024567](https://github.com/egtschopp/Atari8x6/actions/runs/53059024567) completed successfully, including the strict C build, both CPU phases, independent pixel oracle, service/refresh assertions, identical PPM comparison, golden SHA256 check, and `atari826-first-light` artifact upload. Clock-reference regression also passed; other automatically triggered legacy workflows were still running at this observation. No main-branch promotion or physical signoff.
