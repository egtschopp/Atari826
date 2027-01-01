# CSI-07 — guest-controlled sprite positions and first motion

Parent CSI-06: 33c9cd0a8dc12ee53976a89c29e0ca7dac5413ba.
All seven Actions workflows triggered by CSI-06 implementation
8275f142d525c9b31bc7783a6cfdbcbe5f29fa65 subsequently passed, including
CSI-02/03, CSI-05/06, clock, lookahead and trace replay.
No changes to CPU instructions, clock, DRAM, arbiter, bridge, fetch/cache/
admission, pixel compositor, raster geometry, previous stress gates or
product price/BOM constraints. Trial C interface only; no hardware
area, timing, or manufacturing qualification.

## Additive boot interface extension

The CSI-06 provisional bank-08 interface remains version 1; identification
and original registers/commands are unchanged. Preserve the separate
AGL-09B proposed command interface. Extend only the existing boot aperture.

| Byte address | Meaning |
|---|---|
| $080128–129 | RO position-extension capability = 1 (little endian) |
| $080110–127 | Existing four 6-byte sprite records. X and Y may now be staged while enabled and not pending; attribute remains locked. Reads return staged values. |
| $080106 | New command 4 POSITION; $080107 accepts zero padding as before |
| $080104 | Existing status pending/enable/VBLANK/sticky error bits; pending covers any outstanding enable, blank or position submit |

The existing staged X/Y words and active scene positions are reused; no
new palette, framebuffer, sprite artwork, external RAM, fetch master or
external BOM part. Add 16 byte-completion flags (4 per sprite), pending
command discriminator and validation/latch control; C instrumentation
counters are not physical registers. Silicon implementation/cost within
existing integrated allowance remains unqualified.

While enabled, accept X/Y bytes only when not pending. Each touched
sprite must have all four bytes written since the prior successful
commit (or blank cancellation). Validate signed X -16..320 and Y
-16..200 inclusive; untouched entries stay unchanged. Both coordinates
must be written even if one is unchanged. Reject no-op submissions with
no dirty bytes, incomplete, invalid coordinate, disabled mode, pending
command, reserved/locked writes; set sticky error without modifying
active coordinates. Staging remains so guest can correct invalid fields.
Accepted POSITION locks staging until latch. No second submission slot.

Leading VBLANK (y=200, tick=0) takes the position commit only if current
producer/ledger/admission is quiet. Boundary processing precedes local
IO retirement; a command retiring on the exact leading edge waits until
the following leading blank. If producer isn't quiet, defer without
losing the pending command. Atomically copy all touched X/Y pairs to
active descriptors, clear dirty/pending, invalidate stale ready flag,
keep display enabled. No raster reset, no extra cache reset or
invalidation outside CSI-05's normal y=0 full invalidation. Upcoming
frame line 0 is still primed on final blank line. No active fetch reads
staging, so byte writes during active scan cannot tear a frame. Blank
command can cancel unsent partial position staging: on its latch,
restore staging from active coordinates, clear dirty. A submitted
position command cannot be displaced by blank or another submit.
Palette, artwork, atlas and attributes remain immutable while pending/
enabled; this is not general live RAM coherency or protection.

## Fixture and qualification

`sh tests/machine/run_csi07.sh` compiles strict C99, runs directed position
checks, executes the 2307-byte native program on existing pin-level
microcycle interface and compares all captured bytes across four nominal
CPU phases. Same initial boot/control sequence from the 525-byte CSI-06 program factored
into shared source (original CSI-06 generated program byte-identical).
After boot, check position extension ID. Guest unrolls 59 position
submissions, starting at original pose (136,112), moving four X and Y
pixels per frame along a diamond through (196,52), (256,112), (196,172)
and back toward (136,112). For each update, native LDA/STA writes X/Y
and command, then polls enabled/VBLANK with pending clear. No added CPU
opcode, host coordinate injection or host-side frame cutoff work credit.
The sequence is finite, followed by the relocated 1234/B76E diagnostic
loop; the GIF loops the captured sequence as a presentation effect.
The host preloads code and original tile/sprite artwork in RAM only.

