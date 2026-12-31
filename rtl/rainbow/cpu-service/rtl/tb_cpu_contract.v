`timescale 1ns/1ps
// Serial CPU request at controller interface, not pin-level PHI2/RDY.
// Sweep all 160 refresh phases, four graphics patterns, read and write
// byte requests, preserving held request metadata and checking data.
module tb_cpu_contract;
    reg clk=0,reset=1;
    always #25 clk=~clk;
    reg cpu_req=0,cpu_write=0,gfx_req=0;
    reg [17:0] cpu_addr=0,gfx_addr=0;
    reg [1:0] cpu_lanes=1;
    reg [15:0] cpu_wdata=0;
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
    integer pattern=0,seq=0,phase,op,i,total=0,max_grant=0,max_done=0,max_read=0,max_write=0;
    integer reads=0,writes=0,used_chain=0;
    reg gfx_granted=0,prev_hold=0;
    reg [17:0] prev_addr=0;
    reg [17:0] issued_gfx_addr=0;
    always @(posedge clk)begin
        gfx_granted<=grant[1];
        if(!reset&&init_done)begin
            if(refresh_overrun)$fatal(1,"refresh overrun");
            if(prev_hold&&(!gfx_req||gfx_addr!==prev_addr))$fatal(1,"held GFX changed");
            if(grant[1])issued_gfx_addr<=gfx_addr;
            if(grant[1]&&complete_now&&owner[1])used_chain=used_chain+1;
        end
        prev_hold<=gfx_req&&!grant[1];prev_addr<=gfx_addr;
    end
    always @(negedge clk)begin
        if(reset||!init_done)gfx_req=0;
        else if(!gfx_req||gfx_granted)begin
            gfx_req=pattern!=3 || seq%5!=0;
            case(pattern)
                0:gfx_addr=18'h02000+(seq%128);
                1:gfx_addr=(seq%2?18'h02000:18'h04000)+(seq%128);
                2:gfx_addr=18'h10000+(seq%128);
                3:gfx_addr=(seq%3?18'h06000:18'h08000)+(seq%128);
            endcase
            seq=seq+1;
        end
    end
    task request;
        input integer p,wr;
        integer t,g;
        reg [15:0] old_word,expect_word,masked;
        reg finished;
        begin
            while(dut.refresh_ticks!=p)@(negedge clk);
            cpu_addr=18'h10100+(p%128);
            cpu_lanes=(p%2)?2'b10:2'b01;
            cpu_write=wr!=0;cpu_wdata=16'hca35 ^ p;
            old_word=memory.mem[cpu_addr];
            expect_word=(old_word & (cpu_lanes[0]?16'hff00:16'h00ff)) |
                        (cpu_wdata & (cpu_lanes[0]?16'h00ff:16'hff00));
            masked=old_word & (cpu_lanes[0]?16'h00ff:16'hff00);
            cpu_req=1;t=0;g=-1;finished=0;
            while(!finished)begin
                @(posedge clk);
                if(grant[0])begin
                    if(g>=0||!cpu_req)$fatal(1,"duplicated CPU grant");
                    g=t;
                    if(g>22)$fatal(1,"CPU grant deadline %0d",g);
                end
                @(negedge clk);
                if(g>=0)cpu_req=0;
                if(done&&completed_owner[0])begin
                    if(g<0)$fatal(1,"CPU completion before grant");
                    if(wr && memory.mem[cpu_addr]!==expect_word)$fatal(1,"masked write failed");
                    if(!wr && rdata!==masked)$fatal(1,"masked read failed");
                    if(t>28)$fatal(1,"CPU completion bound %0d",t);
                    if(g>max_grant)max_grant=g;
                    if(t>max_done)max_done=t;
                    if(wr)begin writes=writes+1;if(t>max_write)max_write=t;end
                    else begin reads=reads+1;if(t>max_read)max_read=t;end
                    finished=1;total=total+1;
                end
                if(t>28)$fatal(1,"CPU timeout");
                t=t+1;
            end
        end
    endtask
    initial begin
        for(i=0;i<262144;i=i+1)memory.mem[i]=16'hb37d ^ i;
        repeat(3)@(negedge clk);reset=0;wait(init_done);@(negedge clk);
        for(pattern=0;pattern<4;pattern=pattern+1)
            for(op=0;op<2;op=op+1)
                for(phase=0;phase<160;phase=phase+1)request(phase,op);
        if(total!=1280||reads!=640||writes!=640||!used_chain)$fatal(1,"coverage");
        $display("CPU_CONTRACT serial=%0d reads=%0d writes=%0d max_grant_ticks=%0d max_done_ticks=%0d max_read_ticks=%0d max_write_ticks=%0d gfx_chains=%0d",total,reads,writes,max_grant,max_done,max_read,max_write,used_chain);
        $display("PASS: 160 refresh phases x four graphics patterns x read/write; byte lanes, held request, bounded response, refresh");
        $finish;
    end
    initial begin #30000000;$fatal(1,"watchdog");end
endmodule
