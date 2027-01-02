# CSI-14 — native game over and restart

2027-01-01 MT. Parent qualified CSI-13 documentation commit
6a2830cc2b128ecc330ade9f9cf42b5ff115d9ab, tested implementation
e886005029d4fcbd4ad07910fdea7e7e7277f4fb. No device-model change,
CPU opcode, graphics register, external hardware, memory capacity,
palette, clock, bus master or interrupt source. All established
Candidate 009, 7 MHz CPU, 20 MHz Mode 2 DRAM and service gates retained.

## Guest contract

- Play exactly the CSI-13 game rules. When a collision consumes the
  final life, latch state 1 and stage ship and bolt Y=-16. Preserve
  score, counters, enemy positions and cooldowns. Subsequent dead
  updates do not move, fire, collide, decrement lives or respawn.
  All four coordinates are staged atomically each IRQ, even frozen.
- Modes: 0 playing, 1 dead awaiting release, 2 dead armed. At least
  one *post-death* VBLANK sample with fire released is required.
  Next press while armed restarts, not fires or moves that update.
  Directions ignored in both dead states and restart update. Held
  fire on subsequent playing updates follows the inherited fire rule.
- Reset initial ship (136,112), hidden bolt, enemy starting poses/
  cooldowns, shot/fire/hit/damage counts, scratch, published counters,
  score 0000 and three lives. Preserve diagnostic work/IRQ counters,
  video enable, stack and machine state. Guest restart count increments.
- Words at $02002E mode, $020030 reset-publication flag, $020032
  visible game-over flag, $020034 restart count. No host-side reset,
  gameplay injection or new CPU instructions; all guest logic uses
  the existing native subset (short-branch trampolines).
- GAME OVER uses eight tilemap entries in previously transparent BG1
  tile row 10 (Y=160..175, word page $B800 / byte page $017000),
  columns 5–8 and 10–13. Blank plus seven distinct 16x16 INDEX4
  glyphs occupy eight of twelve pre-existing atlas slots in that row;
  use existing palette bank 8 index 1. Fixture artwork preloaded,
  guest changes 16 descriptor bytes on show and 16 on clear only.
- Publish life decrement and message at same leading blank as
  fatal sprite commit. A restart sets reset-publication flag and
  stages initial positions; reset HUD and clear message at next IRQ
  coincident with reset pose commit, before line-zero prefetch.
  Existing row invalidation reloads map data; no new latch, cache
  coherence or active-video tear-free guarantee. No audio, final
  firmware, high-score persistence, attract mode or additional
  distinct-sprite guarantee. Original hardware/BOM constraints remain.

## Local qualification (strict C99)

Fixed 121-contact replay, no seeded lives or score: two full games
lose three lives apiece (fatal updates 43 and 96), including fire
held at death and six held-fire dead updates each. Release at 50/103,
two direction-only armed updates, restart press at 53/106. Third
game plays normally; ends 0100/two lives. Oracle checks game state,
flags, reset counters and all sprite positions at every IRQ/commit,
HUD publication and per-pixel scanout, all RAM/IO service envelopes,
retirements, stack/flag restoration and refresh. Compare actual
guest bus writes during blank/disabled boot; 102 HUD byte writes
including initialization across replay. Independent collision oracle
and original CMP vectors preserved; CSI-12/13 regressions required.

| Nominal phase ns | 0 | 7 | 19 | 33 |
|---|---:|---:|---:|---:|
| Max line fetch ticks | 534 | 540 | 535 | 550 |
| Max IRQ handler ns floor | 445714 | 441857 | 442285 | 442428 |
| Foreground work iterations | 57699 | 57836 | 57852 | 57930 |

All four passed, byte-identical captures; 30,720,000 lit pixels,
484 IRQ/RTI, 480 four-sprite commits, eight complete game-over/
restart cycles, 48 held-fire dead updates, eight releases, 16 armed
direction-only updates and 64 CMP vectors. Zero underruns, skipped,
discarded or historical misses. CPU grant/retire/PHI2 17/22/11
against 20/25/12, I/O 1/4, max row refresh gap 4,096,250 ns vs 8 ms,
worst fetch 550 vs 1143. Handler worst elapsed +88,714 ns vs CSI-13;
this is extra guest execution, not a memory-service relaxation.
Different gameplay workload (freeze periods) means lower observed
gfx grants (1,119,856 per replay) and fetch peak are not an
architecture throughput improvement. Existing external BOM unchanged;
physical CDC/area/timing/manufacturing-cost qualification open.

Four golden SHA256 checks:
- Lit capture: 463fc993196915156c04d8b48bb70dc4c76354dcffa4212b8f81d17fb452e977
- Full CLI scanout: a908b72ea9134265ce36a6efc032f80e404acb3c58407985c1d0d4054a7d1fd6
- RAM fixture: cb46252b1b4bafd9b6f1345c198e443b91cadbc502677a88e6e325103718ca4f
- Contacts: 52a56054a133d5ed2b3ff618e8f3a5438dd15ba7dc7f7594ea6a3d4e4e8e800b

