# Atari 826 emulator — cycle-level system integration 0.1

2026-12-31 MT. Engineering branch proposal for incremental C
implementation. Source snapshot 47b6b76e89c4ee0f5402d5aa9ba6a0275c342ba3.
Git main remains the verified migration baseline; this document
selects the later branch-qualified combination for the emulator
without promoting silicon/physical qualification or merging main.

## 1. Single machine, explicit configuration

Only the hypothetical 1992 Atari 826 console is in scope. Retain
[RAINBOW baseline 0.1](RAINBOW-baseline-0.1.md) and its BOM anchor
(Library product BOM baseline rev 64 for migrated requirements,
full BOM authority remains Library). No new design or BOM revision.

| Parameter | Selected value |
|---|---|
| CPU | 65C816, 7 MHz nominal PHI2, 8-bit multiplexed data/bank bus, 24-bit address; native 16-bit registers |
| Shared memory | 512 KiB, 262144 x 16-bit words, 80 ns FPM candidate |
| Memory controller | 20 MHz / 50 ns, Mode 2 |
| CPU priority | age 8 denied sampled edges, opportunistic drain cap 4, refresh first |
| CPU bridge | EARLY_READ=1, retirement adapter, one outstanding byte |
| Graphics fetch | Candidate 009 OPT2 policy 3, layout 2 qualification fixtures |
| Cache | 128-byte data payload with existing tags and miss ledger, retained map subset as qualified |
| Product limits | $169 retail, $20 integrated graphics/POKEY/controller allowance; no external recurring BOM increase |

Do not infer full native capabilities from API support or the
testbed; Lite is not full RAINBOW. RAINBOW register addresses,
overall console ROM/I/O address decode, interrupt routing, video
raster/pixel timing, underflow policy and software-visible cache
coherency need explicit approval/qualification before software
depends on them. No 816 profile, FPGA, MiSTer, Tankstick, KERI
implementation, audio implementation, or other parallel workstream
introduced here. Existing audio/KERI hardware plans not changed.

## 2. Deterministic time and clock domains

Use integer virtual time, one unit = 1/7 picosecond (not a physical
oscillator). This represents both nominal clocks exactly, plus the
picosecond-grid phases and rounded half-period of the existing RTL
qualification fixture. Events jump directly to the next timestamp;
never loop over the time quanta or use wall clock/float to determine
guest progress. 64-bit unsigned timestamp; check addition before
overflow (about 30.5 emulated days from zero, no silent wrap).
A later long-runtime epoch/rebase design is deferred.

| Quantity | Virtual units | Time |
|---|---:|---|
| Controller full / half | 350000 / 175000 | 50 / 25 ns |
| CPU nominal full / half | 1000000 / 500000 | 142.857142... / 71.428571... ns |
| RTL fixture CPU half | 500003 | 71.429 ns |
| RTL fixture initial extra bias | 21 | 3 ps |
| 1143 controller intervals | 400050000 | 57.15 us |

Both clocks start low at t=0. Controller first rising edge at 25 ns.
Nominal CPU first rising edge = configurable phase + 500000 units
(default phase zero). RTL fixture mode uses phase + 21 + 500003
units, only to reproduce existing testbench timestamps; use nominal
mode for the machine. Preserve 0/7/19/33 ns phase sweeps where
applicable, 0/19 ns for integrated program replay; no claim all
async histories qualified. Never derive 7 MHz by rounded integer
division of 20 MHz.

The initial [C clock reference](../../../../src/machine/atari826_clock.h)
returns a **batch** of all coincident CPU/controller faces and an
optional exact deadline. This kernel advances timestamps only; the
dispatcher/device state transitions below are the next implementation
step. Controller falling edges may be used by fixture drivers; the
qualified controller state advances at rising edges. PHI2 edges
continue on stalls, and refresh/video continue independently of RDY.

### Event order (normative for C port)

1. Advance to earliest scheduled time (clock edge, device event,
   fixture/raster deadline); batch simultaneous events.
2. Settle prior committed combinational signals; read one immutable
   pre-edge snapshot. Inputs established earlier than the sampling
   edge are visible. A same-timestamp registered change is not.
