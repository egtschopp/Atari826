`timescale 1ns/1ps
module tb_deadline #(parameter integer LAYOUT=4, WARM=1, BURST=4, TILE_TICKS=16);
    localparam BATCH_MAX=8, RETAIN=24;
    reg clk=0,reset=1;
    always #25 clk=~clk;
    reg cpu_req=0;
    reg [17:0] cpu_addr=0;
    wire [2:0] grant,owner,completed_owner,cpu_run;
    wire ready,done,init_done,complete_now,chain_ok,page_valid,refresh_pending,refresh_overrun;
    wire [8:0] open_page,refresh_row,dram_addr;
    wire [3:0] cpu_wait;
    wire cpu_urgent,cpu_page_hit,ras_n,lcas_n,ucas_n,we_n,oe_n;
    wire [15:0] rdata,dq;
    wire gfx_req,src_valid,src_ready,mem_rsp_valid;
    wire [17:0] gfx_addr,src_addr;
    wire [15:0] mem_rsp_data;
    rb_memory_handoff #(.MODE(2)) dut(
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
        .done(done),.completed_owner(completed_owner),.rdata(rdata),.rsp_valid(mem_rsp_valid),.rsp_data(mem_rsp_data));
    fpm_dram_model memory(ras_n,lcas_n,ucas_n,we_n,oe_n,dram_addr,dq);
    integer layer=0;
    reg start=0,invalidate=0,invalidate_art=0,bg_finished=0,spr_available=0;
    wire select_bg,spr_valid,early_active,bg_batch_end;
    wire [6:0] tiles_after_boundary;
    wire opportunity,admit;
    reg [10:0] ticks_left=0;
    wire [7:0] remaining_tiles={1'b0,tiles_after_boundary}+(layer==0?{1'b0,tile_count}:8'd0);
    reg [17:0] mbase=0,abase=0,spr_old_addr=0;
    wire [17:0] spr_addr;
    reg [12:0] atlas_tiles=0;
    reg [6:0] tile_count=0;
    reg wide_q=0;
    reg [1:0] first_word=0,last_word=0;
    wire bg_busy,bg_done,bg_error,bg_valid,bg_art,art_valid;
    wire [17:0] bg_addr;
    wire [15:0] art_data;
    wire [11:0] art_tile;
    wire [3:0] art_bank;
    wire [6:0] art_pos;
    wire [1:0] art_word;
    wire req_valid=select_bg?bg_valid:spr_valid;
    wire req_art=select_bg?bg_art:1'b1;
    wire [17:0] req_addr=select_bg?bg_addr:spr_addr;
    wire req_ready,rsp_valid,rsp_art,idle,dependency_stall;
    wire peek_en,peek_valid,peek_take,early_offer;
    wire [17:0] peek_addr;
    wire [15:0] peek_data;
    wire [17:0] rsp_addr;
    wire [15:0] rsp_data;
    rb_split_cache_retain #(.RETAIN(RETAIN)) cache(.clk(clk),.reset(reset),.invalidate(invalidate),
        .invalidate_art(invalidate_art),.map_layer(layer[0]),.map_base(mbase),
        .req_valid(req_valid),.req_art(req_art),.req_addr(req_addr),.req_ready(req_ready),
        .rsp_valid(rsp_valid),.rsp_art(rsp_art),.rsp_addr(rsp_addr),.rsp_data(rsp_data),
        .idle(idle),.src_valid(src_valid),.src_addr(src_addr),.src_ready(src_ready),
        .mem_rsp_valid(mem_rsp_valid),.mem_rsp_data(mem_rsp_data),.dependency_stall(dependency_stall),
        .peek_en(peek_en&&select_bg),.peek_addr(peek_addr),.peek_valid(peek_valid),.peek_data(peek_data));
    rb_bg_fetch_deadline #(.BATCH_MAX(BATCH_MAX),.EARLY(1)) bg(.clk(clk),.reset(reset),.start(start),.map_base(mbase),.row_base(abase),
        .atlas_tiles(atlas_tiles),.tile_count(tile_count),.wide(wide_q),.first_word(first_word),.last_word(last_word),
        .busy(bg_busy),.done(bg_done),.error(bg_error),.req_valid(bg_valid),.req_art(bg_art),.req_addr(bg_addr),
        .req_ready(req_ready&&select_bg),.rsp_valid(rsp_valid&&select_bg),.rsp_art(rsp_art),
        .rsp_addr(rsp_addr),.rsp_data(rsp_data),.art_valid(art_valid),.art_data(art_data),
        .art_tile(art_tile),.art_bank(art_bank),.art_pos(art_pos),.art_word(art_word),
        .peek_en(peek_en),.peek_addr(peek_addr),.peek_valid(peek_valid),.peek_data(peek_data),.peek_take(peek_take),.early_offer(early_offer),.batch_end(bg_batch_end),.tiles_after_boundary(tiles_after_boundary));

    integer map_input;
    // Qualification-only snapshot: exclude late map fills/evictions from
    // next-line state even though the old sequence is drained to verify it.
    // No product hardware snapshot or additional cache array.
    reg [31:0] cutoff_valid;
    reg [15:0] cutoff_data[0:31];
    reg [14:0] cutoff_tag[0:31];
    reg [127:0] first_seen;
    integer first_map_hits,first_map_misses,map_start_valid,k,mi;
    reg [17:0] prior_base;
    reg prior_layer;
    integer fd,outf,rc,i,j,l,n,bg_words,period,sprites,width,y,scroll,phase,align,wflag,tiles,atlas,left,right;
    reg [1023:0] input_path,output_path,cpu_path,case_name;
    reg [17:0] words[0:4095],logical_words[0:4095];
    integer kinds[0:4095];
    reg [15:0] map_values[0:127];
        // Candidate page-aware addresses computed independently in Verilog.
    wire [17:0] page_bias=align==0?18'd0:align==120?18'd512:18'd1024;
    wire [17:0] page0=18'h02000+page_bias,page1=18'h04000+page_bias;
    wire [17:0] pm0,pa0,pm1,pa1;
    wire lay0_valid,lay1_valid;
    reg [4:0] first_rows;
    wire [12:0] atlas_in=atlas;
    wire [3:0] row_in=y;
    wire is_wide=wflag!=0;
    rb_page_layout l0(.page_base(page0),.atlas_tiles(atlas_in),.wide(is_wide),
        .first_rows(first_rows),.row(row_in),.map_base(pm0),.row_base(pa0),.layout_valid(lay0_valid));
    rb_page_layout l1(.page_base(page1),.atlas_tiles(atlas_in),.wide(is_wide),
        .first_rows(first_rows),.row(row_in),.map_base(pm1),.row_base(pa1),.layout_valid(lay1_valid));
    reg [4:0] spr_id=0;
    reg [3:0] spr_row=0;
    reg [1:0] spr_word=0;
    wire [4:0] spr_slots=(case_name=="repeat-cpu400" || case_name=="repeat-cpu800")?5'd4:5'd20;
    wire [17:0] page_sprite_addr;
    wire sprite_layout_valid;
    rb_page_sprite sp(.page_base(18'h08000+page_bias),.row_major(LAYOUT==3),
        .slots(spr_slots),.id(spr_id),.row(spr_row),.word_index(spr_word),
        .addr(page_sprite_addr),.layout_valid(sprite_layout_valid));
    // Place two full 256-word sprite groups in the unused second halves
    // of the distinct background tail pages. Repeat workload unchanged.
    wire [17:0] shared_offset={10'b0,spr_row,spr_id[1:0],spr_word};
    assign spr_addr=LAYOUT==4 && spr_slots==20?
        (spr_id<8?(spr_id<4?page0:page1)+18'd768+shared_offset:page_sprite_addr-18'd512):
        (LAYOUT>=2?page_sprite_addr:spr_old_addr);
    rb_fetch_deadline #(.BURST(BURST),.TILE_TICKS(TILE_TICKS)) scheduler(.clk(clk),.reset(reset),
        .bg_batch_end(bg_batch_end),.bg_finished(bg_finished),.sprite_available(spr_available),
        .sprite_addr(spr_addr),.cache_idle(idle),.accepted(!select_bg&&req_valid&&req_ready),
        .page_valid(page_valid),.open_page(open_page),.cpu_urgent(cpu_urgent),.refresh_pending(refresh_pending),.cpu_pending(cpu_req),
        .ticks_left(ticks_left),.tiles_remaining(remaining_tiles),.wide(wide_q),.opportunity(opportunity),.admit(admit),
        .select_bg(select_bg),.sprite_valid(spr_valid),.early_active(early_active));
    integer sprite_offset;
    integer stage,accepted,retired,spr_sent,spr_retired,art_count,cpu_arrived,cpu_issued,cpu_done;
    integer overlaps, saved_overlaps,early_sprites,early_bursts,opportunities,admissions;
    reg previous_early=0;
    integer early_count, early_chains, gfx_ticks,cpu_ticks,refresh_bus_ticks,idle_ticks,idle_demand,page_switches;
    integer art_misses,map_misses,bg_completed,bg_finish,early_reserved;
    reg [2:0] assigned_owner;
    integer finish_tick,max_cpu,chains,eligible,dep,misses,hits,windows=0,tick;
    integer cpu_out;
    integer saved_finish,saved_done,saved_sprite,saved_cpu,saved_pending,saved_hits,saved_misses,saved_chains,saved_dep;
    reg prev_hold=0,prev_src_hold=0,prev_req_hold=0;
    reg prev_select_bg=1,prev_batch_end=0;
    reg [17:0] prev_addr,prev_src_addr,prev_req_addr;
    reg prev_req_art;
    function [15:0] data_word;
        input [17:0] a;
        begin data_word=16'hb37d ^ a[15:0] ^ {14'b0,a[17:16]};end
    endfunction
    always @(posedge clk)if(!reset && init_done)begin
        if(refresh_overrun)$fatal(1,"refresh overrun");
        if(complete_now && refresh_pending && grant!=0)$fatal(1,"refresh bypass");
        if(prev_hold && (!gfx_req || gfx_addr!==prev_addr))$fatal(1,"held DRAM address changed");
        if(prev_src_hold && (!src_valid || src_addr!==prev_src_addr))$fatal(1,"held miss changed");
        if(prev_req_hold && (!req_valid || req_addr!==prev_req_addr || req_art!==prev_req_art))
            $fatal(1,"held cache request changed");
        if(cache.count>2 || (mem_rsp_valid && cache.count==0))$fatal(1,"miss ledger error");
        if((invalidate || invalidate_art) && (!idle || req_valid))$fatal(1,"unsafe invalidation");
        if(!idle && (mbase!==prior_base || layer[0]!==prior_layer))
            $fatal(1,"map context changed before drain");
        prior_base<=mbase;prior_layer<=layer[0];
        if(select_bg!=prev_select_bg && !idle)$fatal(1,"producer switched with outstanding cache response");
        if(early_active && prev_select_bg && !prev_batch_end)$fatal(1,"unsafe early boundary");
        prev_select_bg<=select_bg;prev_batch_end<=bg_batch_end;
        prev_hold<=gfx_req&&!grant[1];prev_addr<=gfx_addr;
        prev_src_hold<=src_valid&&!src_ready;prev_src_addr<=src_addr;
        prev_req_hold<=req_valid&&!req_ready;prev_req_addr<=req_addr;prev_req_art<=req_art;
    end
    task launch;
        input integer which;
        begin
            layer=which;
            if(LAYOUT!=0)begin
                if(!lay0_valid || !lay1_valid)$fatal(1,"invalid page layout");
                mbase=which?pm1:pm0;abase=which?pa1:pa0;
            end else begin
                mbase=18'h00800+which*512;
                abase=18'h02000+which*8192+align/2+y*atlas*(wflag?4:2);
            end
            atlas_tiles=atlas;tile_count=tiles;wide_q=wflag;first_word=left;last_word=right;
            start=1;
        end
    endtask
    task step;
        input integer t;
        input measure,arrivals;
        integer lat,artaddr,response_index;
        reg [15:0] expected_map;
        begin
            start=0;
            ticks_left=t<1143?1143-t:0;
            if(stage==0)begin launch(0);stage=1;end
            else if(stage==1 && bg_done)begin
                if(bg_error)$fatal(1,"layer0 error");
                launch(1);stage=2;
            end else if(stage==2 && bg_done)begin
                if(bg_error)$fatal(1,"layer1 error");
                stage=3;bg_finished=1;
                if(retired!=bg_words || accepted!=bg_words || !idle)$fatal(1,"background boundary");
            end
            spr_available=spr_sent<n-bg_words;
            if(spr_available)begin
                if(LAYOUT>=2)begin
                    sprite_offset=logical_words[bg_words+spr_sent]-(18'h08000+align/2);
                    spr_id=(sprite_offset/256)*4+(sprite_offset%16)/4;
                    spr_row=(sprite_offset%256)/16;
                    spr_word=sprite_offset%4;
                end else spr_old_addr=words[bg_words+spr_sent];
            end
            if(arrivals && t%period==0)cpu_arrived=cpu_arrived+1;
            cpu_req=cpu_issued<cpu_arrived;
            cpu_addr=18'h10000+(cpu_issued%256);
            @(posedge clk);
            if(spr_valid && LAYOUT>=2 && !sprite_layout_valid)$fatal(1,"sprite layout invalid");
            if(t==0 && !grant[2])$fatal(1,"refresh alignment");
            if(measure)begin
                if(opportunity)opportunities=opportunities+1;
                if(admit)admissions=admissions+1;
                if(early_active && !previous_early)early_bursts=early_bursts+1;
                if(t<1143)begin
                    assigned_owner=owner!=0?owner:grant;
                    case(assigned_owner)
                        3'b001:cpu_ticks=cpu_ticks+1;
                        3'b010:gfx_ticks=gfx_ticks+1;
                        3'b100:refresh_bus_ticks=refresh_bus_ticks+1;
                        3'b000:begin idle_ticks=idle_ticks+1;if(gfx_req||cpu_req||refresh_pending)idle_demand=idle_demand+1;end
                        default:$fatal(1,"bad owner");
                    endcase
                end
                if(grant[1] && (!page_valid || gfx_addr[17:9]!=open_page))page_switches=page_switches+1;
                if(dependency_stall)dep=dep+1;
            end
            if(measure && complete_now && owner[1] && chain_ok && dut.candidate[1])begin
                eligible=eligible+1;if(!grant[1])$fatal(1,"missed eligible chain");
            end
            if(grant[1]&&owner!=0)begin
                if(!complete_now||!chain_ok)$fatal(1,"unsafe chain");
                if(measure&&owner[1])chains=chains+1;
            end
            if(grant[0])begin
                if(cpu_issued>=cpu_arrived)$fatal(1,"CPU grant without request");
                cpu_issued=cpu_issued+1;
            end
            previous_early=early_active;
            if(req_valid && req_ready)begin
                if(!select_bg)begin
                    if(spr_sent>=n-bg_words||req_addr!==words[bg_words+spr_sent]||!req_art)$fatal(1,"sprite request order");
                    spr_sent=spr_sent+1;
                end else begin
                if(early_offer)begin
                    if(early_reserved || accepted+1>=bg_words || kinds[accepted]!=0 ||
                       words[accepted]!==peek_addr || kinds[accepted+1]!=1 || req_addr!==words[accepted+1])
                        $fatal(1,"early request order");
                    early_reserved=1;accepted=accepted+1;
                    if(measure)early_count=early_count+1;
                end
                if(accepted>=bg_words||req_addr!==words[accepted]||req_art!==kinds[accepted][0])
                    $fatal(1,"request mismatch case=%s index=%0d got=%h/%b expected=%h/%0d",case_name,accepted,req_addr,req_art,words[accepted],kinds[accepted]);
                accepted=accepted+1;
                end
            end
            if(rsp_valid)begin
                response_index=select_bg?retired:bg_words+spr_retired;
                if((select_bg?retired>=accepted:spr_retired>=spr_sent)||
                   rsp_addr!==words[response_index]||rsp_art!==kinds[response_index][0]||
                   rsp_data!==memory.mem[words[response_index]])$fatal(1,"response mismatch case=%s index=%0d",case_name,response_index);
                if(rsp_art && rsp_data!==data_word(logical_words[response_index]))$fatal(1,"relocated content mismatch");
                if(measure)begin
                    if(!rsp_art)begin
                        mi=layer*64+(rsp_addr-mbase);
                        if(mi<0||mi>=128)$fatal(1,"map first touch range");
                        if(!first_seen[mi])begin
                            first_seen[mi]=1;
                            if(mem_rsp_valid)first_map_misses=first_map_misses+1;
                            else begin
                                if(!WARM || y==0 || case_name=="directed")$fatal(1,"cold first map hit");
                                first_map_hits=first_map_hits+1;
                            end
                        end
                    end
                    if(mem_rsp_valid)begin misses=misses+1;if(rsp_art)art_misses=art_misses+1;else map_misses=map_misses+1;end else hits=hits+1;
                    
                end
                if(select_bg && rsp_art)begin
                    if(!art_valid || art_pos>=tiles)$fatal(1,"lost art output");
                    expected_map=map_values[layer*64+art_pos];
                    artaddr=abase+expected_map[11:0]*(wflag?4:2)+art_word;
                    if(art_tile!==expected_map[11:0]||art_bank!==expected_map[15:12]||
                        art_data!==rsp_data||rsp_addr!=artaddr)$fatal(1,"decode/bank/word mismatch");
                    art_count=art_count+1;
                end else if(art_valid)$fatal(1,"unexpected art output");
                if(select_bg)retired=retired+1;
                else begin
                    spr_retired=spr_retired+1;
                    if(measure && early_active)early_sprites=early_sprites+1;
                end
            end
            // Borrowed map port consumes the next logical map access on
            // the same edge as the preceding art or final prefetch response.
            if(peek_take)begin
                if(!select_bg || !peek_valid || !rsp_valid || accepted!=retired+(early_reserved?2:0) ||
                   retired>=bg_words || kinds[retired]!=0 || peek_addr!==words[retired] ||
                   peek_data!==memory.mem[words[retired]])$fatal(1,"overlap order/data case=%s index=%0d",case_name,retired);
                if(!early_reserved)accepted=accepted+1;
                early_reserved=0;retired=retired+1;
                if(measure)begin hits=hits+1;overlaps=overlaps+1;end
            end
            if(measure && retired>=bg_words && bg_finish==0)bg_finish=t;
            if(measure && retired==bg_words && spr_retired==n-bg_words && finish_tick==0)finish_tick=t;
            @(negedge clk);
            if(done && completed_owner[0])begin
                if(cpu_done>=cpu_issued||rdata!==data_word(18'h10000+cpu_done%256))$fatal(1,"CPU data");
                lat=t-cpu_done*period;if(measure&&lat>max_cpu)max_cpu=lat;
                if(measure)$fdisplay(cpu_out,"%0d,%0d,%0d",windows,cpu_done,t);
                cpu_done=cpu_done+1;
            end
        end
    endtask
    task window;
        begin
            // between windows only; controller idle, no cache traffic.
            if(!idle||bg_busy||gfx_req)$fatal(1,"undrained window");
            // All scene changes invalidate both banks before fixture writes.
            // Within a scene, map contents must remain unchanged.
            if(448/(atlas*(wflag?4:2))>(wflag?16:8))first_rows=wflag?16:8;
            else first_rows=448/(atlas*(wflag?4:2));
            if(!WARM || y==0 || case_name=="directed")invalidate=1;
            else invalidate_art=1;
            @(negedge clk);invalidate=0;invalidate_art=0;
            for(l=0;l<2;l=l+1)for(j=0;j<tiles;j=j+1)begin
                mi=(LAYOUT!=0?(l?pm1:pm0):(18'h00800+l*512))+j;
                if(y==0 || case_name=="directed")memory.mem[mi]=map_values[l*64+j];
                else if(memory.mem[mi]!==map_values[l*64+j])$fatal(1,"map changed inside tile row");
            end
            // Equal logical artwork bytes in all layouts. Art cache invalidated
            // above; fixture writes only while graphics is quiescent.
            for(j=0;j<n;j=j+1)if(kinds[j])memory.mem[words[j]]=data_word(logical_words[j]);
            first_seen=0;first_map_hits=0;first_map_misses=0;map_start_valid=0;
            for(k=0;k<32;k=k+1)if(cache.valid[k])map_start_valid=map_start_valid+1;
            stage=0;bg_finished=0;start=0;spr_available=0;accepted=0;retired=0;spr_sent=0;spr_retired=0;art_count=0;early_sprites=0;early_bursts=0;opportunities=0;admissions=0;previous_early=0;
            cpu_req=0;cpu_arrived=0;cpu_issued=0;cpu_done=0;finish_tick=0;max_cpu=0;chains=0;eligible=0;dep=0;hits=0;misses=0;overlaps=0;early_reserved=0;early_count=0;gfx_ticks=0;cpu_ticks=0;refresh_bus_ticks=0;idle_ticks=0;idle_demand=0;page_switches=0;art_misses=0;map_misses=0;bg_finish=0;
            while(!(refresh_pending&&owner==0&&ready))@(negedge clk);
            for(tick=0;tick<1143;tick=tick+1)step(tick,1,1);
            step(1143,1,0);
            cutoff_valid=cache.valid[31:0];
            for(k=0;k<32;k=k+1)begin cutoff_data[k]=cache.map_data[k];cutoff_tag[k]=cache.map_tag[k];end
            saved_done=retired+spr_retired;saved_sprite=spr_retired;
            saved_finish=saved_done==n?finish_tick:0;saved_cpu=cpu_done;
            saved_pending=cpu_done<cpu_arrived?1143-cpu_done*period:0;
            saved_hits=hits;saved_misses=misses;saved_chains=chains;saved_dep=dep;saved_overlaps=overlaps;
            if(gfx_ticks+cpu_ticks+refresh_bus_ticks+idle_ticks!=1143 || misses!=art_misses+map_misses)$fatal(1,"profile accounting");
            if(saved_done!=hits+misses||chains!=eligible)$fatal(1,"accounting");
            $fdisplay(outf,"%0s,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d",
                case_name,sprites,width,n,bg_words,saved_done,saved_sprite,saved_finish*50,saved_cpu,max_cpu*50,saved_pending*50,saved_misses,saved_chains,saved_dep,saved_overlaps,early_count,gfx_ticks,cpu_ticks,refresh_bus_ticks,idle_ticks,idle_demand,page_switches,map_misses,art_misses,bg_finish*50,y,map_start_valid,first_map_hits,first_map_misses,early_sprites,early_bursts,opportunities,admissions);
            // Finish the entire native sequence and check all late data;
            // no more synthetic CPU arrivals, no late credit.
            tick=1144;
            while(retired<bg_words || spr_retired<n-bg_words || stage!=3 || !idle || cpu_done<cpu_arrived || owner!=0 || early_active)begin
                step(tick,0,0);tick=tick+1;
                if(tick>4000)$fatal(1,"drain timeout");
            end
            cpu_req=0;spr_available=0;start=0;
            if(accepted!=bg_words||retired!=bg_words||spr_sent!=n-bg_words||spr_retired!=n-bg_words||
                art_count!=bg_words-4*tiles)$fatal(1,"full sequence accounting");
            if(WARM && case_name!="directed")begin
                // Restore only the map state actually present at cutoff;
                // no late data may prime or evict the next measured line.
                cache.valid[31:0]=cutoff_valid;
                for(k=0;k<32;k=k+1)begin cache.map_data[k]=cutoff_data[k];cache.map_tag[k]=cutoff_tag[k];end
            end
            windows=windows+1;
        end
    endtask
    initial begin
        if(!$value$plusargs("TRACE=%s",input_path)||!$value$plusargs("OUT=%s",output_path))$fatal(1,"paths");
        if(!$value$plusargs("CPU=%s",cpu_path))$fatal(1,"CPU path");
        cpu_out=$fopen(cpu_path,"w");fd=$fopen(input_path,"r");outf=$fopen(output_path,"w");if(!fd||!outf||!cpu_out)$fatal(1,"open");
        $fdisplay(outf,"case,sprites,width,requests,bg_words,completed,sprite_done,finish_ns,cpu_done,max_cpu_ns,pending_ns,misses,chains,dependency_stalls,overlaps,early_count,gfx_ticks,cpu_ticks,refresh_bus_ticks,idle_ticks,idle_demand,page_switches,map_misses,art_misses,bg_finish_ns,y,map_start_valid,first_map_hits,first_map_misses,early_sprites,early_bursts,opportunities,admissions");
        for(i=0;i<262144;i=i+1)memory.mem[i]=data_word(i);
        repeat(3)@(negedge clk);reset=0;wait(init_done);@(negedge clk);
        if(memory.refresh_count!=8)$fatal(1,"startup");
        rc=$fscanf(fd,"%s %d %d %d %d %d %d %d %d %d %d %d %d %d %d",case_name,sprites,width,period,y,scroll,phase,align,wflag,tiles,atlas,left,right,n,bg_words);
        while(rc==15 && case_name!="END")begin
            if(n<1||n>4096||tiles<1||tiles>63||bg_words>n)$fatal(1,"header");
            for(j=0;j<n;j=j+1)begin rc=$fscanf(fd,"%d %d %d",words[j],kinds[j],logical_words[j]);if(rc!=3)$fatal(1,"trace word");end
            for(l=0;l<2;l=l+1)for(j=0;j<tiles;j=j+1)begin rc=$fscanf(fd,"%d",map_input);if(rc!=1)$fatal(1,"map");map_values[l*64+j]=map_input;end
            window;
            rc=$fscanf(fd,"%s %d %d %d %d %d %d %d %d %d %d %d %d %d %d",case_name,sprites,width,period,y,scroll,phase,align,wflag,tiles,atlas,left,right,n,bg_words);
        end
        if(rc!=15||case_name!="END"||windows!=590)$fatal(1,"truncated trace/windows=%0d",windows);
        $fclose(fd);$fclose(outf);$fclose(cpu_out);
        $display("PASS: scheduled page layout retention/decode/cache replay %0d windows (14 directed tail/clip 8x8/16x16)",windows);
        $finish;
    end
    initial begin #2500000000;$fatal(1,"native watchdog");end
endmodule
