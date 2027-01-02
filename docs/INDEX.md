# Engineering document index

**Authority:** Git on `main` is authoritative for the migrated RAINBOW engineering artifacts below from the verified handoff. Source Library checkpoint revision 64 was the migration input; revision 74 was the pre-handoff checkpoint. The full product BOM, unimported planning, historical source archives and other engineering work remain in Library. Do not maintain competing editable copies.

| Artifact | Paths | Source baseline | Status |
|---|---|---|---|
| RAINBOW Lite working design and qualification requirements | [RAINBOW baseline 0.1](hardware/atari826/specifications/RAINBOW-baseline-0.1.md) | Product BOM baseline rev 64 | Authoritative working engineering specification; provisional capabilities remain provisional |
| RAINBOW qualification history and verification | [Qualification](qualification/rainbow/README.md) | Rev 64 and original version-0 packages | Preserved historical evidence plus verified Actions results |
| AtariGL reference | [src/rainbow/agl09e](../src/rainbow/agl09e) | AGL-09E version 0 | Authoritative cumulative reference/control baseline; 31/31 C suites passed |
| Synthetic studies | [tests/rainbow](../tests/rainbow) | RSG-09A, RSG-09B, DRAM supplier v0 | Frozen imported controls; reports reproduced exactly |
| Arbitration, integrated memory and handoff modes | [rtl/rainbow](../rtl/rainbow) | Original version-0 RTL packages | Functional RTL qualification passed; hardware timing/area/cost not qualified |

