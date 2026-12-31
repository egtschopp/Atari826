/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_bus.h"
#include <assert.h>
#include <stdio.h>
static uint16_t ram[A826_RAM_WORDS];
int main(void)
{
    a826_bus b;
    a826_clock clk;
    a826_event ev;
    a826_cpu_pins pins={0};
    a826_request gfx={0};
    a826_bus_init(&b,ram);
    assert(a826_ram_select(0x7ffff)&&!a826_ram_select(0x80000)&&!a826_ram_select(0x100000));
    assert(a826_clock_init(&clk,A826_CLOCK_NOMINAL,0)==0);
    unsigned ticks=0;
    while(!b.dram.init_done) {
        assert(!a826_clock_next(&clk,A826_NO_DEADLINE,&ev));
        a826_bus_step(&b,ev,ticks<3,pins,gfx);
        if(ev.edges&A826_MEM_RISE)ticks++;
    }
    assert(ticks==2051&&b.dram.refresh_row==8);
    ram[0]=0xa55a;
    gfx=(a826_request){true,false,0,3,0};
    unsigned grants=0,completions=0,chains=0;
    while(completions<3) {
        assert(!a826_clock_next(&clk,A826_NO_DEADLINE,&ev));
        a826_bus_advance(&b,ev.time);
        a826_bus_signals s=a826_bus_eval(&b,false,a826_bridge_request(&b.bridge,false),gfx);
        if(ev.edges&A826_MEM_RISE) {
            if(s.grant==2) {grants++;if(s.complete_now)chains++;}
            if(s.complete_now&&b.dram.owner==2) completions++;
        }
        a826_bus_step(&b,ev,false,pins,gfx);
        if(grants==3)gfx.req=false;
    }
    assert(grants==3&&chains==2&&b.dram.rdata==0xa55a);
    /* Coincident PHI2 and controller rise: req_meta must see OLD toggle. */
    a826_bridge p={0};pins=(a826_cpu_pins){0,0,true,false,true,true};
    p=a826_bridge_next(p,A826_MEM_RISE|A826_CPU_RISE,false,pins,false,false,0);
    assert(p.read_toggle&&!p.req_meta&&!p.req_sync&&p.rdy_low);
    p=a826_bridge_next(p,A826_MEM_RISE|A826_CPU_FALL,false,pins,false,false,0);
    assert(p.req_meta&&!p.req_sync&&p.busy);
    p=a826_bridge_next(p,A826_MEM_RISE,false,pins,false,false,0);
    assert(a826_bridge_request(&p,false).req);
    puts("PASS: CSI-02 C startup, chaining, read data, full decode and coincident CDC edge");
    return 0;
}
