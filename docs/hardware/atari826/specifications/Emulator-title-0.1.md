# CSI-16 — native title and start

2027-01-01 MT. Parent qualified CSI-15 documentation commit
ee5eb7bb6a868a52dcd0cd927a3d4da381d3a308; tested implementation
527dc087b148c6def0a2be50d8a508080483136d. CSI-16 tested implementation pinned at 9d70e2debdfbe13df5b31be398298a755caab819. Library checkpoint retains product planning and cross-project handoff authority.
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

Branch-level functional qualification closed. No main branch promotion, physical silicon/CDC/area/timing/
cost/manufacturing signoff, attract demo, audio, persistent storage
or final cartridge/firmware. Atari 816, FPGA/MiSTer, Tankstick
and other deferred considerations unchanged.

## GitHub Actions verification — 2027-01-01 Mountain Time

Pinned tested implementation [9d70e2debdfbe13df5b31be398298a755caab819](https://github.com/egtschopp/Atari8x6/commit/9d70e2debdfbe13df5b31be398298a755caab819); only documentation changes in this verification record.

[CSI-16 run 53251766699](https://github.com/egtschopp/Atari8x6/actions/runs/53251766699), job 164910446792, checked out exact pinned SHA and completed successfully. Logs independently checked: four nominal 0/7/19/33 ns and seeded 0 ns replays reproduce local metrics above. 630 lit frames, 126,000 lit scanlines, 40,320,000 lit pixels; 635 IRQ entry/RTI/ack events, 630 atomic position commits, 80 CMP-long vector executions (16 unique), five title starts, ten title held-fire samples, five title releases, ten title armed-idle samples, ten complete game-over/restart cycles. No gameplay advance on title or accepted start update. Final current record/lives as CSI-15; normal high score 0100, seeded carry 1000, eight record bytes, 146/148 HUD map byte writes including title. Eight golden SHA256 checks passed, including 120-frame post-title nominal/seeded CSI-15 suffixes and original 121-contact suffix; four nominal captures identical; lockstep host protocol and invalid contacts passed. All service gates intact: CPU 17/22/11 vs 20/25/12; IO 1 tick/4 PHI2; max fetch 557/1143, row refresh gap 4,096,250 ns vs 8 ms; zero underruns or historical misses. Max IRQ handler 463,285 ns floor (+17,571 vs CSI-15), additional guest execution not a service relaxation.

All fifteen triggered workflows and 25 jobs successful:

- Atari 826 CSI-06 guest display initialization: PASS ([run 53251766662](https://github.com/egtschopp/Atari8x6/actions/runs/53251766662)), 1 job.
- Atari 826 CSI-07 guest sprite animation: PASS ([run 53251766654](https://github.com/egtschopp/Atari8x6/actions/runs/53251766654)), 1 job.
- Atari 826 cycle integration clock reference: PASS ([run 53251766696](https://github.com/egtschopp/Atari8x6/actions/runs/53251766696)), 1 job.
- Atari 826 CSI-13 guest score and lives HUD: PASS ([run 53251766638](https://github.com/egtschopp/Atari8x6/actions/runs/53251766638)), 1 job.
- Atari 826 CSI-02 cycle bus equivalence: PASS ([run 53251766646](https://github.com/egtschopp/Atari8x6/actions/runs/53251766646)), 11 jobs.
- Atari 826 CSI-08 VBLANK interrupt animation: PASS ([run 53251766655](https://github.com/egtschopp/Atari8x6/actions/runs/53251766655)), 1 job.
- Atari 826 CSI-15 session high score: PASS ([run 53251766736](https://github.com/egtschopp/Atari8x6/actions/runs/53251766736)), 1 job.
- Atari 826 CSI-12 guest enemies and collisions: PASS ([run 53251766618](https://github.com/egtschopp/Atari8x6/actions/runs/53251766618)), 1 job.
- Atari 826 CSI-09 reusable machine and headless scanout: PASS ([run 53251766700](https://github.com/egtschopp/Atari8x6/actions/runs/53251766700)), 1 job.
- Atari 826 CSI-14 game over and restart: PASS ([run 53251766658](https://github.com/egtschopp/Atari8x6/actions/runs/53251766658)), 1 job.
- RAINBOW graphics lookahead qualification: PASS ([run 53251766665](https://github.com/egtschopp/Atari8x6/actions/runs/53251766665)), 1 job.
- RAINBOW RSG-09 trace replay: PASS ([run 53251766694](https://github.com/egtschopp/Atari8x6/actions/runs/53251766694)), 1 job.
- Atari 826 CSI-16 native title and start: PASS ([run 53251766699](https://github.com/egtschopp/Atari8x6/actions/runs/53251766699)), 1 job.
- Atari 826 CSI-10 native joystick input: PASS ([run 53251766648](https://github.com/egtschopp/Atari8x6/actions/runs/53251766648)), 1 job.
- Atari 826 CSI-11 native projectile: PASS ([run 53251766622](https://github.com/egtschopp/Atari8x6/actions/runs/53251766622)), 1 job.

Regression logs independently inspected: CSI-15/14/13/12/11/10 original phase/golden/CLI replay checks; CSI-09 reusable machine/headless exact scanout and fail-closed API; CSI-08 native IRQ original four phases and golden animation, CSI-06/07 original first-light PPM and two CSI-05 phases; frozen RSG-09 eight mode/lookahead trace replays (56/2034 windows) and matching C counts/sprite prefixes; graphics lookahead Mode 2 100 ns queued same-row reads, mode stress and handoff checks. CSI-02 matrix and integration clock all green. CSI-03 not separately triggered; device code remains unchanged.

[Artifact atari826-title-scanout](https://github.com/egtschopp/Atari8x6/actions/runs/53251766699/artifacts/18445859194), 136,406 bytes, ZIP SHA256 `0512fe83cd04e68ea6c840f34ffd98b6fc0db7fa041769c37d7e132af5022a2d` reported by upload log and artifact metadata, exact tested SHA. Archive not independently downloaded in this verification. New golden hashes phase0.rgb `9ba53a99dfb9250b17482ace025cd3de64657a93cf4a5749d8f05596b4ce9520`, edge.rgb `7d4f6c52c1b5fd86c50ae19fb3e2b72cffa3b5f8fdb9e13e22b891a35fcfeda0`, full headless stream `85435387f553f354d30e63954ae97462feeb9a1a7fca012bc9835955a252c29c`, fixture.bin `fdb19eb433752f6c26a1086e1941eee0bdb9b687eaae2ead992d486554344f90`, contacts.bin `0112eafb67fc0741aa87d3d6cd248a0260dd65dbb6937f6b3b805a13ca120494`; CSI-15 frozen suffix golden checks in script unchanged. No main promotion or physical signoff; CSI-17 unstarted.
