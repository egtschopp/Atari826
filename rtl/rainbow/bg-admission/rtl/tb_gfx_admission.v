`timescale 1ns/1ps
module tb_gfx_admission;
    reg clk=0,reset=1,src_valid=0,src_transition=0,transition_boundary=0;
    always #25 clk=~clk;
    reg [17:0] src_addr=0;
    reg gfx_grant=0,cpu_req=1,refresh_pending=0,page_valid=1;
    reg [2:0] owner=3'b010,completed_owner=0;
    reg [8:0] open_page=9'h012;
    reg done=0;
    reg [15:0] rdata=16'hcafe;
    wire src_ready,prepared_valid,gfx_req,rsp_valid,speculative,blocked;
    wire [15:0] rsp_data;
    wire [17:0] gfx_addr;
    rb_gfx_admission #(.POLICY(3)) dut(.*);
    initial begin
        repeat(2)@(negedge clk);reset=0;
        src_valid=1;src_transition=1;src_addr=18'h02408;
        @(negedge clk);src_valid=0;src_addr=18'h3ffff;
        if(!prepared_valid||!speculative||!blocked||gfx_req||src_ready||gfx_addr!=18'h02408)
            $fatal(1,"failed preparation behind CPU");
        cpu_req=0;open_page=9'h013;#1;if(gfx_req)$fatal(1,"wrong page allowed");
        open_page=9'h012;owner=3'b001;#1;if(gfx_req)$fatal(1,"CPU owner allowed");
        owner=3'b010;refresh_pending=1;#1;if(gfx_req)$fatal(1,"refresh allowed");
        refresh_pending=0;#1;if(!gfx_req||blocked)$fatal(1,"same page chain opportunity absent");
        // Eligibility may change without withdrawing the prepared address.
        cpu_req=1;@(negedge clk);
        if(!prepared_valid||!blocked||gfx_req||gfx_addr!=18'h02408)$fatal(1,"withheld address changed");
        transition_boundary=1;@(negedge clk);transition_boundary=0;
        if(!blocked||!speculative)$fatal(1,"release too early");
        @(negedge clk);
        if(blocked||speculative||!gfx_req||gfx_addr!=18'h02408)$fatal(1,"ordinary request did not release");
        // A simultaneous grant and replacement takes the new tag.
        gfx_grant=1;src_valid=1;src_transition=1;src_addr=18'h02409;
        @(negedge clk);gfx_grant=0;src_valid=0;
        if(!blocked||!prepared_valid||gfx_addr!=18'h02409)$fatal(1,"replacement tag lost");
        cpu_req=0;#1;if(!gfx_req)$fatal(1,"replacement did not become eligible");
        gfx_grant=1;@(negedge clk);gfx_grant=0;
        if(prepared_valid||gfx_req||!src_ready)$fatal(1,"latch did not drain");
        done=1;completed_owner=3'b010;#1;
        if(!rsp_valid||rsp_data!=16'hcafe)$fatal(1,"response route");
        completed_owner=3'b001;#1;if(rsp_valid)$fatal(1,"CPU response leak");
        $display("PASS: independent preparation, CPU/page/owner/refresh guard, held address, delayed release, replacement, response routing");
        $finish;
    end
    initial begin #100000;$fatal(1,"timeout");end
endmodule
