`timescale 1ns/1ps
module tb_fetch_deadline;
    reg clk=0,reset=1,bg_batch_end=0,bg_finished=0,sprite_available=1;
    reg [17:0] sprite_addr=18'h02200;
    reg cache_idle=1,accepted=0,page_valid=1;
    reg [8:0] open_page=9'h011;
    reg cpu_urgent=0,refresh_pending=0;
    wire select_bg,sprite_valid,early_active,opportunity,admit;
    reg cpu_pending=0,wide=0;
    reg [10:0] ticks_left=200;
    reg [7:0] tiles_remaining=8;
    always #25 clk=~clk;
    rb_fetch_deadline #(.BURST(4),.TILE_TICKS(16)) dut(.*);
    task boundary;
        begin bg_batch_end=1;@(negedge clk);bg_batch_end=0;end
    endtask
    initial begin
        repeat(2)@(negedge clk);reset=0;
        cpu_urgent=1;boundary;if(!select_bg)$fatal(1,"urgent start");
        cpu_urgent=0;refresh_pending=1;boundary;if(!select_bg)$fatal(1,"refresh start");
        refresh_pending=0;open_page=9'h010;boundary;if(!select_bg)$fatal(1,"wrong page start");
        open_page=9'h011;
        // 8*16+4*8+24 = 184. Check exact threshold and wide scaling.
        ticks_left=183;boundary;if(!select_bg)$fatal(1,"budget below threshold");
        ticks_left=184;wide=1;boundary;if(!select_bg)$fatal(1,"wide budget");
        wide=0;cpu_pending=1;boundary;if(!select_bg)$fatal(1,"CPU pending");
        cpu_pending=0;tiles_remaining=255;ticks_left=2047;boundary;if(!select_bg)$fatal(1,"budget overflow");
        tiles_remaining=8;ticks_left=184;boundary;
        if(select_bg||!sprite_valid||!early_active)$fatal(1,"page hit start");
        // Once offered, do not withdraw when CPU/refresh become urgent.
        cpu_urgent=1;refresh_pending=1;page_valid=0;
        @(negedge clk);if(!sprite_valid)$fatal(1,"withdrawn stalled request");
        ticks_left=0;accepted=1;cache_idle=0;
        repeat(4)@(negedge clk);
        accepted=0;if(sprite_valid||select_bg)$fatal(1,"burst cap");
        @(negedge clk);if(select_bg)$fatal(1,"undrained switch");
        cache_idle=1;@(negedge clk);if(!select_bg||early_active)$fatal(1,"resume");
        cpu_urgent=0;refresh_pending=0;page_valid=1;ticks_left=200;boundary;
        if(select_bg||!sprite_valid)$fatal(1,"second start");
        accepted=1;@(negedge clk);accepted=0;sprite_addr=18'h02400;
        #1;if(sprite_valid)$fatal(1,"crossed page");
        repeat(2)@(negedge clk);if(!select_bg)$fatal(1,"page boundary resume");
        bg_finished=1;#1;if(select_bg||!sprite_valid)$fatal(1,"suffix");
        $display("PASS: exact deadline threshold, wide multiplier, overflow, CPU pending, page-hit gate, CPU/refresh inhibition, stable stall, bounded burst, drain, page-change stop, final suffix");
        $finish;
    end
    initial begin #100000;$fatal(1,"timeout");end
endmodule
