# Candidate 009 — separate preparation from admission (experimental)

Preferred Candidate 005, Candidate 008 results preserved at
976962054fc01b89144686a17bb246d81c802493. No main changes.
Same 20MHz, 512KiB, 16-bit, 128B cache, layout2, controller, refresh,
CPU arbitration and historical qualification constraints; $169 target.

Reuse existing 18-bit pending address and pending valid latch.
Tag only misses accepted from the three new 008 transition bypasses
(not the historical same-batch early requests). Arbiter eligibility
is distinct from stable pending validity/address. Eligibility can
change before a grant without dropping a prepared request. Existing
arbiter sees eligible requests only; no changes to its priority rule,
DRAM pin sequencer or refresh. Two added bits (pending transition
tag and one-clock delayed producer boundary), gating/comparison, no
extra data buffer or additional address register. Ordinary requests
never gated; after original producer boundary T the tag clears on
T+1 so eligibility at T+2 matches earliest registered baseline path
for that request, absent other overlapping work. New replacement
takes its own tag. This local rule is not a proof of global baseline
CPU timing; cache hits can also advance logical progress.

Policies: 0 unguarded reproduction; 1 no pending CPU or refresh;
2 also no CPU owner and same open page; 3 same page with graphics
owner only (actual controller still checks chaining); 4 preparation
only, defer physical eligibility until ordinary boundary. OPT7 all
three bypasses, OPT2 first art only. No arrival oracle, no new CPU
bridge rules. Cache may accept into existing ledger even while
eligibility denied. No external BOM component; two flops and added
logic are not physically ASIC cost/timing qualified.

590 windows per replay, paired against OPT0 policy0 historical 005.
Policy0 OPT7 also checked against recorded 008 profile. All requests,
data, addresses, palette, retention, stalls, refresh and full drain
checked; no late credit. Raw prepared address stable under withheld
eligibility; verify no ineligible grants. Count prepared misses,
early physical grants and blocked ticks; idle metric counts no
eligible graphics request, CPU/refresh pending or owner during BG,
not necessarily no prepared work. Compare individual CPU transaction
completion times, not just maxima. Strict performance gate requires
no CPU, BG or sprite prefix loss and positive sprite improvement,
both warm/cold and all workloads, no silently relaxed service rule.
Not a continuous real-time frame or production CPU bus model.

[Measured qualification report](../../../tests/rainbow/bg-admission/RESULTS.md): all functional checks passed; no strict non-sacrificing throughput gain. Candidate 005 remains preferred.
