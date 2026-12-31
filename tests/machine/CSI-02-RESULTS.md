# CSI-02 qualification results

**PASS — 11/11 differential jobs.** Source commit `2dee58a21ed42557c2a879b8ebf986ad3df23480`.
[GitHub Actions run 53047216668](https://github.com/egtschopp/Atari8x6/actions/runs/53047216668).
CSI-01 clock and CSI-02 C99 unit gates also passed in each job.
RTL, historical qualifications and main remain unchanged.

- 3,002,483 sampled clock edges including reset, 1,166,166 PHI2 edges; zero non-reset compared-field mismatches.
- 192,191 same-edge chained grants across the replayed testbenches (including cross-owner chains). Counts are sampled edges, not independent tests or sprite throughput.
- Original Mode 2 memory bench: 100 us startup, eight RAS-only initialization cycles, 21 serial data/timing checks plus two contending clients, eight queued reads at 100 ns spacing, read/write and row hazards, cross-owner tag/lane check, zero-mask no-op, 400 reads under refresh, all 512 rows visited at least twice. Max row interval 4,096,350 ns (8 ms ceiling). Trace ends before final refresh retires; physical RAS refresh count includes that last pulse.
- Both reachable age-8 witnesses: grant 20, same-edge retirement 25, registered completion 26 ticks.
- Four integrated bridge offsets (0, 7, 19, 33 ns): 5,140 selected byte cycles total (2,568 read, 2,572 write); all 160 refresh phase bins per run, zero >12 PHI2, max 25 controller ticks and 12 PHI2. Original assertions enforce byte masks/data, exactly-once transfer, invalid-cycle and drive rules.
- Four separate mock 25-tick boundary runs: 5,140 more selected byte cycles (2,568 read, 2,572 write); identical 12-clock ceiling, all 160 phase bins per run. Mock inputs deliberately supplied to both implementations, not additional evidence about the real arbiter's worst-case bound.

## Raw run summaries
```text
RETIRE_BRIDGE early_read=1 offset=7 boundary=0 total=1285 reads=642 writes=643 max_cycles=12 max_read=12 max_write=12 over12=0 controller_ticks=25 phase_bins=160 chains=47736
PASS: CSI-02 bridge offset=7: 353873 edge samples, 145712 CPU edges, 66301 grants, 66300 retirements, 48044 chains, 1288 refresh retirements
PASS: 100us startup and 8 RAS-only initialization cycles
PASS: MODE 2 eight queued same-row reads, spacing 100 ns
PASS: MODE 2 read/write turnaround and page change
PASS: MODE 2 graphics-to-CPU completion tags and byte read
PASS: 21 serial data/timing checks (including preload) plus 2 contending clients
PASS: 400 read transactions across periodic refresh
PASS: 512 rows refreshed at least twice, max row interval=4096350 ns
PASS: CSI-02 memory offset=0: 165896 edge samples, 0 CPU edges, 1462 grants, 1461 retirements, 8 chains, 1023 refresh retirements
RETIRE_BRIDGE early_read=1 offset=19 boundary=0 total=1285 reads=642 writes=643 max_cycles=12 max_read=12 max_write=12 over12=0 controller_ticks=25 phase_bins=160 chains=47720
PASS: CSI-02 bridge offset=19: 353869 edge samples, 145710 CPU edges, 66290 grants, 66289 retirements, 48028 chains, 1288 refresh retirements
RETIRE_BRIDGE early_read=1 offset=19 boundary=1 total=1285 reads=642 writes=643 max_cycles=12 max_read=12 max_write=12 over12=0 controller_ticks=25 phase_bins=160 chains=0
PASS: CSI-02 boundary offset=19: 354160 edge samples, 145830 CPU edges, 1289 grants, 1289 retirements, 0 chains, 1289 refresh retirements
RETIRE_BRIDGE early_read=1 offset=33 boundary=0 total=1285 reads=642 writes=643 max_cycles=12 max_read=12 max_write=12 over12=0 controller_ticks=25 phase_bins=160 chains=47713
PASS: CSI-02 bridge offset=33: 353874 edge samples, 145712 CPU edges, 66284 grants, 66283 retirements, 48021 chains, 1288 refresh retirements
RETIRE_BRIDGE early_read=1 offset=0 boundary=0 total=1285 reads=642 writes=643 max_cycles=12 max_read=12 max_write=12 over12=0 controller_ticks=25 phase_bins=160 chains=47783
PASS: CSI-02 bridge offset=0: 353873 edge samples, 145712 CPU edges, 66331 grants, 66330 retirements, 48090 chains, 1288 refresh retirements
RETIRE_BRIDGE early_read=1 offset=7 boundary=1 total=1285 reads=642 writes=643 max_cycles=12 max_read=12 max_write=12 over12=0 controller_ticks=25 phase_bins=160 chains=0
PASS: CSI-02 boundary offset=7: 354160 edge samples, 145830 CPU edges, 1289 grants, 1289 retirements, 0 chains, 1289 refresh retirements
RETIRE_BRIDGE early_read=1 offset=33 boundary=1 total=1285 reads=642 writes=643 max_cycles=12 max_read=12 max_write=12 over12=0 controller_ticks=25 phase_bins=160 chains=0
PASS: CSI-02 boundary offset=33: 354160 edge samples, 145830 CPU edges, 1289 grants, 1289 retirements, 0 chains, 1289 refresh retirements
ENVELOPE_WITNESS age=8 write=0 grant_ticks=20 done_ticks=26 retire_ticks=25 gfx_grants=4
PASS: CSI-02 witness offset=0: 2229 edge samples, 0 CPU edges, 5 grants, 5 retirements, 0 chains, 1 refresh retirements
ENVELOPE_WITNESS age=8 write=1 grant_ticks=20 done_ticks=26 retire_ticks=25 gfx_grants=4
PASS: CSI-02 witness offset=1: 2229 edge samples, 0 CPU edges, 5 grants, 5 retirements, 0 chains, 1 refresh retirements
RETIRE_BRIDGE early_read=1 offset=0 boundary=1 total=1285 reads=642 writes=643 max_cycles=12 max_read=12 max_write=12 over12=0 controller_ticks=25 phase_bins=160 chains=0
PASS: CSI-02 boundary offset=0: 354160 edge samples, 145830 CPU edges, 1289 grants, 1289 retirements, 0 chains, 1289 refresh retirements
```

## Boundaries

C is a digital, edge-level replay model. The testbench drives external stimuli;
C independently computes memory and bridge state on the integrated path.
Reset observations are counted but not compared; post-reset comparison includes
38 memory/arbiter and 15 bridge fields, including RDY, read data and old/new
owner. The mock boundary is an external endpoint test. Original RTL assertions
check pin timing and CPU output-enable; C OE is derived from bridge state, not
a separate pin-waveform comparison. Mid-cycle DQ floating/turnoff, physical
CDC/STA/MTBF, analog effects and reset-in-flight are not qualified. Timing
contract remains conditional on the previously qualified traffic/decode
and clock assumptions. Trace equality is not an exhaustive proof.

No external BOM or retail change. CSI-03 next: implement the C CPU microcycle
interface and executable diagnostic; Candidate 009 fetch and continuous raster
remain CSI-04/05. No additional workstreams.

