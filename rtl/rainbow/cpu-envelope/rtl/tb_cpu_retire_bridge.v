`timescale 1ns/1ps
module tb_cpu_retire_bridge;
    parameter integer OFFSET=0;
    parameter integer BOUNDARY=0;
    parameter integer EARLY_READ=1;
    reg clk=0,reset=1,phi2=0;
    always #25 clk=~clk;
    initial begin #(OFFSET+0.003); forever #71.429 phi2=~phi2; end
    reg [15:0] a=0;
    reg [7:0] pin_data=0;
    reg vda=0,vpa=0,rwb=1,dram_select=0;
    wire stall,oe;
    wire [7:0] out;
    wire cpu_req,cpu_write;
    wire [17:0]cpu_addr;
    wire [1:0]cpu_lanes;
    wire [15:0]cpu_wdata;
    reg gfx_req=0;
    reg [17:0]gfx_addr=0;
    wire bridge_grant,bridge_done;
    wire [15:0]bridge_data;
    rb_cpu_bridge #(.EARLY_READ(EARLY_READ)) bridge(clk,phi2,reset,a,pin_data,vda,vpa,rwb,dram_select,
        stall,oe,out,cpu_req,cpu_write,cpu_addr,cpu_lanes,cpu_wdata,
        bridge_grant,bridge_done,bridge_data);
    wire [2:0] grant,owner,completed_owner,cpu_run;
    wire ready,done,init_done,complete_now,chain_ok,page_valid,refresh_pending,refresh_overrun;
    wire [8:0] open_page,refresh_row,dram_addr;
    wire [3:0] cpu_wait;
    wire cpu_urgent,cpu_page_hit,ras_n,lcas_n,ucas_n,we_n,oe_n;
    wire [15:0] rdata,dq;
    rb_memory_handoff #(.MODE(2)) dut(
        .clk(clk),.reset(reset),.cpu_req(cpu_req&&!BOUNDARY),.cpu_write(cpu_write),
        .cpu_addr(cpu_addr),.cpu_lanes(cpu_lanes),.cpu_wdata(cpu_wdata),
        .gfx_req(gfx_req),.gfx_write(1'b0),.gfx_addr(gfx_addr),.gfx_wdata(16'b0),
        .grant(grant),.owner(owner),.ready(ready),.done(done),.init_done(init_done),
        .complete_now(complete_now),.chain_ok(chain_ok),.completed_owner(completed_owner),
        .rdata(rdata),.page_valid(page_valid),.open_page(open_page),.refresh_row(refresh_row),
        .refresh_pending(refresh_pending),.refresh_overrun(refresh_overrun),.cpu_wait(cpu_wait),
        .cpu_run(cpu_run),.cpu_urgent(cpu_urgent),.cpu_page_hit(cpu_page_hit),
        .dram_addr(dram_addr),.ras_n(ras_n),.lcas_n(lcas_n),.ucas_n(ucas_n),.we_n(we_n),.oe_n(oe_n),.dq(dq));
    fpm_dram_model memory(ras_n,lcas_n,ucas_n,we_n,oe_n,dram_addr,dq);

    // Synthetic endpoint deliberately exercises the full *allowed* visible
    // request-to-registered-completion envelope, independent of DRAM.
    reg mock_done=0,mock_busy=0;
    integer mock_age=0;
    wire mock_grant=cpu_req&&!mock_busy;
    always @(posedge clk)begin
        mock_done<=0;
        if(reset)begin mock_busy<=0;mock_age<=0;end
        else if(BOUNDARY)begin
            if(mock_grant)begin mock_busy<=1;mock_age<=0;end
            else if(mock_busy)begin
                mock_age<=mock_age+1;
                if(mock_age==23)begin mock_done<=1;mock_busy<=0;end
            end
        end
    end
    assign bridge_grant=BOUNDARY?mock_grant:grant[0];
    wire retire_cpu_done;
    wire [15:0] retire_cpu_data;
    rb_cpu_retire_adapter adapter(complete_now,owner,dq,retire_cpu_done,retire_cpu_data);
    assign bridge_done=BOUNDARY?mock_done:retire_cpu_done;
    assign bridge_data=BOUNDARY?16'h5a5a:retire_cpu_data;
    integer pattern=0,seq=0,phase,op,i,total=0,reads=0,writes=0;
    integer max_cycles=0,over12=0,max_read=0,max_write=0,chains=0;
    integer grants=0,completions=0,retired=0,visible=0,max_controller=0;
    integer phase_bins[0:159]; integer covered=0;
    reg seen=0,held=0,gfx_granted=0;
    reg [36:0] held_payload;
    wire [36:0] payload={cpu_addr,cpu_write,cpu_lanes,cpu_wdata};
    always @(posedge clk)begin
        gfx_granted<=grant[1];
        if(reset)begin seen=0;held=0;end
        else begin
            if(refresh_overrun)$fatal(1,"refresh overrun");
            if(held&&(!cpu_req||payload!==held_payload))$fatal(1,"request changed under denial");
            held=cpu_req&&!bridge_grant;held_payload=payload;
            if(cpu_req&&!seen)begin
                seen=1;visible=0;
                phase_bins[dut.refresh_ticks]=1;
            end
            if(seen)visible=visible+1;
            if(bridge_grant)begin
                grants=grants+1;
                if(!seen)$fatal(1,"grant without request");
            end
            if(bridge_done)begin
                completions=completions+1;
                if(!seen)$fatal(1,"completion without request");
                if(visible-1>max_controller)max_controller=visible-1;
                if(visible-1>25)$fatal(1,"controller service envelope");
                seen=0;
            end
            if(grant[1]&&complete_now&&owner[1])chains=chains+1;
        end
    end
    always @(negedge clk)begin
        if(reset||!init_done||BOUNDARY)gfx_req=0;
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
    // Drive the bank in low PHI2, write data only after the rising edge.
    // Keep address/control stable on stalls, including write cycles.
    // Start one ps after falling edge to avoid a TB/DUT scheduling race.
    task transfer;
        input [18:0] addr;
        input integer wr,valid,select_ram,program_cycle;
        input [7:0] value;
        integer cycles,g0,c0;
        reg [15:0] old_word,expected_word;
        reg [7:0] expected;
        begin
            g0=grants;c0=completions;
            old_word=memory.mem[addr[18:1]];
            expected=BOUNDARY?8'h5a:(addr[0]?old_word[15:8]:old_word[7:0]);
            expected_word=addr[0]?{value,old_word[7:0]}:{old_word[15:8],value};
            a=addr[15:0];pin_data={5'b0,addr[18:16]};
            vda=valid&&!program_cycle;vpa=valid&&program_cycle;
            dram_select=select_ram;rwb=!wr;cycles=0;
            begin: wait_loop
                forever begin
                    @(posedge phi2);#20;
                    pin_data=wr?value:8'hff;
                    // Inspect data and RDY before the retirement edge.
                    #40;
                    if(!valid||!select_ram)begin
                        if(stall||oe)$fatal(1,"invalid/nonshared cycle stalled or drove data");
                    end else if(stall&&oe)$fatal(1,"read drive during wait");
                    if(wr&&oe)$fatal(1,"write bus contention");
                    if(valid&&select_ram&&!stall&&!wr&&(!oe||out!==expected))
                        $fatal(1,"read byte mismatch %h expected %h got %h",addr,expected,out);
                    @(negedge phi2);
                    cycles=cycles+1;
                    if(!stall)begin
                        #0.001;
                        retired=retired+1;
                        if(valid&&select_ram)begin
                            if(grants!=g0+1||completions!=c0+1)$fatal(1,"non-exactly-once CPU transaction");
                            if(wr&&!BOUNDARY&&memory.mem[addr[18:1]]!==expected_word)$fatal(1,"write lane mismatch");
                            total=total+1;
                            if(wr)begin writes=writes+1;if(cycles>max_write)max_write=cycles;end
                            else begin reads=reads+1;if(cycles>max_read)max_read=cycles;end
                            if(cycles>max_cycles)max_cycles=cycles;
                            if(cycles>12)over12=over12+1;
                        end else if(grants!=g0||completions!=c0)$fatal(1,"unselected cycle request");
                        vda=0;vpa=0;dram_select=0;
                        disable wait_loop;
                    end
                    #0.001;pin_data={5'b0,addr[18:16]};
                    if(cycles>20)$fatal(1,"CPU timeout");
                end
            end
        end
    endtask
    initial begin
        for(i=0;i<160;i=i+1)phase_bins[i]=0;
        for(i=0;i<262144;i=i+1)memory.mem[i]=16'hb37d ^ i;
        repeat(8)@(negedge clk);reset=0;wait(init_done);
        @(negedge phi2);#0.001;
        transfer(19'h7ffff,0,0,1,0,0);
        transfer(19'h00001,1,1,0,0,8'hff);
        // Repeated identical writes and reads, both lanes, bank crossings.
        transfer(19'h0ffff,1,1,1,0,8'h35);
        transfer(19'h0ffff,1,1,1,0,8'h35);
        transfer(19'h0ffff,0,1,1,0,0);
        transfer(19'h10000,1,1,1,0,8'hca);
        transfer(19'h10000,0,1,1,1,0);
        for(pattern=0;pattern<4;pattern=pattern+1)
            for(op=0;op<2;op=op+1)
                for(phase=0;phase<160;phase=phase+1)begin
                    // Phase targets; record actual exposed-request phase_bins.
                    while(dut.refresh_ticks!=phase)@(negedge clk);
                    @(negedge phi2);#0.001;
                    transfer(19'h20200+phase,op,1,1,phase%2,8'hc3^phase);
                end
        for(i=0;i<160;i=i+1)covered=covered+phase_bins[i];
        if(grants!=total||completions!=total||total!=1285||reads!=642||writes!=643)$fatal(1,"coverage");
        if(!BOUNDARY&&!chains)$fatal(1,"graphics chain coverage");
        if(over12)$fatal(1,"12 clock gate failed: %0d",over12);
        $display("RETIRE_BRIDGE early_read=%0d offset=%0d boundary=%0d total=%0d reads=%0d writes=%0d max_cycles=%0d max_read=%0d max_write=%0d over12=%0d controller_ticks=%0d phase_bins=%0d chains=%0d",EARLY_READ,OFFSET,BOUNDARY,total,reads,writes,max_cycles,max_read,max_write,over12,max_controller,covered,chains);
        $display("PASS: functional bridge, exactly-once grants/completions, byte masks, RDY, invalid cycles");
        $finish;
    end
    initial begin #30000000;$fatal(1,"watchdog");end
endmodule
