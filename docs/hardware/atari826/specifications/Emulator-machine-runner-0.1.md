# CSI-09 — reusable machine dispatcher and headless executable

Parent qualified CSI-08 documentation head
c34c80438401159964781f69bbcdad8055023738; tested source
c687dd175043165d76b7aef36d2a1683dc0937bd (all nine Actions workflows passed).
The CSI-01 roadmap did not prescribe an exact CSI-09 scope. Select the
smallest incremental step toward a reusable 826 emulator: remove the
system event loop from the application/test fixture boundary. No new
guest hardware features, machine map, IRQ source, CPU instructions,
memory, peripheral, ROM/cartridge loader or new engineering workstream.

## Host-facing machine interface

`src/machine/atari826_machine.{h,c}` owns one clock, CPU, bus/bridge,
512 KiB DRAM, RAINBOW Candidate 009 OPT2 policy 3, compositor, and
CSI-06/07/08 boot registers/IRQ. Heap allocate one fixed machine object
with `a826_machine_create(phase)`; destroy with
`a826_machine_destroy`. Never copy/move because bus points into owned
RAM. Exposed structs are read-only for inspection, not guest APIs.
Preload exact 512 KiB little-endian physical RAM bytes, only before
first event; no automatic endian casts, host register writes, or
post-start pokes. The CPU retains the CSI-03/06 explicit diagnostic
entry at $00E000 and native-subset guest behavior; this is not hardware
reset vector, ROM boot, arbitrary program or complete CPU support.

`a826_machine_step` advances one entire next timestamp batch. Optional
observation returns pre-edge request/owner, IRQ, CPU wait/IO flags,
refresh retire and emitted pixel; no observer can advance clock or
modify guest state. After clock selection, settle CAS/DQ events as
previous fixture, start CPU/raster only after DRAM initialization,
evaluate leading-blank event/scene and pixel before graphics eval,
sample old RDY/OE/data and IRQ, advance existing bus/IO/graphics
state, perform PHI2 edge then prior 1ps post-fall CPU commit. Preserve
the proven event order and coincident batch semantics exactly. No
physical CDC, STA or asynchronous-pin accuracy extension. A caller
can pause any number of host seconds or advance in chunks; virtual
time is frozen only by not calling step. No wall-clock dependence.
Device failure returns -1 and becomes terminal; unsupported opcode
or unmapped access is not silently executed. Guest sticky MMIO error
still follows existing register semantics, not a host fatal error.
No implicit frame resets or host DMA. Test-only fixture stop/drain
methods preserve CSI-08 termination at the full raster boundary;
not a guest command or general user pause/resume.

## Headless tool

Build with `make atari826-headless` from Git checkout. Strict ISO C99,
no SDL, browser, external libraries or floating-point timing.

```sh
make atari826-headless
# Extract the fixture RAM image from Actions artifact or generate via test.
gzip -dc Atari826-CSI08-RAM.bin.gz > /tmp/826-ram.bin
./build/atari826-headless /tmp/826-ram.bin 61 > /tmp/826-scanout.rgb
```

Optional fourth argument: integer CPU phase 0..142 ns, default zero.
Frame count 1..3600 per invocation (host output bound, not hardware
limit). Exactly 524288-byte image. Output is sequential 320x200 RGB888,
no header, 192000 bytes/frame, first full frame includes initial black
boot; statistics on stderr. No host-added frame pacing, display scaling
or framebuffer in guest DRAM. Complete raster termination freezes
all virtual time at a boundary, not CPU drains for production tool.
Example optional host playback with FFmpeg ffplay installed:
`ffplay -f rawvideo -pixel_format rgb24 -video_size 320x200 -framerate 60 /tmp/826-scanout.rgb`.
60 fps is presentation approximation; trial raster remains 16.6632 ms.
The fixture/artwork are repository-owned original qualification assets.

## Qualification gates

`sh tests/machine/run_csi09.sh` compiles strict C99 and reruns frozen
CSI-08 driver with directed IRQ tests. Separately run the same native
IRQ guest through the machine API at nominal 0/7/19/33 ns phases,
independently compare every pixel with the CSI-08 source-art oracle
and preserve stack/vector/data/refresh/CPU and line budgets. Require
byte-identical per-phase reports and raw captures against frozen
CSI-08 test, including 60 IRQ/RTI, 59 position commits, 61 events,
same foreground counts, RAM grant/retire/PHI2 17/22/11, IO 1 tick/4
PHI2, zero underruns, historical misses, skips or discards, same
graphic words and grant counts. Not a new fully distinct sprite
workload or universal CPU/IRQ latency guarantee. Independently run
two phase-zero machine instances in uneven batches, compare clock,
CPU/RAM/scanout/selected device state as observed versus no
observations; pause one while the other advances, check coincident
faces and invalid load/no late loads/unsupported opcode failure.
This is equivalence of specified observations, not exhaustive
whole-state or formal verification.

