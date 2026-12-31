# RAINBOW page-aware fetch scheduling — candidate 006

Baseline candidate 005 at fde65dd45c9230cf7ec4587920317214d46aefe5.
No change to main, 512KiB, 16-bit bus, 20MHz, Mode 2, refresh,
arbiter, CPU arrival schedule, 128B split-cache payload, tag storage,
lookahead latch, or $169 console target.

rb_bg_fetch_scheduled adds a batch-boundary output to the existing
cross-tile sequencer (final art response of a non-final map batch,
no early next-tile outstanding). rb_fetch_schedule admits a bounded
sprite burst only on that edge when the next sprite address is in
the currently open page and neither CPU urgency nor refresh is pending.
During burst hold source/address until accepted, limit 4/8/16 words,
and stop before a different page, or when source empty. Drain shared
cache ledger before returning background source. CPU or refresh may
preempt through the existing arbiter at any time; never override grant,
never withdraw already offered word. Final sprite suffix continues
after both background layers as in baseline. No extra payload buffer
or miss identity. Proposed state: 2 state bits, 9 page bits, 5 count
bits (16 bits) plus mux/control; no physical ASIC area/timing/cost
claim. Sprite source is still the existing predecoded ordered fixture,
not an object-list engine. Background and sprite streams each preserve
their own address/palette/data order; no compositing change.

Layout2 is prior page-aligned group4. Layout4 also places first two
distinct 256-word sprite groups into unused second halves of each
background tail page (background art 246 words, group starts word256,
no alias). Other 3 groups use two sprite pages. Repeated artwork unchanged
from layout2. No content duplication, no new memory, one fewer dedicated
sprite page for distinct scene. Verilog shared placement address mux
in integration harness (host may compute descriptors; no required new
datapath). Independent C canonical trace check validates 590 scenes/
windows, exact logical address stream, stable one-to-one relocation
through eight rows, no CPU address overlap. Directed scheduler tests
gate CPU/refresh/page hit, hold against stall, stop at page, burst
limit, drain and final suffix. Existing cache and layout tests repeated.
Separate scoreboards verify each producer including all late responses.
No credit for late data. Warm snapshot model as prior; not continuous
frame qualification.

Paired simulations per profile on the same fixtures: baseline BURST=0
and candidate 4/8/16. 590 windows each (14 directed), same 57.15us guard,
cold/warm and CPU400/800. Layout2 baseline must reproduce frozen
candidate-005 summary. Per-line comparison of sprite data, background
prefix and completion, CPU completed count, max completed latency,
pending age. No recommendation for scheduling merely because sprite
words increase if it lowers background/CPU service; keep prior
baseline and document regressions. Build-time caps, not finalized ABI.

Run sh tests/rainbow/bg-schedule/run.sh [layout 2/4] [warm 0/1] [burst 4/8/16].

Measured results: [qualification report](../../../tests/rainbow/bg-schedule/RESULTS.md). **Early scheduling is not recommended for baseline adoption; see paired service regressions.**
