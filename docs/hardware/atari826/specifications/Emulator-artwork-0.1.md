# CSI-17 — guest boot upload of native sprite artwork

2027-01-01 MT. Parent qualified CSI-16 documentation commit
5279d8b68e186af2a37108fe930c75f71041f39d; tested implementation
9d70e2debdfbe13df5b31be398298a755caab819. CSI-17 tested implementation pinned at a89ffecb1c03264c4bc39441762f7f2ebae0b10e. Library checkpoint retains product planning and cross-project handoff authority. Git is sole editable engineering authority.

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

Branch-level functional qualification closed. No main promotion, physical silicon/CDC/timing/area/
cost/manufacturing signoff, audio, live artwork update, full
attract mode, nonvolatile storage or final cartridge/firmware.
Atari 816, FPGA/MiSTer, Tankstick and other deferred considerations
unchanged.

## GitHub Actions verification — 2027-01-01 Mountain Time

Pinned tested implementation [a89ffecb1c03264c4bc39441762f7f2ebae0b10e](https://github.com/egtschopp/Atari8x6/commit/a89ffecb1c03264c4bc39441762f7f2ebae0b10e); only documentation changes in this verification record.

[CSI-17 run 53252735013](https://github.com/egtschopp/Atari8x6/actions/runs/53252735013), job 164913522490, checked out exact pinned SHA and completed successfully. Logs independently checked: four nominal 0/7/19/33 ns and seeded 0 ns replays reproduce local metrics above. Each: 256 correct guest artwork words (512 distinct byte write retirements), eight readback bytes and 256 protected guard words verified. Across five replays 2,560 upload bytes, 40 readback bytes, 1,280 guard words; exactly one boot blank raster followed by 126 lit frames. 630 lit frames, 126,000 lit scanlines, 40,320,000 lit pixels, 635 IRQ entry/RTI/acks, 630 atomic position commits, 80 CMP-long vector executions (16 unique), five title starts and ten game-over/restart cycles. First-to-last artwork write max 984,750 ns; latest display enable request 1,663,775 ns (both 19 ns phase). Eight golden checks passed, full nominal/seeded CSI-16 lit scanout and headless stream unchanged, original CSI-15 gameplay and input suffixes unchanged, new fixture hash reflects guest code and poison/guard values. Lockstep protocol and invalid contacts pass. CPU 17/22/11 vs 20/25/12; IO 1/4; fetch 557/1143, max refresh gap 4,096,250 ns vs 8 ms; max IRQ handler 463,285 ns floor unchanged. Zero underruns or historical misses. No new frame latency, no CPU service relaxation or hardware throughput claim.

All sixteen triggered workflows and 26 jobs successful:

- Atari 826 cycle integration clock reference: PASS ([run 53252734761](https://github.com/egtschopp/Atari8x6/actions/runs/53252734761)), 1 job.
- Atari 826 CSI-02 cycle bus equivalence: PASS ([run 53252734886](https://github.com/egtschopp/Atari8x6/actions/runs/53252734886)), 11 jobs.
- Atari 826 CSI-08 VBLANK interrupt animation: PASS ([run 53252734864](https://github.com/egtschopp/Atari8x6/actions/runs/53252734864)), 1 job.
- Atari 826 CSI-06 guest display initialization: PASS ([run 53252734897](https://github.com/egtschopp/Atari8x6/actions/runs/53252734897)), 1 job.
- RAINBOW graphics lookahead qualification: PASS ([run 53252734820](https://github.com/egtschopp/Atari8x6/actions/runs/53252734820)), 1 job.
- Atari 826 CSI-07 guest sprite animation: PASS ([run 53252734811](https://github.com/egtschopp/Atari8x6/actions/runs/53252734811)), 1 job.
- Atari 826 CSI-09 reusable machine and headless scanout: PASS ([run 53252734919](https://github.com/egtschopp/Atari8x6/actions/runs/53252734919)), 1 job.
- Atari 826 CSI-10 native joystick input: PASS ([run 53252734949](https://github.com/egtschopp/Atari8x6/actions/runs/53252734949)), 1 job.
- Atari 826 CSI-17 native sprite artwork boot upload: PASS ([run 53252735013](https://github.com/egtschopp/Atari8x6/actions/runs/53252735013)), 1 job.
- Atari 826 CSI-13 guest score and lives HUD: PASS ([run 53252734955](https://github.com/egtschopp/Atari8x6/actions/runs/53252734955)), 1 job.
- Atari 826 CSI-12 guest enemies and collisions: PASS ([run 53252734812](https://github.com/egtschopp/Atari8x6/actions/runs/53252734812)), 1 job.
- Atari 826 CSI-11 native projectile: PASS ([run 53252734792](https://github.com/egtschopp/Atari8x6/actions/runs/53252734792)), 1 job.
- Atari 826 CSI-14 game over and restart: PASS ([run 53252734924](https://github.com/egtschopp/Atari8x6/actions/runs/53252734924)), 1 job.
- Atari 826 CSI-16 native title and start: PASS ([run 53252734791](https://github.com/egtschopp/Atari8x6/actions/runs/53252734791)), 1 job.
- Atari 826 CSI-15 session high score: PASS ([run 53252735133](https://github.com/egtschopp/Atari8x6/actions/runs/53252735133)), 1 job.
- RAINBOW RSG-09 trace replay: PASS ([run 53252734767](https://github.com/egtschopp/Atari8x6/actions/runs/53252734767)), 1 job.

Regression logs independently inspected: CSI-16/15/14/13/12/11/10 original phase/golden/CLI replay checks; CSI-09 reusable machine/headless scanout; CSI-08 original VBLANK IRQ golden animation and CSI-06/07/05 exact first-light controls; RSG-09 all eight frozen mode/lookahead trace replays (56/2034 windows), agreement with frozen C counts and sprite prefixes; lookahead Mode 2 100 ns queued same-row reads and mode stress. CSI-02 matrix and integration clock jobs green. CSI-03 not separately triggered; no device-model changes.

[Artifact atari826-artwork-scanout](https://github.com/egtschopp/Atari8x6/actions/runs/53252735013/artifacts/18446554128), 138,898 bytes, ZIP SHA256 `530ff0553d006d9b952bbf0a057ca37f5f49aabce58beec54898368a5e2cff3c` from upload log and artifact metadata; exact tested SHA. Archive not independently downloaded in this verification. All eight golden checks in the run: CSI-15 suffixes frozen, CSI-16 full phase0.rgb `9ba53a99dfb9250b17482ace025cd3de64657a93cf4a5749d8f05596b4ce9520`, edge.rgb `7d4f6c52c1b5fd86c50ae19fb3e2b72cffa3b5f8fdb9e13e22b891a35fcfeda0`, headless.rgb `85435387f553f354d30e63954ae97462feeb9a1a7fca012bc9835955a252c29c`, contacts.bin `0112eafb67fc0741aa87d3d6cd248a0260dd65dbb6937f6b3b805a13ca120494`; new fixture.bin `c56a7134b6680de26d429221f9e961efabea95ef828c7be1895c70570b85fffd`. Background, HUD and message artwork still fixture-preloaded; no cartridge streaming, no active-video guarantee, no main promotion or physical signoff; CSI-18 unstarted.
