`timescale 1ns/1ps
// Mode 2 CPU bridge completion input. No new state or arbitration path.
// Sample at the SAME rising controller edge as rb_dram_handoff retires
// CAS_ACTIVE. Raw DRAM dq is the same input sampled by its rdata register.
// The bridge captures only the addressed byte. A write response is ignored.
// Do NOT use the next grant owner or delayed rdata on this completion edge.
// Not a pad or analog timing signoff.
module rb_cpu_retire_adapter(
    input wire complete_now,
    input wire [2:0] owner,
    input wire [15:0] dq,
    output wire cpu_done,
    output wire [15:0] cpu_data
);
    assign cpu_done=complete_now&&owner[0];
    assign cpu_data=dq;
endmodule
