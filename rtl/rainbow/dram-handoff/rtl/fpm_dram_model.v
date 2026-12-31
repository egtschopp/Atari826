`timescale 1ns/1ps
// Behavioral 256Kx16 memory and independent conservative pin checker.
// NOT a manufacturer/SPICE model. Contents do not decay; refresh row ages
// checked explicitly. All timings below in ns, ideal digital edges.
module fpm_dram_model(
    input wire ras_n,lcas_n,ucas_n,we_n,oe_n,
    input wire [8:0] addr,
    inout wire [15:0] dq
);
    reg [15:0] mem [0:262143];
    reg [8:0] row=0, expected_refresh_row=0;
    reg [7:0] lo_read=0,hi_read=0;
    reg active=0, had_cas=0, cas_active=0;
    time last_ras_start=0,last_ras_end=0,last_cas_start=0,last_cas_end=0;
    time last_addr_change=0,last_we_change=0,last_oe_change=0,last_dq_change=0;
    time first_ras_start=0;
    time last_refresh [0:511];
    integer visits [0:511];
    integer refresh_count=0,reads=0,writes=0,i;
    time max_refresh_gap=0;
    initial for(i=0;i<512;i=i+1) begin last_refresh[i]=0;visits[i]=0;end
    assign #(20,20,20) dq[7:0]=(!ras_n && !lcas_n && !oe_n && we_n)?lo_read:8'bz;
    assign #(20,20,20) dq[15:8]=(!ras_n && !ucas_n && !oe_n && we_n)?hi_read:8'bz;
    always @(addr) last_addr_change=$time;
    always @(we_n) last_we_change=$time;
    always @(oe_n) last_oe_change=$time;
    always @(dq) last_dq_change=$time;
    always @(negedge ras_n) begin
        if (active || !lcas_n || !ucas_n) $fatal(1,"illegal RAS fall");
        if (last_ras_end!=0 && $time-last_ras_end<100) $fatal(1,"RAS precharge <100ns");
        if ($time-last_addr_change<50) $fatal(1,"row setup <50ns");
        if (first_ras_start==0) first_ras_start=$time;
        active=1;had_cas=0;row=addr;last_ras_start=$time;
    end
    always @(negedge lcas_n or negedge ucas_n) begin
        if (!cas_active) begin
            cas_active=1;
            if (!active || ras_n) $fatal(1,"CAS with closed row");
            if ($time-last_ras_start<100) $fatal(1,"RAS-to-first-CAS <100ns");
            if ($time-last_addr_change<50) $fatal(1,"column setup <50ns");
            if (last_cas_end!=0 && $time-last_cas_end<50) $fatal(1,"CAS precharge <50ns");
            if ($time-last_we_change<50 || $time-last_oe_change<50)
                $fatal(1,"WE/OE setup <50ns");
            last_cas_start=$time;had_cas=1;
            // Allow both simultaneously asserted byte strobes to settle.
            #1;
            if (!we_n) begin
                if (!oe_n) $fatal(1,"OE enabled during early write");
                if ($time-last_dq_change<50) $fatal(1,"write data setup <50ns");
                if ((!lcas_n && (^dq[7:0]===1'bx)) ||
                    (!ucas_n && (^dq[15:8]===1'bx))) $fatal(1,"write DQ unknown");
                if (!lcas_n) mem[{row,addr}][7:0]=dq[7:0];
                if (!ucas_n) mem[{row,addr}][15:8]=dq[15:8];
                writes=writes+1;
            end else begin
                if (oe_n) $fatal(1,"read with OE disabled");
                lo_read=mem[{row,addr}][7:0];hi_read=mem[{row,addr}][15:8];
                reads=reads+1;
            end
        end
    end
    always @(posedge lcas_n or posedge ucas_n) begin
        if (cas_active && lcas_n && ucas_n) begin
            if ($time-last_cas_start<50) $fatal(1,"CAS pulse <50ns");
            cas_active=0;last_cas_end=$time;
        end
    end
    always @(posedge ras_n) begin
        if (active) begin
            if (!lcas_n || !ucas_n || cas_active) $fatal(1,"RAS closed during CAS");
            if ($time-last_ras_start<100 || $time-last_ras_start>10000)
                $fatal(1,"RAS pulse outside guarded 100ns..10us");
            if (had_cas && $time-last_cas_end<50) $fatal(1,"CAS-to-RAS close <50ns");
            if (!had_cas) begin
                if (row!==expected_refresh_row) $fatal(1,"refresh row sequence error");
                expected_refresh_row=expected_refresh_row+1'b1;
                if (visits[row]!=0) begin
                    if ($time-last_refresh[row]>8000000) $fatal(1,"refresh age >8ms");
                    if ($time-last_refresh[row]>max_refresh_gap)
                        max_refresh_gap=$time-last_refresh[row];
                end
                last_refresh[row]=$time;visits[row]=visits[row]+1;
                refresh_count=refresh_count+1;
            end
            active=0;last_ras_end=$time;
        end
    end
endmodule
