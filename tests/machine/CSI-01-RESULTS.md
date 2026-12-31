# CSI-01 — clock reference qualification (2026-12-31 MT)

Source commit: a2bee82aa26e6d5020d495fe523081890ae81586
GitHub Actions: https://github.com/egtschopp/Atari8x6/actions/runs/53039119247
The clock-reference job completed successfully. Local C99 compilation
with -pedantic -Wall -Wextra -Werror also passed.

```
PASS nominal 1ms: 20000 controller cycles, 7000 CPU cycles, 2000 coincident edge batches
PASS RTL fixture offset 19ns + 3ps: exact rounded half periods, 7000 CPU cycles
PASS coincident rising edges emitted in one batch
PASS 1143 intervals / 1144 sampled rising edges; cutoff and overflow checks
PASS: Atari 826 clock reference (not CPU/DRAM/graphics implementation)
```

Scope: event timestamps, nominal cycles, rounded RTL fixture phase,
coincident edge batches, precise historical scanline cutoff convention,
and rejection of overflow/invalid deadline. Not device execution,
CPU/DRAM arbitration, pixel or frame qualification. No change to the
qualified RTL, BOM, predecessor regression evidence, main branch or
Library authority. [CSI-01 specification](../../docs/hardware/atari826/specifications/Emulator-cycle-integration-0.1.md).
Next implementation step CSI-02 (C Mode 2 memory and CPU bridge).
