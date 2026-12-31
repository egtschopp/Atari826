`timescale 1ns/1ps
module tb_bubble_errors;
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
    wire peek_en,peek_take,early_offer,launch_offer,prefetch_art_offer,batch_offer;
    wire [17:0] peek_addr;
    reg peek_valid=0;
    reg [15:0] peek_data=16'hf004;
    rb_bg_fetch_bubble #(.OPT(7)) dut(.*);
    reg allow_first=0;
    integer first_art=0;
    always @(posedge clk)if(!reset&&(art_valid||(req_valid&&req_art)))begin
        if(!allow_first || art_pos!=0)$fatal(1,"invalid descriptor issued art");
        if(art_valid)first_art=first_art+1;
    end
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
        tile_count=2;first_word=0;last_word=1;rsp_data=16'h0000;
        allow_first=1;peek_valid=1;
        reject;
        if(first_art!=2)$fatal(1,"wrong first tile output before invalid next tile");
        $display("PASS: invalid tile ID, atlas address overflow, zero count, map overflow, invalid clip rejected before art");
        $finish;
    end
    initial begin #100000;$fatal(1,"timeout");end
endmodule
