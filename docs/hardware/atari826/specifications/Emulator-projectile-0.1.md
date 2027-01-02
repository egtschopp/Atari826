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
GitHub Actions qualification passed; see verification record below.
No BOM or historical gates changed; $169 console/$369.95 Home retained.


## GitHub verification record — 2027-01-01 MT

Pinned tested implementation `266233d8d623a4c14bfbaac1039edd02857f4d70`. [Actions run 53242156267](https://github.com/egtschopp/Atari8x6/actions/runs/53242156267), job 164879748714, completed successfully. Actual job log confirms the four exact phase summaries above, 484 IRQ entries/RTI, 480 atomic position commits, nine committed projectile launches per phase, 30,720,000 lit pixels, zero underruns/historical misses, unchanged 17/22/11 CPU and 1/4 I/O maxima, 4,096,250 ns refresh gap and all four golden hashes. Full 121-frame lockstep CLI stream and keyboard/negative contact tests passed. All ten triggered push workflows green:

- Atari 826 cycle integration clock reference: PASS
- Atari 826 CSI-06 guest display initialization: PASS
- Atari 826 CSI-07 guest sprite animation: PASS
- RAINBOW graphics lookahead qualification: PASS
- Atari 826 CSI-02 cycle bus equivalence: PASS
- Atari 826 CSI-10 native joystick input: PASS
- Atari 826 CSI-08 VBLANK interrupt animation: PASS
- Atari 826 CSI-11 native projectile: PASS
- Atari 826 CSI-09 reusable machine and headless scanout: PASS
- RAINBOW RSG-09 trace replay: PASS

[CSI-10 regression run 53242156298](https://github.com/egtschopp/Atari8x6/actions/runs/53242156298), job 164879748842, independently reproduced all four original phase reports, exact golden lit/full scanouts, live contact protocol and three-raster Tk viewport smoke. No original fixture or API behavior changed. Compared parent/implementation: only two conditional test-fixture helpers, new projectile tests/runner/workflow and documentation changed; no device source, Makefile or frontend changes.

CSI-05 immediate first-light workflow did not trigger because its path filter does not list first_light_scene.h; CSI-03 also was not triggered and its CPU source/tests were unchanged. Supplemental local CSI-05 original runner executed with all 15 source/header/fixture/runner blob hashes matched to the pinned Git commit: both original 0/19 ns two-frame tests, full prior per-phase counters, 17/22/11 CPU maxima and byte-identical first-light PPM SHA256 d7f6fe161982cd3f85b81a935d404b4382c295fd128f3de8baa2e475b48d7111 passed. This supplement was local, not a new GitHub CSI-05 run. Preserve its historical gate and previous Actions evidence. No additional engineering workstream or workflow modification in this documentation closure.

[Artifact atari826-projectile-scanout](https://github.com/egtschopp/Atari8x6/actions/runs/53242156267/artifacts/18442154255), 90,779 bytes, ZIP SHA256 `0f314834a9a2622dfad9e65efe310669752a728c05d8320351064972d9952d82`. Contains guest RAM image, assembly listing, RGB scanout, contact data, reports and hashes. No production signoff, extra external parts, main promotion, historical gate changes, or new distinct-sprite performance claims. CSI-11 branch-level functional qualification closed; CSI-12 not started.
