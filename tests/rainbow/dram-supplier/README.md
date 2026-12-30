# Atari816 512 KiB dual-source DRAM qualification — 001

Preliminary paper qualification and synthetic memory service tests, 2026-12-29.
Scenario: late 1992, not actual procurement. No native hardware/supplier sign-off.

## Candidate parts
- NEC µPD424260LE-80; Hitachi HM514260JP-8, 40-pin 400-mil SOJ, 5 V ±10%.
- 256K words x16 = 512 KiB, nine multiplexed row and nine column address bits.
- The reviewed SOJ pin diagrams match all 40 positions when NEC's I/O1–16
  names are normalized to Hitachi's I/O0–15. Pins 1,6,20 VCC; 21,35,40
  GND/VSS; 2–5 and 7–10 D0–7; 31–34 and 36–39 D8–15; 16–19 A0–3;
  22–26 A4–8; 13 WE#,14 RAS#,27 OE#,28 UCAS#,29 LCAS#; 11,12,15,30 NC.
  Confirm land pattern and assembly process from both mechanical drawings.
- 80ns maximum RAS access; 150ns minimum random cycle; 50/55ns minimum
  page cycles NEC/Hitachi; 60ns RAS precharge; 10/15ns CAS precharge;
  20ns maximum CAS access; 40ns maximum column address access;
  20ns common conservative maximum output turn-off from CAS or OE.
  Standard parts 512 rows per 8ms; do not rely on low-power variants.
  512x512 words, 1024-byte row; local byte offset A0 chooses byte lane,
  A1–A9 column and A10–A18 row in candidate linear map.
- Both data sheets document matching basic electrical interfaces. Specific
  ordering code availability in 1992 and supplier lot characteristics remain
  to be verified; the period market data confirms the generic device class.

## Reproduce synthetic timing
  gcc -std=c89 -pedantic -Wall -Wextra -Werror -O2 qualify.c atarigl.c -o qualify
  ./qualify > timing.csv

24 cases from 09D synthetic traces, 16-bit shared bus, 128-byte direct
mapped graphics word cache, CPU request every 400ns, 8us refresh interval,
57.15us service window, resident descriptors; cold cache each line.
Minima rounded to 50ns model ticks NEC 150/50/150, Hitachi 150/100/150;
guarded common 200/100/200 random/page/refresh. These are abstract service
durations, not legal DRAM pin waveforms. Packed-word reuse coalesces
consecutive matching same-kind word requests. The tests exclude
physical control timing, CPU wait-state protocol, pixel compute, pipeline,
turnaround, refresh row counting, real cache coherency and SRAM timing.
One-bg+8 sprites 41.55us guarded, 34.80us packed; two-bg+16 sprites
still fails even with guarded packing. Finish 0 indicates missed deadline.

## Physical qualification gate
1. Confirm 1992 orderable exact part codes, temperature grade, package
   dimensions, voltage thresholds, loading, current and decoupling.
2. Implement and simulate device-specific waveforms against all relevant
   datasheet AC timing, including RAS/CAS precharge and pulse widths,
   access, address/data setup and hold, early write, byte masks, OE/high-Z,
   refresh, reset and turnaround; enforce max row-open and refresh deadline.
   Guarded 200/100ns transaction targets are not established by this test.
3. Exercise every word and byte lane, address alias/row boundary/bank
   checks, walking ones/zeros, checkerboard and March tests. Verify CPU
   odd/even byte writes preserve other byte, graphics word accesses,
   mixed read/write, contention, refresh under worst-case loading.
4. On boards from at least three lots per supplier, verify operating
   voltage/temperature range, timing guardbands, long-duration and
   production test yield; require incoming QC, PCN and traceability.
5. Release both to approved vendor list only upon electrical, assembly,
   yield, capacity and commercial acceptance. No production release now.

## Planning boundary
Commercial negotiation scenarios retained in Library revision 64; no commercial approval or BOM change.

## Sources
NEC ordering, pinout, timing, package:
https://ardent-tool.com/datasheets/NEC_uPD424260.pdf#page=2
https://ardent-tool.com/datasheets/NEC_uPD424260.pdf#page=4
https://ardent-tool.com/datasheets/NEC_uPD424260.pdf#page=7
https://ardent-tool.com/datasheets/NEC_uPD424260.pdf#page=8
https://ardent-tool.com/datasheets/NEC_uPD424260.pdf#page=39
Hitachi ordering, pinout, timing:
https://ardent-tool.com/datasheets/Hitachi_HM514260_L.pdf#page=1
https://ardent-tool.com/datasheets/Hitachi_HM514260_L.pdf#page=2
https://ardent-tool.com/datasheets/Hitachi_HM514260_L.pdf#page=7
https://ardent-tool.com/datasheets/Hitachi_HM514260_L.pdf#page=8
https://ardent-tool.com/datasheets/Hitachi_HM514260_L.pdf#page=10
Dataquest:
https://manuals.plus/m/ffc48f8209e6fec6cc2a4324e5aa0bde883329af86a947964079582a549343ff.pdf#page=52
https://archive.computerhistory.org/resources/access/text/2013/04/102723262-05-01-acc.pdf#page=184
