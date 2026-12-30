# RAINBOW — DRAM handoff optimization candidate 001
2026-12-29, alternate-history Atari 1992.

## Desktop verification
Extract RSG-DRAM-HANDOFF, then:
```sh
cd ~/Downloads/RSG-DRAM-HANDOFF
chmod +x run_rtl.sh
./run_rtl.sh
gtkwave rainbow_handoff.vcd
```
Runner first reruns the unchanged, previously desktop-verified original
controller/arbiter/testbench and independent DRAM model. Then compiles and
runs the new integrated bench in modes 0, 1 and 2 (full tests incl two
refresh sweeps each); reruns mode 2 directed tests with VCD. Icarus is
not installed here, shell syntax/archive integrity verified, no actual
RTL compilation or simulation yet. Expected results, NOT measurements:

| Mode | Queued same-page reads, grant-to-grant | Handshake overhead |
|---|---:|---:|
| 0 control | 200ns | 100ns |
| 1 retire at completion edge | 150ns | 50ns |
| 2 same-row read chaining | 100ns | 0ns |

For row misses and refresh, mode 1/2 ordinary next acceptance spacing
expected 300ns/350ns (250ns/300ns service +50ns), not shortened pin
sequence. Continuous same-row full-word reads theoretical 10/13.33/20
MB/s respectively, excluding refresh, CPU competition, address
patterns, descriptors, graphics processing and upload cost.

## Mechanism
Original files preserved verbatim, new modules separately named.
Mode 0 retains old registered done retirement for normal accesses; all
new modes give zero-lane no-op a distinct 50ns state rather than original
0ns, to keep completion indication/tag unambiguous (no physical access).

Mode 1: derive complete_now directly from sequencer state (CAS_ACTIVE,
REF_POST_2 after init, NOOP). Retire current owner on the edge that
sets registered done and read data, rather than the following edge;
ordinary pending request now starts one tick later. Retain original
CAS setup/pulse, row precharge, refresh duration and pin sequences.

Mode 2: look ahead at the highest-priority candidate before gating
grant. When completing a read and the selected next request is a
nonzero-mask read in the same open row, with row age below cutoff,
accept and set next column on the CAS-rising/completion edge. RAS
remains low, host DQ drive remains off, OE remains low, CAS high 50ns
before next CAS fall. No change to the 100ns page-hit service latency;
overlap old completion with next acceptance. Byte read masks may
differ; each old response uses old mask before updating new mask.
No chaining across read/write transitions, writes, refresh, new row,
timeout or zero-byte no-op. A higher-priority ineligible request
blocks chaining rather than bypassing refresh/urgent CPU. Candidate
priority combinational independent of ready, avoiding feedback loop.
The same-edge completion introduces a registered completed_owner
alongside done/rdata; consumers must use that tag, not newly assigned
owner. No FIFO, CDC or real 65C816 RDY bridge. CPU wait/priority
policy retained; no hard latency bound.

## Tests
Unchanged baseline bench first, then all three candidate modes:
- 100us power-up, eight RAS-only init, byte/word writes, page changes,
  last word, zero-byte no-op (50ns in new design), CPU/GFX contention.
- Eight queued reads with distinct stored values, assert exact steady
  grant spacing 200/150/100 ns, not a serial-task stimulus.
- Pending hazard stream read -> write -> read -> different-row read
  -> old-row read; no unsafe chaining, check expected ordinary
  service+handoff and data.
- GFX -> CPU queued same-row read, CPU requests one byte.
  Mode 2 checks old GFX completion tag/data while new owner is CPU,
  then next masked CPU completion. Compare spacing across all modes.
- Reuses independent 256Kx16 FPM pin checker for guarded pulse widths,
  precharge, address/WE/OE setup, DQ checks, refresh row age/sequence.
  Additional checks reject grants while owner active unless safe
  mode2 complete_now/chain_ok; reject any chain if refresh already
  pending; full run 400 additional reads across periodic refresh,
  all 512 rows visited twice and max refresh age <=8ms, no overrun.
- Directed waveform dumped only after initialization (~102.55us).
  Add clk, grant, owner, completed_owner, ready, complete_now, done,
  chain_ok, ras_n, lcas_n, ucas_n, we_n, oe_n, dram_addr, dq, rdata,
  page_valid, open_page, refresh_pending. Focus early 103–108us
  (exact interval depends on mode and trace). For chained reads
  see CAS rising simultaneously with next owner grant, then CAS
  falling one tick later. No compiled/simulated result yet.

## Limits and next steps
RTL changes preserve 20MHz ideal-clock, 50ns guarded unit, existing
DRAM, 8us refresh period, no external hardware addition. This is a
candidate implementation, not verified vendor model or physical
timing/synthesis. Chaining same-row reads around CAS rise requires
full setup/hold, output turnoff and bus turnaround audit against NEC
and Hitachi, including pad/PCB delays. Keep all other transactions
conservative. Next desktop run, inspect waveform, compare results,
reconcile C bandwidth model using measured acceptance intervals,
then investigate remaining 50ns for non-chain transactions only if
safe. No BOM/retail or product capability change.