Qualified implementation and test commit: [`8e3875a93122b4eeeb7f70aa1a5b76a7f5522fc9`](https://github.com/egtschopp/Atari8x6/commit/8e3875a93122b4eeeb7f70aa1a5b76a7f5522fc9); [Actions run 52799520538](https://github.com/egtschopp/Atari8x6/actions/runs/52799520538). Preserve the original source and control artifacts in Git history; future engineering changes to the migrated scope occur in Git with associated tests and documentation. No new machine profile, product or design revision is implied. Earlier Library archive copies are immutable historical snapshots for the migrated content; unrelated portions remain authoritative in Library.

## Active 826 emulator integration — engineering branch

The later `rainbow-lookahead` qualification selects Candidate 009 OPT2 policy 3, Mode 2, eight-tick urgency, and the early-read CPU bridge with retirement adapter for emulator work. This is branch-level engineering, not adoption on main or physical signoff. Candidate 005 and earlier strict-comparison results remain historical controls. See [CPU service 0.2 study](hardware/atari826/specifications/CPU-service-contract-0.2-study.md), [native diagnostic qualification](../tests/rainbow/cpu-program/RESULTS.md), and [emulator cycle integration 0.1 (CSI-01)](hardware/atari826/specifications/Emulator-cycle-integration-0.1.md). The latter defines exact clock and device boundaries and the next incremental C port; the clock kernel is executable, not a completed machine. Other Library authority and deferred machine profiles remain unchanged.

CSI-02 is now the qualified C Mode 2 memory/arbiter and early-read bridge reference. See [cycle bus 0.1](hardware/atari826/specifications/Emulator-cycle-bus-0.1.md) and [CSI-02 results](../tests/machine/CSI-02-RESULTS.md). The CSI-01 clock is integrated; the CPU core and Candidate 009 graphics fetch remain CSI-03 and CSI-04 respectively.

CSI-03 qualifies the C diagnostic microcycle interface through the CSI-02 bus. See [CPU microcycle 0.1](hardware/atari826/specifications/Emulator-cpu-microcycle-0.1.md) and [CSI-03 results](../tests/machine/CSI-03-RESULTS.md). The existing diagnostic executes independently in C (subset only); graphics traffic is replayed from RTL. CSI-04 is the next active port, not a full CPU or complete emulator claim.

CSI-04 qualifies the C Candidate 009 graphics fetch, retention cache and admission against original fixed and executable workloads, including frozen control 005. See [RAINBOW fetch 0.1](hardware/atari826/specifications/Emulator-rainbow-fetch-0.1.md) and [CSI-04 results](../tests/machine/CSI-04-RESULTS.md). Both CPU diagnostic and graphics engines independently generate physical requests in C; scene descriptors and cutoff/restore remain fixture-driven. CSI-05 is the next incremental continuous raster/compositor step.

CSI-05 implements continuous scanline scheduling and first native C pixel composition on the existing CSI-04 qualified engine. See [first light 0.1](hardware/atari826/specifications/Emulator-video-first-light-0.1.md). Provisional raster and immutable fixture only; no guest display ABI, general CPU, physical timing or BOM signoff. Existing historical stress requirements remain unchanged.

CSI-06 adds the experimental guest-controlled boot-register aperture and native 65C816 initialization program. See [guest video 0.1](hardware/atari826/specifications/Emulator-guest-video-0.1.md). It preserves the original AGL-09B reference ABI, the CSI-05 golden frame, and prior CPU/graphics qualification. Trial only; no main promotion, final machine map, general CPU, physical timing or BOM signoff.

CSI-07 adds atomic guest sprite X/Y submission at leading VBLANK to the provisional CSI-06 boot aperture, and qualifies actual native animation. See [sprite animation 0.1](hardware/atari826/specifications/Emulator-sprite-animation-0.1.md). Existing CSI-05/06 golden frame, CPU service and historical stress requirements remain unchanged; no new external BOM parts, main promotion or physical qualification.

CSI-08 adds native VBLANK IRQ delivery and guest foreground work to the additive boot aperture. See [VBLANK IRQ 0.1](hardware/atari826/specifications/Emulator-vblank-irq-0.1.md). Preserves CSI-07 exact animation and CPU service gates; all nine triggered Actions workflows passed at the pinned implementation commit; see verification record. No main promotion or physical signoff.

CSI-09 selects a single reusable machine dispatcher and headless executable, preserving the qualified CSI-08 hardware model. See [machine runner 0.1](hardware/atari826/specifications/Emulator-machine-runner-0.1.md). Exact CSI-08 phase reports and scanout reproduced; all nine independently triggered Actions workflows passed at the pinned implementation commit; see verification record. No main promotion, new guest hardware or physical signoff.

CSI-10 adds a native sampled joystick register, host contact API and interrupt-driven guest movement with optional desktop keyboard window. See [joystick 0.1](hardware/atari826/specifications/Emulator-joystick-0.1.md). All four phase/capture tests, live protocol and actual Tk viewport smoke test passed; all eleven triggered Actions workflows green at pinned implementation. See verification record. No new external BOM parts, main promotion or physical signoff.


CSI-11 starts guest projectile and simultaneous position control using the existing four descriptor slots, position-command latch, native joystick and VBLANK IRQ. See [projectile 0.1](hardware/atari826/specifications/Emulator-projectile-0.1.md). All four phase tests and CLI protocol passed in GitHub Actions; all ten triggered workflows green, CSI-05 supplementary exact local regression passed. See verification record. No changed device model, CPU opcode, external BOM part, main promotion or physical signoff.


CSI-12 implements guest enemy patrol, one-bolt collision detection, ship-contact tracking and atomic four-sprite coordinates. See [enemies 0.1](hardware/atari826/specifications/Emulator-enemies-0.1.md). Native guest subset CMP long ($CF) added, unchanged clock/memory/graphics hardware. All four phase tests, directed CMP vectors, CLI protocol and original first-light capture passed; all thirteen triggered GitHub workflows green at the pinned implementation. See verification record. No changed external BOM, hardware descriptor, register, main promotion or physical signoff.

CSI-13 implements a guest-controlled score/lives HUD using VBLANK writes to the existing BG1 tilemap, synchronized with the prior sprite position commit. See [HUD 0.1](hardware/atari826/specifications/Emulator-hud-0.1.md). Four nominal phase tests plus seeded score rollover/zero-life replay and CLI protocol passed in GitHub Actions; all eleven triggered workflows green and supplementary CSI-05 exact local regression passed. See verification record. No device model, opcode, descriptor, palette, memory capacity or external BOM change.

CSI-14 adds guest game-over and release-then-press restart, synchronizing GAME OVER and reset HUD with existing sprite commits. See [restart 0.1](hardware/atari826/specifications/Emulator-restart-0.1.md). Four phase tests and two complete restart cycles per replay passed in GitHub Actions; all twelve triggered workflows green and supplementary CSI-05 exact local regression passed. See verification record. No device model, opcode, register, palette, memory capacity or external BOM change.

CSI-15 adds a guest-owned session high score preserved across game restarts; see [high score 0.1](hardware/atari826/specifications/Emulator-highscore-0.1.md). Five replays, CLI protocol and original CSI-05 passed in GitHub Actions; all thirteen triggered workflows (23 jobs) green at the pinned implementation. See verification record. No new device model, opcode, register, palette, memory capacity or external BOM part.

CSI-16 adds a guest-controlled title and release-then-press start using the existing message atlas and VBLANK IRQ; see [title 0.1](hardware/atari826/specifications/Emulator-title-0.1.md). Five replays and CLI protocol passed in GitHub Actions and preserve the frozen CSI-15 gameplay captures; all fifteen triggered workflows (25 jobs) green at the pinned implementation. See verification record. No new device model, opcode, register, palette, memory capacity or external BOM part.

CSI-17 moves all four native sprite artworks from fixture-preload to guest CPU boot writes, before display enable; see [artwork 0.1](hardware/atari826/specifications/Emulator-artwork-0.1.md). Five local replays preserve frozen CSI-16 full scanout; GitHub Actions qualification pending. No new device model, opcode, register, palette, memory capacity or external BOM part.