Actual CLI lockstep against independent C scanout plus malformed
input tests passed. Original CSI-05 exact PPM (both phases) passed
locally. Actions passed; see verification record. Target $169 console/$369.95 Home, no main
promotion or new workstream.

## GitHub verification record — 2027-01-01 MT

Pinned tested implementation `b2ac8d47e789941ece22580202404d8aa5283c42`. [Actions run 53248499109](https://github.com/egtschopp/Atari8x6/actions/runs/53248499109), job 164900061996, completed successfully; actual checkout log confirms SHA. All four nominal CPU phase summaries reproduce local measurements above, four golden SHA256 checks, byte-identical lit scanouts, full CLI lockstep and malformed contacts pass. Per replay: two three-life game overs, two restarts, twelve held-fire dead updates, two releases, four direction-only armed updates, final score 0100/two lives, 102 HUD byte writes, 121 IRQ/RTI, 120 atomic four-sprite commits, 16 native CMP vectors. Aggregate 8 full game-over/restart cycles, 48 held-fire dead updates, 8 releases, 16 armed updates, 484 IRQ/RTI, 480 commits, 64 CMP executions (16 unique), 30,720,000 lit pixels. Zero underruns/historical misses. RAM grant/retire/PHI2 maxima 17/22/11 vs unchanged 20/25/12, local IO 1/4, max line fetch 550 vs 1143 ticks, refresh gap 4,096,250 ns, longest elapsed IRQ handler floor 445,714 ns; +88,714 ns vs CSI-13, no CPU memory-service relaxation. Different workload means reduced observed fetch is not a new architecture throughput result.

All twelve triggered push workflows passed:
- Atari 826 CSI-06 guest display initialization: PASS ([run 53248498985](https://github.com/egtschopp/Atari8x6/actions/runs/53248498985))
- Atari 826 cycle integration clock reference: PASS ([run 53248499008](https://github.com/egtschopp/Atari8x6/actions/runs/53248499008))
- RAINBOW graphics lookahead qualification: PASS ([run 53248499044](https://github.com/egtschopp/Atari8x6/actions/runs/53248499044))
- Atari 826 CSI-02 cycle bus equivalence: PASS ([run 53248498991](https://github.com/egtschopp/Atari8x6/actions/runs/53248498991))
- Atari 826 CSI-14 game over and restart: PASS ([run 53248499109](https://github.com/egtschopp/Atari8x6/actions/runs/53248499109))
- Atari 826 CSI-12 guest enemies and collisions: PASS ([run 53248499050](https://github.com/egtschopp/Atari8x6/actions/runs/53248499050))
- Atari 826 CSI-10 native joystick input: PASS ([run 53248499036](https://github.com/egtschopp/Atari8x6/actions/runs/53248499036))
- Atari 826 CSI-13 guest score and lives HUD: PASS ([run 53248498994](https://github.com/egtschopp/Atari8x6/actions/runs/53248498994))
- Atari 826 CSI-07 guest sprite animation: PASS ([run 53248499067](https://github.com/egtschopp/Atari8x6/actions/runs/53248499067))
- Atari 826 CSI-09 reusable machine and headless scanout: PASS ([run 53248499014](https://github.com/egtschopp/Atari8x6/actions/runs/53248499014))
- Atari 826 CSI-11 native projectile: PASS ([run 53248499038](https://github.com/egtschopp/Atari8x6/actions/runs/53248499038))
- RAINBOW RSG-09 trace replay: PASS ([run 53248499055](https://github.com/egtschopp/Atari8x6/actions/runs/53248499055))

Regression logs independently inspected: CSI-13 all five original replays and all five golden checks, CSI-12/11 all four replays and four original golden checks, CSI-10 four original phase replays and lit/full-stream checks, RSG-09 eight mode/lookahead trace replays (56/2034 windows) counts and sprite prefixes match frozen C results. CSI-05 path filter did not trigger; supplementary original local CSI-05 at 0/19 ns passed, exact first-light PPM SHA256 `d7f6fe161982cd3f85b81a935d404b4382c295fd128f3de8baa2e475b48d7111` unchanged. CSI-03/08 not triggered; CPU and interrupt device code unchanged.

[Artifact atari826-restart-scanout](https://github.com/egtschopp/Atari8x6/actions/runs/53248499109/artifacts/18445976383), 94,150 bytes, ZIP SHA256 `98d238ff307f7dd07cf74355a3d19cf34e05cb061ea552ec0e8f434b1f6f056b`, pinned to tested SHA. Contains RAM image, assembly listing, scanout, game-over and restart PPMs, contacts, reports and hashes. Branch-level functional qualification closed. No main promotion, device-model, opcode, hardware or external BOM change, no new distinct-sprite guarantee, no physical silicon/CDC/area/timing/cost signoff. Audio, final cartridge/firmware, persistent high score and attract mode remain deferred. CSI-15 unstarted.
