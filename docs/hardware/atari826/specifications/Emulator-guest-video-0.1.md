# CSI-06 — guest-controlled video initialization (experimental)

Parent CSI-05: 07db9c521a9259b250ea94d8415a39002200b01d.
Keep the selected 826 machine profile, Mode 2, CPU service contract,
Candidate 009 OPT2/policy 3 and CSI-05 provisional raster/line buffering.
No changes to DRAM controller, arbiter, RAM bridge or fetch/cache/admission
RTL/C. No new external BOM part or price change. The new local register
decode, control and CDC state are functional C models, NOT RTL area/timing
or manufacturing-cost qualification against the existing integrated allowance.

## Provisional boot-register aperture

AGL-09B's original proposed 64-byte relative interface (ID RNBW,
staged frame list/palette envelope, one-deep submit, IRQ/snapshot) stays
preserved as its own reference. This deliberately smaller boot-only
experiment is NOT that ABI, and does not assign AGL-09B an absolute address.
CSI-06 reserves the trial bank-08 byte range $08:0100–$08:03FF (outside
the 512 KiB RAM decode). Decode all 24 address bits, not a mirrored bank.
The final console memory map and guest driver ABI remain provisional.
Default CPU diagnostic mode remains unchanged; explicit guest subset mode
allows supported 16-bit long LDA/STA in RAM or wholly inside this MMIO range.
Full CPU/reset vector/ROM mapping, IRQs, scrolling and live updates deferred.

All numeric fields are little-endian, byte serial; use 16-bit native
accumulator and STA long as two distinct bus transactions. Reserved reads
zero, writes reject. Map addresses are physical page NUMBERS (512 words,
1024 bytes), not byte offsets. Each layer's 13 tile rows use 2 pages/row.
Sprite page is one 512-word page with the existing group-of-four layout.

| Byte address | Access | Field |
|---|---|---|
| $080100–101 | R | Boot ID $4252 (bytes RB) |
| $080102–103 | R | Boot ABI version 1 |
| $080104–105 | R | Status: pending bit 0, enabled bit 1, VBLANK bit 2, sticky error bit 4; high byte zero |
| $080106 | W | Command 1 enable, 2 blank, 3 clear sticky error |
| $080107 | W | Zero padding accepted for native 16-bit store; nonzero rejects; does not undo accepted low byte |
| $080108–109 | RW | BG0 base page |
| $08010A–10B | RW | BG1 base page |
| $08010C–10D | RW | Atlas slot count (1–14) |
| $08010E–10F | RW | Sprite base page |
| $080110–127 | RW | Four consecutive 6-byte sprite records: signed X, signed Y, attributes |
| $080200–3FF | RW | 256 RGB555 palette entries, entry 0 black |

Sprite attribute bits 0–3 bank; 4 H-flip; 5 V-flip; 6–7 tile ID;
8 enable; 9–15 reserved zero. The whole configuration is writable only
while blank and not pending. Byte writes are staged in the SINGLE existing
resident palette (no extra palette bank or shadow scene); base/atlas/sprite
registers define descriptors at enable validation. Host C expands derived
row addresses and descriptor fields for convenience; not separate physical
storage requirements. The boot control state resets to zero, display blank.
No active scanline is skipped from raster time while blank. On enable check
atlas, full reserved page spans, disjoint layers/sprite, enabled sprite
coordinates/attributes and RGB555 values including black entry 0. Invalid
submit leaves display blank with sticky error; correct staged fields and
clear error. Accepted submit locks writes immediately; activation occurs at
leading VBLANK (y=200, tick 0), only when producer/ledger/admission idle;
if not quiet defer to next leading VBLANK. Submissions during blank after
leading edge wait for next leading edge. Blank command likewise queued and
locks until VBLANK; clears ready, reopens configuration once blank.
No cache write snooping: keep active/pending graphics RAM immutable until
blank completes, including CPU writes; this interface is not a hardware
memory protection unit. The test uses disjoint RAM for code/data/art.
Enable starts next frame using existing blank-line prime and full cache
invalidation for y=0. Blank is black, no memory fetch or underrun credit.

## Pin-level functional IO routing