3. Evaluate all triggered sequential blocks into next-state
   temporaries, including bridge synchronizers, CPU, DRAM, arbiter,
   graphics admission/cache/fetch. Compute grant, complete_now and
   owner from pre-edge signals/state. The memory effect on a retiring
   transaction and the next admitted transaction use distinct saved
   metadata. Do not call device functions in an order that allows
   another block to observe their newly written state at the same edge.
4. Commit together, settle combinational outputs. Process explicit
   device latency events (if coincident, use their specified ordering;
   reject ambiguous test-only stimulus instead of relying on C call
   order). Host tracing samples named pre/post phases. Raster cutoff
   uses the documented edge convention, never host render time.
5. Advance timestamp; no artificial CPU turnaround tick, no extra
   host scheduling delays, no instantaneous DMA.

Example: coincident controller rising and CPU falling edges:
controller can sample a CPU request already synchronized, but cannot
see a request toggle generated on that same CPU falling edge.
Likewise CPU completion crossing samples the old ack on that edge;
it cannot consume the controller's just-committed acknowledgement.
This is the RTL nonblocking-update convention, not physical CDC/STA
or a metastability model.

## 3. CPU, bus, memory contracts

Separate plain C structs for machine timing, CPU state, CPU bridge,
address decode, memory arbiter/controller plus word storage, graphics
sequencer/cache/admission, and eventually raster/compositor state.
One owning machine struct. Functions for evaluate/commit, not threads
or host-timed components. Do not create a universal machine graph or
duplicate the full RAM for each tick. Test-only trace IDs, snapshots,
counters are host instrumentation, not guest registers or on-chip RAM.
Keep C99 fixed-width integer types for new machine code; retain C89
historical references unchanged.

### Qualification-only decode aperture (not the production map)

For CPU cycles where VDA or VPA is asserted, the initial diagnostic
fixture maps byte addresses 000000h..07FFFFh to the 512 KiB shared
RAM. All 24 address bits must be checked before truncation; addresses
outside are an explicit unsupported host/test result, not mirrored
RAM, open bus, or a definitive production decode. Invalid/internal
cycles select nothing and do not submit requests. The earlier
program at 00:E000 and test data at 02:0000 are fixture placements,
not firmware or guest ABI. Reset vector/ROM, cartridges, I/O, IRQ,
ABORT, BE, MLB, WAI/STP hardware behavior and locked cycles remain
to be integrated; diagnostic entry is explicit, not a claimed boot.

CPU byte address -> word index = addr >> 1 (18 bits after full
decode), lane = addr bit 0 (01 low, 10 high). Graphics addresses are
18-bit word indices, both byte lanes. Use explicit little-endian
masks and shifts, never host pointer casts. One selected CPU byte
request has address, R/W, write byte replicated across word, lane
mask, valid flag, accepted flag. Metadata stable from eligible request
until grant and through required completion; grant exactly once.
A 16-bit CPU operand normally issues two external byte transactions,
not a 16-bit instant access. No direct reads/writes for instruction
fetch, operand, data, or future mapped I/O through host pointers.

### CPU bridge

Port [rb_cpu_bridge.v](../../../../rtl/rainbow/cpu-bridge/rtl/rb_cpu_bridge.v)
and [retirement adapter](../../../../rtl/rainbow/cpu-envelope/rtl/rb_cpu_retire_adapter.v)
as explicit state machines. On PHI2 rise capture bank/address, valid
cycle and R/W; assert RDY low for selected first cycle. Launch reads
on rising via read toggle; launch writes only on first falling after
valid write data. Preserve address/control/read-toggle/write-toggle
and the two controller synchronizer stages, inflight flag, response
byte and ack toggle. XOR source toggles; never trigger duplicate
transactions during RDY wait. CPU falling samples ack first stage;
next rising registers RDY and data if ack matches; CPU retires its
cycle at the legal falling edge. Data OE only in selected high-phase
released read; no drive on writes, invalid or stalled reads.
Do not clock-gate PHI2 on RDY or advance the next instruction while
stalled. CPU core must expose one bus microcycle at a time plus
internal cycles and honor edge waits. Instruction-level shortcut
with charged end-of-instruction cycles is expressly insufficient.

