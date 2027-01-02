/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_video.h"
#include "atari826_cpu816.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

#include "first_light_scene.h"
#include "atari826_video_regs.h"
static void load_program(const char *path){
    FILE *f=fopen(path,"r");assert(f);unsigned b,n=0,a;
    while(fscanf(f,"%x %x",&a,&b)==2){assert(b<256&&n<4096&&((a>=0xe000&&a<0xf000)||a==0xffee||a==0xffef));ram[a/2]|=(uint16_t)(b<<((a%2)*8));n++;}
    assert(n>34&&n<4096);fclose(f);ram[0x10000]=0xdead;ram[0x10001]=0xbeef;
    for(unsigned a=0x80;a<0x200;a++)ram[a]=0x5a5a;
}
static unsigned expand(unsigned n){return (n<<3)|(n>>2);}
#define ANIM_FRAMES 60u
/* Independent absolute path oracle; never derives expected coordinates from
   guest register state, staged bytes or generated program. */
static void expected_position(unsigned f,int *x,int *y)
{
    assert(f<ANIM_FRAMES);
    if(f<15){*x=136+4*(int)f;*y=112-4*(int)f;}
    else if(f<30){*x=196+4*(int)(f-15);*y=52+4*(int)(f-15);}
    else if(f<45){*x=256-4*(int)(f-30);*y=112+4*(int)(f-30);}
    else {*x=196-4*(int)(f-45);*y=172-4*(int)(f-45);}
}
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
    FILE *out=fopen(argv[3],"wb");assert(out);
    unsigned frame_pixels=0,captured_frames=0;uint64_t prior_commits=0;
    unsigned offset=(unsigned)strtoul(argv[2],NULL,10);
    a826_clock clk;assert(!a826_clock_init(&clk,A826_CLOCK_NOMINAL,offset*A826_TIME_PER_NS));
    a826_bus bus;a826_bus_init(&bus,ram);a826_cpu816 cpu;a826_cpu816_init(&cpu);
    a826_rainbow g;assert(a826_rainbow_init(&g,2,3));a826_video v;a826_video_init(&v);v.blank=true;
    a826_video_regs regs;a826_video_regs_init(&regs);a826_cpu816_guest_mode(&cpu);
    uint64_t irq_start=0,irq_edge=0,max_entry=0,max_handler=0,entries=0,returns=0;
    uint16_t saved_pc=0,saved_acc=0,saved_s=0;uint8_t saved_bank=0;
    unsigned saved_flags=0;
    uint64_t work_stores=0,stack_reads=0,stack_writes=0,vector_reads=0,dummy_reads=0;
    uint64_t post=A826_NO_DEADLINE,ticks=0,first=0,grants=0,retires=0,gfx_grants=0,refreshes=0,max_refresh=0,last[512]={0};
    uint64_t io_grants=0,io_retires=0,io_first=0,blank_pixels=0,lit_pixels=0,pre_enable_gfx=0;
    unsigned io_max=0,io_phi2_max=0;bool io_seen=false;
    unsigned max_grant=0,max_retire=0;bool seen=false,granted=false,started=false,stopping=false;
    for(;;){
        a826_event e;assert(!a826_clock_next(&clk,post,&e));a826_bus_advance(&bus,e.time);
        bool reset=e.time<200*A826_TIME_PER_NS;
        if(!started&&bus.dram.init_done){started=true;a826_cpu816_run(&cpu,true);v.running=true;}
        if(v.frames==ANIM_FRAMES+2&&!stopping){stopping=true;v.running=false;a826_cpu816_run(&cpu,false);}
        if(stopping&&!cpu.active&&!cpu.pending&&!seen&&!bus.bridge.busy&&!regs.bridge.busy&&!io_seen)break;
        assert(e.time<1100*1000*A826_TIME_PER_US);
        bool old_irq=a826_video_irq_asserted(&regs);
        a826_request req=a826_bridge_request(&bus.bridge,reset),gfx={0};
        a826_gfx_signals s={0};unsigned old_row=bus.dram.refresh_row;
        if(e.edges&A826_MEM_RISE){
            ticks++;
            a826_video_regs_boundary(&regs,&v,&g);
            if(v.running&&v.scan_y==A826_HEIGHT&&!v.line_tick)irq_edge=e.time;
            if(regs.position_commits!=prior_commits){
                assert(v.scan_y==A826_HEIGHT&&v.line_tick==0&&regs.position_commits==prior_commits+1);
                prior_commits=regs.position_commits;
            }
            a826_pixel p=a826_video_begin_edge(&v,&regs.scene,&g);
            if(p.valid){
                if(p.frame==1){assert(!regs.enabled&&p.index==0&&p.rgb555==0);blank_pixels++;}
                else {
                unsigned frame=p.frame-2;int x,y;expected_position(frame,&x,&y);
                /* Compare the whole frame to the expected pose, including
                   clipping/overlap. No expected pose from the live device. */
                assert(regs.position_commits==frame&&regs.scene.sprite[0].x==x&&regs.scene.sprite[0].y==y);
                scene.sprite[0].x=x;scene.sprite[0].y=y;
                unsigned expected=oracle(p.x,p.y);lit_pixels++;
                if(p.index!=expected||p.rgb555!=scene.palette[expected]){fprintf(stderr,"pixel mismatch f%u (%u,%u) got %u expected %u underruns=%"PRIu64" fetch=%u\n",p.frame,p.x,p.y,p.index,expected,v.underruns,v.fetch_ticks);return 1;}
                unsigned o=(p.y*320+p.x)*3;uint8_t colors[3]={(uint8_t)expand(p.rgb555>>10),(uint8_t)expand((p.rgb555>>5)&31),(uint8_t)expand(p.rgb555&31)};
                assert(o==frame_pixels*3);
                memcpy(capture+o,colors,3);
                if(++frame_pixels==320*200){
                    assert(fwrite(capture,1,sizeof capture,out)==sizeof capture);
                    frame_pixels=0;captured_frames++;
                }
                }
            }
            s=a826_rainbow_eval(&g,&bus,reset,req,v.input);gfx=s.gfx;
            if(!reset){
                if(req.req&&!seen){seen=true;first=ticks;}
                if(s.bus.grant==1){assert(seen&&!granted);granted=true;grants++;unsigned d=(unsigned)(ticks-first);assert(d<=20);if(d>max_grant)max_grant=d;}
                if(s.bus.complete_now&&bus.dram.owner==1){assert(seen&&granted);seen=granted=false;retires++;
                    unsigned a=bus.bridge.byte_addr;
                    if(bus.bridge.saved_write&&a==0x02000d){assert(ram[0x10006]==(uint16_t)work_stores);work_stores++;}
                    if(a>=0x1ffa&&a<=0x1fff){if(bus.bridge.saved_write)stack_writes++;else stack_reads++;}
                    if(a==0xffee||a==0xffef){assert(!bus.bridge.saved_write);vector_reads++;}
                    if(cpu.kind==A826_CPU_DUMMY){assert(!bus.bridge.saved_write);dummy_reads++;}
                    unsigned d=(unsigned)(ticks-first);assert(d<=25);if(d>max_retire)max_retire=d;}
                if(seen)assert(ticks-first<=25);
                if(s.bus.grant==2){gfx_grants++;if(!regs.enabled)pre_enable_gfx++;}
                if(s.rsp.valid)assert(s.rsp.data==ram[s.rsp.addr]);
                if(s.peek_take)assert(s.peek_data==ram[s.peek_addr]);
            }
            a826_request iq=a826_bridge_request(&regs.bridge,reset);
            if(iq.req){assert(!io_seen&&!req.req);io_seen=true;io_first=ticks;io_grants++;}
            if(regs.bridge.inflight){assert(io_seen&&!iq.req);io_seen=false;io_retires++;unsigned d=(unsigned)(ticks-io_first);if(d>io_max)io_max=d;}
        }
        bool moe=a826_bridge_oe(&regs.bridge,reset,true),roe=a826_bridge_oe(&bus.bridge,reset,true);
        assert(!(moe&&roe)&&!(regs.bridge.busy&&bus.bridge.busy));
        bool stall=bus.bridge.rdy_low||regs.bridge.rdy_low,oe=moe||roe;uint8_t data=moe?regs.bridge.cpu_d_out:bus.bridge.cpu_d_out;
        if((e.edges&A826_CPU_FALL)&&regs.bridge.busy&&!stall&&cpu.active){unsigned d=cpu.wait_cycles+1;if(d>io_phi2_max)io_phi2_max=d;}
        a826_bus_step(&bus,e,reset,a826_cpu816_pins(&cpu),gfx);
        a826_video_regs_step(&regs,&v,e,reset,a826_cpu816_pins(&cpu));
        if(e.edges&A826_MEM_RISE)a826_video_end_edge(&v,&regs.scene,s);
        if(e.edges&A826_MEM_RISE){
            a826_rainbow_edge(&g,reset,v.input,s);
            if(bus.dram.refresh_row!=old_row&&bus.dram.init_done){
                if(last[old_row]&&e.time-last[old_row]>max_refresh)max_refresh=e.time-last[old_row];
                last[old_row]=e.time;refreshes++;
            }
        }
        if(e.edges&A826_CPU_RISE)a826_cpu816_rise(&cpu);
        if(e.edges&A826_CPU_FALL){a826_cpu816_irq_sample(&cpu,old_irq);a826_cpu816_fall(&cpu,stall,oe,data);if(cpu.pending)post=e.time+A826_TIME_PER_PS;}
        if(e.edges&A826_DEADLINE){
            a826_cpu816_commit(&cpu);post=A826_NO_DEADLINE;
            if(cpu.irq_entries!=entries){
                assert(cpu.irq_entries==entries+1&&entries==returns&&cpu.in_irq&&!cpu.i);
                entries++;irq_start=e.time;assert(irq_edge&&irq_start>=irq_edge);
                if(irq_start-irq_edge>max_entry)max_entry=irq_start-irq_edge;
                saved_pc=cpu.pc;saved_acc=cpu.acc;saved_s=cpu.s;saved_bank=cpu.pbr;
                saved_flags=(cpu.n?128:0)|(cpu.v?64:0)|(cpu.m?32:0)|(cpu.x?16:0)|(cpu.d?8:0)|(cpu.i?4:0)|(cpu.z?2:0)|(cpu.c?1:0);
            }
            if(cpu.irq_returns!=returns){
                unsigned flags=(cpu.n?128:0)|(cpu.v?64:0)|(cpu.m?32:0)|(cpu.x?16:0)|(cpu.d?8:0)|(cpu.i?4:0)|(cpu.z?2:0)|(cpu.c?1:0);
                assert(cpu.irq_returns==returns+1&&entries==returns+1&&!cpu.in_irq);
                assert(cpu.pc==saved_pc&&cpu.acc==saved_acc&&cpu.s==saved_s&&cpu.pbr==saved_bank&&flags==saved_flags);
                assert(v.scan_y>=A826_HEIGHT);returns++;if(e.time-irq_start>max_handler)max_handler=e.time-irq_start;
            }
        }
        assert(!g.error&&!g.bg.error&&!v.error&&!cpu.error&&!bus.dram.refresh_overrun);
    }
    assert(!fclose(out));
    assert(blank_pixels==64000&&lit_pixels==ANIM_FRAMES*64000u&&v.pixels==(ANIM_FRAMES+1)*64000u&&v.active_lines==(ANIM_FRAMES+1)*200u&&!v.underruns&&!v.skipped&&!v.discarded&&!v.late_budget&&v.completed==ANIM_FRAMES*200u+1);
    assert(captured_frames==ANIM_FRAMES&&frame_pixels==0&&regs.position_commits==ANIM_FRAMES-1&&!regs.position_dirty&&!regs.position_pending);
    assert(cpu.lifetime.loops&&cpu.lifetime.max_cycles<=12&&grants==retires&&retires+io_retires==cpu.lifetime.reads+cpu.lifetime.writes);
    assert(ram[0x10000]==0x1234&&ram[0x10001]==0xb76e&&refreshes>=1024&&max_refresh<=8000*A826_TIME_PER_US);
    assert(regs.enabled&&!regs.pending&&!regs.error&&regs.enables==1&&!pre_enable_gfx&&io_grants==io_retires&&io_retires==regs.reads+regs.writes&&io_max==1&&io_phi2_max<=12);
    assert(ram[0x10002]==0x8260&&ram[0x10005]==59&&ram[0x10006]>1000);
    assert(entries==60&&returns==60&&regs.irq_events==61&&regs.irq_acks==60&&!regs.irq_mask&&regs.irq_pending&&!a826_video_irq_asserted(&regs)&&cpu.s==0x1fff);
    assert(regs.reads==130&&regs.writes==122+6*59+2*60+6);
    assert(work_stores==1u+ram[0x10006]&&stack_reads==360&&stack_writes==360&&vector_reads==120&&dummy_reads==60);
    printf("PASS actual RAM retirements: stack writes/reads=%"PRIu64"/%"PRIu64" vector reads=%"PRIu64" dummy reads=%"PRIu64" work stores=%"PRIu64"\n",stack_writes,stack_reads,vector_reads,dummy_reads,work_stores);
    printf("PASS IRQ events=%"PRIu64" entries/RTI=%"PRIu64"/%"PRIu64" acks=%"PRIu64" foreground work=%u max edge-to-entry=%"PRIu64" ns max entry-to-RTI=%"PRIu64" ns\n",regs.irq_events,entries,returns,regs.irq_acks,ram[0x10006],max_entry/A826_TIME_PER_NS,max_handler/A826_TIME_PER_NS);
    for(unsigned a=0x80;a<0x200;a++)assert(ram[a]==0x5a5a);
    assert(regs.scene.atlas_tiles==scene.atlas_tiles&&regs.scene.sprite_page==scene.sprite_page);
    assert(!memcmp(regs.scene.layer_page,scene.layer_page,sizeof scene.layer_page));
    assert(!memcmp(regs.scene.palette,scene.palette,sizeof scene.palette));
    for(unsigned i=0;i<4;i++){const a826_video_sprite *a=&regs.scene.sprite[i],*b=&scene.sprite[i];
        assert(a->x==b->x&&a->y==b->y&&a->id==b->id&&a->bank==b->bank&&a->enable==b->enable&&a->hflip==b->hflip&&a->vflip==b->vflip);}
    printf("PASS guest boot: blank pixels=%"PRIu64" lit pixels=%"PRIu64" IO reads/writes=%"PRIu64"/%"PRIu64" max IO grant-to-retire=%u tick, max IO PHI2=%u, enables=%"PRIu64"\n",blank_pixels,lit_pixels,regs.reads,regs.writes,io_max,io_phi2_max,regs.enables);
    printf("PASS phase=%u ns frames=%u commits=%"PRIu64" pixels=%"PRIu64" lines=%"PRIu64" underruns=%"PRIu64" max fetch=%u ticks historical-budget misses=%"PRIu64"\n",offset,captured_frames,regs.position_commits,lit_pixels,v.active_lines-200,v.underruns,v.max_fetch_ticks,v.late_budget);
    printf("PASS background words=%"PRIu64" sprite words=%"PRIu64" transparent=%"PRIu64" clipped=%"PRIu64" graphics grants=%"PRIu64" (includes next-frame prefetch)\n",v.background_words,v.sprite_words,v.transparent_pixels,v.clipped_pixels,gfx_grants);
    printf("PASS CPU grants/retires=%"PRIu64"/%"PRIu64" max grant/retire/PHI2=%u/%u/%u BRA count=%"PRIu64" signatures=%04x/%04x refreshes=%"PRIu64" max row gap=%"PRIu64" ns\n",grants,retires,max_grant,max_retire,cpu.lifetime.max_cycles,cpu.lifetime.loops,ram[0x10000],ram[0x10001],refreshes,max_refresh/A826_TIME_PER_NS);
    
}
