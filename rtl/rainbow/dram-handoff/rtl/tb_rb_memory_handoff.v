`timescale 1ns/1ps
module tb_rb_memory_handoff #(parameter integer MODE=2);
    reg clk=0,reset=1;
    reg cpu_req=0,cpu_write=0,gfx_req=0,gfx_write=0;
    reg [17:0] cpu_addr=0,gfx_addr=0;
    reg [1:0] cpu_lanes=3;
    reg [15:0] cpu_wdata=0,gfx_wdata=0;
    wire [2:0] grant,owner,cpu_run;
    wire ready,done,init_done,page_valid,refresh_pending,refresh_overrun;
    wire complete_now,chain_ok;
    wire [2:0] completed_owner;
    integer chains=0;
    wire [15:0] rdata;
    wire [8:0] open_page,refresh_row,dram_addr;
    wire [3:0] cpu_wait;
    wire cpu_urgent,cpu_page_hit,ras_n,lcas_n,ucas_n,we_n,oe_n;
    wire [15:0] dq;
    integer checks=0,i,prior_refresh,dual_done;
    time start_time,last_grant_time=0,prev_accept=0,refresh_accept=0;
    integer intervals=0;
    time min_accept_spacing=64'hffffffffffffffff,max_accept_spacing=0;
    rb_memory_handoff #(.MODE(MODE)) dut(.*);
    fpm_dram_model memory(ras_n,lcas_n,ucas_n,we_n,oe_n,dram_addr,dq);
    always #25 clk=~clk;
    always @(negedge clk) if (init_done) begin
        if (refresh_overrun) $fatal(1,"refresh request overrun");
        if (page_valid && ras_n) $fatal(1,"page metadata incorrectly open");
        if (refresh_pending && owner==0 && ready && grant!==3'b100)
            $fatal(1,"refresh not granted first");
        if (done && completed_owner[2] && $time-25-refresh_accept!=300)
            $fatal(1,"refresh command latency !=300ns");
        if (dut.dq_drive && !oe_n) $fatal(1,"read/write drive overlap");
    end
    always @(posedge clk) if (!reset && MODE==2 && complete_now && refresh_pending)
        if(grant!=0) $fatal(1,"chain bypassed pending refresh");
    always @(posedge clk) if (!reset && grant!=0) begin
        if (owner!=0) begin
            if (MODE!=2 || !complete_now || !chain_ok)
                $fatal(1,"unsafe grant while owner active");
            chains=chains+1;
        end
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
            expected_time=(client==0 && mask==0)?50:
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
            while (!(done && completed_owner[client])) @(negedge clk);
            elapsed=$time-25-accepted; // done asserted preceding rising edge
            if (elapsed!=expected_time)
                $fatal(1,"access %h elapsed=%0t expected=%0t",address,elapsed,expected_time);
            if (!wr && rdata!==expected)
                $fatal(1,"data %h got %h expected %h",address,rdata,expected);
            checks=checks+1;
        end
    endtask
    // Keep next read queued BEFORE current operation completes.
    task read_stream;
        integer sent,received;
        time prior,spacing,expected_spacing;
        begin
            sent=0;received=0;prior=0;
            expected_spacing=MODE==0?200:MODE==1?150:100;
            @(negedge clk);gfx_req=1;gfx_write=0;gfx_addr=0;
            while (received<8) begin
                @(posedge clk);
                if (grant[2]) $fatal(1,"unexpected refresh during short stream");
                if (grant[1]) begin
                    if (prior!=0) begin
                        spacing=$time-prior;
                        if (spacing!=expected_spacing)
                            $fatal(1,"MODE %0d stream spacing %0d expected %0d",MODE,spacing,expected_spacing);
                    end
                    prior=$time;sent=sent+1;
                end
                @(negedge clk);
                if (done && completed_owner[1]) begin
                    if (rdata!==(16'ha100+(received%4)))
                        $fatal(1,"stream response %0d got %h",received,rdata);
                    received=received+1;
                end
                gfx_req=(sent<8);gfx_addr=sent%4;
            end
            if (sent!=8) $fatal(1,"stream accepted count mismatch");
            $display("PASS: MODE %0d eight queued same-row reads, spacing %0d ns",MODE,expected_spacing);
        end
    endtask
    // Pending read->write, write->read, read->new row, new row->old row.
    // Even MODE2 must use safe ordinary handoff for all these boundaries.
    task hazard_stream;
        integer sent,received;
        time prior,prior_service,expected_gap;
        reg [17:0] addr_list [0:4];
        reg [15:0] expected [0:4];
        begin
            addr_list[0]=0;addr_list[1]=0;addr_list[2]=0;
            addr_list[3]=18'h00200;addr_list[4]=0;
            expected[0]=16'ha100;expected[1]=0;expected[2]=16'hcafe;
            expected[3]=16'hb200;expected[4]=16'hcafe;
            sent=0;received=0;prior=0;prior_service=0;
            @(negedge clk);gfx_req=1;gfx_write=0;gfx_addr=0;gfx_wdata=16'hcafe;
            while(received<5) begin
                @(posedge clk);
                if(grant[2]) $fatal(1,"unexpected refresh during hazard test");
                if(grant[1]) begin
                    if(owner!=0) $fatal(1,"unsafe chaining across hazard");
                    if(prior!=0) begin
                        expected_gap=prior_service+(MODE==0?100:50);
                        if($time-prior!=expected_gap)
                            $fatal(1,"hazard gap %0d expected %0d",$time-prior,expected_gap);
                    end
                    prior=$time;
                    prior_service=(page_valid && open_page==gfx_addr[17:9])?100:250;
                    sent=sent+1;
                end
                @(negedge clk);
                if(done && completed_owner[1]) begin
                    if(received!=1 && rdata!==expected[received])
                        $fatal(1,"hazard response %0d got %h",received,rdata);
                    received=received+1;
                end
                gfx_req=(sent<5);
                if(sent<5) begin gfx_addr=addr_list[sent];gfx_write=(sent==1);end
            end
            if(sent!=5) $fatal(1,"hazard accepted count mismatch");
            $display("PASS: MODE %0d read/write turnaround and page change",MODE);
        end
    endtask
    task cross_owner;
        integer sent,received;
        time gfx_at,cpu_at;
        begin
            sent=0;received=0;gfx_at=0;cpu_at=0;
            @(negedge clk);gfx_req=1;gfx_write=0;gfx_addr=0;
            while(received<2) begin
                @(posedge clk);
                if(grant[2]) $fatal(1,"unexpected refresh during cross-owner test");
                if(grant[1]) begin gfx_at=$time;sent=sent+1;end
                if(grant[0]) begin cpu_at=$time;sent=sent+1;end
                @(negedge clk);
                if(done) begin
                    if(received==0 &&
                        (completed_owner!==3'b010 || rdata!==16'hcafe))
                        $fatal(1,"old graphics completion tag/data wrong");
                    if(received==0 && MODE==2 && owner!==3'b001)
                        $fatal(1,"same-edge different owner not observed");
                    if(received==1 &&
                        (completed_owner!==3'b001 || rdata!==16'h00fe))
                        $fatal(1,"new CPU completion tag/data wrong");
                    received=received+1;
                end
                gfx_req=(sent==0);
                cpu_req=(sent==1);cpu_write=0;cpu_addr=0;cpu_lanes=1;
            end
            if(sent!=2 || cpu_at-gfx_at!=(MODE==0?200:MODE==1?150:100))
                $fatal(1,"cross-owner spacing mismatch");
            $display("PASS: MODE %0d graphics-to-CPU completion tags and byte read",MODE);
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
            $dumpfile("rainbow_handoff.vcd");
            $dumpvars(0,tb_rb_memory_handoff);
        end
        // Preload four distinct words and one in another row. Return to row 0.
        for(i=0;i<4;i=i+1) access(0,1,i,3,16'ha100+i,0,0);
        access(0,1,18'h00200,3,16'hb200,0,0);
        access(0,0,0,3,0,16'ha100,0);
        read_stream;
        hazard_stream;
        cross_owner;
        // First read/write, consecutive row hits, early writes with byte masks.
        access(0,1,18'h00000,3,16'h1234,0,0);
        access(0,0,18'h00000,3,0,16'h1234,0);
        access(0,1,18'h00000,1,16'h00a5,0,0);
        access(0,1,18'h00000,2,16'h5a00,0,0);
        access(1,0,18'h00000,3,0,16'h5aa5,0);
        access(0,0,18'h00000,1,0,16'h00a5,0);
        access(0,0,18'h00000,2,0,16'h5a00,0);
        access(0,1,18'h001ff,3,16'hbcde,0,0);
        access(1,1,18'h00200,3,16'h6789,0,0);
        access(1,0,18'h00200,3,0,16'h6789,0);
        access(0,0,18'h001ff,3,0,16'hbcde,0);
        access(0,1,18'h3ffff,3,16'hf00d,0,0);
        access(1,0,18'h3ffff,3,0,16'hf00d,0);
        access(0,0,18'h00000,3,0,16'h5aa5,0);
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
            if (done && completed_owner[0]) begin
                if (rdata!==16'h5aa5) $fatal(1,"concurrent CPU data mismatch");
                dual_done=dual_done+1;
            end
            if (done && completed_owner[1]) begin
                if (rdata!==16'h6789) $fatal(1,"concurrent GFX data mismatch");
                dual_done=dual_done+1;
            end
        end
        $display("PASS: %0d serial data/timing checks (including preload) plus 2 contending clients",checks);
        $display("Serial task accept spacing min=%0d ns max=%0d ns (includes intervening groups)",min_accept_spacing,max_accept_spacing);
        if ($test$plusargs("WAVE")) begin
            if (MODE==2 && chains<8) $fatal(1,"insufficient chaining coverage");
            $display("PASS: directed waveform rainbow_handoff.vcd");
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
        if (MODE==2 && chains<8) $fatal(1,"insufficient chaining coverage");
        if (MODE!=2 && chains!=0) $fatal(1,"unexpected chaining");
        $display("PASS: MODE %0d integrated checks, chained grants=%0d",MODE,chains);
        $finish;
    end
    initial begin #12000000; $fatal(1,"watchdog timeout"); end
endmodule
