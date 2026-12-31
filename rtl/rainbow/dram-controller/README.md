# RAINBOW — DRAM page controller RTL candidate 001
2026-12-29, alternate-history Atari 1992.

## Run on desktop
Extract RSG-DRAM-RTL from ZIP:
```sh
cd ~/Downloads/RSG-DRAM-RTL
chmod +x run_rtl.sh
./run_rtl.sh
gtkwave rainbow_dram.vcd
```
Runner compiles integrated bench, runs full test (two complete refresh
sweeps, approx 8.3ms simulated), then directed-only VCD test. No Python
or vendor library required. 100us power-up initialization is simulated
in both tests. VCD dumping starts just after initialization; inspect
the active section near 102–112us (Zoom Fit or set From/To).
Expected output includes 100us startup/eight initialization cycles,
15 directed accesses + 2 contending clients, 400 reads with refresh,
512 rows visited twice, and integrated PASS. NOT observed yet.
Icarus unavailable in scratch, runner syntax checked, exit 77.
No product or silicon sign-off.

## Design and memory map
- NEC uPD424260LE-80 / Hitachi HM514260JP-8, 256K x16 fast page,
  nine row and nine column address bits multiplexed.
- Local 18-bit word address: [17:9] row, [8:0] column. CPU byte address
  A0 becomes lower/upper lane select in future CPU bridge. CPU port
  accepts word address and 2-bit lane mask; GFX port uses both lanes.
- Synchronous start/ready/done, one external operation outstanding.
  Requests must be held with all metadata until grant. Controller
  retains page_valid/open_page from actual RAS state and feeds
  unchanged, desktop-verified RSG-09A rb_page_arbiter.
- Per-byte CAS strobes simultaneous when both selected; early writes
  assert WE and drive data before CAS, OE disabled; reads OE low,
  host high-Z; unselected read bytes zero at host output. Zero-byte
  mask no-op. No read-modify-write or native 65C816 interface/CDC.
- One fixed 50ns tick (20MHz model clock), no physical clock claim.
  All digital transitions ideal; external pad delays, loading,
  electrical limits, skew, rise/fall, setup/hold, full vendor timing
  and production qualification remain open.
- Synchronous reset intended for startup/reset recovery not in-flight
  reset protocol. Power stable before reset release; wait 2,000 ticks
  then eight RAS-only initialization cycles; no host requests accepted
  until init_done. No analog power-good design.

## Timing derived from registered states (NOT measured yet)
Times from accept, not from CPU request or preceding grant.
| Step | Page hit | New/changed row |
|---|---:|---:|
| Present column / row, close row if needed | 0 ns | 0 ns |
| RAS fall | retained low | 100 ns |
| Present column, WE/OE/data setup | 0 ns | 150 ns |
| Selected CAS fall | 50 ns | 200 ns |
| Read sample / CAS rise / done | 100 ns | 250 ns |

RAS-only refresh: accept closes page and presents refresh row; RAS
falls at +100ns, rises +200ns, done +300ns. RAS active 100ns; CAS
remains high. No CBR/internal refresh counter. Scheduled refresh once
per 160 ticks (8us), independent of completion, sticky pending bit
and sticky overrun flag. External 9-bit counter advances once per
refresh, wraps 0..511; nominal whole sweep 4.096ms. Idle row timeout
at 150 ticks (~7.5us plus finite in-flight access) limits open page;
ready suppressed at timeout. Overrun flags lost epoch, no recovery
or rigorous worst-case proof yet. Arbiter sees done after controller
sets it at an edge, releases owner next edge, accepts next operation
one further edge later. Predicted steady back-to-back accept spacing:
page hit 200ns, row miss 350ns, refresh 400ns (100ns handshake overhead).
The old C abstract 100/200/200ns service times are NOT interchangeable.
Need optimize handoff and/or validated clock/phase scheduling and
rerun sprite/CPU performance before committing product spec.

## Independent model/checker
fpm_dram_model.v stores 262,144 16-bit words, per-byte CAS read/write
and 20ns ideal read output/turnoff delay. Data not preinitialized
or magically filled; testbench writes through pin bus. Does not
simulate analog retention, manufacturer timing in full, mode faults
or temperature: instead separately checks sequential RAS-only row
coverage and age. Pin checks guarded minimum RAS precharge 100ns,
RAS low 100ns..10us, row/column setup 50ns, RAS-to-CAS >=100ns,
CAS active/precharge 50ns, CAS-to-RAS close 50ns, WE/OE and write-data
setup, DQ known and legal output direction. Read sample comparison
and 250/100/300ns acceptance-to-done checked; owner/refresh gating
and overrun checked. No exhaustive all-address/byte-lane test.
Directed test exercises low/high partial writes preserving other lane,
word reads, both sides of row boundary and last address, zero mask,
concurrent CPU/GFX while refresh pending. Full test exercises 400 reads
across periodic refresh and waits until rows refreshed at least twice
(1,032 total refresh cycles incl initialization), checks <=8ms per
revisited row. 12ms watchdog. No logic-synthesis or hardware sign-off.

## GTKWave
Add clk, init_done, grant, owner, done, refresh_pending, page_valid,
open_page, refresh_row, dram_addr, ras_n, lcas_n, ucas_n, we_n, oe_n,
dq, rdata, cpu_wait. Expand dut.dram.state if desired.
RAS, LCAS, UCAS, WE, OE active low; DQ high-Z between operations.
After first access compare RAS held low across subsequent byte/word
transfers; new row closes and reopens RAS; RAS-only refresh never
asserts either CAS. VCD is not a performance measurement of any
actual physical DRAM.

## Data sheet references
NEC uPD424260 (1993 revision of 1991 document):
https://ardent-tool.com/datasheets/NEC_uPD424260.pdf
https://docs.rs-online.com/31a1/0900766b80030b7a.pdf#page=8
Hitachi HM514260/HM514260L:
https://ardent-tool.com/datasheets/Hitachi_HM514260_L.pdf#page=8
https://ardent-tool.com/datasheets/Hitachi_HM514260_L.pdf#page=10
https://ardent-tool.com/datasheets/Hitachi_HM514260_L.pdf#page=11
Baseline: 80ns RAS access, 150ns minimum random cycle, 50/55ns
minimum FPM cycle, 60ns RAS precharge, 20ns CAS access, 40ns
column access, 8ms/512 rows, 100us startup +8 RAS-only cycles;
max fast-page RAS pulse 10us. Late RCD/RAD beyond nominal access
reference values means access is governed by CAS/column timing,
not 80ns RAS access. Guarded sequence intentionally slower.
Full electrical/AC parameter audit, actual clock and PCB timing,
CPU byte bridge, refresh overrun recovery and service qualification
remain open; no part approval, no new BOM or retail price.
