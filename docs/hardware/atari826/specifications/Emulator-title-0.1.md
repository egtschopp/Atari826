# CSI-16 — native title and start

2027-01-01 MT. Parent qualified CSI-15 documentation commit
ee5eb7bb6a868a52dcd0cd927a3d4da381d3a308; tested implementation
527dc087b148c6def0a2be50d8a508080483136d. Library checkpoint
revision 83 remains authoritative for product planning and the last
fully qualified cross-project handoff until Actions verification.
Git is sole editable engineering authority.

## Guest contract

- Boot with all four sprite Y coordinates -16, initial score/lives
  and high score as CSI-15. Existing palette and layers retain
  RAINBOW/ATARI 826/FIRST LIGHT lettering. Guest writes PRESS FIRE
  to BG1 row 10 columns 5–9 and 11–14 using bank 8. Existing atlas
  slots 0–7 (GAME OVER) plus four unused slots 8–11 (P/S/F/I),
  total twelve, same allocated storage and palette. No new tiles
  beyond the existing row capacity. Artwork fixture preloaded.
- Guest MODE=3 awaits a released fire sample, MODE=4 awaits a
  subsequent press. No movement, firing, enemy patrol, damage,
  scoring or gameplay advancement while on title. No additional
  joystick edge register or interrupt. Directions ignored on title
  and start update. Existing foreground diagnostic work continues.
- Accept press in armed mode: stage initial ship/enemy coordinates
  (bolt hidden) and set MODE=0; not a restart, no restart increment,
  no reset of score/high score. Existing leading VBLANK position
  commit publishes coordinates at next blank. Same IRQ clears the
  nine prompt descriptors before line-zero prefetch, then gameplay
  updates use the next sampled contacts. No host gameplay injection.
- Existing HUD_DEAD word $020032: 0 no prompt, 1 game-over visible,
  2 title visible. Existing MODE word $02002E extended by two
  software-only values. CSI-14/15 death, restart and high-score
  publication unchanged. No title return on death or timed demo
  attract loop, no persistent score or final firmware/cartridge.
- Same 7 MHz native 65C816 subset, 20 MHz Mode 2 DRAM, 512 KiB
  shared RAM, Candidate 009 and CPU bridge, two backgrounds,
  four sprite slots, twelve atlas slots per row, existing palette.
  No device-model, opcode, register, clock, RAM, IRQ, bus master
  or external BOM component changes. $169 console/$369.95 Home
  targets unchanged. No arbitrary active-video guarantee.

## Local qualification (strict C99)

Six fixed title contacts: held fire + direction for two samples,
release + direction, two armed direction-only samples, then press
+ direction. No movement/fire on start, one title acceptance, no
game restart increment. Independent oracle checks every guest
state, HUD descriptor, and actual pixel, all existing gameplay and
service invariants. 126 lit frames per replay, 127 IRQ entry/RTI/ack
events, 126 atomic position commits, two complete game-over/restart
cycles; record retained, final score 0100/two lives. 146 normal /
148 seeded HUD byte writes (36 extra title show/clear writes).
All writes during disabled boot or VBLANK. Four nominal phases
and seeded score 0900-to-1000 carry run; all 40,320,000 lit pixels,
126,000 active lit scanlines. Four nominal full captures identical.

Most importantly, removing six title rasters yields the exact frozen
CSI-15 120-frame nominal and seeded captures (SHA256
84ad7cbd8ece3d50c6bab058638e93a5b77401eb7902d8ac19c2d9e12b63bd17
and 52ea818f10bf273e0febc94ec3f75b3b3dfee083fe66322bd1515e49ad426cc9).
The 121-contact suffix also matches the CSI-15 golden hash. Prior
guest generators retain default behavior (new optional title flag).

| Phase ns | 0 | 7 | 19 | 33 | seeded 0 |
|---|---:|---:|---:|---:|---:|
| Max line fetch ticks | 557 | 556 | 535 | 534 | 541 |
| Max IRQ handler ns (floor) | 463285 | 461285 | 461428 | 460714 | 463285 |
| Foreground work iterations | 60476 | 60600 | 60628 | 60718 | 60473 |
| Max CPU grant/retire/PHI2 | 17/22/11 | 17/22/11 | 17/22/11 | 17/22/11 | 17/22/11 |

All five pass original 20/25 memory tick and 12 PHI2 gates;
matched CPU/IO retirements, IO 1 tick / 4 PHI2 max, max refresh
gap 4,096,250 ns vs 8 ms. Zero underruns, skipped/discarded lines
or historical fetch-budget misses; worst 557 vs 1143 unchanged,
586 ticks margin. Worst IRQ handler increased 17,571 ns floor
vs CSI-15 (guest branching and title clearing, not CPU service
relaxation). Nominal replay has same 13,056 sprite words and
4,032,160 background words (+192,000 for six title rasters).
No new distinct-sprite guarantee. Original CSI-05 exact first-light
PPM at 0/19 ns passes. Actual headless lockstep and input errors pass.
New golden hashes and CSI-15 suffix checks in run_csi16.sh.

## Status

Candidate passes local replays only; GitHub Actions qualification
pending. No main branch promotion, physical silicon/CDC/area/timing/
cost/manufacturing signoff, attract demo, audio, persistent storage
or final cartridge/firmware. Atari 816, FPGA/MiSTer, Tankstick
and other deferred considerations unchanged.
