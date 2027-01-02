# CSI-11 — native guest projectile and multiple-sprite position submission

2027-01-01 MT. Parent CSI-10 verified documentation commit
d8905acb092ea53a6be8e45bc358f21fd77e65e6, tested implementation
95f2b82ad32cebba622aaef89d52136103765b9a. Incremental selection for
CSI-11: guest gameplay and concurrent sprite position control, not new
graphics hardware. Existing four trial descriptors are sufficient for
a ship, a single projectile and two other sprites. No new register, opcode,
interrupt, bus master, hardware descriptor, CPU/graphics memory, or external
BOM part. Candidate 009, Mode 2 DRAM, PHI2/RDY bridge and raster unchanged.

## Guest trial behavior

- Sprite slot 0 follows existing CSI-10 controls, four pixels per axis
  per leading VBLANK, saturating x 0..304 and y 0..184. Slot 1 uses a
  narrow original bolt in its existing 16x16 artwork cell (bank 11,
  ID 1); unused pixels are transparent. Boot initial pose (136,-16).
- A hidden bolt is represented by Y=-16, fully offscreen. On sampled
  held fire, if idle and the updated ship Y is at least 16, launch at
  ship X and ship Y-16. An existing active bolt moves up 8 pixels per
  guest update, independent of subsequent ship position and fire state;
  when Y<8 on entry, retire to Y=-16. No collision, damage, sound, enemy
  logic or second bolt. Holding fire relaunches once idle, not on the
  same update that retires a bolt. Ignore launch near the top edge.
- Guest RAM $020012/$020014 holds bolt X/Y, $020016 launch count
  (16-bit wrapping counter); existing held-contact count separate.
  Guest stages all four coordinate words at $080110/112 and $080116/118,
  then submits one existing POSITION command. Dirty mask $00FF. Existing
  next-leading-VBLANK atomic latch and input-to-display latency retained.
  No active descriptor attribute updates or host-side coordinate writes.
- New fixture and test only; original scene and program generation are
  default unchanged. Trial fixture art is preloaded as before; not a
  cartridge boot or guest artwork upload. Existing headless executable
  and host contact protocol/desktop frontend run unchanged.

## Qualification plan and initial result

Independent guest/contact simulation oracle checks each position after
RTI, committed poses during every lit pixel, all RGB555/INDEX4 outputs,
both sprites' complete atomic update, separate held-fire/launch counts,
foreground work and unchanged actual RAM/MMIO retirement evidence. Use
120 lit frames plus boot black raster, 121 IRQ/RTI, phase 0/7/19/33 ns,
held/released fire, diagonals, saturation and opposing inputs. Preserve
all original CSI-10 qualification, exact captures, 20/25/12 service budgets,
1143-tick historical fetch budget and refresh interval. New headless
contact stream must exactly match the independent C oracle scanout.
All four local strict C99 runs passed all these per-frame checks; phase 0 summary
(121 IRQ/RTI, 120 commits, 7,680,000 lit pixels, nine committed launches,
zero underruns or historical misses; 17/22/11 service maxima,
542-tick max line fetch, 4,096,250 ns max refresh gap). Guest handler
worst observed 173,142 ns versus CSI-10 113,000 ns floor: additional
game logic time is not zero, but no memory service budget relaxation.
No new distinct-sprite-stress capability or physical qualification.
All phases had identical captures, 9 committed launches, 62 held-fire
samples including final sample, 120 position commits and 121 IRQ/RTI,
0 misses/underruns/skips/discards, 17/22/11 memory grant/retire/PHI2,
1/4 local MMIO grant-to-retire/PHI2.

| CPU phase ns | 0 | 7 | 19 | 33 |
|---|---:|---:|---:|---:|
| Foreground work iterations | 58256 | 58364 | 58401 | 58463 |
| Worst VBLANK-to-IRQ entry ns | 3403 | 3267 | 3622 | 3636 |
| Worst handler ns floor | 173142 | 174285 | 174000 | 173142 |
| Max line fetch ticks | 542 | 541 | 542 | 542 |
| Max row interval ns | 4096250 | 4096250 | 4096250 | 4096250 |

All 30,720,000 lit pixels across four runs matched; CLI protocol
validated full 121-frame stream, keyboard mapping and negative input
cases. Local original CSI-10 generated guest hex byte-identical
(default boot helper behavior preserved). Golden hashes:
120 lit RGB888 frames 4cc9dec040e3be43087b2bf6c0e330fed63a5a2a07efd2923f4a5e564ac5080f;
121 total frames 77e28b2acc4148a7c5d5ae004c0f79e20eb46e39745c72ce8ca143e03d43ec81;
fixture 064710af91c1705c1d41dd706c7b0eb5e06a60486ef222f8ec91487b5bf37953;
contacts 08693a2a68ac5514dde5368a8d926e0a3b58fbdea18aefa93784eea1f368d6f8.
GitHub Actions verification pending; do not classify CSI-11 as closed.
No BOM or historical gates changed; $169 console/$369.95 Home retained.

