# Candidate 008 — fetch-engine transition bypass qualification

Verified implementation 4ebc34325a358e7c96f3a181370499dd1f68a8ab. [GitHub Actions run 53026260782](https://github.com/egtschopp/Atari8x6/actions/runs/53026260782).
2026-12-31 Mountain time. All eight paired jobs passed functional checks:
9,440 windows (590 x 2 x 8, including repeated controls and 224 directed
tail/clip windows). Baseline OPT0 reproduces frozen candidate 005 captures
for all historical counters checked. No changes to main.

## Distinct CPU800, two BG layers and 20 distinct sprites (144 windows each)

Layout2 unchanged. 20 MHz, cutoff 1143 clocks (57.15 us); CPU arrival
800 ns. No change to arbitration or DRAM refresh. Each profile is paired
with OPT0. Idle clocks count background active and no graphics, CPU or
refresh request and no bus owner, not an attribution of every pipeline
bubble. Positive idle reduction is not automatically useful sprite time.

| Cache | OPT | BG pairs | BG logical words | Sprite words | BG idle clocks saved (sum / max) | BG pair finish delta (sum clocks, both finished) | CPU later lines | CPU later requests | Job / CSV |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| cold baseline | 0 | 72 | 45423 | 1032 | — | — | — | — | — |
| cold | 1 | 72 | 45423 | 1032 | 0 / 0 | 0 | 0 | 0 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53026260782/job/164191402286) / [CSV](profile-0-1.csv) |
| cold | 2 | 72 | 46413 | 996 | 468 / 8 | 162 | 144 | 3114 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53026260782/job/164191402189) / [CSV](profile-0-2.csv) |
| cold | 4 | 0 | 43551 | 0 | 414 / 15 | 0 | 144 | 3606 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53026260782/job/164191402082) / [CSV](profile-0-4.csv) |
| cold | 7 | 117 | 46458 | 801 | 729 / 14 | -1413 | 144 | 3678 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53026260782/job/164191401908) / [CSV](profile-0-7.csv) |
| warm baseline | 0 | 135 | 46305 | 2277 | — | — | — | — | — |
| warm | 1 | 99 | 46233 | 2133 | 153 / 3 | 432 | 63 | 990 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53026260782/job/164191402203) / [CSV](profile-1-1.csv) |
| warm | 2 | 108 | 46449 | 2358 | 81 / 8 | 1071 | 144 | 2613 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53026260782/job/164191402210) / [CSV](profile-1-2.csv) |
| warm | 4 | 99 | 45990 | 1503 | 207 / 15 | -2484 | 144 | 3093 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53026260782/job/164191402200) / [CSV](profile-1-4.csv) |
| warm | 7 | 144 | 46512 | 2499 | 801 / 17 | 2160 | 144 | 3273 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53026260782/job/164191402276) / [CSV](profile-1-7.csv) |

OPT1 launch, OPT2 first art ahead of map prefetch retirement, OPT4 next
batch first map ahead of final artwork retirement, OPT7 all three.
Positive BG finish delta means earlier; excludes lines where either
profile missed the BG deadline. No distinct full line (all 20 sprites)
passes in any profile.

Warm OPT7 is most promising: 801 fewer measured idle clocks across 144
windows (5.56 clocks/278 ns per line on average, max 17/850 ns; 45 lines
actually have more idle clocks). Total idle 2115 -> 1314. For 135 paired
BG-complete lines, summed finish improvement 2160 clocks, mean 16
clocks/800 ns; max 63 clocks/3.15 us. All 144 BG pairs now complete,
+207 logical BG words, +222 sprite words (+9.75%). Sprite prefix
improved on 72 lines, decreased on 72. CPU peak latency 900 ns and
minimum completions 71 unchanged, but 24 lines have fewer CPU completions
and worse pending age; all 144 have at least one later completion
(3273 individual requests, including missing-at-cutoff). Zero strict
joint gain lines. No deployment recommendation.

Cold OPT7: 729 fewer idle clocks (5.06 per line), +45 BG pairs but
-231 sprite words (-22.38%) and 15 CPU fewer/pending-worse lines.
Cold OPT2 preserves BG pair count and CPU aggregate service but reduces
sprite words and delays 3114 individual CPU completions. Cold OPT1
matches distinct results, but repeat-cpu800 has 78 lines with later CPU
completions; no throughput gain.

CPU400 distinct: zero sprite words in all cases. Warm OPT7 gains 99
BG logical words (37746 -> 37845) and 306 idle clocks, but 8874 later
CPU completions. Cold OPT7 33840 -> 34083 BG words with peak CPU latency
1050 -> 1150 ns and 10125 later CPU completions. Repeated-art cases
still complete 144/144 but some CPU timings regress. All directed
tail/clip cases complete. All functional exact-order assertions pass;
none of the profile/subset strict qualification flags pass.

## Disposition

Keep candidate 005 preferred. Candidate 008 is experimental evidence
that transition overlap can reclaim idle clocks without buying external
memory, but it changes the point at which requests reach the unchanged
arbiter, and therefore CPU service. Extra mux/address/control logic
uses existing early flag, no additional registers or data storage in
sequencer. No physical ASIC synthesis/timing/area/cost proof, no new
external BOM line, $169 target unchanged. Layer launch bypass tested;
true cross-layer and sprite suffix request routing not attempted.
The next incremental option is to separate address preparation from
request admission, or define an explicit CPU service contract before
any arbitration change. No relaxed service criterion silently adopted.
