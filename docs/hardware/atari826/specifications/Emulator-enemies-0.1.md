# CSI-12 — guest-controlled enemies and software collision detection

2027-01-01 MT. Parent CSI-11 verified documentation commit
a29a3fa60056f74bd6b06de223f18339059b8447, tested implementation
266233d8d623a4c14bfbaac1039edd02857f4d70. Existing four trial sprite
slots, 320x200 INDEX4 scanout, fixed palette and existing positions
remain. No new hardware descriptor, sprite evaluation circuitry,
collision register, bus master, interrupt, external component, RAM
capacity, clock or profile. Candidate 009, Mode 2, qualified CPU bridge
and historical service/refresh/scanline gates retained.

## Trial guest behavior

- Slots 0 and 1 preserve ship movement and one upward bolt, including
  held-fire launch policy, with collision retirement of the bolt added.
  Slots 2 and 3 use original 16x16 enemy art in the existing artwork
  cells, palettes 12 and 13. Each enemy has a fixed lane (Y=52 or 88),
  starts X=96 or 124, independently patrols at +/-4 pixels per VBLANK,
  wraps X 0..304. No hidden hardware motion or host-side pose writes.
- During a VBLANK guest update: move ship from sampled joystick; update
  bolt; update both patrols and countdowns; test collisions in sprite
  slot order, projectile before ship contact for each enemy. A hit
  consumes the active bolt and increments 16-bit hit count. Ship
  contact increments 16-bit contact/damage count, not actual lives.
  Both remove the corresponding enemy by staging Y=-16, starting
  a 20-update cooldown; after elapsed cooldown respawn at original
  X/lane, eligible for collision immediately. No repeated contact
  while hidden; a bolt can hit at most one target. Counts wrap at 65536.
- Rectangles are half-open in the independent oracle: enemy 16x16, ship
  16x16, bolt visible rectangle (X+7,Y+2) of size 2x12. Guest compares
  inclusive extrema using unsigned CMP and bounded nonnegative active
  coordinates. Edge adjacency without overlap misses. This is sampled
  per-update AABB, not pixel-perfect or swept collision. Enemy art
  may be transparent within the logical collision box.
- Additional guest RAM words at $020018/1A/1C (enemy 0 X/Y/cooldown),
  $02001E/20/22 (enemy 1), $020024 hit counter, $020026 contact counter,
  $020028 scratch word. Existing projectile/ship state preserved.
  All eight coordinate words staged into existing registers,
  dirty mask $FFFF, a single existing POSITION command commits all
  four sprites together at next leading VBLANK. No active attribute
  update. Host sends only contact bytes.
- Add native 16-bit guest-subset CMP absolute long ($CF), six nominal
  byte bus cycles (opcode, three operand bytes, two data bytes);
  C/Z/N compare semantics, accumulator and other flags unchanged.
  No new physical 65C816 capability. Direct 8 directed operand pairs
  with/without RDY waits verify address/kind/VDA/VPA and cycle counts,
  flags and preserved state; actual guest employs long comparisons
  during game logic. No claim of complete general CPU implementation.
- Fixture art preloaded as before; original scene and boot generator
  default unchanged. Not a final firmware/cartridge program, scoring
  display, audio, lives, game-over or multi-projectile implementation.

## Qualification

Original CSI-11 contact sequence plus independent expected-game state
snapshots checks every actual 65C816 RTI (including all enemy cooldown,
hit and contact counters), all four committed poses and all active
pixels against the independent scene oracle. Coverage explicitly
requires projectile hit in both lanes, ship contact, both respawns
and wraps. First black boot raster plus 120 lit frames, 121 IRQ/RTI
and 120 position commits per phase; four nominal CPU phases 0/7/19/33
ns. Check actual RAM/MMIO retirement counts and service envelopes
20 grant /25 retire /12 PHI2, historical 1143-tick fetch budget,
refresh <=8 ms, no underruns, skipped/discarded or historical misses.
Original CSI-11/10/05 and historical regressions mandatory. Live CLI
lockstep must match independent C golden captures; no host-side
collision or simulation shortcut. No new distinct-sprite stress or
physical qualification. Target $169 console/$369.95 Home unchanged.

## Local results (strict C99)

| CPU phase ns | 0 | 7 | 19 | 33 |
|---|---:|---:|---:|---:|
| Foreground work iterations | 57849 | 57989 | 58002 | 58075 |
| Worst IRQ entry ns | 3403 | 3410 | 3622 | 3636 |
| Worst handler ns floor | 337142 | 335428 | 335857 | 335000 |
| Max line fetch ticks | 541 | 558 | 552 | 550 |
| Max row interval ns | 4096250 | 4096250 | 4096250 | 4096250 |

