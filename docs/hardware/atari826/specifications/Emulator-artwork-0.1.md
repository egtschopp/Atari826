# CSI-17 — guest boot upload of native sprite artwork

2027-01-01 MT. Parent qualified CSI-16 documentation commit
5279d8b68e186af2a37108fe930c75f71041f39d; tested implementation
9d70e2debdfbe13df5b31be398298a755caab819. Library checkpoint
revision 84 remains the last fully qualified cross-project handoff
until Actions verification. Git is sole editable engineering authority.

## Guest contract

- Native 65C816 boot now writes all four 16x16 INDEX4 sprite
  images (ship, projectile and two enemies), 128 bytes each,
  512 bytes total. Same pixel artwork, palette, descriptor slots,
  addresses and geometry as CSI-16. Word page $D000, guest byte
  addresses $01A000–$01A1FF. Row-major, four words per sprite per
  row, sixteen words per scanline. Original nibble packing indexed
  as [bits 7:4, 3:0, 15:12, 11:8]. No larger sprite atlas.
- Guest program generated from original pixel patterns, grouping
  equal packed words for one LDA immediate followed by multiple
  STA long instructions. No new opcode, DMA, device model, register
  or hardware. Four representative nonzero word readbacks (one
  per sprite) performed by guest using existing LDA/CMP/branch
  diagnostic checks. Full-memory comparison is an independent test
  harness check, not a guest readback of every byte.
- Defer existing display-enable doorbell until sprite upload,
  representative readbacks, title/HUD setup completed. IRQ enable
  and normal foreground loop follow. No graphics request before
  display enable; existing first blank raster and first lit title
  raster preserved. No extra black frame during boot or live
  artwork update/cache-coherence guarantee. Existing default boot
  generator behavior unchanged for all previous diagnostics.
- 3,884 program bytes (plus two IRQ vector bytes) in existing 4 KiB
  window; 212 bytes remain. Compiled immediate words, not final
  cartridge ROM streaming or compressed asset loader. Backgrounds,
  HUD and message artwork still fixture-preloaded; remaining boot
  independence and final cartridge/firmware deferred.
- Unchanged 7 MHz native 65C816 subset, 20 MHz Mode 2 DRAM,
  512 KiB shared RAM, Candidate 009/qualified CPU bridge, four
  sprite slots, two backgrounds and twelve atlas slots per row.
  No new external BOM parts. $169 console/$369.95 Home targets.

## Local qualification (strict C99)

Independent C artwork oracle from CSI-16 calculates all expected
256 words, then overwrites every byte in the test RAM image with
EE poison before guest boot. Unused adjacent half-page $01A200–
$01A3FF filled with 5A guard; guest must not write any guard byte.
Every actual CPU retirement checked: 512 distinct byte writes,
each correct and while display disabled and no enable pending,
eight readback byte retirements, no additional artwork writes.
At the enable request verify all 256 expected words, all 256 guard
words and all 512 unique retirements. Check data and guards again
at end of replay; no host changes after fixture load.

Five replays (four nominal phases and seeded 0900 carry) with
126 lit frames each, 127 IRQ/RTI/ack events and 126 position commits.
All 40,320,000 lit pixels, 126,000 scanlines verified; no extra blank
frame. All nominal and seeded output matches original CSI-16
golden SHA256 byte-for-byte including title and entire gameplay,
and original full headless capture and contacts unchanged. CSI-15
suffix golden checks retained. Same 4,032,160 background and
13,056 sprite words per nominal replay. New fixture hash because
of poisoned sprite RAM, guard words and changed boot program.
Existing title, restart, score/high-score, CMP and collision
oracles unchanged. Prior CSI-10..16 guest generators and CSI-15/16
seeded generators byte-identical. Original CSI-05 exact first-light
PPM at 0/19 ns passed.

| Phase ns | 0 | 7 | 19 | 33 | seeded 0 |
|---|---:|---:|---:|---:|---:|
| First-to-last artwork write ns | 975000 | 983150 | 984750 | 978750 | 975000 |
| Enable request ns | 1659875 | 1660625 | 1663775 | 1657075 | 1659875 |
| Max fetch ticks | 557 | 556 | 535 | 534 | 557 |
| Max IRQ handler ns (floor) | 463285 | 462000 | 461428 | 462428 | 463285 |
| Foreground work iterations | 60443 | 60564 | 60597 | 60684 | 60438 |
| Max CPU grant/retire/PHI2 | 17/22/11 | 17/22/11 | 17/22/11 | 17/22/11 | 17/22/11 |

Upload elapsed under 0.985 ms (first-to-last retired byte), request
display enable before 1.664 ms. Same first visible title frame.
Original CPU gates 20/25 ticks, 12 PHI2; matched retirements, IO
1 tick / 4 PHI2, refresh gap 4,096,250 ns vs 8 ms; no underruns,
skipped/discarded lines or historical fetch-budget misses. Max
557 vs 1143 ticks and max handler 463,285 ns floor unchanged from
CSI-16. Minor extra boot work, no service-envelope relaxation.
No new distinct-sprite guarantee or physical timing/area claim.

## Status

Candidate passes local replays, GitHub Actions qualification
pending. No main promotion, physical silicon/CDC/timing/area/
cost/manufacturing signoff, audio, live artwork update, full
attract mode, nonvolatile storage or final cartridge/firmware.
Atari 816, FPGA/MiSTer, Tankstick and other deferred considerations
unchanged.
