# CSI-02 — Atari 826 cycle bus reference, v0.1

Implements CSI-01's Mode 2 memory/CPU bridge in C. Active branch
rainbow-lookahead, Candidate 009 foundation, age 8 / drain limit 4.
No change to the qualified Verilog, BOM, clocks, memory capacity or
graphics scheduling policy. Candidate 009 graphics fetch itself is CSI-04.

## Interfaces

`atari826_bus.h`: caller owns the 262144-word RAM array and the clock.
`a826_bus_step` consumes a CSI-01 event batch, resolved CPU pins and
current graphics request. `a826_bus_eval` exposes pre-edge arbitration,
grant and completion; `a826_bridge_request` exposes the synchronized
request. Graphics clients must hold payload until grant; completion
uses the old owner, and registered done/tag/rdata are separate from
the same-edge retirement used by the CPU bridge. The caller must
decode all 24 address bits before asserting select_ram; helper
`a826_ram_select` accepts 000000–07FFFF only. CPU pins are multiplexed:
bank on PHI2 rise, write byte on first PHI2 fall. No full CPU core.

One old-state snapshot feeds both next-state computations on coincident
edges. A read launches at rise, a write at fall, two request stages
cross into the controller, retirement acknowledges the old CPU owner,
and fall/rise ack/RDY resolution releases the stalled CPU at its next
fall. CPU data output enable is available as a combinational helper.

The DRAM sequencer retains exact states, 2000-tick startup and eight
RAS-only cycles, byte mask, row timeout, fixed refresh epoch and sticky
overrun, owner, age, priority and same-page read-only chaining.
Two-tick page hits and five-tick misses; six-tick refresh. No bypass of
an unchainable priority candidate. Writes update RAM at CAS+1 ns;
read latch sampled at CAS+1 ns and presented internally at CAS+21 ns.
Pending timed effects are applied before the next clock event or
explicit advance; inactive DQ lanes are zero rather than electrical
Z/X. No analog behavior, decay or pin-level delay simulation; do not
use floating DQ or inspect RAM asynchronously as a guest bus access.
RAM contents are initialized by the caller/fixture; reset restores
controller state but does not erase RAM. Common startup reset only;
reset-in-flight recovery and physical CDC remain outside this contract.

## Qualification

C99 strict compile and startup, chain, decode and coincident CDC tests.
Differential harness instruments temporary copies of the original
Mode 2 memory, exact age-8 read/write witness and retire-bridge benches.
Their original assertions and pin checker remain active. Pre-NBA
traces record input pins/graphics request plus 38 memory/arbiter fields
and 15 bridge fields; compare all output fields on every non-reset
sample, including registered data. Replay uses only inputs (not RTL
state or grants for the integrated path); the synthetic 25-tick endpoint
deliberately supplies its mock grant/completion/data as external input.
The C scheduler must match the recorded edge timestamps and group
simultaneous edges. Original memory fixture initializes data by
writes; bridge and witness seed b37d XOR word index. Reset samples
are counted but not compared while RTL initial values may be unknown.
Trace files are temporary, original RTL is untouched.

The original 25-tick request-to-retirement contract and 12 PHI2 ceiling
remain conditional digital requirements; no change to historical
qualification or the $169 console / 512 KiB / $20 integrated allowance.
No claim of full CPU execution, graphics throughput, final raster timing,
physical timing/CDC signoff, historical DRAM supplier or silicon
manufacturing-cost qualification. CSI-03 follows with a CPU microcycle
interface and the existing executable diagnostic, not new workstreams.
