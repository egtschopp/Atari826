`timescale 1ns/1ps
// Existing 128-byte payload: 32 map + 32 art 16-bit words.
// Ordered response, no backpressure; at most two accepted misses (one
// controller transaction plus one pending lookahead latch).
// Invalidate only with idle cache and quiescent request source.
module rb_split_cache_overlap(
    input wire clk,reset,invalidate,
    input wire req_valid,req_art,
    input wire [17:0] req_addr,
    output wire req_ready,
    output wire rsp_valid,rsp_art,
    output wire [17:0] rsp_addr,
    output wire [15:0] rsp_data,
    output wire idle,
    output wire src_valid,
    output wire [17:0] src_addr,
    input wire src_ready,mem_rsp_valid,
    input wire [15:0] mem_rsp_data,
    output wire dependency_stall,
    input wire peek_en,
    input wire [17:0] peek_addr,
    output wire peek_valid,
    output wire [15:0] peek_data
);
    reg [15:0] map_data [0:31],art_data [0:31];
    reg [12:0] map_tag [0:31],art_tag [0:31];
    reg [63:0] valid;
    // Two ordered identities, not two extra data words. One may be pending
    // in the existing lookahead's address latch. Reuse/compaction of these
    // identity registers is a later area qualification question.
    reg [18:0] q0,q1;
    reg [1:0] count;
    wire [5:0] idx={req_art,req_addr[4:0]};
    wire [5:0] i0={q0[18],q0[4:0]},i1={q1[18],q1[4:0]};
    wire pop=mem_rsp_valid && count!=0;
    wire [1:0] remain=count-{1'b0,pop};
    wire conflict=(remain!=0 && idx==(pop?i1:i0)) || (remain==2 && idx==i1);
    // Returning fill is authoritative for this slot even before NBA update.
    // The map bank has ONE read address. It is borrowed only while
    // the normal request is absent or addresses the independent art bank.
    wire peek_port=peek_en && (!req_valid || req_art);
    wire [4:0] mi=peek_port?peek_addr[4:0]:req_addr[4:0];
    wire [4:0] ai=req_addr[4:0];
    wire peek_pending=(count!=0 && !q0[18] && q0[4:0]==mi) ||
                      (count==2 && !q1[18] && q1[4:0]==mi);
    assign peek_valid=!reset && !invalidate && peek_port && !peek_pending &&
                      valid[{1'b0,mi}] && map_tag[mi]==peek_addr[17:5];
    assign peek_data=map_data[mi];
    wire [12:0] req_tag=req_art?art_tag[ai]:map_tag[mi];
    wire [15:0] req_data=req_art?art_data[ai]:map_data[mi];
    wire hit=(pop && idx==i0)?(req_addr==q0[17:0]):
             (valid[idx] && req_tag==req_addr[17:5]);
    wire hit_take=!reset && !invalidate && req_valid && count==0 && hit;
    assign src_valid=!reset && !invalidate && req_valid && !hit && !conflict && remain<2;
    assign src_addr=req_addr;
    wire push=src_valid && src_ready;
    assign req_ready=hit_take || push;
    assign rsp_valid=!reset && (pop || hit_take);
    assign rsp_art=pop?q0[18]:req_art;
    assign rsp_addr=pop?q0[17:0]:req_addr;
    assign rsp_data=pop?mem_rsp_data:req_data;
    assign idle=count==0;
    assign dependency_stall=req_valid && (conflict || (hit && count!=0));
    always @(posedge clk)begin
        if(reset)begin valid<=0;count<=0;q0<=0;q1<=0;end
        else begin
            if(invalidate && idle)valid<=0;
            if(pop)begin
                if(q0[18])begin art_data[q0[4:0]]<=mem_rsp_data;art_tag[q0[4:0]]<=q0[17:5];end
                else begin map_data[q0[4:0]]<=mem_rsp_data;map_tag[q0[4:0]]<=q0[17:5];end
                valid[i0]<=1;
            end
            case({push,pop})
                2'b10:begin
                    if(count==0)q0<={req_art,req_addr};
                    else q1<={req_art,req_addr};
                    count<=count+1'b1;
                end
                2'b01:begin q0<=q1;count<=count-1'b1;end
                2'b11:begin
                    if(count==1)q0<={req_art,req_addr};
                    else begin q0<=q1;q1<={req_art,req_addr};end
                end
                default:begin end
            endcase
        end
    end
endmodule
