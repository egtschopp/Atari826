# RSG-09A — Packed-word fetching and page-aware arbitration
2026-12-29 | Alternate-history Atari 1992 | Preliminary host study

## Purpose
Recover throughput without changing the 512 KiB shared DRAM, 16-bit graphics
bus, 128-byte candidate cache, or external chip count. Original AGL-09E
atarigl.c/h included unchanged as control. rsg09a.c is an isolated derivative
of agl_rb_mem_simulate, not a replacement driver or RTL implementation.

## Method
- 16-bit aligned read = four INDEX4 pixels. rsg09_pack reduces adjacent
  immutable same-kind same-word requests to one request; preserves order,
  does not reorder across different words or kinds. This is trace-only:
  the hardware must still extract and deliver every original pixel. It
  models a word latch, not a four-pixel parallel pipe.
- Original arbitration: refresh first, then CPU/GFX round-robin when both
  need external service. Proposed age policy: refresh first, graphics
  first unless the oldest queued CPU request has waited at least the
  selected age or a pending CPU request can continue an open CPU page
  (opportunistic drain capped at 4 consecutive grants). Urgent CPU
  service overrides the drain cap. A 0 age selects original policy.
  Nonpreemptible transaction already in flight and refresh can delay a
  request beyond the age threshold. No guaranteed hard CPU response,
  no starvation guarantee under overload, and no additional CPU-visible
  queue is assumed to fit silicon. Real serial 65C816 wait/bridge TBD.
- 50 ns model tick, guarded random/page/refresh 200/100/200 ns, 1 KiB
  open page, 16-bit bus, cold 64-word unified direct-mapped cache,
  refresh every 8 us, 400/800 ns synthetic CPU request arrivals to a
  separate sequential region, 57.15 us deadline (63.5 us minus 10%).
  Cache hits cost 1 tick and may overlap independent CPU/refresh service.
  No turnaround beyond guarded timing, descriptors assumed resident
  elsewhere, palette/line buffers not charged on this trace, no blitter.
- 16,384 synthetic cases: 1/2 INDEX4 8x8 tile backgrounds, four repeated
  tiles per layer vs all distinct; 8/16/20/32 sprites of width 8/16,
  same four repeated images vs distinct, original row layout vs atlas,
  source rows equal or staggered by floor(i/4), y=0/5/10/15 and
  horizontal scroll=0/1; raw vs packed, CPU period 400/800 ns,
  age=0/400/800/1200 ns. Sprite rows fully visible, no occlusion credit;
  positions/priority/composition not modeled. No claim for 32 slots
  or 320 sprite pixels together, other alignments, games or all scenes.
  Atlas is included solely to reproduce earlier findings; RSG-09B will
  evaluate asset layout independently. Page/random counters count
  starts, potentially one unfinished transaction at cutoff.
- CSV finish_ns=0 for incomplete; do not treat as fast. Deadline_met
  flags success. CPU latency max is completed requests only; inspect
  pending age/count separately. Refresh latency is transaction response,
  not proof of worst physical row age. All numbers model-only.

## Reproduce
With GCC:
```sh
gcc -std=c89 -pedantic -Wall -Wextra -Werror -O2 atarigl.c rsg09a.c test.c -o test_rsg09a
./test_rsg09a
gcc -std=c89 -pedantic -Wall -Wextra -Werror -O1 -fsanitize=undefined -fno-sanitize-recover=all atarigl.c rsg09a.c test.c -o test_ubsan
./test_ubsan
gcc -std=c89 -pedantic -Wall -Wextra -Werror -O2 atarigl.c rsg09a.c qualify.c -o qualify
./qualify > qualification.csv
```
Passed 3,000 randomized packed trace cases (byte/16/32-bit), 2,000
stress profiles (including overload), directed guard/invalid/page/CPU
checks, both strict C89 and UBSan. All 4,096 age=0 control cases compared
every report field exactly against original AGL-09D implementation; all
16,384 cases checked request/bus accounting. No hardware simulation or
silicon timing/cost verification.

## Selected results — worst of 8 sampled scanlines per group, CPU 400 ns
All times microseconds. "Fail" = at least one missed deadline (in these
rows all 8 missed). Cases are not a complete frame or game.

| Workload | Raw/RR | Packed/RR | Packed/age 400ns | Packed/age 800ns |
|---|---:|---:|---:|---:|
| 1 BG + 8x16 repeated, conventional |42.55|35.60|26.40|24.60|
| 2 BG + 16x16 repeated, conventional |Fail|Fail|52.70|49.50|
| 2 BG + 20x16 repeated, atlas, equal rows |Fail|54.80|45.90|44.00|
| 2 BG + 20x16 repeated, atlas, staggered |Fail|Fail|55.90|51.70|
| 2 BG + 32x8 repeated, atlas, staggered |Fail|Fail|52.70|49.50|
| 1 BG + 20x16 distinct, atlas, staggered |Fail|Fail|51.30|46.50|
| 2 BG + 20x16 distinct, atlas, staggered |Fail|Fail|Fail|Fail|

400 ns age selected as initial candidate, not committed register/timing;
all six successful rows complete 143/143 synthetic CPU requests,
max completed CPU latency 800 ns and refresh response <=300 ns.
800 ns threshold trades additional graphics time for worst completed CPU
latency up to 1.2 us in these cases. Longer age not automatically better.
The 2 BG + 20x16 staggered result leaves only 1.25 us within guarded
memory deadline. 2 BG + 20x16 distinct still misses, even at age 1200 ns.
A 320px scene with two layers and 320 sprite candidate pixels needs
960 candidate pixels per line (~16.8M/s within 57.15 us); actual
pipeline, descriptor delivery, line buffer writes/scanout and CPU
latency need integration. No native feature or zero-cost sign-off.

## Next steps
RSG-09B atlas/cache layout, then compact active descriptors, priority/
clipping/occlusion, end-to-end line pipeline and ASIC/zero-BOM gate.
Investigate bounded grants and actual CPU RDY/bridge, pin-level DRAM
waveforms, refresh deadline, page-crossing stalls, frame uploads,
CPU workloads and synthesis. No BOM/retail change.
