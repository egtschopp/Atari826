`timescale 1ns/1ps
module tb_overlap_dependencies;
    reg clk=0,reset=1;
    always #25 clk=~clk;
    reg invalidate=0,req_valid=0,req_art=0,src_ready=1,mem_rsp_valid=0;
    reg [17:0] req_addr=0;
    reg [15:0] mem_rsp_data=0;
    wire req_ready,rsp_valid,rsp_art,idle,src_valid,dependency_stall;
    wire [17:0] rsp_addr,src_addr;
    wire [15:0] rsp_data;
    reg peek_en=0;
    reg [17:0] peek_addr=0;
    wire peek_valid;
    wire [15:0] peek_data;
    rb_split_cache_overlap dut(.*);
    // Drive at falling edge, check and sample rising edge, then return at
    // next falling edge. Synthetic responder exercises exact ledger edges.
    task cycle;
        input offer,art;input [17:0] addr;
        input ret;input [15:0] data;
        input accept,issue,response,resp_kind;
        input [17:0] response_addr;input [15:0] response_data;
        begin
            req_valid=offer;req_art=art;req_addr=addr;mem_rsp_valid=ret;mem_rsp_data=data;
            @(posedge clk);
            if(req_ready!==accept || (src_valid&&src_ready)!==issue ||
               rsp_valid!==response ||
               (response && (rsp_addr!==response_addr||rsp_art!==resp_kind||rsp_data!==response_data)))
                $fatal(1,"dependency check addr=%h accept=%b/%b issue=%b/%b response=%b/%b data=%h/%h",addr,req_ready,accept,src_valid,issue,rsp_valid,response,rsp_data,response_data);
            @(negedge clk);
        end
    endtask
    initial begin
        repeat(2)@(negedge clk);reset=0;
        cycle(1,0,0,0,0,1,1,0,0,0,0); // miss A
        cycle(1,0,32,0,0,0,0,0,0,0,0); // same-slot B blocked
        cycle(1,0,32,1,16'haaaa,1,1,1,0,0,16'haaaa); // retire A, B fills slot later
        peek_en=1;peek_addr=0;
        cycle(1,0,0,0,0,0,0,0,0,0,0); // old A hit must wait for B
        req_valid=0;#1;if(peek_valid)$fatal(1,"pending same map slot peek");
        peek_en=0;
        cycle(1,0,0,1,16'hbbbb,1,1,1,0,32,16'hbbbb); // B supersedes A, A is now miss
        cycle(1,0,1,0,0,1,1,0,0,0,0); // independent miss accepted
        cycle(1,1,0,0,0,0,0,0,0,0,0); // both identity slots full
        cycle(1,1,0,1,16'hcccc,1,1,1,0,0,16'hcccc); // simultaneous pop/push
        cycle(1,0,0,1,16'hdddd,0,0,1,0,1,16'hdddd); // hit behind art miss
        cycle(1,0,0,1,16'heeee,0,0,1,1,0,16'heeee);
        cycle(1,0,0,0,0,1,0,1,0,0,16'hcccc); // actual cache hit
        cycle(1,1,0,0,0,1,0,1,1,0,16'heeee); // partitions independent
        // Art and map hit simultaneously; same map read port is not doubled.
        peek_en=1;peek_addr=0;req_valid=1;req_art=1;req_addr=0;mem_rsp_valid=0;
        #1;if(!peek_valid||peek_data!==16'hcccc||!rsp_valid||rsp_data!==16'heeee)$fatal(1,"parallel map/art read");
        @(negedge clk);req_art=0;req_addr=1;
        #1;if(peek_valid||!rsp_valid||rsp_data!==16'hdddd)$fatal(1,"map port exclusion");
        @(negedge clk);peek_en=0;
        req_valid=0;mem_rsp_valid=0;invalidate=1;@(negedge clk);invalidate=0;
        cycle(1,0,0,0,0,1,1,0,0,0,0);
        cycle(0,0,0,1,16'h1234,0,0,1,0,0,16'h1234);
        req_valid=0;mem_rsp_valid=0;
        if(!idle)$fatal(1,"drain");
        $display("PASS: same-slot fill hazard, two independent misses, full ledger, simultaneous pop/push, map/art separation, ordered hits, invalidation");
        $finish;
    end
    initial begin #100000;$fatal(1,"timeout");end
endmodule