All four phases passed: 10 committed launches, two hits (one in each
lane), one ship contact, three enemy respawns, both patrol wraps
(one each), 121 IRQ/RTI, 120 atomic four-sprite commits per phase.
30,720,000 lit pixels checked total, four identical captures, zero
underruns, skipped/discarded or historical misses. RAM grant/retire/
PHI2 17/22/11, local I/O 1/4 each. Longest handler ~337.142 us vs
CSI-11 174.285 us floor; extra game instructions consume CPU time,
not a loss of memory-service envelope. 16 CMP directed vectors per
phase passed with/without RDY stalls (six nominal cycles).
Per-phase 496/2546 MMIO read/write bytes, 3,840,160 BG and 22,976
sprite words, 1,091,996 graphics grants including next-frame
prefetch. No general distinct sprite throughput claim.

Golden SHA256: lit 120 RGB888 frames
f41c4057ed5f4bf51d7e91dce0d07ea395daa2b238bad5311e14df4102bcd6e9;
121-raster stream
9ce670bb880efc177753757aca9725f4ac0b364e63c4a50b6b48011d89a48979;
fixture
f7ffce0f1a83d12902e92cbf54a06381f862afe5c6ed1890462a07cbaad3fe49;
contacts
08693a2a68ac5514dde5368a8d926e0a3b58fbdea18aefa93784eea1f368d6f8.
Full CLI contact/frame exchange and invalid/truncated contacts passed.
CSI-10/11 default boot generator hex byte-identical to prior local
fixtures; original CSI-05 exact PPM hash and both phase reports
reproduced locally. Guest CMP extension affects no original test
opcode. GitHub Actions qualification passed; see verification record.

## GitHub verification record — 2027-01-01 MT

Pinned tested implementation `e75f6f78ad7c63ea8547e9faa5ad8ffe1eba0938`. [Actions run 53244042687](https://github.com/egtschopp/Atari8x6/actions/runs/53244042687), job 164885734714, completed successfully. Actual job log confirms exact four local phase summaries and four golden hashes, 64 directed CMP long vector executions (16 unique vectors repeated per phase), 484 IRQ/RTI, 480 atomic four-sprite commits, 40 launches, 8 hits across both enemy lanes, 4 ship contacts, 12 respawns, 8 wraps in the four replays, 30,720,000 lit pixels, zero underruns/historical misses, 17/22/11 RAM and 1/4 I/O maxima, 558-tick worst line fetch, 4,096,250 ns refresh row gap. Longest elapsed IRQ handler floor 337,142 ns. Full 121-frame independent CLI contact/frame exchange and invalid/truncated contact cases passed. All thirteen triggered push workflows green:

- Atari 826 CSI-06 guest display initialization: PASS
- Atari 826 CSI-05 native video first light: PASS
- RAINBOW graphics lookahead qualification: PASS
- Atari 826 cycle integration clock reference: PASS
- Atari 826 CSI-03 diagnostic microcycle equivalence: PASS
- Atari 826 CSI-07 guest sprite animation: PASS
- Atari 826 CSI-08 VBLANK interrupt animation: PASS
- Atari 826 CSI-11 native projectile: PASS
- Atari 826 CSI-02 cycle bus equivalence: PASS
- Atari 826 CSI-10 native joystick input: PASS
- Atari 826 CSI-09 reusable machine and headless scanout: PASS
- Atari 826 CSI-12 guest enemies and collisions: PASS
- RAINBOW RSG-09 trace replay: PASS

Regression evidence: [CSI-03 diagnostic microcycle run 53244042522](https://github.com/egtschopp/Atari8x6/actions/runs/53244042522) all eight matrix jobs passed; [CSI-05 run 53244042471](https://github.com/egtschopp/Atari8x6/actions/runs/53244042471) both phases and original exact PPM SHA256 passed; [CSI-10 run 53244042532](https://github.com/egtschopp/Atari8x6/actions/runs/53244042532) original four phase results, golden lit/full stream and contact protocol passed; [CSI-11 run 53244042480](https://github.com/egtschopp/Atari8x6/actions/runs/53244042480) original four phase summaries and all four golden hashes passed. No original device behavior intentionally changed; only guest native subset CMP long added, fixture variants and tests. No hardware/BOM or threshold change.

[Artifact atari826-enemies-scanout](https://github.com/egtschopp/Atari8x6/actions/runs/53244042687/artifacts/18444255462), 92,830 bytes, ZIP SHA256 `5a0f1e15a84da3a9bc24e9bba92346b647671f95cccb0433610421e935614cea`. Contains guest RAM image, assembly listing, RGB scanout, contacts, reports and hashes. Branch-level functional qualification closed; no main promotion, distinct-sprite performance expansion, physical silicon/CDC/area/production signoff, or additional engineering workstream. CSI-13 unstarted.
