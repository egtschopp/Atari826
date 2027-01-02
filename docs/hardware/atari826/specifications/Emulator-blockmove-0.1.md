# CSI-18 — Native 65C816 block move, revision 0.1

2027-01-01 MT. Qualified CSI-17 parent documentation commit
e09420fec9799f157898e417ef9f456a4438bdf9; tested implementation
a89ffecb1c03264c4bc39441762f7f2ebae0b10e. Checkpoint revision 85
remains the cross-project qualified handoff until Actions verification.
Git retains sole editable engineering authority.

## Guest contract

- Extend the existing native 16-bit diagnostic CPU subset with LDX
  immediate ($A2), LDY immediate ($A0) and MVN ($54). X/Y/DBR are
  existing 65C816 architectural registers, not new board hardware.
  Native 16-bit only; unsupported modes and non-RAM MVN endpoints are
  rejected, not silently approximated. MVP and general CPU completeness
  remain out of scope.
- Reference: WDC W65C816S datasheet, table 5-7 block move timing
  (https://www.westerndesigncenter.com/wdc/documentation/w65c816s.pdf).
  Seven nominal microcycles per byte: opcode, destination bank operand,
  source bank operand, source read, destination write, two internal
  cycles. Refetch instruction for every nonterminal byte; X/Y advance
  modulo 65536 without changing banks, A decrements to FFFF, DBR
  receives destination bank, flags unchanged. Internal cycles have
  invalid VPA/VDA and no RAM request. Reads/writes use normal RDY bridge;
  no DMA, host memcpy, graphics fast path or guest service exemption.
  Native IRQ may enter at a byte boundary; RTI resumes at the same
  instruction if interrupt code preserves move registers. Boot upload
  masks IRQ as before.
- Load 512 guest asset bytes at $030000–$0301FF in the diagnostic RAM
  image; CPU copies to $01A000–$01A1FF before display enable.
  Independent C expected artwork, EE poison destination, 5A half-page
  guard. Every retired source read/destination write checked in order,
  source data unchanged, eight readback bytes and guards checked.
  Asset table is not a new ROM or reserved physical RAM device.
  Background, HUD and message artwork remain fixture-preloaded.
- Executable 2,782 bytes plus two vector bytes, versus 3,884 plus
  vectors in CSI-17. Frees 1,102 bytes in 4 KiB window (1,314 remain).
  Executable + 512 data bytes = 3,294 bytes plus vector, net saving
  590 loaded bytes. The one-time upload takes longer; no extra blank
  frame. No change to runtime sprite scheduling or rendering.

## Local qualification

Strict C99 build. Six directed MVN/index-load vectors cover single byte,
multi-byte, X/Y bank wrap, seven nominal cycles, held RDY read/write
cycles, flags, DBR, byte-boundary IRQ and actual RTI continuation.
Three unsupported-mode/endpoint vectors rejected. Prior CMP vectors
retained. Four nominal phases plus seeded score-carry replay; every
lit pixel checked independently; 126 frames and 127 IRQ/RTI/ack
events per replay; exact frozen CSI-16/17 full scanout, seeded scanout,
CSI-15 gameplay suffix, contacts and 127-frame headless scanout.
Original CSI-05 first-light PPM exact at 0 and 19 ns. No extra blank
frame, underruns, skipped/discarded scanlines or historical budget misses.

| Phase ns | 0 | 7 | 19 | 33 | seeded 0 |
|---|---:|---:|---:|---:|---:|
| First-to-last artwork write ns | 1817150 | 1817000 | 1788300 | 1788600 | 1817150 |
| Enable request ns | 2505325 | 2497875 | 2470325 | 2469625 | 2505325 |
| Max fetch ticks | 557 | 556 | 535 | 534 | 557 |
| Max IRQ handler ns (floor) | 463285 | 462000 | 461428 | 460714 | 463285 |
| Foreground work iterations | 60416 | 60538 | 60570 | 60658 | 60412 |
| Max CPU grant/retire/PHI2 | 17/22/11 | 17/22/11 | 17/22/11 | 17/22/11 | 17/22/11 |

Existing gates: grant 20 ticks, retire 25 ticks, 12 PHI2; fetch 1143
ticks; refresh 8 ms (observed 4,096,250 ns). IO 1 tick / 4 PHI2;
matched CPU grants/retirements. Same nominal scene graphics totals:
4,032,160 background words, 13,056 sprite words, 1,186,104
graphics grants. No physical silicon qualification or improved
distinct-sprite throughput claim.

No hardware register, memory bus, board or BOM change. Unchanged
7 MHz native 65C816, 20 MHz Mode 2 DRAM, 512 KiB, Candidate 009 and
qualified CPU bridge. $169 console/$369.95 Home. No new external
parts. No main promotion; Actions qualification pending, checkpoint
not advanced. Remaining fixture independence, audio, cartridge
firmware, Atari 816, FPGA/MiSTer and Tankstick deferred.
