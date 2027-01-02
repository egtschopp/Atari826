# CSI-13 — guest-controlled score and lives HUD

2027-01-01 MT. Parent CSI-12 verified documentation commit
b7a165e9e53063c6b37e844fec4489c27e492797, tested implementation
e75f6f78ad7c63ea8547e9faa5ad8ffe1eba0938. No device-model, opcode,
register, sprite descriptor, clock, external RAM or hardware changes.
All original CPU, DRAM, Candidate 009, scanline and refresh gates retained.

## Guest trial

The formerly transparent first tile row of BG1 (word page $9000)
uses the existing 12-entry 16x16 INDEX4 atlas and palette bank 6,
index 7. Twelve glyphs: decimal 0–9, blank and L. All art is fixture
preloaded, as in CSI-12. Four score digits at columns 1–4, L at 7,
lives digit at 8. Score starts 0000, +100 per hit, modulo 10000;
lives start 3, decrement on ship contact, clamp to zero.
The guest writes the three changeable descriptors through normal
native long RAM stores at byte addresses $012002, $012004, $012010.
No new graphics allocation: fixed two-page row, 12 existing atlas
slots, same four sprite slots and unchanged palette. Last-published
hit and damage count words at $02002A and $02002C. Given fixed lanes,
at most one ship contact and one projectile hit per update: distinct
enemy lanes cannot intersect a 16-pixel ship simultaneously.

The position doorbell commits at the next leading VBLANK, whereas
ordinary RAM is directly writable. Therefore HUD publication is
deliberately delayed until the IRQ at the corresponding commit
boundary: publish previous game update counters before processing new
input/motion. All descriptor writes retire during blank or disabled
boot, before line-zero prefetch. Existing row-boundary invalidation
reloads tilemap entries; no cache coherence circuitry, DMA or
hardware atomic tilemap latch is assumed. No writes to live atlas art.
CPU can write ordinary shared RAM during active scan, but CSI-13
does not promise tear-free arbitrary active-video updates.
Game-over, restart, full scoring rules, audio and firmware/cartridge
remain deferred; diagnostic game continues at zero lives.

## Qualification (local C99)

Independent game oracle inherited from CSI-12, extended with arithmetic
score/lives predictions and per-pixel HUD oracle. Actual guest RAM
checked at every RTI (HUD reflects previous committed update), and
actual bus retirements check HUD writes occur inside blank/disabled
boot. Every visible pixel compared; all four sprite positions, enemy
state, IRQ/RTI, RAM/MMIO retirements, stack and register/flag restoration
and historic service/fetch/refresh limits checked. Four nominal phases
0/7/19/33 ns, 120 lit + 1 boot raster apiece. Additional 0 ns seeded
guest starts 9900 and one life; score wraps to zero then reaches 0100,
lives reaches zero. Ordinary run finishes 0200 and two lives.
Repeated damage at zero not separately exercised. Both runs preserve
two enemy hits and one contact; no new distinct-sprite stress claim.

| CPU phase ns | 0 | 7 | 19 | 33 | edge 0 |
|---|---:|---:|---:|---:|---:|
| Maximum line fetch ticks | 535 | 544 | 564 | 550 | 541 |
| Maximum handler ns floor | 357000 | 355571 | 354857 | 355285 | 357000 |
| Foreground work iterations | 57631 | 57766 | 57787 | 57877 | 57698 |
| HUD byte writes including initialization | 12 | 12 | 12 | 12 | 14 |

All five replays passed: 38,400,000 lit pixels, zero underruns,
skipped/discarded or historical misses, 605 IRQ/RTI, 600 atomic
position commits, 80 CMP vector executions (16 unique). CPU
grant/retire/PHI2 maxima 17/22/11 vs unchanged 20/25/12 gates,
MMIO 1/4, max refresh gap 4,096,250 ns vs 8 ms. Worst fetch 564
vs 1143 ticks. Four nominal scanouts byte-identical. Normal HUD
requires 12 byte writes over whole replay (6 initialization, 6
as events occur); edge replay 14. Normal per-phase graphics grants
1,131,892 vs CSI-12 1,091,996 (+39,896, ~3.65%) from glyph diversity,
not extra sprites. Worst handler elapsed increases by 19,858 ns
(~5.9%) vs CSI-12 and foreground work decreases slightly. This
consumes guest execution time and graphics bandwidth, but does not
violate CPU memory service or scanline deadlines. No hardware/BOM
increase; physical silicon area/timing/CDC/cost remain open.

SHA256 nominal lit scanout:
f8463dba2e4c110fb450ef0cdc6a821392d052936c5e58f311d490e059bbefe8;
edge lit scanout:
6ff79af2264726ac9979ee9df92186752caee042d5c28fde20d816de5ce2e01d;
full CLI stream:
c30c135d206c96e8052759ccff95e662eb9a4464df3db4aa5441562b2282192e;
RAM image:
3d0fd7e1b3db7d4b7d3e8028094b4c00976765345ff1806d81c825e8bf33468d;
contacts:
08693a2a68ac5514dde5368a8d926e0a3b58fbdea18aefa93784eea1f368d6f8.
Real CLI lockstep verified against independent C scanout and invalid
contact inputs. New CI workflow reproduces these results; Actions
verification passed; see verification record. $169 console/$369.95 Home targets unchanged;
no main promotion or additional workstream.

