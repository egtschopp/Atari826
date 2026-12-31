# Candidate 009 — separate graphics preparation/admission qualification

2026-12-31 Mountain time. RTL implementation 708f6e1c2a9fdf817942e8babf8f1591c28f1049.
[Initial Actions run 53027530924](https://github.com/egtschopp/Atari8x6/actions/runs/53027530924) (12 jobs).
[Isolated map-to-art follow-up 53027826982](https://github.com/egtschopp/Atari8x6/actions/runs/53027826982) (6 jobs; matrix-only commit 012798619125015a73092d3e7f03c1c24e4207ab).
All 18 jobs passed functional checks: 21,240 workload windows (590 x 2 x 18,
including repeated controls and 504 directed tail/clip windows).
Historical candidate 005 counters reproduced; unguarded OPT7 policy0
reproduces Candidate 008 including CPU timing regression counts.
All previous qualification requirements preserved, main unchanged.

## CPU800 distinct two backgrounds, 20 distinct 16px sprites (144 windows/profile)

Preferred layout2 cold baseline 72 complete BG pairs, 45423 BG words,
1032 sprite words; warm baseline 135 pairs, 46305 BG words, 2277 sprite
words. Warm total idle 2115 clocks; cold 954. Each row paired against
candidate 005. Positive idle delta means fewer idle bus clocks;
BG-idle is no eligible gfx/CPU/refresh request and no assigned bus
owner with BG active; it is not necessarily a lack of prepared demand.
All distinct full lines still miss the complete 20-sprite deadline.

| Cache | OPT | Policy | BG pairs | Sprite words | BG-idle saved | Total idle saved | CPU later lines | CPU later requests | CPU fewer lines | Early grants | Job / CSV |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| cold | 2 | 1 | 72 | 1032 | -153 | -153 | 72 | 1233 | 27 | 252 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53027530924/job/164195639350) / [CSV](profile-0-2-1.csv) |
| cold | 2 | 2 | 72 | 1032 | -45 | -45 | 45 | 855 | 0 | 225 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53027826982/job/164196607186) / [CSV](profile-0-2-2.csv) |
| cold | 2 | 3 | 72 | 1032 | -45 | -45 | 45 | 855 | 0 | 225 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53027826982/job/164196607020) / [CSV](profile-0-2-3.csv) |
| cold | 2 | 4 | 72 | 1032 | 0 | 0 | 0 | 0 | 0 | 0 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53027826982/job/164196607216) / [CSV](profile-0-2-4.csv) |
| cold | 7 | 0 | 117 | 801 | 729 | 729 | 144 | 3678 | 15 | 2034 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53027530924/job/164195639287) / [CSV](profile-0-7-0.csv) |
| cold | 7 | 1 | 27 | 387 | 774 | 774 | 117 | 2490 | 27 | 765 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53027530924/job/164195639447) / [CSV](profile-0-7-1.csv) |
| cold | 7 | 2 | 27 | 387 | 585 | 585 | 90 | 1815 | 0 | 630 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53027530924/job/164195639031) / [CSV](profile-0-7-2.csv) |
| cold | 7 | 3 | 27 | 387 | 585 | 585 | 90 | 1815 | 0 | 630 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53027530924/job/164195639486) / [CSV](profile-0-7-3.csv) |
| cold | 7 | 4 | 72 | 1032 | 0 | 0 | 0 | 0 | 0 | 0 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53027530924/job/164195639304) / [CSV](profile-0-7-4.csv) |
| warm | 2 | 1 | 135 | 2565 | -189 | -225 | 45 | 903 | 0 | 297 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53027530924/job/164195639436) / [CSV](profile-1-2-1.csv) |
| warm | 2 | 2 | 135 | 2565 | -189 | -225 | 45 | 903 | 0 | 297 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53027826982/job/164196607301) / [CSV](profile-1-2-2.csv) |
| warm | 2 | 3 | 135 | 2565 | -189 | -225 | 45 | 903 | 0 | 297 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53027826982/job/164196607269) / [CSV](profile-1-2-3.csv) |
| warm | 2 | 4 | 135 | 2277 | 0 | 0 | 0 | 0 | 0 | 0 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53027826982/job/164196607182) / [CSV](profile-1-2-4.csv) |
| warm | 7 | 0 | 144 | 2499 | 801 | 801 | 144 | 3273 | 24 | 1773 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53027530924/job/164195639512) / [CSV](profile-1-7-0.csv) |
| warm | 7 | 1 | 126 | 1848 | 864 | 828 | 144 | 3144 | 60 | 828 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53027530924/job/164195639455) / [CSV](profile-1-7-1.csv) |
| warm | 7 | 2 | 126 | 2064 | 702 | 666 | 117 | 2361 | 24 | 666 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53027530924/job/164195639299) / [CSV](profile-1-7-2.csv) |
| warm | 7 | 3 | 126 | 2064 | 702 | 666 | 117 | 2361 | 24 | 666 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53027530924/job/164195639266) / [CSV](profile-1-7-3.csv) |
| warm | 7 | 4 | 99 | 2133 | 153 | 153 | 63 | 990 | 0 | 0 | [job](https://github.com/egtschopp/Atari8x6/actions/runs/53027530924/job/164195639202) / [CSV](profile-1-7-4.csv) |

## Findings

* Combined OPT7 policy1 (warm) reduces total idle by 828 clocks versus
  801 in unguarded 008; BG idle reduction 864, but sprite words 1848
  and BG pairs 126, with 60 fewer-CPU-completion windows. Policies 2/3
  save 666 actual idle clocks (83.15% of 008's 801; 702 BG-idle)
  but fetch only 2064 sprite words and complete 126 BG pairs, 24 CPU
  fewer/pending-worse lines and 117 later-CPU lines. Preparation-only
  combined policy4 saves 153 clocks, but warm cache hit progression
  still changes timing: 99 BG pairs, 2133 sprite words, 63 later-CPU
  lines. Cold combined policy4 matches measured baseline service and
  throughput; no gain.
* Best raw guarded sprite throughput: isolated OPT2 policies 1/2/3,
  warm CPU800. 2565 sprite words vs 2277 (+288, +12.65%);
  135/144 BG pairs unchanged, +27 logical BG words, no per-line BG
  or sprite prefix loss; 36 lines gain sprite words. With both BG
  pairs finished in 135 lines, 1368 clocks faster in sum (10.13
  clocks/507 ns per line). Maximum CPU latency 900 ns, minimum
  completions 71, and pending age unchanged, no line with fewer CPU
  completions, but 45 lines have later CPU transactions (903 total);
  repeated warm CPU800 also 15 later-CPU lines. 1062 prepared misses,
  297 early grants, and 1710/2475 blocked ticks for policies 1/2,3.
  Total bus idle **increased** by 225 clocks; BG idle increased by
  189 clocks. Gain is not a retained portion of 008 idle reduction.
  Cold OPT2 policy1 preserves aggregate sprite and BG pair counts
  but loses BG prefix on 27 lines and has 27 fewer CPU completion
  lines. Cold OPT2 policies2/3 retain sprite and BG pair counts and
  no fewer CPU completions, but 45 later CPU lines. No strict joint
  gain lines for any profile.
* Isolated OPT2 policy4 (both cache conditions, all workloads) matches
  the baseline BG/sprite counts, idle counts, CPU counts/max/pending
  and no later CPU completion; zero early physical grants. It prepares
  1062 warm/1440 cold misses for distinct CPU800 but recovers **zero**
  clocks or sprite words. This is a successful service-preserving
  separation, not a qualified throughput gain. CPU400 distinct no
  sprites anywhere; all guarded isolated profiles match baseline counts
  and no later CPU completions.
* No strict performance qualification flag passes, even for an
  individual subset. The gate checks no BG/sprite prefix reduction
  and no later individual CPU completion, not just aggregate service.
  Earlier individual completions are allowed. No claim of exact
  equality of all absolute CPU timestamps where only no-later is measured.

## Disposition

Candidate 005 remains preferred. Candidate 009 preserved as functional
research. One existing address latch, two extra internal tag/release
bits and new eligibility logic; no extra address buffer, cache RAM or
external BOM line. ASIC area, timing and actual cost unqualified;
$169 target unchanged. Existing arbiter/controller unchanged. No
prediction of future CPU arrivals, no new CPU service contract or
silently relaxed qualification. No merge to main. The best isolated
guarded variant is worth revisiting only with an explicit, agreed CPU
service contract (e.g. per-transaction deadline/latency rather than
baseline-specific timestamps) or an approach that reduces physical
memory traffic without accelerating contending requests. Keep emulator
focus and scope unchanged.
