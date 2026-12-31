# Atari 826 PHI2/RDY bridge candidate 0.1

Scope: RAINBOW Lite shared DRAM only; preserve Candidate 009 OPT2 policy 3
and the existing Mode 2 arbiter and memory controller unchanged. The
contract in CPU-service-contract-0.1.md is unchanged. Not a production
part or main-branch adoption. 7 MHz PHI2 and 20 MHz controller remain
independent; 512 KiB DRAM, 16-bit DRAM words, 8-bit CPU bus.

## Architecture

Latch low-phase bank/address, selected valid cycle (VDA or VPA), and
R/W at rising PHI2; assert wait at that edge. Capture write data and
toggle the request at the first falling PHI2. A held bundled-data
mailbox carries one byte request through two controller-clock
synchronizer stages. Byte address bit 0 selects lower or upper CAS;
the remaining 18 bits address the DRAM word. Replicate the byte across
the word for a write. Grant inhibits further requests until tagged
CPU completion. Capture the selected byte and acknowledge the toggle.
A falling PHI2 first-stage response synchronizer followed by a rising
PHI2 registered RDY decision/data capture releases the CPU for the next
falling edge. No clock stretching/gating, speculative writes, or
multiple outstanding CPU cycles. No data drive during PHI2 low,
writes, invalid cycles or stalled reads. The bridge exports drive-low
RDY and data output enable to a pad wrapper, not a push-pull RDY output.

The selected flat 512 KiB byte address is a test aperture, not approval
of the complete system address map. Board/pad decode must qualify the
full bank; the low 3 bank bits alone must not mirror non-DRAM banks.
Only one CPU wait source, BE enabled, no external RDY holder/WAI
interaction while a bridge transaction is outstanding. Common reset
with CPU quiescent, memory startup complete before access; in-flight
reset/abort semantics, locked RMW cycles, ROM and I/O arbitration and
external bus ownership are not qualified.

## Early-read alternative

EARLY_READ=1 launches valid read requests at the first rising PHI2
instead of waiting for the initial falling edge. Writes still launch
after data capture at falling PHI2. Separate source toggles combine
with XOR (only one changes per transaction; both held through completion).
The new logic costs one additional internal source bit and XOR. The
read data mailbox is stable before either request can be sampled
as valid by the arbiter. This saves half a CPU clock for reads but
does not reduce the unconditional worst-case write bound. Test both.

## Budget

Count first rising PHI2 through the retiring falling edge: N CPU
clocks (N-0.5 elapsed periods), one initial clock plus N-1 waits.
12 clocks = 1714.3 ns envelope; 12th falling edge is 1642.9 ns after
first rising. 20 MHz tick = 50 ns. The existing controller guarantee
is 28 ticks from first sampled visible request to completion observation.
A conservative bridge composition charges 71.4 ns to initial data
capture, up to 150 ns to first sampled controller request (two CDC
stages plus grant sampling), 1400 ns for the controller, and up to
285.7 ns for response falling-edge capture, rising decision and
retirement. This is ~1907 ns before physical margin, so the old
controller bound alone cannot prove 12 clocks with this bridge.
Do not confuse passing nominal workload tests with a hard guarantee.

Test both the actual Mode 2 controller under streaming/alternating
graphics traffic and a synthetic endpoint returning at the allowed
28-tick observation boundary. Report timing misses explicitly even
when functional simulation passes. The boundary model tests contract
composition, not a claim that actual hardware reaches that latency.
The ideal digital test uses 71.429 ns half-period and several offsets;
the recorded phase bins are observed, not proof of exhaustive
asynchronous phase or arbitration history. No metastability model
or physical timing signoff. The opposite-edge response crossing has
only half a PHI2 cycle of resolution before the next register; verify
MTBF, bundled-data min/max, RDY/data setup and hold, pad OE timing,
reset release, and physical constraints for a 1992 part. Later WDC
W65C816S datasheet (2024, sections 2.16, 2.22–2.24 and figures 4-1,
5-1) is behavioral guidance only:
https://www.westerndesigncenter.com/wdc/documentation/w65c816s.pdf

No external BOM line items or higher clock/DRAM grade proposed.
New internal storage and CDC/pad integration must fit existing silicon
and $20 graphics allowance; no ASIC area, package, yield or dollar
signoff. $169 retail target unchanged.
