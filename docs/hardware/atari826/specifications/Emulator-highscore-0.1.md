# CSI-15 — native session high score

2027-01-01 MT. Parent qualified CSI-14 documentation commit
f9f8c68084f01439bd2fa2e18d55c004e9c168c2; tested implementation
b2ac8d47e789941ece22580202404d8aa5283c42. CSI-15 implementation pinned at 527dc087b148c6def0a2be50d8a508080483136d.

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
capture. Frozen golden hashes and historical Actions regressions now pass (see verification record below).

## Status

Branch-level functional qualification closed. No main promotion, physical silicon/CDC/area/timing/cost
signoff, persistent storage, audio, attract mode, final cartridge
or firmware work. Atari 816 and FPGA/MiSTer remain deferred.

## GitHub Actions verification — 2027-01-01 Mountain Time

Pinned tested implementation [527dc087b148c6def0a2be50d8a508080483136d](https://github.com/egtschopp/Atari8x6/commit/527dc087b148c6def0a2be50d8a508080483136d); no implementation changes in this verification record.

[CSI-15 run 53249973493](https://github.com/egtschopp/Atari8x6/actions/runs/53249973493), job 164904751441, checked out the exact pinned SHA and completed successfully. Logs independently checked: all four nominal 0/7/19/33 ns and seeded 0 ns replays reproduce the local metrics in the table above; 600 lit frames, 120,000 lit scanlines, 38,400,000 lit pixels, 605 IRQ entry/RTI/ack events, 600 atomic position commits, 80 CMP-long vector executions (16 unique), ten game-over/restart cycles, 60 held-fire dead updates, ten releases and 20 armed idle updates. Normal high score 0100, seeded carry 1000, final current score 0100/two lives in each replay. Eight record-byte writes per replay, 110/112 total HUD bytes. All five golden SHA256 checks and lockstep CLI/invalid contacts passed. CPU max 17/22/11 (gates 20/25/12), IO 1/4, fetch max 557/1143 ticks, refresh gap 4,096,250 ns (8 ms limit), max IRQ handler 445,714 ns floor. Zero underruns or historical misses. No claim of more sprite throughput or arbitrary active-video safety.

All thirteen triggered workflows and 23 jobs successful:

- RAINBOW RSG-09 trace replay: PASS ([run 53249973621](https://github.com/egtschopp/Atari8x6/actions/runs/53249973621)), 1 job.
- RAINBOW graphics lookahead qualification: PASS ([run 53249973386](https://github.com/egtschopp/Atari8x6/actions/runs/53249973386)), 1 job.
- Atari 826 CSI-07 guest sprite animation: PASS ([run 53249973422](https://github.com/egtschopp/Atari8x6/actions/runs/53249973422)), 1 job.
- Atari 826 CSI-11 native projectile: PASS ([run 53249973384](https://github.com/egtschopp/Atari8x6/actions/runs/53249973384)), 1 job.
- Atari 826 CSI-09 reusable machine and headless scanout: PASS ([run 53249973425](https://github.com/egtschopp/Atari8x6/actions/runs/53249973425)), 1 job.
- Atari 826 CSI-13 guest score and lives HUD: PASS ([run 53249973429](https://github.com/egtschopp/Atari8x6/actions/runs/53249973429)), 1 job.
- Atari 826 CSI-10 native joystick input: PASS ([run 53249973436](https://github.com/egtschopp/Atari8x6/actions/runs/53249973436)), 1 job.
- Atari 826 CSI-12 guest enemies and collisions: PASS ([run 53249973449](https://github.com/egtschopp/Atari8x6/actions/runs/53249973449)), 1 job.
- Atari 826 CSI-15 session high score: PASS ([run 53249973493](https://github.com/egtschopp/Atari8x6/actions/runs/53249973493)), 1 job.
- Atari 826 CSI-14 game over and restart: PASS ([run 53249973393](https://github.com/egtschopp/Atari8x6/actions/runs/53249973393)), 1 job.
- Atari 826 CSI-02 cycle bus equivalence: PASS ([run 53249973385](https://github.com/egtschopp/Atari8x6/actions/runs/53249973385)), 11 jobs.
- Atari 826 cycle integration clock reference: PASS ([run 53249973464](https://github.com/egtschopp/Atari8x6/actions/runs/53249973464)), 1 job.
- Atari 826 CSI-06 guest display initialization: PASS ([run 53249973474](https://github.com/egtschopp/Atari8x6/actions/runs/53249973474)), 1 job.

Independent regression-log inspection: CSI-14/13/12/11/10 original phase replay and golden checks, CSI-06/07 original first-light PPM and both CSI-05 phases (also exact supplementary local control), RSG-09 eight frozen mode/lookahead trace replays (56/2034 windows) and matching C counts/sprite prefixes, lookahead 100 ns queued same-row Mode 2 spacing, mode stress and handoff tests. CSI-02 matrix and cycle clock jobs green. CSI-03/08 not independently triggered, relevant device code untouched. 

[Artifact atari826-highscore-scanout](https://github.com/egtschopp/Atari8x6/actions/runs/53249973493/artifacts/18447030223), 120,415 bytes, ZIP SHA256 `022fdc6202bb009d9d6adba547ccad2016183be2c14815006d5508c91c1373ce` reported by upload log and artifact metadata, exact tested SHA. Archive not independently downloaded in this verification. Five golden checks verified in run; phase0.rgb `84ad7cbd8ece3d50c6bab058638e93a5b77401eb7902d8ac19c2d9e12b63bd17`, edge.rgb `52ea818f10bf273e0febc94ec3f75b3b3dfee083fe66322bd1515e49ad426cc9`, full headless stream `8e026e0a57d8ce1456136d775f65e8944f23733214de46bbad7d1da305ca2634`, fixture.bin `6562dd0c38f9db16120ef21324549c8c5ba332d2010c5bb5abea4fb77ec0a336`, contacts.bin `52a56054a133d5ed2b3ff618e8f3a5438dd15ba7dc7f7594ea6a3d4e4e8e800b`. Session record only; no persistent storage or hardware/BOM change; CSI-16 unstarted.
