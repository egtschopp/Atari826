`timescale 1ns/1ps
// Read-only one-entry lookahead between a predecoded graphics miss
// producer and the existing rb_memory_handoff interface.
// Producer holds src_valid/address until src_ready sampled high.
// One pending address; no data FIFO or extra outstanding DRAM access.
// All responses are in order and must be consumed (no response stalls).
module rb_gfx_lookahead(
    input wire clk, reset,
    input wire src_valid,
    input wire [17:0] src_addr,
    output wire src_ready,
    output wire gfx_req,
    output wire [17:0] gfx_addr,
    input wire gfx_grant,
    input wire done,
    input wire [2:0] completed_owner,
    input wire [15:0] rdata,
    output wire rsp_valid,
    output wire [15:0] rsp_data
);
    reg pending_valid;
    reg [17:0] pending_addr;
    wire take = src_valid && src_ready;
    wire issue = gfx_req && gfx_grant;
    assign src_ready = !reset && (!pending_valid || gfx_grant);
    assign gfx_req = !reset && pending_valid;
    assign gfx_addr = pending_addr;
    assign rsp_valid = !reset && done && completed_owner[1];
    assign rsp_data = rdata;
    always @(posedge clk) begin
        if (reset) begin
            pending_valid <= 0;
            pending_addr <= 0;
        end else begin
            if (take) begin
                pending_addr <= src_addr;
                pending_valid <= 1;
            end else if (issue) pending_valid <= 0;
        end
    end
endmodule
