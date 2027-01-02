# CSI-10 — native VBLANK joystick and guest-controlled movement

Parent CSI-09 documentation head e3cbfa065236c805fead7bd9c81e431e46f13bcc,
tested 0bc2040a47dbee415f66c6415de058cc2e15531f. Existing Candidate 009
OPT2 policy 3, Mode 2, clocks, CPU PHI2/RDY bridge, refresh, scheduler,
cache, compositor, raster and position submission semantics unchanged.
One planned console controller port only; no new external BOM part,
no new IRQ, bus master, RAM or extra DMA. Five logical sample bits plus
existing local I/O decode; physical pad/synchronizer, area, timing and
cost within the integrated-chip allowance not signed off. Neither
specific physical USB devices nor Atari 816 compatibility qualified.

## Trial guest interface and timing

Extend version-1 CSI boot aperture (not AGL-09B ABI):

| Byte address | Meaning |
|---|---|
| $080130 | RO joystick 0 contacts: active-low up=bit0, down=1, left=2, right=3, fire=4; bits 7:5 zero |
| $080131 | RO high byte zero |
| $080132–133 | RO capability word = 1 |

Guest neutral word $001F; host mask uses pressed-high bits 0..4.
Any write to either word, even zero padding, sets existing sticky
MMIO error, leaves sample unchanged. No read side effects. Reset
sample neutral, independent external held level persists at machine API.
Sample contacts at leading VBLANK (before existing IRQ event/scene
processing); same-edge local read retirement sees new sample, subsequent
reads stable through next leading blank. No input IRQ or edge counting.
Brief presses between samples may be missed, as intended for sampled
digital controls. Opposite contacts both retained by hardware; guest
cancels opposing axes. No electrical/CDC signoff or additional physical
part assumed. Use `a826_machine_joystick(m, pressed)` at host timestamp
batch boundary; rejects values outside 0..31 without altering state or
advancing time. A host change after sampling takes effect next blank.

Guest native 16-bit AND immediate ($29, 3 nominal cycles) added to the
existing diagnostic subset only; N/Z updated, other flags preserved.
Actual guest uses existing IRQ/PHA/RTI, 16-bit LDA through byte MMIO,
stores the sampled word, tests axes by AND/CMP/branches, moves four
pixels per VBLANK, clamps aligned X=0..304 and Y=0..184 for 16x16 ship.
Fire count increments once per sampled held contact (no projectile or
fire IRQ). Guest always stages both X/Y and submits POSITION, even
neutral; this preserves one commit per update. Foreground signature
computation continues independently. CSI-07 commit occurs strictly
at next leading VBLANK; no immediate late-blank latch or host position
writes. Thus visible movement follows input sample by one additional
full raster plus following blank-to-active interval (~20.6 ms nominal),
and host contact arrival may wait almost one more raster. No universal
IRQ/latency guarantee. No floating-point guest timing.

## Running the interactive demonstration

Build `make atari826-headless` and extract the supplied artifact.
`gzip -dc Atari826-CSI10-RAM.bin.gz > 826-joystick.bin`.
`python3 tools/atari826-play.py 826-joystick.bin`.
Thin optional host Python/Tk keyboard window, arrows and space, Esc to
quit; retains C executable as sole emulator. Tk may require python3-tk
on Pop!_OS. 640x400 nearest-neighbor display, focus loss releases all
keys. Host pacing is presentation-only. Default demo bounded to 3600
rasters (about 60 guest seconds) without reset; no claim real-time on
all hosts. No third-party input device mapping. Headless CLI preserves
old usage, adds `RAM_IMAGE FRAME_COUNT CPU_PHASE_NS --joystick`:
one binary pressed-mask byte on stdin per full raster (including
first blank boot frame), one complete raw RGB888 frame on stdout,
flushed for lockstep exchange. EOF or byte >31 fails closed; no
host coordinates/scene mutation. GUI window depends on desktop
Tk/display; protocol, keyboard mask and guest path qualified headless.

## Qualification

Four nominal CPU phases 0/7/19/33 ns, 121 total rasters (one entirely
black + 120 lit), 121 IRQ entries/RTI, 120 position commits per phase;
final IRQ stages next position but next frame not shown. Test sequence
36 up-left (alternating fire), 78 down-right, release, opposite contacts,
left/fire, up/fire, release, down-right, fire. Exercises all four fully
visible boundaries, cancellation, diagonals, held/released fire.
Independent C input and saturated pose oracle checks every lit pixel,
both axes/guest RAM after RTI, actual low/high MMIO retirements,
stack/vector/dummy read counts, foreground signature and state restore.
After each blank sample, invert external contacts until next frame:
latch/actual guest reads remain stable. All captures byte-identical.
Separate CLI protocol test feeds one contact byte and reads one complete
raster in lockstep, compares black boot frame and all 120 lit frames
to oracle capture; validates host keyboard mask and invalid/truncated
input. Original CSI-08/09 controls and all existing historical gates
remain mandatory.