Separate local IO endpoint models the qualified bridge's toggle, two-stage
request CDC, grant/inflight/ACK, PHI2 fall ACK sample and next-rise RDY/data.
On rising PHI2 decode bank/address with valid VDA/VPA, capture local address
and R/W. Writes sample data on first falling PHI2. Once request visible,
local endpoint grants on that controller rise, retires on following rise
(1 tick backend service; observed full CPU service separately).
Use old bridge state for coincident edges: capture pins before CPU rise;
no byte duplicate on RDY retries, and no direct host pointer CPU accesses.
RAM bridge never sees mapped IO select; local read OE and RAM read OE must
never overlap, RDY is combined, IO does not consume a DRAM grant.
At a controller edge leading blank activation is evaluated BEFORE local IO
retirement (a same-edge submit waits until next VBLANK). Status read sees
that boundary state and current raster coordinates; writes apply at retire.
This is a proposed digital model, not measured MMIO RTL timing or CDC
physical signoff; shared physical control implementation/cost is unresolved.

## Reproduce / qualification

Run `sh tests/machine/run_csi06.sh`. The existing first-light source art
and independent oracle are shared with CSI-05, but only packed tile/map
and sprite bytes are host-preloaded in RAM. Separate register state begins
zero. A 525-byte test program at $00:E000 enters native 16-bit mode, verifies
boot ID/version, writes two bases, atlas count, sprite page/descriptors and
palette, reads back base/palette, queues enable, polls status and writes
$8260 to $02:0004 after observing enabled VBLANK. Then it executes the existing
relocated 1234/B76E diagnostic loop without fixture resets. Program listing
and raw captured PPM are Actions artifacts. This is actual CPU microcycle
execution through the model, not host register injection; assets and test
program are preloaded, not a boot ROM or cartridge loader yet. Test guards
low-bank RAM from accidental alias writes. No graphics grant while disabled,
first active frame entirely black; next two complete frames compared by
independent per-pixel index/RGB555 oracle and exact CSI-05 PPM hash.
Unit checks invalid ranges, overlap, palette, flags, reserved writes, signed
coordinates, pending/live lock, late/busy activation, blank/re-enable, reset.
Original CSI-05 control re-run with its original phases and golden output.
Historical CSI-04 stress results and earlier qualification gates unchanged.

| Phase (ns) | 0 | 7 | 19 | 33 |
|---|---:|---:|---:|---:|
| Blank pixels | 64000 | 64000 | 64000 | 64000 |
| Lit pixels checked | 128000 | 128000 | 128000 | 128000 |
| MMIO byte writes | 122 | 122 | 122 | 122 |
| MMIO byte reads (polling included) | 4256 | 4258 | 4258 | 4258 |
| Max IO backend grant→retire ticks | 1 | 1 | 1 | 1 |
| Max IO PHI2 cycles | 4 | 4 | 4 | 4 |
| RAM byte grants/retirements each | 80384 | 80529 | 80600 | 80657 |
| Max RAM grant/retire ticks | 17/22 | 17/22 | 17/22 | 17/22 |
| Max RAM/IO overall PHI2 | 11 | 11 | 11 | 11 |
| Longest scanline fetch ticks | 506 | 506 | 516 | 513 |
| Underflow, skipped, discarded, historical-budget misses | 0 | 0 | 0 | 0 |
| Refreshes | 6257 | 6256 | 6256 | 6256 |
| Max repeated row gap (ns) | 4096250 | 4096250 | 4096250 | 4096250 |

Each run performs 18388 physical graphics grants incl next-frame prefetch,
64160 background words, 512 sprite words. These are the sparse first-light
fixture only, not a new distinct-sprite stress or physical timing claim.
Golden PPM SHA256 d7f6fe161982cd3f85b81a935d404b4382c295fd128f3de8baa2e475b48d7111.

## Verification record

Implementation commit [`8275f142d525c9b31bc7783a6cfdbcbe5f29fa65`](https://github.com/egtschopp/Atari8x6/commit/8275f142d525c9b31bc7783a6cfdbcbe5f29fa65). [CSI-06 Actions run 53085393152](https://github.com/egtschopp/Atari8x6/actions/runs/53085393152) completed successfully, including directed register checks, all four guest boot CPU phases and golden PPM comparison, original CSI-05 control, and `atari826-guest-first-light` artifact upload. Independent CSI-05 and clock-reference workflows also passed; other automatic legacy regression runs were still queued/running when recorded. Local strict C original CSI-03 diagnostic and CSI-06 phase 19 UBSan check passed. All original RTL qualification evidence preserved; no main promotion or physical signoff.
