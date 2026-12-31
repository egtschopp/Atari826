`timescale 1ns/1ps
module tb_cpu_program #(parameter integer LAYOUT=2, WARM=0, OPT=2, POLICY=3, OFFSET=0);
    localparam BATCH_MAX=8, RETAIN=24;
    reg clk=0,reset=1;
    always #25 clk=~clk;
    reg phi2=0,run_enable=0;
    initial begin #(OFFSET+0.003); forever #71.429 phi2=~phi2;end
    wire cpu_req,cpu_write;
    wire [17:0] cpu_addr;
    wire [1:0] cpu_lanes;
    wire [15:0] cpu_wdata;
    wire [15:0] cpu_a;
    wire [7:0] cpu_pin_data,cpu_data_out;
    wire cpu_vda,cpu_vpa,cpu_rwb,cpu_select,cpu_stall,cpu_oe,cpu_active;
    wire cpu_retire;
    wire [15:0] cpu_retire_data;
    integer edge_no=0,first_req_edge=0,grant_total=0,retire_total=0;
    integer max_grant=0,max_retire=0,life_max_grant=0,life_max_retire=0,write_grants=0;
    integer line_grants=0,line_retired=0,line_write_grants=0;
    reg pending_cpu=0,granted_cpu=0,held_cpu=0;
    reg [36:0] held_payload;
    wire [36:0] payload={cpu_addr,cpu_write,cpu_lanes,cpu_wdata};
    reg [7:0] program_image[0:33];
    reg [1023:0] program_path;
    integer saved_instructions,saved_loops,saved_reads,saved_writes,saved_dreads,saved_phi2,saved_cpu_cycles,saved_max_grant,saved_max_retire;
    integer total_loops=0,total_ins=0,total_reads=0,total_writes=0,total_dreads=0,total_phi2=0;

    wire [2:0] grant,owner,completed_owner,cpu_run;
    wire ready,done,init_done,complete_now,chain_ok,page_valid,refresh_pending,refresh_overrun;
    wire [8:0] open_page,refresh_row,dram_addr;
    wire [3:0] cpu_wait;
    wire cpu_urgent,cpu_page_hit,ras_n,lcas_n,ucas_n,we_n,oe_n;
    wire [15:0] rdata,dq;
    wire gfx_req,prepared_valid,speculative,blocked,src_transition,transition_boundary,src_valid,src_ready,mem_rsp_valid;
    wire [17:0] gfx_addr,src_addr;
    wire [15:0] mem_rsp_data;
    rb_memory_handoff #(.MODE(2)) dut(
        .clk(clk),.reset(reset),.cpu_req(cpu_req),.cpu_write(cpu_write),
        .cpu_addr(cpu_addr),.cpu_lanes(cpu_lanes),.cpu_wdata(cpu_wdata),
        .gfx_req(gfx_req),.gfx_write(1'b0),.gfx_addr(gfx_addr),.gfx_wdata(16'b0),
        .grant(grant),.owner(owner),.ready(ready),.done(done),.init_done(init_done),
        .complete_now(complete_now),.chain_ok(chain_ok),.completed_owner(completed_owner),
        .rdata(rdata),.page_valid(page_valid),.open_page(open_page),.refresh_row(refresh_row),
        .refresh_pending(refresh_pending),.refresh_overrun(refresh_overrun),.cpu_wait(cpu_wait),
        .cpu_run(cpu_run),.cpu_urgent(cpu_urgent),.cpu_page_hit(cpu_page_hit),
        .dram_addr(dram_addr),.ras_n(ras_n),.lcas_n(lcas_n),.ucas_n(ucas_n),
        .we_n(we_n),.oe_n(oe_n),.dq(dq));
    rb_gfx_admission #(.POLICY(POLICY)) look(.clk(clk),.reset(reset),.src_valid(src_valid),.src_addr(src_addr),
        .src_ready(src_ready),.prepared_valid(prepared_valid),.src_transition(src_transition),.transition_boundary(transition_boundary),
        .cpu_req(cpu_req),.refresh_pending(refresh_pending),.page_valid(page_valid),.open_page(open_page),.owner(owner),
        .speculative(speculative),.blocked(blocked),.gfx_req(gfx_req),.gfx_addr(gfx_addr),.gfx_grant(grant[1]),
        .done(done),.completed_owner(completed_owner),.rdata(rdata),.rsp_valid(mem_rsp_valid),.rsp_data(mem_rsp_data));
    fpm_dram_model memory(ras_n,lcas_n,ucas_n,we_n,oe_n,dram_addr,dq);
    rb_cpu_retire_adapter adapter(complete_now,owner,dq,cpu_retire,cpu_retire_data);
    rb_cpu_bridge #(.EARLY_READ(1)) bridge(clk,phi2,reset,cpu_a,cpu_pin_data,cpu_vda,cpu_vpa,cpu_rwb,
        cpu_select,cpu_stall,cpu_oe,cpu_data_out,cpu_req,cpu_write,cpu_addr,cpu_lanes,cpu_wdata,
        grant[0],cpu_retire,cpu_retire_data);
    cpu816_diag_bfm cpu(phi2,reset,run_enable,cpu_stall,cpu_oe,cpu_data_out,
        cpu_a,cpu_pin_data,cpu_vda,cpu_vpa,cpu_rwb,cpu_select,cpu_active);
    always @(posedge clk)begin
        edge_no=edge_no+1;
        if(reset)begin pending_cpu=0;granted_cpu=0;held_cpu=0;end
        else if(init_done)begin
            if(held_cpu&&(!cpu_req||payload!==held_payload))$fatal(1,"held CPU metadata changed");
            held_cpu=cpu_req&&!grant[0];held_payload=payload;
            if(cpu_req&&!pending_cpu)begin pending_cpu=1;first_req_edge=edge_no;end
            if(grant[0])begin
                if(!pending_cpu||granted_cpu||!cpu_req||!(cpu_lanes==1||cpu_lanes==2))$fatal(1,"invalid CPU grant");
                granted_cpu=1;grant_total=grant_total+1;line_grants=line_grants+1;
                if(edge_no-first_req_edge>20)$fatal(1,"CPU grant bound");
                if(edge_no-first_req_edge>max_grant)max_grant=edge_no-first_req_edge;
                if(max_grant>life_max_grant)life_max_grant=max_grant;
                if(cpu_addr<18'h07000||cpu_addr>18'h07010)begin
                    if(cpu_addr!=18'h10000&&cpu_addr!=18'h10001)$fatal(1,"CPU aperture %h",cpu_addr);
                end
                if(cpu_write)begin
                    write_grants=write_grants+1;line_write_grants=line_write_grants+1;
                    case(cpu_addr)
                        18'h10000:if(cpu_wdata!==(cpu_lanes==1?16'h3434:16'h1212))$fatal(1,"wrong diagnostic write");
                        18'h10001:if(cpu_wdata!==(cpu_lanes==1?16'h6e6e:16'hb7b7))$fatal(1,"wrong diagnostic write");
                        default:$fatal(1,"write outside diagnostic words");
                    endcase
                end
            end
            if(cpu_retire)begin
                if(!pending_cpu||!granted_cpu)$fatal(1,"CPU retirement without grant");
                if(edge_no-first_req_edge>25)$fatal(1,"CPU retirement bound");
                if(edge_no-first_req_edge>max_retire)max_retire=edge_no-first_req_edge;
                if(max_retire>life_max_retire)life_max_retire=max_retire;
                pending_cpu=0;granted_cpu=0;retire_total=retire_total+1;line_retired=line_retired+1;
            end
            if(pending_cpu&&edge_no-first_req_edge>25)$fatal(1,"CPU starvation");
        end
    end
    integer layer=0;
    reg start=0,invalidate=0,invalidate_art=0,select_bg=1,spr_valid=0;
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
    wire peek_en,peek_valid,peek_take,early_offer,launch_offer,prefetch_art_offer,batch_offer;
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
    rb_bg_fetch_admission #(.BATCH_MAX(BATCH_MAX),.EARLY(1),.OPT(OPT)) bg(.clk(clk),.reset(reset),.start(start),.map_base(mbase),.row_base(abase),
        .atlas_tiles(atlas_tiles),.tile_count(tile_count),.wide(wide_q),.first_word(first_word),.last_word(last_word),
        .busy(bg_busy),.done(bg_done),.error(bg_error),.req_valid(bg_valid),.req_art(bg_art),.req_addr(bg_addr),
        .req_ready(req_ready&&select_bg),.rsp_valid(rsp_valid&&select_bg),.rsp_art(rsp_art),
        .rsp_addr(rsp_addr),.rsp_data(rsp_data),.art_valid(art_valid),.art_data(art_data),
        .art_tile(art_tile),.art_bank(art_bank),.art_pos(art_pos),.art_word(art_word),
        .peek_en(peek_en),.peek_addr(peek_addr),.peek_valid(peek_valid),.peek_data(peek_data),.peek_take(peek_take),.early_offer(early_offer),.launch_offer(launch_offer),.prefetch_art_offer(prefetch_art_offer),.batch_offer(batch_offer),.transition_boundary(transition_boundary));
    assign src_transition=select_bg && (launch_offer || prefetch_art_offer || batch_offer);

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
    reg [1023:0] input_path,output_path,cpu_path,event_path,case_name;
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
    assign spr_addr=LAYOUT>=2?page_sprite_addr:spr_old_addr;
    integer sprite_offset;
    integer stage,accepted,retired,spr_sent,art_count,cpu_arrived,cpu_issued,cpu_done;
    integer overlaps, saved_overlaps;
    integer launches,prefetch_arts,batch_maps,bg_no_req_idle,cpu_out;
    integer blocked_ticks,spec_grants,prepared_misses,blocked_cpu_ticks,event_out;
    integer early_count, early_chains, gfx_ticks,cpu_ticks,refresh_bus_ticks,idle_ticks,idle_demand,page_switches;
    integer art_misses,map_misses,bg_completed,bg_finish,early_reserved;
    reg [2:0] assigned_owner;
    integer finish_tick,max_cpu,chains,eligible,dep,misses,hits,windows=0,tick;
    integer saved_finish,saved_done,saved_sprite,saved_cpu,saved_pending,saved_hits,saved_misses,saved_chains,saved_dep;
    reg prev_hold=0,prev_src_hold=0,prev_req_hold=0;
    reg [17:0] prev_addr,prev_src_addr,prev_req_addr;
    reg prev_req_art;
    function [15:0] data_word;
        input [17:0] a;
        begin data_word=16'hb37d ^ a[15:0] ^ {14'b0,a[17:16]};end
    endfunction
    always @(posedge clk)if(!reset && init_done)begin
        if(refresh_overrun)$fatal(1,"refresh overrun");
        if(complete_now && refresh_pending && grant!=0)$fatal(1,"refresh bypass");
        if(prev_hold && (!prepared_valid || gfx_addr!==prev_addr))$fatal(1,"held DRAM address changed");
        if(prev_src_hold && (!src_valid || src_addr!==prev_src_addr))$fatal(1,"held miss changed");
        if(prev_req_hold && (!req_valid || req_addr!==prev_req_addr || req_art!==prev_req_art))
            $fatal(1,"held cache request changed");
        if(cache.count>2 || (mem_rsp_valid && cache.count==0))$fatal(1,"miss ledger error");
        if((invalidate || invalidate_art) && (!idle || req_valid))$fatal(1,"unsafe invalidation");
        if(!idle && (mbase!==prior_base || layer[0]!==prior_layer))
            $fatal(1,"map context changed before drain");
        prior_base<=mbase;prior_layer<=layer[0];
        if(grant[1] && (!prepared_valid || blocked))$fatal(1,"ineligible graphics grant");
        if(POLICY!=0 && speculative && grant[1] && (cpu_req||refresh_pending))$fatal(1,"spec grant with pending CPU/refresh");
        if(POLICY==4 && speculative && grant[1])$fatal(1,"prep-only early grant");
        if(POLICY>=2 && POLICY<=3 && speculative && grant[1] &&
           (!page_valid || open_page!=gfx_addr[17:9] || owner[0]))$fatal(1,"spec page/owner guard");
        if(POLICY==3 && speculative && grant[1] && !owner[1])$fatal(1,"spec chain guard");
        prev_hold<=prepared_valid&&!grant[1];prev_addr<=gfx_addr;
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
        integer lat,artaddr;
        reg [15:0] expected_map;
        begin
            start=0;
            if(stage==0)begin launch(0);stage=1;end
            else if(stage==1 && bg_done)begin
                if(bg_error)$fatal(1,"layer0 error");
                launch(1);stage=2;
            end else if(stage==2 && bg_done)begin
                if(bg_error)$fatal(1,"layer1 error");
                stage=3;select_bg=0;
                if(retired!=bg_words || accepted!=bg_words || !idle)$fatal(1,"background boundary");
            end
            spr_valid=stage==3 && spr_sent<n-bg_words;
            if(spr_valid)begin
                if(LAYOUT>=2)begin
                    sprite_offset=logical_words[bg_words+spr_sent]-(18'h08000+align/2);
                    spr_id=(sprite_offset/256)*4+(sprite_offset%16)/4;
                    spr_row=(sprite_offset%256)/16;
                    spr_word=sprite_offset%4;
                end else spr_old_addr=words[bg_words+spr_sent];
            end
            @(posedge clk);
            if(spr_valid && LAYOUT>=2 && !sprite_layout_valid)$fatal(1,"sprite layout invalid");
            if(t==0 && !grant[2])$fatal(1,"refresh alignment");
            if(measure)begin
                if(blocked)begin blocked_ticks=blocked_ticks+1;if(cpu_req)blocked_cpu_ticks=blocked_cpu_ticks+1;end
                if(speculative && grant[1])spec_grants=spec_grants+1;
                if(src_valid && src_ready && src_transition)prepared_misses=prepared_misses+1;
                if(t<1143)begin
                    assigned_owner=owner!=0?owner:grant;
                    case(assigned_owner)
                        3'b001:cpu_ticks=cpu_ticks+1;
                        3'b010:gfx_ticks=gfx_ticks+1;
                        3'b100:refresh_bus_ticks=refresh_bus_ticks+1;
                        3'b000:begin idle_ticks=idle_ticks+1;if(gfx_req||cpu_req||refresh_pending)idle_demand=idle_demand+1;
                        if(select_bg&&!gfx_req&&!cpu_req&&!refresh_pending)bg_no_req_idle=bg_no_req_idle+1;end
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
            if(req_valid && req_ready)begin
                if(measure&&select_bg)begin
                    if(launch_offer)launches=launches+1;
                    if(prefetch_art_offer)prefetch_arts=prefetch_arts+1;
                    if(batch_offer)batch_maps=batch_maps+1;
                end
                if(select_bg && early_offer)begin
                    if(early_reserved || accepted+1>=bg_words || kinds[accepted]!=0 ||
                       words[accepted]!==peek_addr || kinds[accepted+1]!=1 || req_addr!==words[accepted+1])
                        $fatal(1,"early request order");
                    early_reserved=1;accepted=accepted+1;
                    if(measure)early_count=early_count+1;
                end
                if(accepted>=n||req_addr!==words[accepted]||req_art!==kinds[accepted][0])
                    $fatal(1,"request mismatch case=%s index=%0d got=%h/%b expected=%h/%0d",case_name,accepted,req_addr,req_art,words[accepted],kinds[accepted]);
                accepted=accepted+1;
                if(!select_bg)spr_sent=spr_sent+1;
            end
            if(rsp_valid)begin
                if(retired>=accepted||rsp_addr!==words[retired]||rsp_art!==kinds[retired][0]||
                   rsp_data!==memory.mem[words[retired]])$fatal(1,"response mismatch case=%s index=%0d",case_name,retired);
                if(rsp_art && rsp_data!==data_word(logical_words[retired]))$fatal(1,"relocated content mismatch");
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
                    if(retired+1==n)finish_tick=t;
                end
                if(retired<bg_words && rsp_art)begin
                    if(!art_valid || art_pos>=tiles)$fatal(1,"lost art output");
                    expected_map=map_values[layer*64+art_pos];
                    artaddr=abase+expected_map[11:0]*(wflag?4:2)+art_word;
                    if(art_tile!==expected_map[11:0]||art_bank!==expected_map[15:12]||
                        art_data!==rsp_data||rsp_addr!=artaddr)$fatal(1,"decode/bank/word mismatch");
                    art_count=art_count+1;
                end else if(art_valid)$fatal(1,"unexpected art output");
                retired=retired+1;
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
            @(negedge clk);
        end
    endtask
    task window;
        begin
            // between windows only; controller idle, no cache traffic.
            if(!idle||bg_busy||prepared_valid)$fatal(1,"undrained window");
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
            launches=0;prefetch_arts=0;batch_maps=0;bg_no_req_idle=0;blocked_ticks=0;spec_grants=0;prepared_misses=0;blocked_cpu_ticks=0;
            stage=0;select_bg=1;start=0;spr_valid=0;accepted=0;retired=0;spr_sent=0;art_count=0;
            if(cpu_active||pending_cpu||run_enable)$fatal(1,"CPU not drained");
            cpu_arrived=0;cpu_issued=0;cpu_done=0;finish_tick=0;max_cpu=0;chains=0;eligible=0;dep=0;hits=0;misses=0;overlaps=0;early_reserved=0;early_count=0;gfx_ticks=0;cpu_ticks=0;refresh_bus_ticks=0;idle_ticks=0;idle_demand=0;page_switches=0;art_misses=0;map_misses=0;bg_finish=0;
            // Fixture writes while CPU and graphics idle; protected apertures.
            memory.mem[18'h10000]=16'hdead;memory.mem[18'h10001]=16'hbeef;
            max_grant=0;max_retire=0;line_grants=0;line_retired=0;line_write_grants=0;
            while(!(refresh_pending&&owner==0&&ready))@(negedge clk);
            run_enable=1;
            for(tick=0;tick<1143;tick=tick+1)step(tick,1,1);
            step(1143,1,0);
            run_enable=0;
            // Count program progress at the same historical graphics cutoff.
            saved_instructions=cpu.instructions;saved_loops=cpu.loops;
            saved_reads=cpu.reads;saved_writes=cpu.writes;saved_dreads=cpu.data_reads;
            saved_phi2=cpu.total_cycles;saved_cpu_cycles=cpu.max_cycles;
            saved_max_grant=max_grant;saved_max_retire=max_retire;
            total_loops=total_loops+saved_loops;total_ins=total_ins+saved_instructions;
            total_reads=total_reads+saved_reads;total_writes=total_writes+saved_writes;
            total_dreads=total_dreads+saved_dreads;total_phi2=total_phi2+saved_phi2;
            cutoff_valid=cache.valid[31:0];
            for(k=0;k<32;k=k+1)begin cutoff_data[k]=cache.map_data[k];cutoff_tag[k]=cache.map_tag[k];end
            saved_done=retired;saved_sprite=retired>bg_words?retired-bg_words:0;
            saved_finish=retired==n?finish_tick:0;saved_cpu=cpu.reads+cpu.writes;
            saved_pending=0;
            saved_hits=hits;saved_misses=misses;saved_chains=chains;saved_dep=dep;saved_overlaps=overlaps;
            if(gfx_ticks+cpu_ticks+refresh_bus_ticks+idle_ticks!=1143 || misses!=art_misses+map_misses)$fatal(1,"profile accounting");
            if(saved_done!=hits+misses||chains!=eligible)$fatal(1,"accounting");
            $fdisplay(outf,"%0s,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d",
                case_name,y,n,bg_words,saved_done,saved_sprite,saved_instructions,saved_loops,saved_reads,saved_writes,saved_dreads,saved_phi2,saved_cpu_cycles,saved_max_grant,saved_max_retire,gfx_ticks,cpu_ticks,refresh_bus_ticks,idle_ticks,line_retired);
            // Finish the entire native sequence and check all late data;
            // no more synthetic CPU arrivals, no late credit.
            tick=1144;
            while(retired<n || stage!=3 || !idle || cpu_active || pending_cpu || owner!=0)begin
                step(tick,0,0);tick=tick+1;
                if(tick>4000)$fatal(1,"drain timeout");
            end
            spr_valid=0;start=0;
            if(line_grants!=line_retired||line_retired!=cpu.reads+cpu.writes||line_write_grants!=cpu.writes||cpu.loops<1)
                $fatal(1,"CPU drain/accounting loops=%0d",cpu.loops);
            if(memory.mem[18'h10000]!==16'h1234||memory.mem[18'h10001]!==16'hb76e)$fatal(1,"CPU signature mismatch");
            if(accepted!=n||retired!=n||spr_sent!=n-bg_words||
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
        if(!$value$plusargs("PROGRAM=%s",program_path))$fatal(1,"program path");
        fd=$fopen(input_path,"r");outf=$fopen(output_path,"w");if(!fd||!outf)$fatal(1,"open");
        $fdisplay(outf,"case,y,requests,bg_words,completed,sprite_done,instructions,loops,reads,writes,data_reads,phi2_cycles,max_cpu_cycles,max_grant_ticks,max_retire_ticks,gfx_ticks,cpu_ticks,refresh_bus_ticks,idle_ticks,controller_retired");
        for(i=0;i<262144;i=i+1)memory.mem[i]=data_word(i);
        $readmemh(program_path,program_image);
        for(i=0;i<17;i=i+1)memory.mem[18'h07000+i]={program_image[i*2+1],program_image[i*2]};
        repeat(8)@(negedge clk);reset=0;wait(init_done);@(negedge clk);
        if(memory.refresh_count!=8)$fatal(1,"startup");
        rc=$fscanf(fd,"%s %d %d %d %d %d %d %d %d %d %d %d %d %d %d",case_name,sprites,width,period,y,scroll,phase,align,wflag,tiles,atlas,left,right,n,bg_words);
        while(rc==15 && case_name!="END")begin
            if(n<1||n>4096||tiles<1||tiles>63||bg_words>n)$fatal(1,"header");
            for(j=0;j<n;j=j+1)begin rc=$fscanf(fd,"%d %d %d",words[j],kinds[j],logical_words[j]);if(rc!=3)$fatal(1,"trace word");end
            for(l=0;l<2;l=l+1)for(j=0;j<tiles;j=j+1)begin rc=$fscanf(fd,"%d",map_input);if(rc!=1)$fatal(1,"map");map_values[l*64+j]=map_input;end
            // CPU400/800 labels are historical fixture IDs only; select
            // one representative of each duplicate scene workload.
            if(case_name=="repeat-cpu400"||case_name=="distinct-cpu800"||case_name=="directed")window;
            rc=$fscanf(fd,"%s %d %d %d %d %d %d %d %d %d %d %d %d %d %d",case_name,sprites,width,period,y,scroll,phase,align,wflag,tiles,atlas,left,right,n,bg_words);
        end
        if(rc!=15||case_name!="END"||windows!=302)$fatal(1,"truncated trace/windows=%0d",windows);
        $fclose(fd);$fclose(outf);
        if(grant_total!=retire_total||grant_total!=cpu.lifetime_reads+cpu.lifetime_writes||
            write_grants!=cpu.lifetime_writes||cpu.lifetime_loops<windows)$fatal(1,"lifetime accounting");
        $display("PROGRAM_TOTAL warm=%0d opt=%0d policy=%0d offset=%0d windows=%0d instructions=%0d loops=%0d reads=%0d writes=%0d max_cpu_cycles=%0d max_grant_ticks=%0d max_retire_ticks=%0d drain_instructions=%0d drain_loops=%0d drain_reads=%0d drain_writes=%0d",WARM,OPT,POLICY,OFFSET,windows,total_ins,total_loops,total_reads,total_writes,cpu.lifetime_max,life_max_grant,life_max_retire,cpu.lifetime_instructions,cpu.lifetime_loops,cpu.lifetime_reads,cpu.lifetime_writes);
        $display("PASS: real diagnostic byte fetch/decode/execute, CPU deadline, exactly-once retirement and graphics data/prefix checks");
        $finish;
    end
    initial begin #2500000000;$fatal(1,"native watchdog");end
endmodule