One initial entirely black active frame, 60 lit frames at each phase.
Every pixel is compared with independent direct source-art oracle using
absolute expected trajectory (not live/staged position data or generated
program values). Check commit edge and count, active position and
expected pixel on every lit pixel, locked attributes, RAM guard words,
all RAM/IO request retirement accounting, refresh deadline, no skips/
discards/underruns/historical 1143-tick misses. Directed tests: incomplete
byte/axis rejection, invalid ranges, full multi-sprite atomic commit,
pending/live locks, late/busy/same-edge defer, blank cancellation, reset.
Original CSI-06 and CSI-05 fixtures run unchanged semantically.

| Phase (ns) | 0 | 7 | 19 | 33 |
|---|---:|---:|---:|---:|
| Lit frames | 60 | 60 | 60 | 60 |
| VBLANK position commits | 59 | 59 | 59 | 59 |
| Lit pixels compared | 3840000 | 3840000 | 3840000 | 3840000 |
| IO byte writes (boot+movement) | 476 | 476 | 476 | 476 |
| IO byte reads (includes polling) | 320056 | 320390 | 320116 | 320224 |
| IO grant-to-retire ticks / max PHI2 | 1/4 | 1/4 | 1/4 | 1/4 |
| RAM byte grants and retirements each | 1475752 | 1477295 | 1476106 | 1476641 |
| Max RAM grant / retire ticks | 17/22 | 17/22 | 17/22 | 17/22 |
| Max CPU PHI2 cycles | 11 | 11 | 11 | 11 |
| Longest fetch ticks | 519 | 512 | 536 | 508 |
| Underruns / skipped / discarded / historical misses | 0 | 0 | 0 | 0 |
| Refreshes | 127065 | 127064 | 127064 | 127065 |
| Max repeated row gap ns | 4096250 | 4096250 | 4096250 | 4096250 |

Each phase: 1920160 BG words, 15360 sprite words, 549900 physical graphics
grants including next-frame prefetch. These are sparse original scene
results, NOT a new fully distinct sprite stress qualification. Polling
produces substantial CPU traffic; IRQ delivery not implemented.

Raw 60 frames RGB888 host scanout, each 320x200, top-to-bottom, no header,
11520000 total bytes. SHA256
5b9b411cbfdd20a4f0a36eaebb97e7dbbd41600c2b0aa12d04229dee107ba78e.
First frame PPM hash equals CSI-05/06 golden
d7f6fe161982cd3f85b81a935d404b4382c295fd128f3de8baa2e475b48d7111.
Artifact contains compressed raw stream, first-frame PPM, guest listing,
phase reports and directed test log. Example presentation (not guest
framebuffer): gunzip raw, convert each 192000-byte slice to RGB 320x200;
optional nearest-neighbor 2x GIF at 20 ms per frame for compatible mobile
playback, every decoded frame verified against actual captured pixels.
Actual provisional raster period remains 16.6632 ms (~60.012 Hz).

## Verification record

Implementation commit [`c15b99378bef13551e57b2761ca2718f2db33efe`](https://github.com/egtschopp/Atari8x6/commit/c15b99378bef13551e57b2761ca2718f2db33efe). [CSI-07 Actions run 53086359636](https://github.com/egtschopp/Atari8x6/actions/runs/53086359636) completed successfully, including directed position tests, all four 60-frame CPU phases, exact raw capture/first-frame SHA256 comparisons, original CSI-06 and CSI-05 control tests, and `atari826-first-animation` artifact upload. Independently triggered CSI-05, CSI-06, clock and lookahead runs also passed at the observed checkpoint; other legacy regressions were still running. Local GIF presentation decoded all 60 frames pixel-exact at nearest-neighbor 2x scale. No main promotion or physical signoff.
