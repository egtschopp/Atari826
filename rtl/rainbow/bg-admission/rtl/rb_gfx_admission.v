`timescale 1ns/1ps
// One existing pending address latch, separate eligibility to arbiter.
// Tag only the three *new* transition lookaheads, not historical
// intra-batch lookahead. Eligibility can change; pending_valid/address
// remain stable through denial and backpressure. No data FIFO.
// POLICY 0 no guard; 1 no pending CPU/refresh; 2 also no CPU owner and
// same currently open page; 3 only a same-page graphics-owner chain
// opportunity; 4 preparation-only, no early physical admission.
module rb_gfx_admission #(parameter integer POLICY=1)(
    input wire clk, reset,
    input wire src_valid,src_transition,transition_boundary,
    input wire [17:0] src_addr,
    output wire src_ready,
    output wire prepared_valid,
    output wire gfx_req,
    output wire [17:0] gfx_addr,
    input wire gfx_grant,
    input wire cpu_req,refresh_pending,page_valid,
    input wire [2:0] owner,
    input wire [8:0] open_page,
    input wire done,
    input wire [2:0] completed_owner,
    input wire [15:0] rdata,
    output wire rsp_valid,
    output wire [15:0] rsp_data,
    output wire speculative,blocked
);
    reg pending_valid,pending_transition,release_d;
    reg [17:0] pending_addr;
    wire take=src_valid && src_ready;
    wire issue=gfx_req && gfx_grant;
    wire no_cpu=!cpu_req && !refresh_pending;
    wire page_safe=page_valid && open_page==pending_addr[17:9];
    wire eligible=POLICY==0 || (POLICY==1 && no_cpu) ||
        (POLICY==2 && no_cpu && !owner[0] && page_safe) ||
        (POLICY==3 && no_cpu && owner[1] && page_safe);
    assign src_ready=!reset && (!pending_valid || gfx_grant);
    assign prepared_valid=!reset && pending_valid;
    assign speculative=prepared_valid && pending_transition;
    assign blocked=speculative && !eligible;
    assign gfx_req=prepared_valid && !blocked;
    assign gfx_addr=pending_addr;
    assign rsp_valid=!reset && done && completed_owner[1];
    assign rsp_data=rdata;
    always @(posedge clk)begin
        if(reset)begin
            pending_valid<=0;pending_addr<=0;pending_transition<=0;release_d<=0;
        end else begin
            // Boundary at T: ordinary source can enter latch at T+1;
            // physical eligibility at T+2. Clear old tag at T+1.
            // A replacement request takes its own independent tag.
            release_d<=transition_boundary;
            if(take)begin
                pending_addr<=src_addr;
                pending_valid<=1;
                pending_transition<=src_transition;
            end else if(issue)begin
                pending_valid<=0;pending_transition<=0;
            end else if(release_d)pending_transition<=0;
        end
    end
endmodule
