# CSI-15 — native session high score

2027-01-01 MT. Parent qualified CSI-14 documentation commit
f9f8c68084f01439bd2fa2e18d55c004e9c168c2; tested implementation
b2ac8d47e789941ece22580202404d8aa5283c42. Checkpoint revision 82
remains the last fully qualified checkpoint until Actions verification.

## Guest contract

- The high score is the largest displayed four-digit score achieved
  since guest initialization; a new game clears current score/lives
  and positions exactly as CSI-14 but not the session record.
  Cold guest initialization sets it to 0000; no nonvolatile storage
  or host-maintained score. Current-score modulo-10000 behavior is
  unchanged. A rollover cannot lower the existing high score.
- BG1 row 0, columns 14–17, byte addresses $01201C–$012023, reuse
  existing bank 6 digit descriptors. Only thousands and hundreds
  vary (+100 points per hit), tens and ones remain glyph zero.
  A static HI label is preloaded in row 1 (existing atlas allocation).
  All artwork remains fixture-preloaded, not cartridge/firmware boot.
- Guest code initializes the two variable record words before enable;
  when it publishes a hit, it compares current thousands, then hundreds
  using existing native CMP long and conditional branches. Strictly
  greater publishes both descriptor words, equal or less publishes
  neither. This happens during the same leading blank as score and
  sprite publication, before line-zero prefetch. No extra cache
  coherence, register, latch, interrupt source, opcode or bus master.
- Same 7 MHz 65C816, 20 MHz Mode 2 DRAM, 512 KiB, Candidate 009;
  two backgrounds and four sprite slots, twelve atlas slots per row,
  existing palette and memory map. No new external BOM component,
  no modification to device model, $169 console/$369.95 Home targets.
  No guarantee for arbitrary active-video writes or other sprite loads.

## Local qualification (strict C99)

Independent gameplay and pixel oracle checks all CSI-14 behavior
including two death/restart cycles, held-fire interlock, precise HUD
and coordinate publication, 121 IRQ entries/returns/acks, and the
full 120 lit frames per phase. Normal replay starts at 0000, establishes
0100, retains it across both restarts and equal later scores. Seeded
0900 replay establishes 1000 on carry and retains it after subsequent
lower scores and both restarts; seed is test-only. Exactly eight record
byte writes (four disabled-boot, four new-record) per replay, all during
disabled boot or vertical blank. No record write on restart or tie.
Total HUD byte writes 110 normal, 112 seeded. Record and current
score checked independently after every IRQ and at all visible pixels.

| Phase ns | 0 | 7 | 19 | 33 | seeded 0 |
|---|---:|---:|---:|---:|---:|
| Max line fetch ticks | 557 | 540 | 546 | 550 | 557 |
| Max IRQ handler ns (floor) | 445714 | 441000 | 442285 | 442428 | 445714 |
| Foreground work iterations | 57661 | 57782 | 57809 | 57898 | 57662 |
| Max CPU grant / retire / PHI2 | 17/22/11 | 17/22/11 | 17/22/11 | 17/22/11 | 17/22/11 |

All five phases pass original CPU gates 20/25 memory ticks and 12 PHI2,
matched CPU/IO retirements, 1-tick IO, max 4 IO PHI2, refresh
max 4096250 ns (8 ms limit), zero underruns, skipped/discarded lines,
or fetch-budget misses (1143 ticks). 38,400,000 lit pixels and
120,000 lit scanlines across five replays. Four nominal captures are
byte-identical. Worst measured fetch rises from CSI-14's 550 to 557
ticks (+7, leaves 586 ticks in historical budget); worst handler
unchanged. Same 13,056 sprite words and 3,840,160 background words
per nominal replay; no additional sprite guarantee. Foreground loop
counts vary slightly as expected with the guest workload.
Original CSI-05 byte-exact PPM regression passed at 0/19 ns.
CLI contact/frame protocol passed locally against the identical nominal
capture; frozen golden hashes and historical Actions
regressions are required before closing qualification.

## Status

Local implementation candidate only. GitHub Actions qualification
pending. No main promotion, physical silicon/CDC/area/timing/cost
signoff, persistent storage, audio, attract mode, final cartridge
or firmware work. Atari 816 and FPGA/MiSTer remain deferred.