| phase ns | 0 | 7 | 19 | 33 |
|---|---:|---:|---:|---:|
| Foreground iterations | 58371 | 58480 | 58511 | 58594 |
| Worst VBLANK-to-IRQ entry ns | 3346 | 3382 | 3622 | 3665 |
| Worst entry-to-RTI ns (reported floor) | 113000 | 113000 | 113000 | 112000 |
| RAM byte grants/retires each | 3231742 | 3237767 | 3239485 | 3244005 |
| Max RAM grant/retire/PHI2 | 17/22/11 | 17/22/11 | 17/22/11 | 17/22/11 |
| Max MMIO grant->retire/PHI2 | 1/4 | 1/4 | 1/4 | 1/4 |
| Worst line fetch ticks | 541 | 551 | 542 | 530 |
| Refreshes | 252038 | 252038 | 252039 | 252038 |
| Max row gap ns | 4096250 | 4096250 | 4096250 | 4096250 |
| Underruns/skips/discards/historical misses | 0 | 0 | 0 | 0 |

Each phase 7,680,000 lit pixels, 726 stack reads/writes each, 242
vector reads, 121 dummy reads, 121 actual low/high joystick byte
reads each, 21 fire samples, final committed position (304,184),
496/1094 MMIO read/write bytes total (including boot + 121 ISR),
3,840,160 BG and 30,720 sprite words, 1,099,740 graphics grants
(includes next-frame prefetch). IRQ handler is longer than CSI-08
because it interprets inputs; service envelope unchanged, not zero
CPU instruction overhead. Existing service gates <=20 grant, <=25
retire, <=12 PHI2; no new distinct sprite stress claims. Historical
1143-tick deadline and refresh limits preserved.

120 lit RGB888 frames (23,040,000 bytes) SHA256
c54ded42830d762597d90c6724673aac1af845b9fa2236d4627a60224f643f0e.
Full 121-frame scanout 23,232,000 bytes SHA256
d0dc1a690649383eb17e4e52be1bc6c972a11a6aae4325fec89039346b57c78c.
Fixture image SHA256
72d0382bc514edb507c486a597a04f7a2417d71ad454e30aba198e081afa2c26.
Contact sequence SHA256
60fc6cfa7572eefa57661f937103e1446173d66351179295062da795f8048431.
Artifacts contain compressed RAM image and scanout, contact bytes,
guest listing, phase/protocol reports. Local phase and protocol
qualification passed; see verification record.

No main promotion, change to $169 console/$369.95 Home targets,
historical gates or external BOM. Complete CPU, final ROM/cartridge,
audio, physical hardware and other machine profiles deferred.

## GitHub verification record — 2027-01-01 MT

Pinned tested implementation `95f2b82ad32cebba622aaef89d52136103765b9a`. [Actions run 53240536182](https://github.com/egtschopp/Atari8x6/actions/runs/53240536182), job 164874526479, completed successfully. Actual job logs confirm all four phases, all stated IRQ/RTI, CPU service, pixel, refresh and contact oracles, 121-raster CLI lockstep and invalid/truncated contact rejection. Optional Tk viewport smoke test under Xvfb (three rasters) passed; this is not physical joystick or native-speed host qualification. All 11 triggered push workflows green:

- Atari 826 CSI-05 native video first light: PASS
- Atari 826 cycle integration clock reference: PASS
- RAINBOW graphics lookahead qualification: PASS
- Atari 826 CSI-06 guest display initialization: PASS
- Atari 826 CSI-02 cycle bus equivalence: PASS
- Atari 826 CSI-09 reusable machine and headless scanout: PASS
- Atari 826 CSI-07 guest sprite animation: PASS
- Atari 826 CSI-03 diagnostic microcycle equivalence: PASS
- Atari 826 CSI-08 VBLANK interrupt animation: PASS
- Atari 826 CSI-10 native joystick input: PASS
- RAINBOW RSG-09 trace replay: PASS

[Artifact atari826-joystick-scanout](https://github.com/egtschopp/Atari8x6/actions/runs/53240536182/artifacts/18440979818), 74,765 bytes, ZIP SHA256 `4c17605dce00f82ac2f4a9ceb095303bcc9f857c0b5d3d6effd771248810ccd0`. Source/captures pinned separately from this documentation-only record. All branch-level software/RTL regression and service gates remain unchanged; no production signoff or main promotion.