## GitHub verification record — 2027-01-01 MT

Pinned tested implementation `e886005029d4fcbd4ad07910fdea7e7e7277f4fb`. [Actions run 53245931677](https://github.com/egtschopp/Atari8x6/actions/runs/53245931677), job 164891833857, completed successfully. Actual checkout log verifies pinned SHA. All five C replays match the local results above, including five SHA256 checks (nominal and seeded lit captures, full CLI stream, RAM fixture and contacts). Four nominal phases have byte-identical scanout, score 0200, two remaining lives and 12 guest HUD byte writes including initialization; seeded 0 ns replay finishes 0100/zero lives, 14 HUD byte writes. Each replay: 121 IRQ/RTI, 120 atomic four-sprite commits, 10 launches, two hits, one contact, three respawns, two patrol wraps, 16 CMP vectors, 7,680,000 lit pixels. Aggregate: 605 IRQ/RTI, 600 commits, 80 CMP vector executions (16 unique), 38,400,000 lit pixels, zero underruns/historical misses. Worst CPU grant/retire/PHI2 17/22/11 against unchanged 20/25/12, local I/O 1/4, fetch 564 against 1143 ticks, refresh row gap 4,096,250 ns, IRQ handler elapsed floor 357,000 ns; CLI lockstep and error paths verified. Extra guest execution and graphics bandwidth quantified above; no CPU memory-service relaxation.

All eleven triggered push workflows passed:
- Atari 826 CSI-09 reusable machine and headless scanout: PASS ([run 53245931542](https://github.com/egtschopp/Atari8x6/actions/runs/53245931542))
- Atari 826 CSI-11 native projectile: PASS ([run 53245931512](https://github.com/egtschopp/Atari8x6/actions/runs/53245931512))
- RAINBOW graphics lookahead qualification: PASS ([run 53245931553](https://github.com/egtschopp/Atari8x6/actions/runs/53245931553))
- Atari 826 CSI-07 guest sprite animation: PASS ([run 53245931509](https://github.com/egtschopp/Atari8x6/actions/runs/53245931509))
- Atari 826 CSI-06 guest display initialization: PASS ([run 53245931610](https://github.com/egtschopp/Atari8x6/actions/runs/53245931610))
- Atari 826 cycle integration clock reference: PASS ([run 53245931524](https://github.com/egtschopp/Atari8x6/actions/runs/53245931524))
- Atari 826 CSI-02 cycle bus equivalence: PASS ([run 53245931544](https://github.com/egtschopp/Atari8x6/actions/runs/53245931544))
- Atari 826 CSI-12 guest enemies and collisions: PASS ([run 53245931525](https://github.com/egtschopp/Atari8x6/actions/runs/53245931525))
- Atari 826 CSI-10 native joystick input: PASS ([run 53245931523](https://github.com/egtschopp/Atari8x6/actions/runs/53245931523))
- Atari 826 CSI-13 guest score and lives HUD: PASS ([run 53245931677](https://github.com/egtschopp/Atari8x6/actions/runs/53245931677))
- RAINBOW RSG-09 trace replay: PASS ([run 53245931551](https://github.com/egtschopp/Atari8x6/actions/runs/53245931551))

Regression logs independently inspected: CSI-12 and CSI-11 all four phase reports and four original golden checks, CSI-10 all four phases and original lit/full-stream checks, RSG-09 trace replay all eight mode/lookahead combinations covering 56 and 2034 windows, counts and sprite prefixes match frozen C results. CSI-05 path filter did not trigger; supplementary local original CSI-05 0/19 ns tests with pinned Git file identity passed and exact first-light PPM SHA256 `d7f6fe161982cd3f85b81a935d404b4382c295fd128f3de8baa2e475b48d7111` matches CSI-12. CSI-03 and CSI-08 not triggered; CPU and interrupt device code untouched.

[Artifact atari826-hud-scanout](https://github.com/egtschopp/Atari8x6/actions/runs/53245931677/artifacts/18444557079), 120,149 bytes, ZIP SHA256 `f8172857607f39e01e5e63611bec90cbc8355d8d44d478011bce0f812ea6eca8`, pinned to the tested SHA. Contains guest RAM image, assembly listing, RGB scanout, final PPM, contacts, reports and hashes. Branch-level functional qualification closed; no main promotion, external hardware/BOM increase, distinct-sprite guarantee, physical silicon/CDC/area/timing/cost signoff, or new workstream. Repeated damage at zero was not separately exercised; diagnostic gameplay continues at zero. Game over/restart, final firmware/cartridge and audio remain deferred. CSI-14 unstarted.
