`timescale 1ns/1ps
// Optional layer-setup helper. The host may compute these same pointers
// instead; no change to the native art address datapath.
// Word addresses, 512 words per DRAM row, 64 reserved map words.
module rb_page_layout(
    input wire [17:0] page_base,
    input wire [12:0] atlas_tiles,
    input wire wide,
    input wire [4:0] first_rows,
    input wire [3:0] row,
    output wire [17:0] map_base,row_base,
    output wire layout_valid
);
    wire [14:0] stride=wide?{atlas_tiles,2'b00}:{1'b0,atlas_tiles,1'b0};
    wire [4:0] height=wide?5'd16:5'd8;
    function [19:0] product;
        input [14:0] s;
        input [4:0] r;
        integer j;
        begin
            product=0;
            for(j=0;j<5;j=j+1)if(r[j])product=product+({5'b0,s}<<j);
        end
    endfunction
    wire first=row<first_rows;
    wire [4:0] local_row=first?{1'b0,row}:{1'b0,row}-first_rows;
    wire [19:0] row_addr={2'b0,page_base}+(first?20'd64:20'd512)+product(stride,local_row);
    wire [19:0] last_alloc={2'b0,page_base}+(first_rows==height?20'd511:20'd1023);
    assign layout_valid=page_base[8:0]==0 && atlas_tiles!=0 &&
        first_rows!=0 && first_rows<=height && row<height &&
        product(stride,first_rows)<=20'd448 &&
        product(stride,height-first_rows)<=20'd512 && last_alloc<=20'h3ffff;
    assign map_base=page_base;
    assign row_base=row_addr[17:0];
endmodule

// Existing logical sprite source supplies id/row/word; this is an address
// resolver for the two candidate layouts, not an object renderer.
module rb_page_sprite(
    input wire [17:0] page_base,
    input wire row_major,
    input wire [4:0] slots,id,
    input wire [3:0] row,
    input wire [1:0] word_index,
    output wire [17:0] addr,
    output wire layout_valid
);
    reg [1:0] page;
    reg [3:0] local_row;
    reg [19:0] offset;
    wire [19:0] end_addr={2'b0,page_base}+(slots==4?20'd511:20'd1535);
    always @* begin
        page=0;local_row=row;
        if(row_major)begin
            if(slots==20)begin
                if(row>=12)begin page=2;local_row=row-12;end
                else if(row>=6)begin page=1;local_row=row-6;end
                offset=({18'b0,page}<<9)+({16'b0,local_row}<<6)+({16'b0,local_row}<<4)+({15'b0,id}<<2)+word_index;
            end else offset=({16'b0,row}<<4)+({15'b0,id}<<2)+word_index;
        end else offset=({17'b0,id[4:2]}<<8)+({16'b0,row}<<4)+({18'b0,id[1:0]}<<2)+word_index;
    end
    assign addr=page_base+offset[17:0];
    assign layout_valid=page_base[8:0]==0 && (slots==4 || slots==20) &&
                        id<slots && end_addr<=20'h3ffff;
endmodule
