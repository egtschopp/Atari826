`timescale 1ns/1ps
// Integration candidate: verified arbiter + page sequencer + refresh request.
// Addresses are local WORD addresses; CPU bridge supplies byte enables.
// No CDC or native CPU RDY, no cartridge/KERI, no pixel datapath.
module rb_memory_handoff #(parameter integer MODE=0)(
    input wire clk, reset,
    input wire cpu_req, cpu_write,
    input wire [17:0] cpu_addr,
    input wire [1:0] cpu_lanes,
    input wire [15:0] cpu_wdata,
    input wire gfx_req, gfx_write,
    input wire [17:0] gfx_addr,
    input wire [15:0] gfx_wdata,
    output wire [2:0] grant, owner,
    output wire ready, done, init_done, complete_now, chain_ok,
    output reg [2:0] completed_owner,
    output wire [15:0] rdata,
    output wire page_valid,
    output wire [8:0] open_page, refresh_row,
    output reg refresh_pending, refresh_overrun,
    output wire [3:0] cpu_wait,
    output wire [2:0] cpu_run,
    output wire cpu_urgent,cpu_page_hit,
    output wire [8:0] dram_addr,
    output wire ras_n,lcas_n,ucas_n,we_n,oe_n,
    inout wire [15:0] dq
);
    reg [7:0] refresh_ticks;
    wire [15:0] dq_out;
    wire dq_drive;
    wire [2:0] candidate;
    wire retire = MODE==0 ? done : complete_now;
    // Completion is tagged explicitly; the grant on a chaining edge
    // may be a different master than the read data now being returned.
    always @(posedge clk) begin
        if (reset) completed_owner<=0;
        else if (complete_now) completed_owner<=owner;
        else completed_owner<=0;
    end
    assign dq=dq_drive?dq_out:16'bz;
    // Fixed period independent of completion. One pending slot; sticky
    // overrun means a deadline epoch has been lost, not a safe recovery.
    always @(posedge clk) begin
        if (reset || !init_done) begin
            refresh_ticks<=0; refresh_pending<=0; refresh_overrun<=0;
        end else if (refresh_ticks==8'd159) begin
            refresh_ticks<=0;
            refresh_pending<=1;
            if (refresh_pending && !grant[2]) refresh_overrun<=1;
        end else begin
            refresh_ticks<=refresh_ticks+1'b1;
            if (grant[2]) refresh_pending<=0;
        end
    end
    rb_handoff_arbiter #(.MODE(MODE)) arb(
        .clk(clk),.reset(reset),.req({refresh_pending,gfx_req,cpu_req}),
        .ready(ready),.retire(retire),.page_valid(page_valid),
        .open_page(open_page),.cpu_page(cpu_addr[17:9]),.grant(grant),.candidate(candidate),
        .owner(owner),.cpu_wait(cpu_wait),.cpu_run(cpu_run),
        .cpu_urgent(cpu_urgent),.cpu_page_hit(cpu_page_hit));
    rb_dram_handoff #(.MODE(MODE)) dram(
        .clk(clk),.reset(reset),.start(|grant),.candidate_valid(|candidate),.refresh(candidate[2]),
        .write(candidate[0]?cpu_write:gfx_write),
        .word_addr(candidate[0]?cpu_addr:gfx_addr),
        .lanes(candidate[0]?cpu_lanes:2'b11),
        .wdata(candidate[0]?cpu_wdata:gfx_wdata),.dq_in(dq),.rdata(rdata),
        .ready(ready),.done(done),.init_done(init_done),.complete_now(complete_now),.chain_ok(chain_ok),
        .page_valid(page_valid),.open_page(open_page),.refresh_row(refresh_row),
        .dram_addr(dram_addr),.ras_n(ras_n),.lcas_n(lcas_n),.ucas_n(ucas_n),
        .we_n(we_n),.oe_n(oe_n),.dq_drive(dq_drive),.dq_out(dq_out));
endmodule
