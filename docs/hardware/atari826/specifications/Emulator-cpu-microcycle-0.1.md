# CSI-03 — Atari 826 diagnostic CPU microcycle interface, v0.1

Active RAINBOW-first branch. CSI-01 integer clock and CSI-02 digital
Mode 2 controller, arbitration and early-read CPU bridge are unchanged.
The qualification CPU is a small native-mode 65C816 diagnostic subset,
not a general emulator, reset/vector sequence or licensed full CPU core.

## Execution and bus

The existing program.asm and make_program.py provide the 34-byte
program at 00:E000; the initial architectural state intentionally
matches the RTL diagnostic fixture (emulation mode, A=0, flags as
defined in cpu816_diag_bfm). Every opcode and operand is fetched from
shared DRAM via VPA/VDA and the qualified bridge. Supported instructions
are CLC, XCE, REP, 16-bit immediate LDA/EOR/CMP, 16-bit long LDA/STA,
BNE and BRA with the fixture's cycle counts. STP is an error sentinel,
not implemented behavior. Data accesses are intentionally constrained
to 02:0000 and 02:0002. There is no arbitrary-program compatibility claim.

Interface: a826_cpu816 owns current microcycle pins and architectural
state. The board samples bank on PHI2 rise and data at PHI2 fall;
a826_cpu816_rise then supplies the high-phase byte, equivalent at
the bridge sample edges to the RTL's +20ns drive. On fall,
a826_cpu816_fall samples OLD RDY/data/OE before board commit; a pending
action holds on RDY or retires exactly one microcycle. The fixture
caller invokes a826_cpu816_commit after 1ps (an explicit historical
testbench settling convention, not a hardware propagation claim).
PC, A, flags and instruction counters advance at retirement, never
while stalled. The high/low byte transfers are distinct external
cycles despite native 16-bit accumulator width. Internal cycles
have VDA=VPA=0, and the next instruction begins only after completion.
When the fixture disables run_enable, the current instruction drains.

## Qualification

Strict C99 local gate with the actual assembled program, nominal 7/20
MHz clocks, no graphics contention; verify three loops, signatures and
exactly-once CPU grants/retirement. Differential against temporary
instrumented copies of the existing 302-window CPU program bench
and diagnostic BFM, preserving every original assertion, for control
005 (OPT0/policy0) and Candidate 009 (OPT2/policy3), cold/warm and
offsets 0/19 ns. Log only external fixture changes, graphics requests
and expected state/events. Generate CPU pins, instruction progress,
memory grants, RDY and results independently in C. Apply host fixture
RAM patches at original quiescent boundaries (not guest stores).
Seed RAM identically and load the same assembler output. Compare each
memory rising edge and PHI2 rise/fall, every retired byte/internal
cycle kind/address/data/wait count, PC/A/flags, instruction and data
counts at the original cutoff and after drain, signatures and exact
grant/retire ceilings. The C clock independently predicts event times;
batch simultaneous clock edges; compare every retired microcycle at
the RTL-specific falling-edge +1ps point.

Graphics request stream is an RTL stimulus at this stage: no C graphics
fetch engine, no independent sprite/scene throughput claim. Original
RTL tests enforce graphics data/prefix checks and preserve historical
metrics. Windows restart CPU architectural state by fixture design,
not guest reset. No late instruction/sprite credit; drain verifies
integrity. The fixed raster cutoff is not a validated continuous frame.
No physical pin waveforms, clocks/CDC/STA, DRAM supplier or BOM
signoff. No new hardware, change in $169 retail target or external
BOM. CSI-04 ports Candidate 009 graphics fetch; CSI-05 continuous
scanline/presentation, after actual timing/map/coherency approval.
