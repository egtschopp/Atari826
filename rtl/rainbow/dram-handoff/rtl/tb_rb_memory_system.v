`timescale 1ns/1ps
module tb_rb_memory_system;
    reg clk=0,reset=1;
    reg cpu_req=0,cpu_write=0,gfx_req=0,gfx_write=0;
    reg [17:0] cpu_addr=0,gfx_addr=0;
    reg [1:0] cpu_lanes=3;
    reg [15:0] cpu_wdata=0,gfx_wdata=0;
    wire [2:0] grant,owner,cpu_run;
    wire ready,done,init_done,page_valid,refresh_pending,refresh_overrun;
    wire [15:0] rdata;
    wire [8:0] open_page,refresh_row,dram_addr;
    wire [3:0] cpu_wait;
    wire cpu_urgent,cpu_page_hit,ras_n,lcas_n,ucas_n,we_n,oe_n;
    wire [15:0] dq;
    integer checks=0,i,prior_refresh,dual_done;
    time start_time,last_grant_time=0,prev_accept=0,refresh_accept=0;
    integer intervals=0;
    time min_accept_spacing=64'hffffffffffffffff,max_accept_spacing=0;
    rb_memory_system dut(.*);
    fpm_dram_model memory(ras_n,lcas_n,ucas_n,we_n,oe_n,dram_addr,dq);
    always #25 clk=~clk;
    always @(negedge clk) if (init_done) begin
        if (refresh_overrun) $fatal(1,"refresh request overrun");
        if (page_valid && ras_n) $fatal(1,"page metadata incorrectly open");
        if (refresh_pending && owner==0 && ready && grant!==3'b100)
            $fatal(1,"refresh not granted first");
        if (done && owner[2] && $time-25-refresh_accept!=300)
            $fatal(1,"refresh command latency !=300ns");
        if (dut.dq_drive && !oe_n) $fatal(1,"read/write drive overlap");
    end
    always @(posedge clk) if (!reset && grant!=0) begin
        if (last_grant_time!=0 && $time-last_grant_time<100)
            $fatal(1,"invalid transfer spacing");
        last_grant_time=$time;
        if (grant[2]) refresh_accept=$time;
    end
    task access;
        input integer client; input wr;
        input [17:0] address; input [1:0] mask;
        input [15:0] data,expected;
        input integer latency; // 0 checks dynamically from actual page state.
        time accepted,elapsed,expected_time;
        begin
            @(negedge clk);
            if (client==0) begin
                cpu_req=1;cpu_write=wr;cpu_addr=address;
                cpu_lanes=mask;cpu_wdata=data;
            end else begin
                gfx_req=1;gfx_write=wr;gfx_addr=address;gfx_wdata=data;
            end
            @(posedge clk);
            while (grant[client]!==1'b1) @(posedge clk);
            accepted=$time;
            expected_time=(client==0 && mask==0)?0:
                (page_valid && open_page==address[17:9])?100:250;
            if (latency!=0 && expected_time!=latency)
                $fatal(1,"unexpected page hit/miss at accept");
            if (prev_accept!=0) begin
                if (accepted-prev_accept<min_accept_spacing)min_accept_spacing=accepted-prev_accept;
                if (accepted-prev_accept>max_accept_spacing)max_accept_spacing=accepted-prev_accept;
                intervals=intervals+1;
            end
            prev_accept=accepted;
            @(negedge clk);
            if (client==0) cpu_req=0; else gfx_req=0;
            while (!done) @(negedge clk);
            elapsed=$time-25-accepted; // done asserted preceding rising edge
            if (elapsed!=expected_time)
                $fatal(1,"access %h elapsed=%0t expected=%0t",address,elapsed,expected_time);
            if (!wr && rdata!==expected)
                $fatal(1,"data %h got %h expected %h",address,rdata,expected);
            checks=checks+1;
        end
    endtask
    initial begin
        // Full real 100us startup and eight RAS-only cycles, even for waveform run.
        repeat(3) @(negedge clk);
        reset=0;start_time=$time;
        wait(init_done); @(negedge clk);
        if (memory.first_ras_start-start_time<100000 || memory.refresh_count!=8)
            $fatal(1,"initialization sequence invalid");
        $display("PASS: 100us startup and 8 RAS-only initialization cycles");
        if ($test$plusargs("WAVE")) begin
            $dumpfile("rainbow_dram.vcd");
            $dumpvars(0,tb_rb_memory_system);
        end
        // First read/write, consecutive row hits, early writes with byte masks.
        access(0,1,18'h00000,3,16'h1234,0,250);
        access(0,0,18'h00000,3,0,16'h1234,100);
        access(0,1,18'h00000,1,16'h00a5,0,100);
        access(0,1,18'h00000,2,16'h5a00,0,100);
        access(1,0,18'h00000,3,0,16'h5aa5,100);
        access(0,0,18'h00000,1,0,16'h00a5,100);
        access(0,0,18'h00000,2,0,16'h5a00,100);
        access(0,1,18'h001ff,3,16'hbcde,0,100);
        access(1,1,18'h00200,3,16'h6789,0,250);
        access(1,0,18'h00200,3,0,16'h6789,100);
        access(0,0,18'h001ff,3,0,16'hbcde,250);
        access(0,1,18'h3ffff,3,16'hf00d,0,250);
        access(1,0,18'h3ffff,3,0,16'hf00d,100);
        access(0,0,18'h00000,3,0,16'h5aa5,250);
        access(0,0,18'h00000,0,0,0,0); // zero mask defined no-op
        // Simultaneous CPU and GFX compete after refresh is posted.
        @(negedge clk);
        while (!refresh_pending) @(negedge clk);
        cpu_req=1;cpu_addr=0;cpu_write=0;cpu_lanes=3;
        gfx_req=1;gfx_addr=18'h00200;gfx_write=0;
        dual_done=0;
        while (dual_done!=2) begin
            @(posedge clk);
            if (grant[0]) begin @(negedge clk);cpu_req=0;end
            else if (grant[1]) begin @(negedge clk);gfx_req=0;end
            else @(negedge clk);
            if (done && owner[0]) begin
                if (rdata!==16'h5aa5) $fatal(1,"concurrent CPU data mismatch");
                dual_done=dual_done+1;
            end
            if (done && owner[1]) begin
                if (rdata!==16'h6789) $fatal(1,"concurrent GFX data mismatch");
                dual_done=dual_done+1;
            end
        end
        $display("PASS: %0d directed data/timing checks plus 2 contending clients",checks);
        $display("Observed directed accept spacing min=%0d ns max=%0d ns",min_accept_spacing,max_accept_spacing);
        if ($test$plusargs("WAVE")) begin
            $display("PASS: directed waveform rainbow_dram.vcd");
            $finish;
        end
        // Continued traffic across periodic refreshes; no direct write of
        // model memory from TB, all data sent through controller.
        prior_refresh=memory.refresh_count;
        for(i=0;i<400;i=i+1) access(i%2,0,18'h00000,3,0,16'h5aa5,0);
        if (memory.refresh_count-prior_refresh<5) $fatal(1,"refresh not exercised under traffic");
        $display("PASS: 400 read transactions across periodic refresh");
        // Two complete 512-row passes plus initialization.
        wait(memory.refresh_count>=1032); @(negedge clk);
        for(i=0;i<512;i=i+1) if (memory.visits[i]<2)
            $fatal(1,"refresh row %0d not visited twice",i);
        $display("PASS: 512 rows refreshed at least twice, max row interval=%0d ns",memory.max_refresh_gap);
        $display("PASS: RAINBOW page controller + arbiter integrated functional checks");
        $finish;
    end
    initial begin #12000000; $fatal(1,"watchdog timeout"); end
endmodule
