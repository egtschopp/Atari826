`timescale 1ns/1ps
// One outstanding shared-DRAM byte cycle. Bundled-data toggle CDC.
// reset is common; release only with CPU quiescent and DRAM initialized.
// CPU pad wrapper supplies the raw multiplexed data bus; external RDY is
// open drain (pull low or release), never actively driven high here.
module rb_cpu_bridge #(parameter integer EARLY_READ=0)(
    input wire clk, phi2, reset,
    input wire [15:0] a,
    input wire [7:0] cpu_d_in,
    input wire vda,vpa,rwb,dram_select, // decoded from bank/address during low
    output reg rdy_low,
    output wire cpu_d_oe,
    output reg [7:0] cpu_d_out,
    output wire cpu_req,cpu_write,
    output wire [17:0] cpu_addr,
    output wire [1:0] cpu_lanes,
    output wire [15:0] cpu_wdata,
    input wire cpu_grant,cpu_done,
    input wire [15:0] rdata
);
    // Address/bank sampled at rising PHI2. Write data at first falling
    // PHI2, after initial stall; do not resample on repeated wait clocks.
    reg selected, saved_write;
    reg [18:0] byte_addr;
    reg [7:0] saved_data;
    reg busy, fall_toggle, read_toggle;
    wire req_toggle=fall_toggle ^ read_toggle;
    (* ASYNC_REG="TRUE" *) reg req_meta,req_sync;
    reg inflight, ack_toggle;
    reg [7:0] response;
    // Response synchronizer uses two consecutive opposite PHI2 edges.
    // First-stage resolution budget is a half CPU clock; physical STA
    // and MTBF qualification required. Second stage is registered RDY.
    (* ASYNC_REG="TRUE" *) reg ack_meta;
    always @(negedge phi2 or posedge reset) begin
        if(reset)begin busy<=0;fall_toggle<=0;saved_data<=0;ack_meta<=0;end
        else begin
            ack_meta<=ack_toggle;
            if(busy)begin
                if(!rdy_low)busy<=0;
            end else if(selected)begin
                if(saved_write)saved_data<=cpu_d_in;
                if(!EARLY_READ||saved_write)fall_toggle<=~fall_toggle;
                busy<=1;
            end
        end
    end
    always @(posedge phi2 or posedge reset)begin
        if(reset)begin selected<=0;saved_write<=0;byte_addr<=0;rdy_low<=0;cpu_d_out<=0;read_toggle<=0;end
        else if(busy)begin
            rdy_low<=ack_meta!=req_toggle;
            if(ack_meta==req_toggle)cpu_d_out<=response;
        end else begin
            selected<=dram_select&&(vda||vpa);
            saved_write<=!rwb;
            byte_addr<={cpu_d_in[2:0],a};
            rdy_low<=dram_select&&(vda||vpa);
            if(EARLY_READ&&dram_select&&(vda||vpa)&&rwb)read_toggle<=~read_toggle;
        end
    end
    assign cpu_d_oe=!reset&&phi2&&busy&&selected&&!saved_write&&!rdy_low;
    assign cpu_req=!reset&&(req_sync!=ack_toggle)&&!inflight;
    assign cpu_write=saved_write;
    assign cpu_addr=byte_addr[18:1];
    assign cpu_lanes=byte_addr[0]?2'b10:2'b01;
    assign cpu_wdata={saved_data,saved_data};
    always @(posedge clk or posedge reset)begin
        if(reset)begin req_meta<=0;req_sync<=0;inflight<=0;ack_toggle<=0;response<=0;end
        else begin
            req_meta<=req_toggle;req_sync<=req_meta;
            if(cpu_req&&cpu_grant)inflight<=1;
            if(inflight&&cpu_done)begin
                response<=byte_addr[0]?rdata[15:8]:rdata[7:0];
                ack_toggle<=req_sync;
                inflight<=0;
            end
        end
    end
endmodule
