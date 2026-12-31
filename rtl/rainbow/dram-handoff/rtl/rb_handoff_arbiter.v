`timescale 1ns/1ps
// RSG-09A candidate; one outstanding external transaction.
// Synchronous req held until grant; ready and done synchronous.
// Page metadata is supplied by the future DRAM controller, not inferred here.
// CPU_AGE_TICKS=0 selects AGL-09E round robin.
// Otherwise age counts denied sampled CPU request edges (saturates).
// CPU_DRAIN_LIMIT=0 means no opportunistic limit, counter held at zero.
// MODE0 legacy registered retirement, MODE1/2 retire at completion edge.
// Candidate priority independent of ready; external eligibility must not bypass it.
module rb_handoff_arbiter #(
    parameter integer MODE=0,
    parameter [3:0] CPU_AGE_TICKS = 4'd8,
    parameter [2:0] CPU_DRAIN_LIMIT = 3'd4
)(
    input wire clk, reset,
    input wire [2:0] req, // [0] CPU, [1] graphics, [2] refresh
    input wire ready, retire,
    input wire page_valid,
    input wire [8:0] open_page, cpu_page,
    output wire [2:0] grant,
    output reg [2:0] candidate, owner,
    output reg [3:0] cpu_wait,
    output reg [2:0] cpu_run,
    output wire cpu_urgent, cpu_page_hit
);
    reg last_cpu;
    assign cpu_page_hit = page_valid && (open_page == cpu_page);
    assign cpu_urgent = req[0] && (CPU_AGE_TICKS != 0) &&
                        (cpu_wait >= CPU_AGE_TICKS);

    always @* begin
        candidate = 3'b000;
        if (!reset) begin
            if (req[2])
                candidate = 3'b100;
            else if (CPU_AGE_TICKS == 0) begin
                if (req[1] && (!req[0] || last_cpu))
                    candidate = 3'b010;
                else if (req[0])
                    candidate = 3'b001;
            end else if (req[0] && (!req[1] || cpu_urgent ||
                         (last_cpu && cpu_page_hit &&
                          ((CPU_DRAIN_LIMIT == 0) ||
                           (cpu_run < CPU_DRAIN_LIMIT)))))
                candidate = 3'b001;
            else if (req[1])
                candidate = 3'b010;
        end
    end

    assign grant=(!reset && ready && (owner==0 || (MODE!=0 && retire))) ?
                 candidate : 3'b000;
    always @(posedge clk) begin
        if (reset) begin
            owner <= 3'b000;
            last_cpu <= 1'b1;
            cpu_wait <= 4'd0;
            cpu_run <= 3'd0;
        end else begin
            // Count waiting edges, including while busy or ready is low.
            if (!req[0] || grant[0] || CPU_AGE_TICKS == 0)
                cpu_wait <= 4'd0;
            else if (cpu_wait < CPU_AGE_TICKS)
                cpu_wait <= cpu_wait + 4'd1;

            if (grant != 3'b000) begin
                owner <= grant;
                if (grant[0]) begin
                    last_cpu <= 1'b1;
                    if (cpu_run < CPU_DRAIN_LIMIT)
                        cpu_run <= cpu_run + 3'd1;
                end else begin
                    cpu_run <= 3'd0;
                    if (grant[1])
                        last_cpu <= 1'b0;
                    // Refresh resets run but preserves last CPU/GFX winner.
                end
            end else if (owner!=0 && retire) owner<=0;
        end
    end
endmodule