CPU service [contract 0.2 study](CPU-service-contract-0.2-study.md):
from first sampled visible request, grant <=20 controller ticks,
retirement <=25; old registered done observed <=26, not 25.
Native PHI2 service <=12 cycles under defined digital assumptions.
Count all requests and post-cutoff completions, no dropped or
repeated grants. Earlier 28-tick contract and synthetic 400/800 ns
replay envelopes remain historical separate gates.

### Memory controller

Port the exact [Mode 2 arbiter/controller](../../../../rtl/rainbow/dram-handoff/rtl/)
rather than assign fixed delays per request independent of row and
owner. Preserve init: common reset; 2000 controller ticks then eight
RAS-only initialization cycles, CPU held quiescent until init_done.
No invented mid-transaction reset/abort protocol. Periodic refresh
counter starts following initialization, epoch 160 ticks (8 us),
single pending slot/overrun, 512 rows, row revisit <=8 ms. Refresh
pending generation and arbiter old-state sampling stay distinct.
Page maximum age 150 ticks; idle close consumes edge and cannot
permit an invalid grant. Preserve age 8, drain cap 4, candidate
priority independent of ready, never bypass a higher-priority but
unchainable request. Grant one-hot for CPU/graphics/refresh.

| Transaction | Grant -> retire | Next ordinary grant earliest |
|---|---:|---:|
| Same-row read or write | 2 ticks | +3 ticks |
| Row miss read/write | 5 ticks | +6 ticks |
| Refresh | 6 ticks | +7 ticks |
| Eligible same-row read-to-read | 2 ticks | same retirement edge (+2) |

No concurrent writes or extra master. Same-edge chain requires both
reads, nonzero lane mask, page hit, open row age below 150 and actual
highest-priority candidate eligibility. CPU ack samples retirement
and selected live DQ byte (not previous rdata, not new grant's
owner). Graphics sees registered done/completed_owner/rdata at
the following controller edge; metadata must match retiring owner
even if a new grant was accepted at the same edge.

For differential pin-model traces, respect fpm_dram_model.v's
behavioral 1 ns CAS settling before masked write or read-array sample,
20 ns output delay, 50 ns CAS width, RAS/CAS setup and row checks.
An abstract C memory device may stage read/write at those equivalent
events and omit analog pins only when no guest-visible observation
differs. In particular do not expose grant-time data or complete
writes before CAS. CPU writes to graphics cached data are outside
current qualification; do not invent coherent snooping or cache
invalidations. Until coherency/update rules are approved, fixtures
use disjoint writable CPU data and quiescent graphics data updates.

## 4. RAINBOW fetch and raster interface

Use [Candidate 009 source](../../../../rtl/rainbow/bg-admission/rtl/)
with OPT2 isolated first art after map batch, POLICY3 guarded
admission; [retention/cache RTL](../../../../rtl/rainbow/bg-retain/rtl/),
[page layout](../../../../rtl/rainbow/bg-page/rtl/).
Prepared address/valid persists even if physical admission blocked.
Tag only qualified transition; early eligibility requires no visible
CPU request/refresh pending, graphics owner, valid same open page.
Controller independently decides whether chain can occur. Preserve
registered boundary release and tag replacement ordering, existing
ledger and cache limits. Do not add buffering, reorder arbitrary
sprites ahead of background, reroute CPU accesses, or apply
unqualified optimal scheduling based on future requests.

The prior [program integration](CPU-program-integration-0.1.md)
and [results](../../../../tests/rainbow/cpu-program/RESULTS.md) are
qualification fixtures: 1143 memory intervals / 57.15 us from
first sampled edge 0 to cutoff edge 1143, with response credit at
that sampled cutoff as in the existing bench, bus occupancy counted
over [0,1143). Later drain checks data but gives no display credit;
warm map snapshot/restore is test instrumentation ONLY. Fixtures
may align refresh, reload art and pause/restart CPU between windows.
Never copy those fixture behaviors into the continuous machine.

