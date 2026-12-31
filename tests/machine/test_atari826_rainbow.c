/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_rainbow.h"
#include <assert.h>
#include <stdio.h>
static uint16_t ram[A826_RAM_WORDS];
int main(void)
{
    a826_bus bus;a826_bus_init(&bus,ram);
    a826_rainbow g;assert(a826_rainbow_init(&g,2,3));
    uint32_t m,a,sp;
    assert(a826_rainbow_layer(0x2000,4,false,8,0,&m,&a));
    assert(m==0x2000&&a==0x2040);
    assert(a826_rainbow_sprite(0x8000,20,19,15,3,&sp)&&sp==0x84ff);
    assert(!a826_rainbow_sprite(0x8001,20,19,15,3,&sp));
    ram[m]=0xa001;ram[a+2]=0x1234;ram[a+3]=0x5678;
    a826_request cpu={0};a826_gfx_input in={.select_bg=true,.map_base=m,.row_base=a,.atlas_tiles=4,.tile_count=1,.last_word=1};
    unsigned art=0,retired=0,grants=0;
    for(unsigned tick=0;tick<4000;tick++){
        a826_bus_advance(&bus,A826_MEM_HALF+(uint64_t)tick*A826_MEM_PERIOD);
        bool reset=tick<3;
        in.start=tick==2052;
        a826_gfx_signals s=a826_rainbow_eval(&g,&bus,reset,cpu,in);
        if(s.rsp.valid)retired++;
        if(s.peek_take)retired++;
        if(s.art_valid){assert(s.art_tile==1&&s.art_bank==10&&s.rsp.data==(art?0x5678:0x1234));art++;}
        if(s.bus.grant==2)grants++;
        a826_bus_memory_edge(&bus,reset,cpu,s.bus);
        a826_rainbow_edge(&g,reset,in,s);
        assert(!g.bg.error&&!g.error);
        if(g.bg.done)break;
    }
    assert(art==2&&retired==4&&grants==3&&g.cache.count==0&&!g.admission.valid);
    puts("PASS: native one-tile decode, palette bank, cache hit, artwork and page layout");
    return 0;
}
