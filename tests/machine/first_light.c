/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_video.h"
#include "atari826_cpu816.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

#include "first_light_scene.h"
static void load_program(const char *path){
    FILE *f=fopen(path,"r");assert(f);unsigned b,n=0;
    while(fscanf(f,"%x",&b)==1){assert(b<256&&n<34);ram[0x7000+n/2]|=(uint16_t)(b<<((n%2)*8));n++;}
    assert(n==34);fclose(f);ram[0x10000]=0xdead;ram[0x10001]=0xbeef;
}
static unsigned expand(unsigned n){return (n<<3)|(n>>2);}
static void negative(void){
    a826_video v;a826_rainbow g;assert(a826_rainbow_init(&g,2,3));
    a826_video_init(&v);v.running=true;v.scan_y=0;v.frames=2;v.lines[0][0]=33;
    v.ready=true;v.ready_y=0;v.ready_frame=1; /* stale frame */
    a826_pixel p=a826_video_begin_edge(&v,&scene,&g);
    assert(p.valid&&p.index==0&&p.rgb555==0&&v.underruns==1&&v.discarded==1&&v.front==0&&v.lines[0][0]==33);
    v.scan_y=1;v.line_tick=0;g.bg.state=1;p=a826_video_begin_edge(&v,&scene,&g);
    assert(p.valid&&p.index==0&&v.skipped==1&&v.fetch_active&&v.front==0);
    assert(a826_video_nibble(0xcdab,0)==10&&a826_video_nibble(0xcdab,1)==11&&a826_video_nibble(0xcdab,2)==12&&a826_video_nibble(0xcdab,3)==13);
}
int main(int argc,char **argv){
    assert(argc==4);make_scene();negative();load_program(argv[1]);
    unsigned offset=(unsigned)strtoul(argv[2],NULL,10);
    a826_clock clk;assert(!a826_clock_init(&clk,A826_CLOCK_NOMINAL,offset*A826_TIME_PER_NS));
    a826_bus bus;a826_bus_init(&bus,ram);a826_cpu816 cpu;a826_cpu816_init(&cpu);
    a826_rainbow g;assert(a826_rainbow_init(&g,2,3));a826_video v;a826_video_init(&v);
    uint64_t post=A826_NO_DEADLINE,ticks=0,first=0,grants=0,retires=0,gfx_grants=0,refreshes=0,max_refresh=0,last[512]={0};
    unsigned max_grant=0,max_retire=0;bool seen=false,granted=false,started=false,stopping=false;
    for(;;){
        a826_event e;assert(!a826_clock_next(&clk,post,&e));a826_bus_advance(&bus,e.time);
        bool reset=e.time<200*A826_TIME_PER_NS;
        if(!started&&bus.dram.init_done){started=true;a826_cpu816_run(&cpu,true);v.running=true;}
        if(v.frames==3&&!stopping){stopping=true;v.running=false;a826_cpu816_run(&cpu,false);}
        if(stopping&&!cpu.active&&!cpu.pending&&!seen&&!bus.bridge.busy)break;
        assert(e.time<40*1000*A826_TIME_PER_US);
        a826_request req=a826_bridge_request(&bus.bridge,reset),gfx={0};
        a826_gfx_signals s={0};unsigned old_row=bus.dram.refresh_row;
        if(e.edges&A826_MEM_RISE){
            ticks++;
            a826_pixel p=a826_video_begin_edge(&v,&scene,&g);
            if(p.valid){
                unsigned expected=oracle(p.x,p.y);
                if(p.index!=expected||p.rgb555!=scene.palette[expected]){fprintf(stderr,"pixel mismatch f%u (%u,%u) got %u expected %u underruns=%"PRIu64" fetch=%u\n",p.frame,p.x,p.y,p.index,expected,v.underruns,v.fetch_ticks);return 1;}
                unsigned o=(p.y*320+p.x)*3;uint8_t colors[3]={(uint8_t)expand(p.rgb555>>10),(uint8_t)expand((p.rgb555>>5)&31),(uint8_t)expand(p.rgb555&31)};
                if(p.frame==1)memcpy(capture+o,colors,3);else assert(!memcmp(capture+o,colors,3));
            }
            s=a826_rainbow_eval(&g,&bus,reset,req,v.input);gfx=s.gfx;
            if(!reset){
                if(req.req&&!seen){seen=true;first=ticks;}
                if(s.bus.grant==1){assert(seen&&!granted);granted=true;grants++;unsigned d=(unsigned)(ticks-first);assert(d<=20);if(d>max_grant)max_grant=d;}
                if(s.bus.complete_now&&bus.dram.owner==1){assert(seen&&granted);seen=granted=false;retires++;unsigned d=(unsigned)(ticks-first);assert(d<=25);if(d>max_retire)max_retire=d;}
                if(seen)assert(ticks-first<=25);
                if(s.bus.grant==2)gfx_grants++;
                if(s.rsp.valid)assert(s.rsp.data==ram[s.rsp.addr]);
                if(s.peek_take)assert(s.peek_data==ram[s.peek_addr]);
            }
            a826_video_end_edge(&v,&scene,s);
        }
        bool stall=bus.bridge.rdy_low,oe=a826_bridge_oe(&bus.bridge,reset,true);uint8_t data=bus.bridge.cpu_d_out;
        a826_bus_step(&bus,e,reset,a826_cpu816_pins(&cpu),gfx);
        if(e.edges&A826_MEM_RISE){
            a826_rainbow_edge(&g,reset,v.input,s);
            if(bus.dram.refresh_row!=old_row&&bus.dram.init_done){
                if(last[old_row]&&e.time-last[old_row]>max_refresh)max_refresh=e.time-last[old_row];
                last[old_row]=e.time;refreshes++;
            }
        }
        if(e.edges&A826_CPU_RISE)a826_cpu816_rise(&cpu);
        if(e.edges&A826_CPU_FALL){a826_cpu816_fall(&cpu,stall,oe,data);if(cpu.pending)post=e.time+A826_TIME_PER_PS;}
        if(e.edges&A826_DEADLINE){a826_cpu816_commit(&cpu);post=A826_NO_DEADLINE;}
        assert(!g.error&&!g.bg.error&&!v.error&&!cpu.error&&!bus.dram.refresh_overrun);
    }
    assert(v.pixels==128000&&v.active_lines==400&&!v.underruns&&!v.skipped&&!v.discarded&&v.completed==401);
    assert(cpu.lifetime.loops&&cpu.lifetime.max_cycles<=12&&grants==retires&&retires==cpu.lifetime.reads+cpu.lifetime.writes);
    assert(ram[0x10000]==0x1234&&ram[0x10001]==0xb76e&&refreshes>=1024&&max_refresh<=8000*A826_TIME_PER_US);
    printf("PASS phase=%u ns frames=2 pixels=%"PRIu64" lines=%"PRIu64" underruns=%"PRIu64" max fetch=%u ticks historical-budget misses=%"PRIu64"\n",offset,v.pixels,v.active_lines,v.underruns,v.max_fetch_ticks,v.late_budget);
    printf("PASS background words=%"PRIu64" sprite words=%"PRIu64" transparent=%"PRIu64" clipped=%"PRIu64" graphics grants=%"PRIu64" (includes next-frame prefetch)\n",v.background_words,v.sprite_words,v.transparent_pixels,v.clipped_pixels,gfx_grants);
    printf("PASS CPU grants/retires=%"PRIu64"/%"PRIu64" max grant/retire/PHI2=%u/%u/%u loops=%"PRIu64" signatures=%04x/%04x refreshes=%"PRIu64" max row gap=%"PRIu64" ns\n",grants,retires,max_grant,max_retire,cpu.lifetime.max_cycles,cpu.lifetime.loops,ram[0x10000],ram[0x10001],refreshes,max_refresh/A826_TIME_PER_NS);
    FILE *f=fopen(argv[3],"wb");assert(f);fprintf(f,"P6\n320 200\n255\n");assert(fwrite(capture,1,sizeof capture,f)==sizeof capture);assert(!fclose(f));
}
