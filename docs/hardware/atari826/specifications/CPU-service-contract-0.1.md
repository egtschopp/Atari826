# Atari 826 CPU service contract 0.1 — proposed engineering gate

2026-12-31, alternate-history 1992 console. Builds on
[RAINBOW baseline 0.1](RAINBOW-baseline-0.1.md) and
[verified Mode 2 timing](../../../qualification/rainbow/README.md).
Candidate 005 remains historical preferred control; Candidate 009
source and strict transaction-equivalence results are preserved.
This contract is a proposed branch-level architecture qualification,
not a change to the physical CPU or product BOM, or a merge to main.

## CPU boundary and clock budget

- 7 MHz nominal 65C816, native 16-bit registers, **8-bit external data bus**;
  one PHI2 cycle = 142.857 ns. A 16-bit CPU operand may need multiple
  byte transfers. RAINBOW controller 20 MHz (50 ns tick), separate domain.
  512 KiB shared, 16-bit FPM bus; CPU byte lanes select correct byte.
- CPU adapter presents a legal synchronous request with stable address,
  R/W, data and nonzero byte lane until grant; one native CPU bus request
  outstanding until its completion. Completion has owner identity and
  data; next CPU cycle resumes only at a legal PHI2 edge with setup/hold
  satisfied. Waits are imposed via a qualified RDY/clock bridge, not
  by assuming every 7 MHz cycle completes in one memory tick.
- WDC W65C816S datasheet, March 13 2024, sections 2.14, 2.22–2.24 and
  7.17, https://www.westerndesigncenter.com/wdc/documentation/w65c816s.pdf
  describes bus width, PHI2 and RDY including write stalls. Later
  datasheet corroborates behavior, **not** 1992 part-speed qualification.
  Period-specific part and electrical timing still must be verified.

## Hard controller-side service envelope (conditional digital bound)

From first sampled valid CPU request exposed to arbiter, inclusive
of contention and normal refresh, grant by 22 ticks = 1.10 us,
registered completion observable by 28 ticks = 1.40 us. Measured at
the controller interface, not at the native CPU pins. Bound assumes
clock continues, reset/init complete, legal held requests, exactly
one nonpreemptive DRAM owner, ordinary Mode 2 FSM timings, periodic
refresh every 160 ticks, no faults or overrun; no additional bus masters
or unbounded bursts. For queued synthetic traffic, the bound applies
to the **visible head**, not time spent in an arbitrary upstream FIFO.

Conservative bound, not the age threshold alone:
| Charge | 20 MHz ticks | ns |
|---|---:|---:|
| CPU age counter saturates after eight denied edges | 8 | 400 |
| Residual other transaction, ordinary handoff and at most one idle page-close tick | 7 | 350 |
| One mandatory refresh plus ordinary handoff | 7 | 350 |
| CPU row-miss read/write service (5) + one observation tick | 6 | 300 |
| Total | 28 | 1400 |

Mode 2 random read/write takes at most 5 ticks, refresh 6 ticks,
same-page read 2 ticks; ordinary handoff one additional tick. Idle row
timeout can delay acceptance at most one tick and closes page. Once
age is saturated, CPU wins over graphics at the next eligible grant:
no further graphics grant can pass it. Urgency cannot interrupt the
current owner or bypass refresh. Refresh has first priority and its
next grant is bounded by existing finite owner/timeout; epoch 160
ticks exceeds worst delay plus service, so at most one intervening
refresh after urgency in this envelope. Count residual as 7 ticks
even if current owner already is refresh; double-count conservatively.
No new priority circuitry required. Verify with serial read/write
and phase sweeps, not a formal proof for unmodeled masters or analog
timing. Actual worst observed may be less.

Proposed CPU-pin integration budget: **12 PHI2 cycles = 1.714 us** from
a qualified native request boundary through legal RDY release; reserve
~314 ns beyond controller bound for crossing, alignment and setup.
This budget is a design requirement, not a measured bridge guarantee.
No promise of zero wait states or twelve-cycle instruction time.
Bridge, CDC, CPU memory writes/order, reset, I/O, MLB/locked cycles
and bus ownership outside shared DRAM require separate qualification.
Do not advertise the pin-level bound as achieved before then.

## Preserve existing performance: replay gate

Archived 005 results use arrivals every 400 ns or 800 ns, not a
7 MHz CPU instruction stream. Preserve observed max envelope rather
than exact baseline-specific completion timestamps:
- every periodic request completes, correct order/data, including
  post-cutoff drain; end-to-end from synthetic arrival **<=1100 ns**
  (400 ns workload, 22 ticks), **<=900 ns** (800 ns, 18 ticks).
  These tighter historical service envelopes are workload qualification
  constraints, not arbitrary-arrival hard guarantees.
- Every deadline due at 57.15 us scanline cutoff must be met; pending
  last requests may legally finish after cutoff within their deadline.
  Each paired line's CPU completion count at cutoff cannot be lower
  than 005. No dropping or ignoring late requests.
- No line loses BG logical prefix or sprite prefix, preserve all
  previous functionality, refresh and cache qualification. Require
  positive aggregate sprite gain across cold/warm matched workloads.
  An individual CPU transaction can be later than 005 within its
  deadline; retain earlier strict-equivalence reports unchanged.
- Fail any configuration with a service, graphics, or historical
  functional regression; screen archived summaries first (cutoff
  only), replay surviving variants with all grant/completion timestamps,
  including drain. Preparation-only is useful as a no-gain control.

CPU service and render deadline are separate requirements. A registered
completion can move within a contractual envelope without changing
software-visible ordering or violating the wait contract; exact timing
of the selected hardware must still be reproduced by the emulator.
Conditional no-external-BOM increase: retain 20 MHz, 7 MHz, 512 KiB,
128 B cache, same controller/silicon cost allowance and $169 target.
Candidate 009 two additional tag/release bits and logic remain subject
to ASIC timing, area, power, yield and historical qualification.
No external memory/chips added; no physical cost sign-off.

## Qualification result

[Controller stress and full-drain reevaluation](../../../../tests/rainbow/cpu-service/RESULTS.md): service envelope passed in tested cases; OPT2/policy3 recommended for continued 826 engineering, subject to pending physical and native CPU bridge gates. Historical 005 remains frozen comparator.