Headless tool receives fixture as a serialized RAM image, no test
oracle, and runs 61 full frames (black + 60 lit). Require first
192000 bytes all zero, remaining 11520000 bytes exact CSI-08
SHA256 5b9b411cbfdd20a4f0a36eaebb97e7dbbd41600c2b0aa12d04229dee107ba78e.
Full 11712000 byte stream SHA256
0c7bcbb4d07e2d921f2ad8456876d70d9b0b7686851086cc5276aff0d31b0a8d.
Test short/long images, invalid counts/phases and unsupported blank
code fail closed. The fixture RAM image, capture, SHA256s, per-phase
logs, API/headless reports and guest listing are Actions artifacts.

CSI-08 underlying component source/tests remain entirely unchanged.
Existing 1985/1992 profiles, Mode 2 timing/refresh/historical stress
gates, $169 console and $369.95 Home target, and integrated-chip
allowance remain unchanged. No extra external BOM component or
physical manufacturing signoff. C emulator branch only, no main
promotion; audio/input/cartridge/ROM/reset/complete CPU and alternate
profiles are not implemented here.

## Verification record — 2027-01-01 (Mountain Time)

Pinned tested implementation [0bc2040a47dbee415f66c6415de058cc2e15531f](https://github.com/egtschopp/Atari8x6/commit/0bc2040a47dbee415f66c6415de058cc2e15531f). [CSI-09 run 53238278331](https://github.com/egtschopp/Atari8x6/actions/runs/53238278331), job 164867316376, completed successfully. Actual log: frozen CSI-08 IRQ control, all four exact phase reports/captures, API pause/independent RAM comparison (2,958,472 batches per instance, 192,000 pixels per instance, 100,311 coincident clock faces), headless 61 frames, 60 IRQ entries/RTI, zero underruns, maximum CPU 11 PHI2, invalid CLI/image and unsupported opcode failure. Phase-zero headless stop time 7,116,349,625,000 virtual units. Fixture RAM SHA256 a8cc3ed57a75bbcd6e9c41cfa7b0810b2dae8881078e412c9e0ebff7ddd41f17 (local uncompressed). Headless full scanout SHA256 checked against the specified golden. Artifact [atari826-headless-scanout](https://github.com/egtschopp/Atari8x6/actions/runs/53238278331/artifacts/18441751533) uploaded, 48,666 bytes, ZIP digest sha256:8312119d7d480f30d6f59dd10b66e7821c7371995d3239facf5a594491e29e43. All nine triggered workflows passed:

- Atari 826 CSI-02 cycle bus equivalence: [53238278322](https://github.com/egtschopp/Atari8x6/actions/runs/53238278322) — PASS
- Atari 826 CSI-05 native video first light: [53238278309](https://github.com/egtschopp/Atari8x6/actions/runs/53238278309) — PASS
- Atari 826 CSI-06 guest display initialization: [53238278357](https://github.com/egtschopp/Atari8x6/actions/runs/53238278357) — PASS
- Atari 826 CSI-07 guest sprite animation: [53238278308](https://github.com/egtschopp/Atari8x6/actions/runs/53238278308) — PASS
- Atari 826 CSI-08 VBLANK interrupt animation: [53238278414](https://github.com/egtschopp/Atari8x6/actions/runs/53238278414) — PASS
- Atari 826 CSI-09 reusable machine and headless scanout: [53238278331](https://github.com/egtschopp/Atari8x6/actions/runs/53238278331) — PASS
- Atari 826 cycle integration clock reference: [53238278370](https://github.com/egtschopp/Atari8x6/actions/runs/53238278370) — PASS
- RAINBOW graphics lookahead qualification: [53238278406](https://github.com/egtschopp/Atari8x6/actions/runs/53238278406) — PASS
- RAINBOW RSG-09 trace replay: [53238278411](https://github.com/egtschopp/Atari8x6/actions/runs/53238278411) — PASS

CSI-03 did not trigger on this additive dispatcher commit; its prior verified core and diagnostic remain unchanged. CSI-09 closed at branch-level functional qualification. No main promotion, new guest hardware, BOM or historical gate change; next milestone is not started.

