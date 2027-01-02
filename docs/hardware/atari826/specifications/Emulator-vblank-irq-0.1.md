# CSI-08 — native vertical blank interrupts

Parent CSI-07 qualification record: 3b3470da40c1def69977bcb047b570d116c99a2d.
Working branch rainbow-lookahead only. Candidate 009 OPT2 policy 3, Mode 2,
existing eight-tick urgency, CPU PHI2/RDY bridge, clocks, fetch/cache/admission,
raster and composition are unchanged. Retain all historical qualification
gates (including 25-tick CPU retirement and 12 PHI2 budgets and 1143-tick
historical scanline stress envelope). No new external BOM component;
internal logic, area, pin timing/CDC and cost are not physically qualified.

## Provisional guest interface

Add to CSI-06/07 version-1 boot aperture, not to AGL-09B reference ABI.

| Byte address | Meaning |
|---|---|
| $08012A–12B | IRQ mask, bit 0 enables VBLANK, reset 0 |
| $08012C–12D | Sticky pending, bit 0, write-one-to-clear, reset 0 |
| $08012E–12F | Read-only capability word = 1 |

High bytes read zero; zero padding accepted for writable words; invalid
reserved bits rejected. Leading VBLANK (y=200, tick=0) sets pending even
while masked or display disabled, independent of scene latching. Events
coalesce while pending. Logical IRQ asserted when mask AND pending,
corresponding to active-low IRQB. Acknowledge clears pending, not mask;
same-edge event dominates acknowledge. Mask/ack independent of pending
scene and live locks. Two logical bits plus gating/control; instrumentation
counters are not proposed hardware. No new bus master or memory structure.

Native CPU subset samples logical IRQ with old-state PHI2 falling event;
complete current instruction including any RDY stall before taking an
unmasked interrupt. Entry uses eight nominal microcycles: dummy read at
PBR:PC, internal, push PBR/PCH/PCL/P through the existing byte bus, set I,
clear D, set PBR=0, read vector $00FFEE/$00FFEF. RTI uses seven: opcode,
two internal, pull P/PCL/PCH/PBR. PHA/PLA preserve A; TCS, CLI/SEI,
binary immediate ADC and conditional branches support the guest.
Directed tests include exact nominal cycle counts, stack bytes, masked
and held-level re-entry, no nesting with I set and RDY stalls.
Architectural reference: WDC W65C816S datasheet, section 2.18 and
instruction/bus timing tables 5-3, 5-7, 22a/b/c/g
(https://www.westerndesigncenter.com/wdc/documentation/w65c816s.pdf).
This is a native bank-0 diagnostic subset, not complete 65C816
emulation, emulation-mode IRQ/NMI, VPB pin, silicon IRQ setup/hold or
exact CLI recognition-quirk qualification.

## Executable qualification

Run `sh tests/machine/run_csi08.sh` (strict C99). Guest image is 797 code
bytes plus 2 IRQ vector bytes. Host loads only guest bytes/vector and
original artwork. Shared boot generator preserves prior CSI-06 and
CSI-07 byte images. Guest initializes stack, acknowledges stale pending,
enables mask, CLI, then performs a RAM read/write signature computation
and increments a verified RAM counter. ISR acknowledges, checks VBLANK
status once, updates sprite coordinates in native integer arithmetic,
submits POSITION and returns. 60th IRQ masks source. No polling or host
coordinate injection. 59 position commits and 60 lit frames match CSI-07
exactly. The final masked leading blank supplies event 61. Tests verify
resume PC/A/S/PBR/P, exact actual stack/vector/dummy RAM retirements,
foreground count, both signatures, all request accounting, refresh,
independent source-art pixel oracle, no skipped/discarded/underrun lines.
One initial blank frame. CSI-07, CSI-06 and CSI-05 controls remain required.

| CPU phase ns | 0 | 7 | 19 | 33 |
|---|---:|---:|---:|---:|
| IRQ entries / RTI / acknowledgements | 60/60/60 | 60/60/60 | 60/60/60 | 60/60/60 |
| Foreground iterations | 29486 | 29543 | 29556 | 29593 |
| Max edge-to-entry ns (observed) | 3603 | 3010 | 3508 | 3636 |
| Max entry-to-RTI ns (observed) | 85857 | 86285 | 86000 | 86142 |
| MMIO read bytes | 130 | 130 | 130 | 130 |
| MMIO write bytes | 602 | 602 | 602 | 602 |
| RAM grants and retirements each | 1630105 | 1633240 | 1633958 | 1636033 |
| Max RAM grant/retire ticks | 17/22 | 17/22 | 17/22 | 17/22 |
| Max RAM PHI2 / MMIO PHI2 | 11/4 | 11/4 | 11/4 | 11/4 |
| Max MMIO grant-to-retire ticks | 1 | 1 | 1 | 1 |
| Longest fetch ticks | 541 | 541 | 547 | 556 |
| Refreshes | 127064 | 127064 | 127064 | 127065 |
| Max row gap ns | 4096250 | 4096250 | 4096250 | 4096250 |
| Misses/underruns/skips/discards | 0 | 0 | 0 | 0 |

Each phase: 360 stack writes and 360 pulls, 120 vector reads, 60 dummy
reads, 3,840,000 lit pixels checked, 12,000 lit scanlines, 1,920,160 BG
words, 15,360 sprite words, 549,900 physical graphics grants including
next-frame prefetch. Phase 0 polling control reads 320,056 MMIO bytes;
IRQ fixture reads 130 (99.96% reduction). Foreground iteration count
is useful executed test work, not a matched benchmark speedup ratio.
IRQ latencies are observed workload-specific, not a universal guarantee.

All four captures byte-identical to CSI-07 raw RGB888 (320x200, 60 frames,
11,520,000 bytes), SHA256
5b9b411cbfdd20a4f0a36eaebb97e7dbbd41600c2b0aa12d04229dee107ba78e.
Artifact includes compressed capture, directed test and per-phase reports,
guest listing. Local qualification passed; GitHub Actions verification
record to follow. No main promotion. CSI-09 remains deferred until this
checkpoint is verified.
