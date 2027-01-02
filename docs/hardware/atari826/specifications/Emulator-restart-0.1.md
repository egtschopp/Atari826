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
locally. Actions pending. Target $169 console/$369.95 Home, no main
promotion or new workstream.
