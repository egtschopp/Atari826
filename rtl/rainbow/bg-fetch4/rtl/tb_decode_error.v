`timescale 1ns/1ps
module tb_decode_error;
    reg clk=0,reset=1,start=0;
    always #25 clk=~clk;
    reg [17:0] map_base=0,row_base=0;
    reg [12:0] atlas_tiles=4;
    reg [6:0] tile_count=1;
    reg wide=0;
    reg [1:0] first_word=0,last_word=1;
    wire busy,done,error,req_valid,req_art,art_valid;
    wire [17:0] req_addr;
    wire [15:0] art_data;
    wire [11:0] art_tile;
    wire [3:0] art_bank;
    wire [6:0] art_pos;
    wire [1:0] art_word;
    wire req_ready=req_valid;
    wire rsp_valid=req_valid;
    wire rsp_art=req_art;
    wire [17:0] rsp_addr=req_addr;
    reg [15:0] rsp_data=16'hf004; // index 4 out of bounds
    rb_bg_fetch4 dut(.*);
    always @(posedge clk)if(!reset&&(art_valid||req_art))$fatal(1,"invalid descriptor issued art");
    task reject;
        begin
            start=1;@(negedge clk);start=0;
            while(!done)@(negedge clk);
            if(!error||busy)$fatal(1,"invalid input not rejected");
            @(negedge clk);
        end
    endtask
    initial begin
        repeat(2)@(negedge clk);reset=0;
        reject;
        rsp_data=16'hf003;row_base=18'h3fffe;reject;
        row_base=0;tile_count=0;reject;
        tile_count=2;map_base=18'h3ffff;reject;
        map_base=0;tile_count=1;first_word=1;last_word=0;reject;
        $display("PASS: invalid tile ID, atlas address overflow, zero count, map overflow, invalid clip rejected before art");
        $finish;
    end
    initial begin #100000;$fatal(1,"timeout");end
endmodule
