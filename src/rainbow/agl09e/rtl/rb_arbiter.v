// AGL-09E candidate synchronous arbiter. Requests held until grant.
// grant is a combinational, one-hot acceptance at rising edge.
// owner remains set until a synchronous done; next grant on later edge.
// No DRAM waveforms, CDC, read/write data path or deadline guarantees.
module rb_arbiter(
    input wire clk, reset,
    input wire [2:0] req,  // bit 0 CPU, bit 1 graphics, bit 2 refresh
    input wire ready, done,
    output reg [2:0] grant,
    output reg [2:0] owner
);
    reg last_cpu;
    always @* begin
        grant = 3'b000;
        if (!reset && owner == 3'b000 && ready) begin
            if (req[2]) grant = 3'b100;
            else if (req[1] && (!req[0] || last_cpu)) grant = 3'b010;
            else if (req[0]) grant = 3'b001;
        end
    end
    always @(posedge clk) begin
        if (reset) begin
            owner <= 3'b000;
            last_cpu <= 1'b1;
        end else if (owner != 3'b000) begin
            if (done) owner <= 3'b000;
        end else if (grant != 3'b000) begin
            owner <= grant;
            if (grant[0]) last_cpu <= 1'b1;
            else if (grant[1]) last_cpu <= 1'b0;
        end
    end
endmodule
