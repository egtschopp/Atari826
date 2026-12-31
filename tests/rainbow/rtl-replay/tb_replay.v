`timescale 1ns/1ps
// Behavioral producer and cache around unchanged, actual RTL arbiter,
// DRAM sequencer and pending latch. No synthesized cache is claimed.
module tb_replay #(parameter integer MODE=2, LOOK=1);
    reg clk=0,reset=1;
    always #25 clk=~clk;
    reg cpu_req=0;
    reg [17:0] cpu_addr=0;
    reg src_valid=0;
    reg [17:0] src_addr=0;
    wire src_ready,gfx_req,rsp_valid;
    wire [17:0] gfx_addr;
    wire [15:0] rsp_data,rdata,dq;
    wire [2:0] grant,owner,completed_owner,cpu_run;
    wire ready,done,init_done,complete_now,chain_ok,page_valid,refresh_pending,refresh_overrun;
    wire [8:0] open_page,refresh_row,dram_addr;
    wire [3:0] cpu_wait;
    wire cpu_urgent,cpu_page_hit,ras_n,lcas_n,ucas_n,we_n,oe_n;
    rb_memory_handoff #(.MODE(MODE)) dut(
        .clk(clk),.reset(reset),.cpu_req(cpu_req),.cpu_write(1'b0),
        .cpu_addr(cpu_addr),.cpu_lanes(2'b11),.cpu_wdata(16'b0),
        .gfx_req(gfx_req),.gfx_write(1'b0),.gfx_addr(gfx_addr),.gfx_wdata(16'b0),
        .grant(grant),.owner(owner),.ready(ready),.done(done),.init_done(init_done),
        .complete_now(complete_now),.chain_ok(chain_ok),.completed_owner(completed_owner),
        .rdata(rdata),.page_valid(page_valid),.open_page(open_page),.refresh_row(refresh_row),
        .refresh_pending(refresh_pending),.refresh_overrun(refresh_overrun),.cpu_wait(cpu_wait),
        .cpu_run(cpu_run),.cpu_urgent(cpu_urgent),.cpu_page_hit(cpu_page_hit),
        .dram_addr(dram_addr),.ras_n(ras_n),.lcas_n(lcas_n),.ucas_n(ucas_n),
        .we_n(we_n),.oe_n(oe_n),.dq(dq));
    rb_gfx_lookahead look(.clk(clk),.reset(reset),.src_valid(src_valid),.src_addr(src_addr),
        .src_ready(src_ready),.gfx_req(gfx_req),.gfx_addr(gfx_addr),.gfx_grant(grant[1]),
        .done(done),.completed_owner(completed_owner),.rdata(rdata),.rsp_valid(rsp_valid),.rsp_data(rsp_data));
    fpm_dram_model memory(ras_n,lcas_n,ucas_n,we_n,oe_n,dram_addr,dq);

    integer fd,outf,rc,i,j,n,bg_words,map_words,period,clear_cache,pre,sprites,width,windows=0;
    reg [1023:0] input_path,output_path,group_name;
    reg [17:0] words[0:4095];
    integer kinds[0:4095];
    reg [17:0] tags[0:63];
    reg [63:0] valid=0;
    integer submitted,retired,flight,cpu_arrived,cpu_issued,cpu_done,hit_count,miss_count;
    integer finish_tick,max_cpu,chain_count,eligible,refresh_count,dep_stall,stall_edges,missed_chain_empty;
    integer saved_done,saved_cpu,saved_pending,saved_finish,saved_hits,saved_misses;
    integer tick,slot_now;
    reg held=0;
    reg [17:0] held_addr;
    function integer slot;
        input integer idx;
        begin
            if(map_words==0)slot=words[idx]%64;
            else slot=(kinds[idx]==1?32:0)+(words[idx]%32);
        end
    endfunction
    function [15:0] data_word;
        input [17:0] a;
        begin data_word=16'hb37d ^ a[15:0] ^ {14'b0,a[17:16]};end
    endfunction
    always @(posedge clk) if(!reset && init_done)begin
        if(refresh_overrun) $fatal(1,"refresh overrun");
        if(complete_now && refresh_pending && grant!=0)$fatal(1,"refresh bypass");
        if(held && (!gfx_req||gfx_addr!==held_addr))$fatal(1,"held pending address changed");
        held <= gfx_req&&!grant[1];held_addr<=gfx_addr;
    end

    // Called at falling edge; sample grants on rising edge; consume
    // registered return data at following falling edge. The behavioral
    // cache can prepare one independent miss per tick. A next hit waits
    // for older requests, as does a miss to the older request's slot.
    task step;
        input integer t;
        input measure,offer;
        reg hit_now,took;
        integer s,lat;
        begin
            hit_now=0;
            if(offer && t%period==0)cpu_arrived=cpu_arrived+1;
            cpu_req=cpu_issued<cpu_arrived;
            cpu_addr=18'h10000+(cpu_issued%256);
            // Maintain a source offer until accepted even at the cutoff.
            if(!src_valid && offer && submitted<n)begin
                s=slot(submitted);
                if(submitted==retired)begin
                    if(valid[s] && tags[s]==words[submitted])hit_now=1;
                    else begin src_valid=1;src_addr=words[submitted];end
                end else if(LOOK && submitted==retired+1) begin
                    if(s==slot(retired))dep_stall=dep_stall+1;
                    else if(!(valid[s] && tags[s]==words[submitted]))begin
                        src_valid=1;src_addr=words[submitted];
                    end
                end
            end
            @(posedge clk);
            if(t==0 && !grant[2])$fatal(1,"window not refresh aligned");
            took=src_valid&&src_ready;
            if(grant[2] && measure)refresh_count=refresh_count+1;
            if(measure && gfx_req && !grant[1])stall_edges=stall_edges+1;
            if(measure && complete_now && owner[1] && chain_ok && dut.candidate[1])begin
                eligible=eligible+1;
                if(!grant[1])$fatal(1,"missed eligible presented chain");
            end
            if(measure && MODE==2 && complete_now && owner[1] && !gfx_req && submitted<n)
                missed_chain_empty=missed_chain_empty+1; // diagnostic, not necessarily chainable
            if(grant[1])begin
                if(retired+flight>=submitted || gfx_addr!==words[retired+flight])
                    $fatal(1,"issue order mismatch group=%s retired=%0d flight=%0d submitted=%0d",group_name,retired,flight,submitted);
                if(owner!=0)begin
                    if(MODE!=2 || !complete_now || !chain_ok)$fatal(1,"unsafe chain");
                    if(measure && owner[1])chain_count=chain_count+1;
                end
                flight=flight+1;
            end
            if(grant[0])begin
                if(cpu_issued>=cpu_arrived)$fatal(1,"CPU grant without pending request");
                cpu_issued=cpu_issued+1;
            end
            if(took)submitted=submitted+1;
            if(hit_now)begin
                if(submitted!=retired || flight!=0)$fatal(1,"hit skipped outstanding read");
                submitted=submitted+1;retired=retired+1;hit_count=hit_count+1;
                if(retired==n)finish_tick=t+1;
            end
            @(negedge clk);
            if(took)src_valid=0;
            if(rsp_valid)begin
                if(flight<=0 || retired>=submitted || rsp_data!==data_word(words[retired]))
                    $fatal(1,"GFX response order/data mismatch group=%s index=%0d",group_name,retired);
                if(measure)begin
                    valid[slot(retired)]=1;tags[slot(retired)]=words[retired];
                    miss_count=miss_count+1;
                    if(retired+1==n)finish_tick=t;
                end
                retired=retired+1;flight=flight-1;
            end
            if(done && completed_owner[0])begin
                if(cpu_done>=cpu_issued || rdata!==data_word(18'h10000+(cpu_done%256)))
                    $fatal(1,"CPU response order/data mismatch");
                lat=t-cpu_done*period;
                if(measure && lat>max_cpu)max_cpu=lat;
                cpu_done=cpu_done+1;
            end
            if(retired>submitted || submitted-retired>2 || flight<0 || flight>1 ||
                submitted-retired-flight>1)$fatal(1,"queue depth invariant");
        end
    endtask

    task window;
        begin
            if(clear_cache)valid=0;
            submitted=0;retired=0;flight=0;cpu_arrived=0;cpu_issued=0;cpu_done=0;
            hit_count=0;miss_count=0;finish_tick=0;max_cpu=0;chain_count=0;eligible=0;
            refresh_count=0;dep_stall=0;stall_edges=0;missed_chain_empty=0;
            src_valid=0;cpu_req=0;
            // Every window begins with the actual periodic refresh pending.
            // Controller runs continuously; idle between windows, no forced
            // sequencer state or modification to refresh/arbiter RTL.
            while(!(refresh_pending && owner==0 && ready))@(negedge clk);
            for(tick=0;tick<1143;tick=tick+1)step(tick,1,1);
            // Finish at the inclusive deadline edge; no new source/CPU arrival.
            step(1143,1,0);
            saved_done=retired;saved_cpu=cpu_done;saved_finish=retired==n?finish_tick:0;
            saved_hits=hit_count;saved_misses=miss_count;
            saved_pending=cpu_done<cpu_arrived?1143-cpu_done*period:0;
            if(saved_done!=saved_hits+saved_misses || eligible!=chain_count)
                $fatal(1,"completion/chain accounting");
            if(pre && saved_done!=n)$fatal(1,"prefetch window missed");
            $fdisplay(outf,"%0s,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d",
                group_name,sprites,width,pre,MODE,LOOK,n,bg_words,saved_done,saved_finish*50,
                saved_cpu,max_cpu*50,saved_pending*50,saved_hits,saved_misses,chain_count,eligible,
                refresh_count,dep_stall,missed_chain_empty);
            // Drain already presented requests; late responses validated but
            // never counted or inserted into the warm cache for next line.
            tick=1144;
            while(src_valid || gfx_req || flight!=0 || cpu_done<cpu_arrived || owner!=0)begin
                step(tick,0,0);tick=tick+1;
                if(tick>1600)$fatal(1,"drain timeout");
            end
            cpu_req=0;
            if(submitted!=retired)$fatal(1,"drain lost pending work");
            windows=windows+1;
        end
    endtask

    initial begin
        if(!$value$plusargs("TRACE=%s",input_path) || !$value$plusargs("OUT=%s",output_path))
            $fatal(1,"TRACE and OUT required");
        fd=$fopen(input_path,"r");outf=$fopen(output_path,"w");
        if(!fd||!outf)$fatal(1,"cannot open trace/report");
        $fdisplay(outf,"case,sprites,width,prefetch,mode,look,requests,bg_words,completed,finish_ns,cpu_done,max_cpu_ns,pending_ns,hits,misses,chains,eligible,refresh_grants,dependency_stalls,empty_completion");
        // Fixture data only; physical read cycles use independent pin checker.
        // No write traffic in historical RSG traces. Prior handoff controls
        // separately qualify real CPU writes and initialization.
        for(i=0;i<262144;i=i+1)memory.mem[i]=data_word(i);
        repeat(3)@(negedge clk);reset=0;
        wait(init_done);@(negedge clk);
        if(memory.refresh_count!=8)$fatal(1,"startup");
        rc=$fscanf(fd,"%s %d %d %d %d %d %d %d %d",group_name,sprites,width,n,bg_words,map_words,period,clear_cache,pre);
        while(rc==9 && group_name!="END")begin
            if(n<1||n>4096||bg_words<0||bg_words>n||(period!=8&&period!=16)||(map_words!=0&&map_words!=32))
                $fatal(1,"bad trace header");
            for(j=0;j<n;j=j+1)begin
                rc=$fscanf(fd,"%d %d",words[j],kinds[j]);
                if(rc!=2 || kinds[j]<0 || kinds[j]>1)$fatal(1,"bad trace word");
            end
            window;
            rc=$fscanf(fd,"%s %d %d %d %d %d %d %d %d",group_name,sprites,width,n,bg_words,map_words,period,clear_cache,pre);
        end
        if(rc!=9 || group_name!="END")$fatal(1,"truncated trace or missing END");
        if(windows==0)$fatal(1,"empty trace");
        $fclose(fd);$fclose(outf);
        $display("PASS: trace replay MODE=%0d LOOK=%0d windows=%0d",MODE,LOOK,windows);
        $finish;
    end
    initial begin #2500000000;$fatal(1,"replay watchdog");end
endmodule
