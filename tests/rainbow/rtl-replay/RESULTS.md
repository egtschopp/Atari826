# RSG-09 request replay — functional qualification 001

2026-12-30 Mountain time. Source commit
`40db7919455670c7f8d44dd2bf7005afa70a7c55`, branch rainbow-lookahead.
[Actions replay run 52903965734](https://github.com/egtschopp/Atari8x6/actions/runs/52903965734)
(job 163785190215) passed all four variants; same-commit
[lookahead/control run 52903965751](https://github.com/egtschopp/Atari8x6/actions/runs/52903965751)
also passed the existing controller, exact C CSV reproduction and prior
lookahead tests. The first attempt stopped on Icarus's trailing-whitespace
EOF status after the A traces; explicit END marker fixed the test-file
parser only. Nothing changed in the trace patterns or RTL.

[summary.csv](summary.csv) is the 84-row aggregate printed by the passing
CI job. Full per-window CSVs and summary in
[artifact 18304188124](https://github.com/egtschopp/Atari8x6/actions/runs/52903965734/artifacts/18304188124)
(SHA-256 digest b61aeea00720f5a3478b0d53a8a76e7d024bd1df23df6050a2ed7b065ff23692,
expires March 2027). Recreate with the runner at the source commit.
Check each selected group's number of requests and sprite prefix against
frozen C output; all matched. 2,072 visible line windows and 18 separate
prefetch windows per variant = 8,288 line tests + 72 prefetch windows.
Independent FPM pin checker active; all accepted data checked in order;
no refresh overrun, queue invariant violation or missed presented eligible
chain. This does not qualify the full pixel/cache pipeline or actual CPU.

## Measured results

Each variant offered exactly 537,168 packed graphics words across the
selected visible windows, of which 130,560 are sprite words. The physical
RTL is used for every miss; hits are a behavioral cache result, no pixel
processing. Counts exclude late drain and prefetch windows.

| Variant | Complete lines / 2072 | Graphics words completed | Sprite words completed | GFX->GFX chains / eligible |
|---|---:|---:|---:|---:|
| Mode 0 queued | 0 | 263902 | 2015 | 0/0 |
| Mode 1 queued | 367 | 364897 | 37589 | 0/0 |
| Mode 2 serial | 192 | 342100 | 26214 | 0/0 |
| Mode 2 queued | 689 | 406596 | 47000 | 57078/57078 |

Within this fixed sample, Mode 2 queue versus same latch with a
response-dependent source completed 79.3% more sprite words; compared
with Mode 1 queued, 25.0% more. Full scanline pass count is 192->689.
This is not a representative game mix or constant FPS, and no extrapolation
beyond the selected traces is warranted. Modes 0/1 use same queued
producer in this experiment, unlike no-lookahead C-model modes 0/1.

| Selected B repeated 1-BG strip/split group (CPU400) | Mode 0 | Mode 1 | Mode 2 serial | Mode 2 queued |
|---|---:|---:|---:|---:|
| 8 x16 | 0/144 | 144/144 | 48/144 | 144/144, 42.40us |
| 16 x16 | 0/144 | 48/144 | 48/144 | 144/144, 50.60us |
| 20 x16 | 0/144 | 48/144 | 48/144 | 144/144, 55.40us |
| 32 x8 | 0/144 | 48/144 | 48/144 | 144/144, 53.10us |

All four Mode 2 queued results **exactly match** the C predicted pass
count, completed words and worst completion time. 20x16: sprite words
6,672->11,520 (+72.7%) vs mode2 serial, slack 1.75us. 32x8:
5,904->9,216 (+56.1%), slack 4.05us. All 143 synthetic CPU requests
complete per line, max completed CPU latency 1.15us for these groups.
1-BG A repeated 8x16 completes 8/8 at 43.60us vs C 42.75us;
Mode 2 serial actual 0/8 vs C 8/8. Its registered latch and dependency
timing are more conservative than the abstract serial model.
Heavier A groups and distinct B 1-BG 20x16 remain 0 pass.

2 repeated BG +20x16 strip/split at CPU400: all four modes 0/144, no
sprite words reached. Mode 0 -> Mode 2 queued total completed prefix
17,856->30,744 (+72.2%), only 66.3% of the required combined graphics
words; even zero-sprite background diagnostic fails 144/144.
Warm cache did not fix it. Distinct 16x16-tile colored prefetch
completed in up to 12us with Mode 2 queued, but no visible-line pass.

At CPU800 sensitivity (not a change to CPU400 requirement), 2 repeated
BG +8x16: actual 57/144 Mode 2 queued vs C 144/144, 4,422/4,608 sprite
words. 20x16: 48/144, 6,723/11,520 words vs C 8,718, worst successful
56.75us. Phase/actual pending timing, registered latch and conservative
dependency/stall rules differ from C; these deltas are not hidden.
Do not compare worst completed finish across unequal pass populations
as a latency speedup; actual 8x16 worst successful 57.15us has no slack.

## Disposition

Use measured replay as an additional qualification layer, not replacement
for historical or previous C model outputs. Continue existing RSG-09
background fetch/cache reuse and descriptor preparation, with integrated
cache tags, miss generator, returned data path, writes/coherency and
actual CPU interface still to qualify. No change to 512 KiB DRAM,
128B candidate cache, 16-bit graphics bus, 57.15us stress deadline,
historical requirements or $169 target. No added external hardware;
the same 19-bit candidate (area/timing/yield unqualified). No product
guarantee of 32 sprites with two backgrounds or 320 sprite pixels in
every scene. Main remains unchanged pending candidate review.
