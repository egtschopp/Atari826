`timescale 1ns/1ps
module tb_rb_gfx_lookahead #(parameter integer MODE=2);
    reg clk=0,reset=1;
    always #25 clk=~clk;
    reg cpu_req=0,cpu_write=0;
    reg [17:0] cpu_addr=0;
    reg [1:0] cpu_lanes=3;
    reg [15:0] cpu_wdata=0;
    wire gfx_req,src_ready,rsp_valid;
    wire [17:0] gfx_addr;
    wire [15:0] rsp_data;
    wire [2:0] grant,owner,completed_owner,cpu_run;
    wire ready,done,init_done,complete_now,chain_ok,page_valid;
    wire refresh_pending,refresh_overrun,cpu_urgent,cpu_page_hit;
    wire [8:0] open_page,refresh_row,dram_addr;
    wire [3:0] cpu_wait;
    wire [15:0] rdata,dq;
    wire ras_n,lcas_n,ucas_n,we_n,oe_n;
    rb_memory_handoff #(.MODE(MODE)) dut(
        .clk(clk),.reset(reset),.cpu_req(cpu_req),.cpu_write(cpu_write),
        .cpu_addr(cpu_addr),.cpu_lanes(cpu_lanes),.cpu_wdata(cpu_wdata),
        .gfx_req(gfx_req),.gfx_write(1'b0),.gfx_addr(gfx_addr),.gfx_wdata(16'b0),
        .grant(grant),.owner(owner),.ready(ready),.done(done),.init_done(init_done),
        .complete_now(complete_now),.chain_ok(chain_ok),.completed_owner(completed_owner),
        .rdata(rdata),.page_valid(page_valid),.open_page(open_page),.refresh_row(refresh_row),
        .refresh_pending(refresh_pending),.refresh_overrun(refresh_overrun),
        .cpu_wait(cpu_wait),.cpu_run(cpu_run),.cpu_urgent(cpu_urgent),.cpu_page_hit(cpu_page_hit),
        .dram_addr(dram_addr),.ras_n(ras_n),.lcas_n(lcas_n),.ucas_n(ucas_n),
        .we_n(we_n),.oe_n(oe_n),.dq(dq));
    fpm_dram_model memory(ras_n,lcas_n,ucas_n,we_n,oe_n,dram_addr,dq);

    integer accepted=0,issued=0,received=0,total=0,pattern=0;
    integer refills=0,stalls=0,eligible=0,chains=0,ordinary=0,refresh_grants=0;
    integer cpu_grants=0, cross_owner=0, cross_to_cpu=0, same_row_intervals=0, i;
    time first_accept=0,last_accept=0,prev_accept=0,min_spacing,max_spacing,expected_spacing;
    reg running=0,serial=0,verify_spacing=0;
    reg was_stalled=0;
    reg [17:0] held_addr;
    function [17:0] address;
        input integer index;
        input integer kind;
        begin
            // two known rows; block boundaries force row changes.
            address=(kind==1 && ((index/16)%2))?18'h00200+(index%8):index%8;
            if(kind==2) address=((index%3)==0)?18'h00200+(index%8):index%8;
        end
    endfunction
    function [15:0] value;
        input [17:0] addr;
        begin value=16'ha000 ^ addr[15:0];end
    endfunction
    // Sender is a synthetic independent address producer: advances
    // only on ready/valid, never on the DRAM completion in queued mode.
    wire src_valid=running && accepted<total && (!serial || accepted==received ||
        (rsp_valid && accepted==received+1));
    wire [17:0] src_addr=address(accepted,pattern);
    rb_gfx_lookahead look(
        .clk(clk),.reset(reset),.src_valid(src_valid),.src_addr(src_addr),
        .src_ready(src_ready),.gfx_req(gfx_req),.gfx_addr(gfx_addr),
        .gfx_grant(grant[1]),.done(done),.completed_owner(completed_owner),.rdata(rdata),
        .rsp_valid(rsp_valid),.rsp_data(rsp_data));

    // Read the controller's registered response at the following rising
    // edge. Compare graphics data to the original accepted address, not
    // the current owner or current pending address.
    always @(posedge clk) begin
        if(reset) was_stalled=0;
        else begin
            if(refresh_overrun) $fatal(1,"refresh overrun");
            if(complete_now && refresh_pending && grant!=0)
                $fatal(1,"chain bypassed refresh");
            if(rsp_valid !== (done && completed_owner[1])) $fatal(1,"wrong completion tag");
            if(was_stalled && (!gfx_req || gfx_addr!==held_addr))
                $fatal(1,"pending request changed without grant");
            was_stalled=gfx_req && !grant[1];held_addr=gfx_addr;
            if(running) begin
                if(issued>accepted || received>issued || accepted-issued>1 ||
                   issued-received>2 || (issued-received==2 && !rsp_valid))
                    $fatal(1,"one pending / one outstanding plus registered response invariant violated");
                if(gfx_req && !grant[1]) stalls=stalls+1;
                if(grant[2]) refresh_grants=refresh_grants+1;
                if(grant[0]) begin
                    cpu_grants=cpu_grants+1;
                    if(owner[1]) cross_to_cpu=cross_to_cpu+1;
                end
                if(complete_now && owner[1] && chain_ok && dut.candidate[1]) begin
                    eligible=eligible+1;
                    if(!grant[1]) $fatal(1,"eligible graphics chain missed");
                end
                if(rsp_valid) begin
                    if(received>=issued) $fatal(1,"response without accepted read");
                    if(rsp_data!==value(address(received,pattern)))
                        $fatal(1,"response %0d got %h expected %h",received,rsp_data,value(address(received,pattern)));
                    received<=received+1;
                end
                if(grant[1]) begin
                    if(!gfx_req || issued>=accepted || gfx_addr!==address(issued,pattern))
                        $fatal(1,"dropped, duplicated or reordered request %0d addr=%h",issued,gfx_addr);
                    if(owner!=0) begin
                        if(MODE!=2 || !chain_ok || !complete_now)
                            $fatal(1,"unsafe chain");
                        if(owner[1]) chains=chains+1;
                        else cross_owner=cross_owner+1;
                    end else ordinary=ordinary+1;
                    if(src_valid && src_ready) refills=refills+1;
                    if(issued==0) first_accept=$time;
                    if(verify_spacing && issued>=2) begin
                        if($time-prev_accept!=expected_spacing)
                            $fatal(1,"MODE %0d serial=%0d gap %0d ns expected %0d",MODE,serial,$time-prev_accept,expected_spacing);
                        same_row_intervals=same_row_intervals+1;
                        if($time-prev_accept<min_spacing) min_spacing=$time-prev_accept;
                        if($time-prev_accept>max_spacing) max_spacing=$time-prev_accept;
                    end
                    prev_accept=$time;last_accept=$time;issued<=issued+1;
                end
                if(src_valid && src_ready) accepted<=accepted+1;
            end
        end
    end
    // CPU task drives only on falling edge. All test data written through
    // qualified controller; no direct memory model preload.
    task cpu_access;
        input wr;input [17:0] addr;input [15:0] data;
        begin
            @(negedge clk);
            cpu_req=1;cpu_addr=addr;cpu_write=wr;cpu_wdata=data;cpu_lanes=3;
            @(posedge clk);while(!grant[0]) @(posedge clk);
            @(negedge clk);cpu_req=0;
            while(!(done && completed_owner[0])) @(negedge clk);
            if(!wr && rdata!==data) $fatal(1,"CPU data %h expected %h",rdata,data);
        end
    endtask
    task align_after_refresh;
        begin
            @(negedge clk);
            while(!(done && completed_owner[2])) @(negedge clk);
        end
    endtask
    task stream;
        input integer count,kind;
        input serial_input,spacing_check;
        begin
            @(negedge clk);
            total=count;pattern=kind;serial=serial_input;verify_spacing=spacing_check;
            accepted=0;issued=0;received=0;refills=0;stalls=0;eligible=0;chains=0;ordinary=0;
            refresh_grants=0;cpu_grants=0;cross_owner=0;cross_to_cpu=0;same_row_intervals=0;
            first_accept=0;last_accept=0;prev_accept=0;min_spacing=64'hffffffffffffffff;max_spacing=0;
            // Serial adapter: wait for the registered response before
            // enqueueing, then allow one full tick to issue pending address.
            expected_spacing=serial_input?200:(MODE==0?200:MODE==1?150:100);
            running=1;
            while(received<count) @(negedge clk);
            running=0;
            if(accepted!=count || issued!=count || received!=count || gfx_req)
                $fatal(1,"stream failed to drain");
            if(eligible!=chains) $fatal(1,"eligible chain count mismatch");
            if(MODE!=2 && (chains!=0 || cross_owner!=0)) $fatal(1,"chain outside mode 2");
            if(spacing_check) begin
                if(same_row_intervals!=count-2 || min_spacing!=expected_spacing || max_spacing!=expected_spacing)
                    $fatal(1,"steady spacing coverage");
                if(!serial_input && refills!=count-1) $fatal(1,"simultaneous refill coverage");
                if(MODE==2 && !serial_input && chains!=count-1)
                    $fatal(1,"did not chain every same-row successor");
                if(serial_input && chains!=0) $fatal(1,"serial chain unexpected");
                $display("PASS: MODE %0d serial=%0d %0d reads; steady spacing %0d ns, chains=%0d/%0d, refills=%0d",
                    MODE,serial_input,count,min_spacing,chains,count-1,refills);
            end else begin
                if(stalls==0 || refresh_grants==0 || refills==0) $fatal(1,"stress coverage missing");
                if(MODE==2 && (chains==0 || eligible==0)) $fatal(1,"stress did not chain");
                if(kind==2 && cpu_grants==0) $fatal(1,"CPU contention coverage missing");
                $display("PASS: MODE %0d stress pattern=%0d reads=%0d chains=%0d eligible=%0d cpu_to_gfx=%0d gfx_to_cpu=%0d ordinary=%0d stalls=%0d refresh=%0d CPU=%0d span=%0d ns",
                    MODE,kind,count,chains,eligible,cross_owner,cross_to_cpu,ordinary,stalls,refresh_grants,cpu_grants,last_accept-first_accept);
            end
        end
    endtask
    initial begin
        repeat(3) @(negedge clk);reset=0;
        wait(init_done);@(negedge clk);
        if(memory.refresh_count!=8) $fatal(1,"startup refresh count");
        for(i=0;i<8;i=i+1) begin
            cpu_access(1,i,value(i));
            cpu_access(1,18'h00200+i,value(18'h00200+i));
        end
        cpu_access(1,18'h00400,16'hdead);
        align_after_refresh;
        if($test$plusargs("WAVE")) begin
            $dumpfile("rainbow_lookahead.vcd");
            $dumpvars(0,tb_rb_gfx_lookahead);
        end
        stream(12,0,0,1);
        if(MODE==2) begin
            align_after_refresh;
            stream(12,0,1,1);
        end
        if($test$plusargs("WAVE")) begin
            $display("PASS: directed lookahead waveform");$finish;
        end
        stream(512,1,0,0);
        fork
            stream(1024,2,0,0);
            begin : contention
                integer j;
                for(j=0;j<300;j=j+1) begin
                    cpu_access(0,18'h00400,16'hdead);
                    // Same-row CPU reads interleaved with graphics, then
                    // separate-row writes. All writes to CPU-only word.
                    cpu_access(0,18'h00000,value(0));
                    cpu_access(1,18'h00400,16'hdead);
                end
            end
        join
        $display("PASS: MODE %0d graphics lookahead integration",MODE);
        $finish;
    end
    initial begin #12000000;$fatal(1,"watchdog timeout");end
endmodule
