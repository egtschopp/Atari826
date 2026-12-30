`timescale 1ns/1ps
// Conservative 20 MHz candidate for NEC/Hitachi 256K x16 FPM DRAM.
// Standalone pin sequencer. start accepted only when ready.
// Reset is a startup/reset recovery operation, not a bus transaction abort
// protocol. All commands/metadata are synchronous to clk.
module rb_dram_handoff #(parameter integer MODE=0)(
    input wire clk, reset,
    input wire start, candidate_valid, refresh, write,
    input wire [17:0] word_addr,
    input wire [1:0] lanes,
    input wire [15:0] wdata, dq_in,
    output reg [15:0] rdata,
    output wire ready, complete_now, chain_ok,
    output reg done, init_done,
    output reg page_valid,
    output reg [8:0] open_page,
    output reg [8:0] refresh_row,
    output reg [8:0] dram_addr,
    output reg ras_n, lcas_n, ucas_n, we_n, oe_n,
    output reg dq_drive,
    output reg [15:0] dq_out
);
    localparam [3:0] POWERUP=0, IDLE=1, PRE_1=2, PRE_2=3,
                     ROW_HOLD=4, COLUMN_SETUP=5, CAS_ACTIVE=6,
                     REF_HOLD_1=7, REF_HOLD_2=8,
                     REF_POST_1=9, REF_POST_2=10, NOOP=11;
    reg [3:0] state;
    reg [10:0] power_ticks;
    reg [3:0] init_cycles;
    reg [7:0] row_age;
    reg is_refresh, is_write;
    reg [8:0] column;
    reg [1:0] mask;
    reg [15:0] saved_data;
    // Bound open RAS to ~7.5us plus the finite current access.
    // Ready deasserts before the idle timeout edge.
    // Combinational lookahead identifies the edge on which the
    // current operation will finish. Candidate metadata is independent
    // of grant; only same-row read->read can enter the fast path.
    assign complete_now = init_done &&
        (state==CAS_ACTIVE || state==REF_POST_2 || state==NOOP);
    assign chain_ok = MODE==2 && init_done && state==CAS_ACTIVE &&
        !is_write && candidate_valid && !refresh && !write &&
        lanes!=0 && page_valid && open_page==word_addr[17:9] &&
        row_age<8'd150;
    assign ready = (init_done && state==IDLE &&
                   !(page_valid && row_age>=8'd150)) || chain_ok;
    always @(posedge clk) begin
        if (reset) begin
            state<=POWERUP; power_ticks<=0; init_cycles<=0; init_done<=0;
            row_age<=0; refresh_row<=0; page_valid<=0; open_page<=0;
            dram_addr<=0; ras_n<=1; lcas_n<=1; ucas_n<=1;
            we_n<=1; oe_n<=1; dq_drive<=0; dq_out<=0; rdata<=0;
            done<=0; is_refresh<=0; is_write<=0; column<=0;
            mask<=0; saved_data<=0;
        end else begin
            done<=0;
            if (page_valid && row_age!=8'hff) row_age<=row_age+1'b1;
            else if (!page_valid) row_age<=0;
            case(state)
                POWERUP: begin
                    // 2,000 x 50ns before eight RAS-only initialization cycles.
                    if (power_ticks==11'd1999) begin
                        is_refresh<=1; dram_addr<=refresh_row; state<=PRE_1;
                    end else power_ticks<=power_ticks+1'b1;
                end
                IDLE: begin
                    if (page_valid && row_age>=8'd150) begin
                        ras_n<=1; page_valid<=0;
                    end else if (start && ready) begin
                        if (!refresh && lanes==0) begin
                            // Defined no-op, no DRAM pins toggled.
                            rdata<=0; state<=NOOP;
                        end else begin
                            is_refresh<=refresh;
                            is_write<=write && !refresh;
                            column<=word_addr[8:0];
                            mask<=lanes; saved_data<=wdata;
                            if (!refresh && page_valid && open_page==word_addr[17:9]) begin
                                // Same row: RAS stays low. Set up column and
                                // early-write controls one full tick before CAS.
                                dram_addr<=word_addr[8:0];
                                we_n<=!write; oe_n<=write;
                                dq_drive<=write; dq_out<=wdata;
                                state<=COLUMN_SETUP;
                            end else begin
                                // Close old page, present row, precharge 100ns.
                                ras_n<=1; page_valid<=0;
                                dram_addr<=refresh?refresh_row:word_addr[17:9];
                                state<=PRE_1;
                            end
                        end
                    end
                end
                PRE_1: state<=PRE_2;
                PRE_2: begin
                    ras_n<=0;
                    if (is_refresh) state<=REF_HOLD_1;
                    else begin
                        page_valid<=1; open_page<=dram_addr; row_age<=0;
                        state<=ROW_HOLD;
                    end
                end
                ROW_HOLD: begin
                    // Row address held 50ns after RAS. Then column setup.
                    dram_addr<=column;
                    we_n<=!is_write; oe_n<=is_write;
                    dq_drive<=is_write; dq_out<=saved_data;
                    state<=COLUMN_SETUP;
                end
                COLUMN_SETUP: begin
                    lcas_n<=!mask[0]; ucas_n<=!mask[1];
                    state<=CAS_ACTIVE;
                end
                CAS_ACTIVE: begin
                    // CAS active 50ns; read data sampled before CAS rises.
                    if (!is_write)
                        rdata<={mask[1]?dq_in[15:8]:8'b0,
                                mask[0]?dq_in[7:0]:8'b0};
                    lcas_n<=1; ucas_n<=1; we_n<=1; oe_n<=1; dq_drive<=0;
                    done<=1; state<=IDLE;
                    // Complete the old read and set up the next column
                    // together. CAS rises, both host drivers remain off,
                    // RAS stays open; OE remains asserted. Next CAS falls
                    // one full tick later. Rdata belongs to retired owner.
                    if (start && chain_ok) begin
                        is_refresh<=0;is_write<=0;
                        column<=word_addr[8:0];mask<=lanes;
                        dram_addr<=word_addr[8:0];
                        we_n<=1;oe_n<=0;dq_drive<=0;
                        state<=COLUMN_SETUP;
                    end
                end
                NOOP: begin done<=1;state<=IDLE;end
                REF_HOLD_1: state<=REF_HOLD_2;
                REF_HOLD_2: begin
                    // RAS-only refresh: 100ns RAS low, CAS always high.
                    ras_n<=1; refresh_row<=refresh_row+1'b1;
                    state<=REF_POST_1;
                end
                REF_POST_1: state<=REF_POST_2;
                REF_POST_2: begin
                    // 100ns recovery following RAS release.
                    if (!init_done) begin
                        if (init_cycles==4'd7) begin
                            init_done<=1; state<=IDLE;
                        end else begin
                            init_cycles<=init_cycles+1'b1;
                            dram_addr<=refresh_row; state<=PRE_1;
                        end
                    end else begin
                        done<=1; state<=IDLE;
                    end
                end
                default: begin
                    state<=POWERUP; init_done<=0; power_ticks<=0;
                    init_cycles<=0; refresh_row<=0; page_valid<=0;
                    ras_n<=1; lcas_n<=1; ucas_n<=1; we_n<=1; oe_n<=1; dq_drive<=0;
                end
            endcase
        end
    end
endmodule
