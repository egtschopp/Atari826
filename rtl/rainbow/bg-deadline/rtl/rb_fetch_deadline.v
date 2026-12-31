`timescale 1ns/1ps
// Switch only when the sequencer retires the final art word of a
// non-final map batch. One shared ordered response path, no new FIFO.
// Sprite source holds address/valid until accepted. CPU/refresh
// arbitration remains in existing controller (we never grant the bus).
module rb_fetch_deadline #(parameter integer BURST=4, TILE_TICKS=16)(
    input wire clk,reset,
    input wire bg_batch_end,bg_finished,
    input wire sprite_available,
    input wire [17:0] sprite_addr,
    input wire cache_idle,
    input wire accepted,
    input wire page_valid,
    input wire [8:0] open_page,
    input wire cpu_urgent,refresh_pending,cpu_pending,
    input wire [10:0] ticks_left,
    input wire [7:0] tiles_remaining,
    input wire wide,
    output wire opportunity, admit,
    output wire select_bg,
    output wire sprite_valid,
    output wire early_active
);
    localparam BACKGROUND=0,SPRITE=1,DRAIN=2;
    reg [1:0] state;
    reg [8:0] burst_page;
    reg [4:0] used;
    // Admission uses the existing raster countdown and descriptor tile
    // count. Constant multiplication reduces to shifts/adds. The budget
    // is an empirical envelope (not a proven worst-case service bound).
    // Charge wide tiles twice, every admitted sprite word eight ticks,
    // and 24 ticks for switching, refresh and uncontended tail margin.
    wire [15:0] bg_budget=tiles_remaining*TILE_TICKS*(wide?2:1);
    wire [15:0] required_ticks=bg_budget+BURST*8+24;
    assign opportunity=BURST!=0 && !bg_finished && bg_batch_end &&
                    sprite_available && page_valid && open_page==sprite_addr[17:9];
    assign admit=opportunity && !cpu_pending && !cpu_urgent && !refresh_pending &&
                 ticks_left>=required_ticks;
    assign early_active=state!=BACKGROUND;
    assign select_bg=!bg_finished && !early_active;
    // Continue the fixed-page burst through controller backpressure;
    // page may temporarily close for CPU/refresh, not a reason to
    // withdraw an offered request.
    assign sprite_valid=sprite_available && (bg_finished ||
            (state==SPRITE && used<BURST && sprite_addr[17:9]==burst_page));
    always @(posedge clk)begin
        if(reset)begin state<=BACKGROUND;burst_page<=0;used<=0;end
        else case(state)
            BACKGROUND:if(admit)begin
                state<=SPRITE;burst_page<=sprite_addr[17:9];used<=0;
            end
            SPRITE:begin
                if(!sprite_available || sprite_addr[17:9]!=burst_page || used>=BURST)
                    state<=DRAIN;
                else if(accepted)begin
                    used<=used+1'b1;
                    if(used+1==BURST)state<=DRAIN;
                end
            end
            DRAIN:if(cache_idle)state<=BACKGROUND;
            default:state<=BACKGROUND;
        endcase
    end
endmodule
