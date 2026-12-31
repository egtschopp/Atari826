/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_cpu816.h"
#include <assert.h>
#include <stdio.h>
static uint16_t ram[A826_RAM_WORDS];
int main(int argc,char **argv)
{
    assert(argc==2);
    FILE *f=fopen(argv[1],"r");assert(f);
    unsigned v,bytes=0;
    while(fscanf(f,"%x",&v)==1) {
        assert(bytes<34&&v<256);
        ram[0x7000+bytes/2]|=(uint16_t)(v<<((bytes&1)*8));bytes++;
    }
    assert(bytes==34);fclose(f);
    ram[0x10000]=0xdead;ram[0x10001]=0xbeef;
    a826_bus b;a826_bus_init(&b,ram);
    a826_clock clk;assert(!a826_clock_init(&clk,A826_CLOCK_NOMINAL,0));
    a826_cpu816 cpu;a826_cpu816_init(&cpu);
    a826_event ev;uint64_t post=A826_NO_DEADLINE;
    unsigned grants=0,retires=0;bool started=false;
    while(!started||cpu.run_enable||cpu.active||cpu.pending) {
        assert(!a826_clock_next(&clk,post,&ev));
        assert(ev.time<1000*A826_TIME_PER_US);
        bool reset=ev.time<400*A826_TIME_PER_NS;
        a826_bus_advance(&b,ev.time);
        a826_request gfx={0};a826_request req=a826_bridge_request(&b.bridge,reset);
        a826_bus_signals s=a826_bus_eval(&b,reset,req,gfx);
        if(ev.edges&A826_MEM_RISE){grants+=s.grant==1;retires+=s.complete_now&&b.dram.owner==1;}
        a826_cpu_pins pins=a826_cpu816_pins(&cpu);
        bool stall=b.bridge.rdy_low,oe=a826_bridge_oe(&b.bridge,reset,true);uint8_t data=b.bridge.cpu_d_out;
        a826_bus_step(&b,ev,reset,pins,gfx);
        if(ev.edges&A826_CPU_RISE)a826_cpu816_rise(&cpu);
        if(ev.edges&A826_CPU_FALL){
            a826_cpu816_fall(&cpu,stall,oe,data);
            if(cpu.pending)post=ev.time+A826_TIME_PER_PS;
        }
        if(ev.edges&A826_DEADLINE){a826_cpu816_commit(&cpu);post=A826_NO_DEADLINE;}
        if(b.dram.init_done&&!started){a826_cpu816_run(&cpu,true);started=true;}
        if(cpu.count.loops>=3)a826_cpu816_run(&cpu,false);
        assert(!cpu.error);
        /* startup request may be armed before the initial PHI2 fall */
    }
    assert(cpu.count.loops>=3&&ram[0x10000]==0x1234&&ram[0x10001]==0xb76e);
    assert(grants==retires&&retires==cpu.count.reads+cpu.count.writes&&cpu.count.max_cycles<=12);
    printf("PASS: nominal C clock, executed %llu instructions, %llu loops, %u byte bus cycles, max %u PHI2, signatures %04x %04x\n",
        (unsigned long long)cpu.count.instructions,(unsigned long long)cpu.count.loops,grants,cpu.count.max_cycles,ram[0x10000],ram[0x10001]);
    return 0;
}
