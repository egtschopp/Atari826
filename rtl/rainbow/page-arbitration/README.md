# RSG-09A — page-aware memory arbitration RTL candidate
2026-12-29, alternate-history Atari 1992

## Run on Erik's desktop
From the extracted RSG-09A-RTL directory:
```sh
chmod +x run_rtl.sh
./run_rtl.sh
gtkwave rainbow_page_arbiter.vcd
```
Requires Icarus Verilog and vvp; GTKWave optional. Expected (NOT yet
observed) outputs: PASS: 49 page-aware RTL vectors and original
round-robin comparisons; PASS: 16384 page-aware RTL vectors and original
round-robin comparisons. Original arbiter unchanged, so Icarus may
warn about its missing explicit timescale. New RTL/testbench use 1ns/1ps.
The directed test generates VCD in current directory; random test does not.
Optional regenerate vectors with python3 generate_vectors.py.

## Interface
Same req/grant/owner encoding as AGL-09E: bit0 CPU, bit1 GFX, bit2 refresh.
All inputs synchronous; req and its associated address held until rising
edge grant, each accepted request removed/replaced afterward. ready
indicates service engine ready, done completes current owner. done when
idle ignored; no new grant at same edge as owner release. No CDC, data
transfer or DRAM waveform generation. page_valid/open_page are inputs
from future DRAM controller; cpu_page is pending CPU row address. For
selected single 256Kx16 DRAM, 512 rows use nine bits; this is a candidate
address mapping, not finalized memory-controller design. Invalidate
open page on actual precharge/refresh; arbiter does not track it itself.

The policy is a clocked adaptation of RSG-09A C model, not a cycle-for-cycle
replacement. Default 50ns simulation tick (20MHz candidate), age=8
denied rising edges -> escalation at the next eligible grant (~400ns
from first denied edge to potential acceptance). Count while owner busy,
refresh or ready low, saturate, clear when request disappears or CPU
grant; one pending request only. Original C used synthetic independent
arrival queue, no release bubble; these differences are deliberate.
Age=0 restores original round robin grant/owner behavior.
Page-hit opportunistic CPU drain only when last CPU/GFX grant was CPU,
page_valid and open_page==cpu_page, and run<4; count CPU grants including
uncontested, saturate at four; reset run on GFX or REF grant, refresh
preserves last CPU/GFX winner. Cap 0 disables cap and counter held 0.
Urgency overrides cap and page mismatch but never refresh priority,
ready gating or in-flight transaction. Not a hard latency or fairness
guarantee (e.g., refresh bursts, overload or indefinitely delayed done).
No same-edge handoff yet; 50ns release-to-next-accept bubble may reduce
throughput; C service timings not assumed to hold with this interface.

## Verification
- generate_vectors.py: independent priority-list + state-transition model;
  49 directed cycles covering reset, graphics preference on miss, held
  owner, urgent CPU delayed by refresh, CPU page drain, drain cap,
  urgent override after ready low, saturation and page mismatch.
- 16,384 seeded traffic cycles; hold pending req until acceptance by
  candidate; random ready/done/page metadata; random resets. CPU page held until acceptance; open-page
  metadata synthetic, not physical timing. Directed stimulus also
  exercises request withdrawal/reset as robustness checks. Age-0 control checked against
  old module on identical inputs (stimulus not necessarily a legal
  independent queue for control).
- Directed generator checked expected grants independently; reference
  age=0 grant/owner matched all 16,384 original AGL-09E vectors on host.
  Python vectors generated, shell script syntax checked.
- Testbench checks expected pre-edge grants, post-edge owner/wait/run,
  one-hot, ownership hold, refresh priority, page match, urgency,
  saturation and original round robin versus age-0 on every vector.
- Icarus not installed in current scratch environment; runner exits 77.
  HDL compilation, simulation and VCD review OPEN until desktop run.
  No gate-level/timing/area sign-off, no actual CPU latency guarantee.

## GTKWave signals
tb_rb_page_arbiter: clk reset req ready done page_valid open_page cpu_page
grant owner cpu_wait cpu_urgent cpu_run cpu_page_hit. Optionally add
rr_grant/rr_owner and original.last_cpu for comparison.
Zoom Fit after loading directed trace (~2.5us). Bus vectors binary;
cpu_wait and cpu_run unsigned decimal. Each row is sampled rising edge.
Sequence includes: GFX held while CPU age saturates, refresh gets grant
before urgent CPU, CPU gets eligible same-page grants until run=4, new
young contention goes to GFX, later age overrides cap on a page miss.
No actual DRAM data operations; this test is arbitration logic only.

## Next
Review actual Icarus output and VCD; then integrate legal DRAM page
tracking, ready/done handshake and cycle timing, analyze release bubble
and real 65C816 RDY/bridge, qualify end-to-end under game workloads.
Keep baseline module unchanged for regression. No added DRAM/cache
capacity, no BOM/timeline/capability change; physical area/cost OPEN.
