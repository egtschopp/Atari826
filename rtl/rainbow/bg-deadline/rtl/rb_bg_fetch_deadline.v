`timescale 1ns/1ps
// One visible layer row. All addresses are 16-bit words.
// Candidate physical entry packing follows AtariGL logical encoding:
// [11:0] tile ID, [15:12] INDEX4 palette bank. Not final register ABI.
// Precomputed row_base is the chosen atlas row's first word: 2 words/tile
// (8x8) or 4 words/tile (16x16). Descriptor geometry validated upstream.
// No data FIFO, no output backpressure; consumer must take every valid.
// Pixel clipping/composition/line buffer not included.
module rb_bg_fetch_deadline #(parameter integer BATCH_MAX=4, EARLY=1)(
    input wire clk,reset,start,
    input wire [17:0] map_base,row_base,
    input wire [12:0] atlas_tiles,
    input wire [6:0] tile_count,
    input wire wide,
    input wire [1:0] first_word,last_word,
    output wire busy,
    output reg done,error,
    output reg req_valid,req_art,
    output reg [17:0] req_addr,
    input wire req_ready,rsp_valid,rsp_art,
    input wire [17:0] rsp_addr,
    input wire [15:0] rsp_data,
    output wire art_valid,
    output wire [15:0] art_data,
    output wire [11:0] art_tile,
    output wire [3:0] art_bank,
    output wire [6:0] art_pos,
    output wire [1:0] art_word,
    output wire peek_en,
    output wire [17:0] peek_addr,
    input wire peek_valid,
    input wire [15:0] peek_data,
    output wire peek_take,
    output wire early_offer,
    output wire batch_end,
    output wire [6:0] tiles_after_boundary
);
    localparam IDLE=0,PRE=1,MAP=2,ART=3;
    reg [1:0] state;
    reg [17:0] mbase,abase;
    reg [12:0] limit;
    reg [6:0] count,pos,base_pos;
    reg wide_q;
    reg [1:0] first_q,last_q;
    reg [5:0] batch,sent,got;
    reg early_sent;
    reg map_sent;
    reg [11:0] tile_q;
    reg [3:0] bank_q;
    reg [2:0] hi; // inclusive maximum 3
    wire [18:0] art_base={1'b0,abase}+
          (wide_q?{5'b0,tile_q,2'b0}:{6'b0,tile_q,1'b0});
    wire [18:0] decoded_base={1'b0,abase}+
          (wide_q?{5'b0,rsp_data[11:0],2'b0}:{6'b0,rsp_data[11:0],1'b0});
    wire [18:0] art_address=art_base+sent;
    wire [18:0] decoded_end=decoded_base+(wide_q?19'd3:19'd1);
    wire take=req_valid && req_ready;
    // Read next map entry while art is being fetched; commit only at
    // the ordered response boundary. The first tile of a batch can also
    // use the idle map port as the last prefetch returns.
    wire next_in_batch=(pos+1<count && pos+1<base_pos+batch);
    assign peek_en=(state==PRE && sent==batch) ||
                   (state==ART && next_in_batch);
    assign peek_addr=mbase+(state==PRE?base_pos:pos+1'b1);
    assign peek_take=peek_en && peek_valid && rsp_valid &&
         ((state==PRE && !rsp_art && got+1==batch) ||
          (state==ART && rsp_art && got==hi));
    wire [18:0] peek_base={1'b0,abase}+
        (wide_q?{5'b0,peek_data[11:0],2'b0}:{6'b0,peek_data[11:0],1'b0});
    wire [18:0] peek_end=peek_base+(wide_q?19'd3:19'd1);
    wire peek_safe=peek_valid && {1'b0,peek_data[11:0]}<limit && peek_end<=19'h3ffff;
    assign early_offer=EARLY && state==ART && sent>hi && !early_sent && next_in_batch && peek_safe;
    task load_peek;
        input [6:0] p;
        begin
            if({1'b0,peek_data[11:0]}>=limit || peek_end>19'h3ffff)begin
                error<=1;done<=1;state<=IDLE;
            end else begin
                tile_q<=peek_data[11:0];bank_q<=peek_data[15:12];
                hi<=p==count-1?{1'b0,last_q}:(wide_q?3'd3:3'd1);
                sent<=p==0?{4'b0,first_q}:
                      (state==ART && (early_sent || (early_offer && take))?6'd1:6'd0);
                early_sent<=0;
                got<=p==0?{1'b0,first_q}:3'd0;
                state<=ART;
            end
        end
    endtask
    // No remaining early access at this boundary (next_in_batch is false).
    // The cache may be retiring its last miss on this edge.
    assign batch_end=state==ART && rsp_valid && rsp_art && got==hi &&
                     pos+1<count && pos+1==base_pos+batch;
    // Valid at batch_end; excludes the tile retiring on this edge.
    assign tiles_after_boundary=count-pos-7'd1;
    assign busy=state!=IDLE;
    assign art_valid=state==ART && rsp_valid && rsp_art;
    assign art_data=rsp_data;
    assign art_tile=tile_q;assign art_bank=bank_q;
    assign art_pos=pos;assign art_word=got[1:0];
    function [5:0] batch_len;
        input [6:0] remaining;
        begin batch_len=remaining>=BATCH_MAX?BATCH_MAX:remaining[5:0];end
    endfunction
    always @* begin
        req_valid=0;req_art=0;req_addr=0;
        case(state)
            PRE:begin req_valid=sent<batch;req_addr=mbase+base_pos+sent;end
            MAP:begin req_valid=!map_sent;req_addr=mbase+pos;end
            ART:begin req_valid=sent<=hi || early_offer;req_art=1;
                req_addr=early_offer?peek_base[17:0]:art_address[17:0];end
            default:begin end
        endcase
    end
    always @(posedge clk)begin
        if(reset)begin
            state<=IDLE;done<=0;error<=0;mbase<=0;abase<=0;limit<=0;count<=0;
            pos<=0;base_pos<=0;wide_q<=0;first_q<=0;last_q<=0;batch<=0;
            sent<=0;got<=0;early_sent<=0;map_sent<=0;tile_q<=0;bank_q<=0;hi<=0;
        end else begin
            done<=0;
            case(state)
                IDLE:if(start)begin
                    error<=0;
                    if(tile_count==0 || atlas_tiles==0 || atlas_tiles>4096 ||
                       (!wide && (first_word>1 || last_word>1)) ||
                       (tile_count==1 && first_word>last_word) ||
                       ({1'b0,map_base}+{12'b0,tile_count}-1)>19'h3ffff)begin
                        error<=1;done<=1;
                    end else begin
                        mbase<=map_base;abase<=row_base;limit<=atlas_tiles;count<=tile_count;
                        wide_q<=wide;first_q<=first_word;last_q<=last_word;
                        pos<=0;base_pos<=0;batch<=batch_len(tile_count);
                        sent<=0;got<=0;early_sent<=0;state<=PRE;
                    end
                end
                PRE:begin
                    if(take)sent<=sent+1'b1;
                    if(rsp_valid)begin
                        if(rsp_art || rsp_addr!=mbase+base_pos+got)error<=1;
                        got<=got+1'b1;
                        if(got+1==batch)begin
                            if(peek_take)load_peek(pos);
                            else begin state<=MAP;map_sent<=0;end
                        end
                    end
                end
                MAP:begin
                    if(take)map_sent<=1;
                    if(rsp_valid)begin
                        if(rsp_art || rsp_addr!=mbase+pos ||
                           {1'b0,rsp_data[11:0]}>=limit || decoded_end>19'h3ffff)begin
                            error<=1;done<=1;state<=IDLE;
                        end else begin
                            tile_q<=rsp_data[11:0];bank_q<=rsp_data[15:12];
                            hi<=pos==count-1?{1'b0,last_q}:(wide_q?3'd3:3'd1);
                            sent<=pos==0?{1'b0,first_q}:3'd0;
                            got<=pos==0?{1'b0,first_q}:3'd0;
                            early_sent<=0;state<=ART;
                        end
                    end
                end
                ART:begin
                    if(take)begin
                        if(early_offer)early_sent<=1;else sent<=sent+1'b1;
                    end
                    if(rsp_valid)begin
                        if(!rsp_art || rsp_addr!=art_base+got)error<=1;
                        if(got==hi)begin
                            if(pos==count-1)begin state<=IDLE;done<=1;end
                            else begin
                                pos<=pos+1'b1;
                                if(pos+1==base_pos+batch)begin
                                    base_pos<=pos+1'b1;
                                    batch<=batch_len(count-pos-1'b1);
                                    sent<=0;got<=0;early_sent<=0;state<=PRE;
                                end else if(peek_take)load_peek(pos+1'b1);
                                else begin state<=MAP;map_sent<=0;end
                            end
                        end else got<=got+1'b1;
                    end
                end
                default:state<=IDLE;
            endcase
        end
    end
endmodule