Real raster requires explicit mode descriptor: pixel clock/divider,
total horizontal and vertical counts, active/blank intervals,
line fetch start, display buffer handoff, palette/priority/transparent
index rules, interrupt edge/latching, and defined incomplete-line
behavior. Preserve current 320x200 indexed target, 320x240 timing
target and two-background/sprite requirements from baseline without
inventing counts, pixel clock, IRQ registers or underflow policy.
The 57.15 us window is not a qualified complete scanline or frame
rate. Implement fetch instrumentation first; do not claim 60 Hz
or 20 fully distinct sprites. A continuous-frame milestone must
run clocks, CPU, refresh and graphics without fixture drains, cache
snapshot restores or CPU resets between lines. Real cache retention,
line buffer ownership and coherency qualify before guest-visible
presentation. Host display/pacing reads completed output, never
advances or accelerates the guest.

## 5. Proposed C interfaces and trace

Minimal synchronous machine ownership: machine_init(test profile),
machine_next_event(), machine_run_until(deadline), machine_destroy
(if resources allocated); explicit fixture load and read-only debug
inspection outside guest bus. These are interfaces to implement,
not existing APIs. Clock kernel committed here is intentionally
independent. CPU implementation choice remains deferred until a
cycle/bus suitable and compatible-license core is evaluated, or
incremental native C implementation is selected. Existing diagnostic
subset is a reference workload, not a full core.

Log integer timestamp, event mask, pre/post sample marker, PHI2,
controller edge index, CPU PC/instruction boundary when available,
VDA/VPA/RWB/RDY/address/lanes/write byte/request, ready/candidate/
grant/old owner/retiring owner/new owner, page valid/row/age,
refresh epoch/pending/row, CPU ack/read byte, registered completion
tag/data, prepared/miss/admission/chain, cache hits, render prefix,
line cutoff and error flags. Stable schema to be frozen against
reference traces in CSI-02. Debug counters cannot change timing.
Distinguish first request sample, grant, retire, registered done,
CPU falling release, CPU instruction completion; compare by edge
and transaction identity, not only aggregate latency or wall clock.

## 6. Incremental implementation and acceptance

| Step | Delivery | Gate |
|---|---|---|
| CSI-01 | This definition + integer event-clock reference | 7/20 MHz, phases, coincident batches, cutoff, overflow checks |
| CSI-02 | C Mode 2 DRAM/arbiter and CPU bridge state machine integration | Compare edge/owner/row/grant/retirement/data/RDY traces to RTL; original memory startup, lane, column, refresh, same-edge chain, exact 25-tick witness and 12-clock boundary |
| CSI-03 | CPU microcycle interface and executable diagnostic in C | Match source image, opcode/operand/data bus trace, signatures, instruction progress, bounds, fixture phase and cutoff conventions; full CPU selection/qualification incrementally |
| CSI-04 | C Candidate 009 map/art/cache/admission fetch | Reproduce cold/warm 590-window fixed input profiles and 302-window executable fixture groups with identical RTL inputs/phase; compare per-line prefix and deadlines, not just averages |
| CSI-05 | Continuous scanlines, composition and first visible native frame | Approve timing/map/coherency/line handoff policy before guest exposure; no fixture resets, same guest time, validate data/pixels and service; no hidden host acceleration |

Preserve all original migration, AGL and historical qualification
gates. Specific 009 evidence: fixed-input warm distinct CPU800
2565 vs 2277 words, +12.65%; integrated program comparison 8331 vs
6756 distinct words, +23.31%, 31 prefix-loss and 12 instruction-loss
windows despite aggregate gains; 162462 accesses, observed <=17
grant/<=22 retire ticks/<=11 PHI2 cycles. Do not turn these
observations into guaranteed arbitrary-program performance.
The earlier strict-equivalence results and age-7 rejection remain
in Git. Old Candidate 005 remains frozen comparator; branch
selection follows later CPU-service/retirement/program evidence,
not the initial 009 README's earlier disposition.

No physical silicon, clock-domain MTBF, area, historical part timing,
or manufacturing-cost signoff by software tests. No merge to main
or change to Library authority for other scopes. This step adds
only the C clock kernel and tests; CPU, bridge, memory, graphics and
raster dispatcher are specified, not yet ported.
