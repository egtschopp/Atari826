`timescale 1ns/1ps
// Directed reachable worst case: page-miss graphics grants separated by
// six clocks, last grant on final nonurgent edge; refresh at same edge.
module tb_cpu_envelope #(parameter integer AGE=8, WR=0);
    reg clk=0,reset=1;
    always #25 clk=~clk;
    reg cpu_req=0,cpu_write=0,gfx_req=0;
    reg [17:0] cpu_addr=18'h10000,gfx_addr=18'h02000;
    reg [1:0] cpu_lanes=2'b01;
    reg [15:0] cpu_wdata=16'h0035;
    wire [2:0] grant,owner,completed_owner,cpu_run;
    wire ready,done,init_done,complete_now,chain_ok,page_valid,refresh_pending,refresh_overrun;
    wire [8:0] open_page,refresh_row,dram_addr;
    wire [3:0] cpu_wait;
    wire cpu_urgent,cpu_page_hit,ras_n,lcas_n,ucas_n,we_n,oe_n;
    wire [15:0] rdata,dq;
    rb_memory_handoff #(.MODE(2)) dut(
        .clk(clk),.reset(reset),.cpu_req(cpu_req),.cpu_write(cpu_write),
        .cpu_addr(cpu_addr),.cpu_lanes(cpu_lanes),.cpu_wdata(cpu_wdata),
        .gfx_req(gfx_req),.gfx_write(1'b0),.gfx_addr(gfx_addr),.gfx_wdata(16'b0),
        .grant(grant),.owner(owner),.ready(ready),.done(done),.init_done(init_done),
        .complete_now(complete_now),.chain_ok(chain_ok),.completed_owner(completed_owner),
        .rdata(rdata),.page_valid(page_valid),.open_page(open_page),.refresh_row(refresh_row),
        .refresh_pending(refresh_pending),.refresh_overrun(refresh_overrun),.cpu_wait(cpu_wait),
        .cpu_run(cpu_run),.cpu_urgent(cpu_urgent),.cpu_page_hit(cpu_page_hit),
        .dram_addr(dram_addr),.ras_n(ras_n),.lcas_n(lcas_n),.ucas_n(ucas_n),.we_n(we_n),.oe_n(oe_n),.dq(dq));
    fpm_dram_model memory(ras_n,lcas_n,ucas_n,we_n,oe_n,dram_addr,dq);

    integer t, g=-1, d=-1, retire=-1, i, gfx_grants=0, first_cpu=13-AGE;
    reg g_taken=0,c_taken=0;
    initial begin
        for(i=0;i<262144;i=i+1)memory.mem[i]=16'hb37d ^ i;
        repeat(3)@(negedge clk);reset=0;wait(init_done);
        // Idle after startup, real refresh counter, no force or deposits.
        while(dut.refresh_ticks!=147)@(negedge clk);
        gfx_req=1; cpu_write=WR!=0;
        for(t=0;t<50;t=t+1)begin
            if(t==first_cpu)cpu_req=1;
            @(posedge clk);
            if(refresh_overrun)$fatal(1,"refresh overrun");
            g_taken=grant[1]; c_taken=grant[0];
            if(grant[1])gfx_grants=gfx_grants+1;
            if(grant[0])begin
                if(g>=0||!cpu_req)$fatal(1,"duplicate CPU grant");
                g=t-first_cpu;
            end
            $display("WITNESS_EDGE age=%0d wr=%0d t=%0d phase=%0d wait=%0d state=%0d owner=%b grant=%b refresh=%b done=%b",
                AGE,WR,t-first_cpu,dut.refresh_ticks,cpu_wait,dut.dram.state,owner,grant,refresh_pending,done);
            if(complete_now&&owner[0])retire=t-first_cpu;
            if(done&&completed_owner[0])begin
                d=t-first_cpu;
                if(WR && memory.mem[cpu_addr]!==16'hb335)$fatal(1,"write byte mismatch");
                if(!WR && rdata!==16'h007d)$fatal(1,"read byte mismatch");
                if(g!=AGE+12||d!=AGE+18||retire!=AGE+17)$fatal(1,"witness schedule unexpected g=%0d d=%0d",g,d);
                $display("ENVELOPE_WITNESS age=%0d write=%0d grant_ticks=%0d done_ticks=%0d retire_ticks=%0d gfx_grants=%0d",AGE,WR,g,d,retire,gfx_grants);
                $finish;
            end
            @(negedge clk);
            if(g_taken)gfx_addr=(gfx_addr==18'h02000)?18'h04000:18'h02000;
            if(c_taken)cpu_req=0;
        end
        $fatal(1,"witness timeout");
    end
endmodule
