`timescale 1ns/1ps
module tb_page_layout;
    reg [17:0] page_base=18'h02000;
    reg [12:0] atlas_tiles=41;
    reg wide=0;
    reg [4:0] first_rows=5;
    reg [3:0] row=0;
    wire [17:0] map_base,row_base;
    wire layout_valid;
    rb_page_layout bg(.*);
    reg row_major=0;
    reg [4:0] slots=20,id=0;
    reg [1:0] word_index=0;
    wire [17:0] addr;
    wire sprite_valid;
    rb_page_sprite sp(.page_base(page_base),.row_major(row_major),.slots(slots),
        .id(id),.row(row),.word_index(word_index),.addr(addr),.layout_valid(sprite_valid));
    integer r,i,w,mode,expected;
    reg [1535:0] seen;
    initial begin
        for(r=0;r<8;r=r+1)begin
            row=r;#1;
            expected=page_base+(r<5?64+r*82:512+(r-5)*82);
            if(!layout_valid||map_base!==page_base||row_base!=expected ||
                (row_base[8:0]+82)>512)$fatal(1,"background row address");
        end
        first_rows=6;#1;if(layout_valid)$fatal(1,"overlap first page");
        first_rows=1;#1;if(layout_valid)$fatal(1,"overflow tail");
        first_rows=5;page_base=18'h02001;#1;if(layout_valid)$fatal(1,"unaligned");
        page_base=18'h3fe00;#1;if(layout_valid)$fatal(1,"address overflow");
        page_base=18'h02000;atlas_tiles=7;wide=1;first_rows=16;row=15;#1;
        if(!layout_valid||row_base!=page_base+64+15*28||row_base[8:0]+28!=512)$fatal(1,"16x16 exact fit");
        for(mode=0;mode<2;mode=mode+1)begin
            row_major=mode;seen=0;
            for(i=0;i<20;i=i+1)for(r=0;r<16;r=r+1)for(w=0;w<4;w=w+1)begin
                id=i;row=r;word_index=w;#1;
                expected=mode?(r/6)*512+(r%6)*80+i*4+w:(i/4)*256+r*16+(i%4)*4+w;
                if(!sprite_valid||addr!=page_base+expected||seen[expected])$fatal(1,"sprite address or alias");
                seen[expected]=1;
            end
        end
        id=20;#1;if(sprite_valid)$fatal(1,"invalid sprite");
        $display("PASS: row page boundaries, descriptor bounds, 16x16 fit, all 2560 distinct sprite addresses and no alias");
        $finish;
    end
endmodule
