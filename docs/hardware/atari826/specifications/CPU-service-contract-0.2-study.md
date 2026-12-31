# CPU service contract 0.2 candidate — Mode 2 retirement boundary

2026-12-31. Scope: unchanged RAINBOW Lite Mode 2, Candidate 009 OPT2
policy 3, no external BOM changes. Preserve the 0.1 contract and
all prior qualification results. The distinction here is a new
completion observation endpoint, not a retroactive reinterpretation
of registered-done latency.

## Conditional digital bound

Let edge 0 be the first edge sampling a held, legal CPU request.
All time is in 20 MHz clocks. CPU age saturates at A (8 by default);
no newly granted graphics transaction can pass the CPU at or after
edge A, except mandatory refresh, because priority is refresh,
urgent CPU, then other eligibility. At most one nonpreemptive owner.
CPU grant to DRAM retirement is at most 5 edges. The arbiter and
controller use complete_now for Mode 2 retirement: same-edge chain
only when both transactions are reads in the same open row. When
there is no chain, the next grant is one edge after retirement.

After urgency, consider the owner present and its last acceptance:
- A non-refresh grant before urgency is no later than A-1. A row miss
  retires by A+4; the next grant is by A+5. This is also a bound for
  a prior CPU owner for a queued visible head.
- Idle-page timeout cannot add a tick to that worst-case row miss:
  the row-age counter was reset on activation only two edges before
  retirement. For a same-page grant or same-edge chain, retirement
  costs 2 edges; an additional idle close tick still fits A+5.
  A previously idle expired row closes in one tick, not a second
  transaction. A zero-lane NOOP (if any) is shorter.
- A refresh already in flight at urgency, even if granted at A-1,
  retires by A+5 and permits next grant by A+6; no second refresh
  can arrive in the remaining interval. If refresh is pending after
  non-refresh residual, it is accepted by A+5, retires six edges
  later (A+11), then CPU grant by A+12. Once the old refresh starts,
  the pending flag clears; the next epoch is 160 ticks away from
  request generation. Generation-to-acceptance delay is bounded by
  one in-flight access and idle close (no refresh overrun), hence
  two refreshes cannot occur in this short interval.

Therefore grant <= A+12 = 20, retirement <= A+17 = 25, and
registered done observable at a rising edge <= A+18 = 26.
These bounds assume stable legal requests, reset/init complete,
Mode 2, one owner, no faults/refresh overrun, no clock pauses or
new masters, unchanged refresh cadence. Age counted from first
sampled request, not upstream FIFO. The proof is a case split on
the exact RTL state machine; directed witness makes equality
reachable for both CPU reads and writes. Not formal physical timing
or a proof of unspecified traffic protocols.

Existing registered-done bridge observes at edge 26, so a **25-tick
registered-done guarantee is false** at A=8. A=7 would make that
endpoint 25, but changes arbitration timing; qualify only as a
test-only parameter variant against frozen Candidate 009.

## Capture on retirement instead

The bridge already has a response register. Feed its CPU completion
from complete_now && owner[0], rather than done && completed_owner[0].
Capture the addressed byte from the same live DRAM dq input used by
the memory controller on CAS_ACTIVE retirement. For writes the
returned byte is ignored. Do not capture delayed rdata early or use
the new grant as the retiring owner. This moves the acknowledgement
one tick earlier without changing any request priority, DRAM
sequence, clock or graphics eligibility. Existing registered-done
consumer remains intact for graphics. The adapter is combinational,
no state/FIFO/cache added. Physical data fanout, pin timing and
additional routing remain to be qualified.

At the 25-tick boundary, write acknowledgement deadline from first
rising PHI2 is 71.429 + 150 + 1250 = 1471.429 ns, before the
11th falling PHI2 at 1500 ns (28.571 ns ideal margin). Early reads
launch at rising PHI2 and have more margin. This assumes the
two-stage request crossing and half-cycle response synchronizer
settle in their planned cycles; metastability may extend latency.
Treat 12-cycle guarantee as conditional digital, not electrical.

Test against real Mode 2 and a synthetic endpoint exactly at 25
ticks. Preserve Candidate 009 replay with same inputs; earlier
CPU acknowledgement can change future real CPU arrivals, so no
claim of identical graphics metrics for all possible live CPU
programs. No modification of the production arbiter in this study.
