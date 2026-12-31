`timescale 1ns/1ps
module tb_retain_policy #(parameter integer RETAIN=16);
    reg clk=0,reset=1,invalidate=0,invalidate_art=0,map_layer=0;
    always #25 clk=~clk;
    reg [17:0] map_base=18'h00103,req_addr=0,peek_addr=0;
    reg req_valid=0,req_art=0,src_ready=1,mem_rsp_valid=0,peek_en=0;
    reg [15:0] mem_rsp_data=0;
    wire req_ready,rsp_valid,rsp_art,idle,src_valid,dependency_stall,peek_valid;
    wire [17:0] rsp_addr,src_addr;
    wire [15:0] rsp_data,peek_data;
    rb_split_cache_retain #(.RETAIN(RETAIN)) dut(.*);
    task access;
        input art,expected_hit;
        input [17:0] a;
        input [15:0] value;
        begin
            req_valid=1;req_art=art;req_addr=a;
            @(posedge clk);
            if(!req_ready || src_valid!==!expected_hit || rsp_valid!==expected_hit)
                $fatal(1,"access state addr=%h hit=%b",a,expected_hit);
            if(expected_hit && (rsp_data!==value||rsp_addr!==a||rsp_art!==art))
                $fatal(1,"hit value addr=%h data=%h expected=%h",a,rsp_data,value);
            @(negedge clk);req_valid=0;
            if(!expected_hit)begin
                mem_rsp_data=value;mem_rsp_valid=1;
                @(posedge clk);
                if(!rsp_valid||rsp_addr!==a||rsp_art!==art||rsp_data!==value)$fatal(1,"fill");
                @(negedge clk);mem_rsp_valid=0;
            end
        end
    endtask
    initial begin
        repeat(2)@(negedge clk);reset=0;
        access(0,0,map_base,16'h1234);
        access(0,0,map_base+16,16'h1111);
        access(0,0,map_base+32,16'h2222); // same scratch slot, no pin eviction
        access(0,1,map_base,16'h1234);
        if(!idle)$fatal(1,"not idle");
        map_layer=1;map_base=18'h00303;
        access(0,0,map_base,16'h5678);
        access(0,0,map_base+16,16'h3333);
        access(0,0,map_base+32,16'h4444);
        access(0,1,map_base,16'h5678);
        map_layer=0;map_base=18'h00103;
        access(0,1,map_base,16'h1234);
        access(1,0,map_base,16'habcd);
        access(1,1,map_base,16'habcd);
        invalidate_art=1;@(negedge clk);invalidate_art=0;
        access(0,1,map_base,16'h1234);
        access(1,0,map_base,16'hdcba);
        // Same low bits, changed address; tag must prevent false hit.
        map_base=18'h00503;
        access(0,0,map_base,16'h9999);
        // Pending scratch fill must not permit stale hit/peek at its slot.
        req_valid=1;req_art=0;req_addr=map_base+16;
        @(posedge clk);if(!req_ready||!src_valid)$fatal(1,"miss");
        @(negedge clk);req_valid=0;peek_en=1;peek_addr=map_base+32;
        #1;if(peek_valid)$fatal(1,"pending scratch peek");
        @(negedge clk);peek_en=0;req_valid=1;req_addr=map_base+32;
        @(posedge clk);if(req_ready||src_valid||!dependency_stall)$fatal(1,"alias not stalled");
        @(negedge clk);mem_rsp_valid=1;mem_rsp_data=16'h0101;
        @(posedge clk);if(!rsp_valid||rsp_addr!==map_base+16||!req_ready||!src_valid)$fatal(1,"pending retire/push");
        @(negedge clk);req_valid=0;mem_rsp_data=16'h0202;
        @(posedge clk);if(!rsp_valid||rsp_addr!==map_base+32)$fatal(1,"second retire");
        @(negedge clk);mem_rsp_valid=0;
        access(0,1,map_base,16'h9999);
        invalidate=1;@(negedge clk);invalidate=0;
        access(0,0,map_base,16'h7777);
        access(0,1,map_base,16'h7777);
        $display("PASS: retention policy %0d, two layers, unaligned bases, scratch conflicts, art-only invalidation, tag change, full invalidation",RETAIN);
        $finish;
    end
    initial begin #100000;$fatal(1,"timeout");end
endmodule
