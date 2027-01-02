/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_machine.h"
#include "atari826_cpu816.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

#define CSI11_PROJECTILE 1
#include "first_light_scene.h"
#include "atari826_video_regs.h"
static void load_program(const char *path){
    FILE *f=fopen(path,"r");assert(f);unsigned b,n=0,a;
    while(fscanf(f,"%x %x",&a,&b)==2){assert(b<256&&n<4096&&((a>=0xe000&&a<0xf000)||a==0xffee||a==0xffef));ram[a/2]|=(uint16_t)(b<<((a%2)*8));n++;}
    assert(n>34&&n<4096);fclose(f);ram[0x10000]=0xdead;ram[0x10001]=0xbeef;
    for(unsigned a=0x80;a<0x200;a++)ram[a]=0x5a5a;
}
static unsigned expand(unsigned n){return (n<<3)|(n>>2);}
#define ANIM_FRAMES 120u
/* Independent input sequence and saturating movement oracle. */
static unsigned contacts(unsigned f)
{
    if(f<=36)return A826_JOY_LEFT|A826_JOY_UP|(f%2?A826_JOY_FIRE:0);
    if(f<=114)return A826_JOY_RIGHT|A826_JOY_DOWN|((f>=45&&f<=85)?A826_JOY_FIRE:0);
    switch(f){
    case 115:return 0;
    case 116:return 15;
    case 117:return A826_JOY_LEFT|A826_JOY_FIRE;
    case 118:return A826_JOY_UP|A826_JOY_FIRE;
    case 119:return 0;
    case 120:return A826_JOY_RIGHT|A826_JOY_DOWN;
    case 121:return A826_JOY_FIRE;
    default:return 0;
    }
}
static void move(unsigned mask,int *x,int *y)
{
    *x+=((mask&8)!=0?4:0)-((mask&4)!=0?4:0);
    *y+=((mask&2)!=0?4:0)-((mask&1)!=0?4:0);
    if(*x<0)*x=0;
    if(*x>304)*x=304;
    if(*y<0)*y=0;
    if(*y>184)*y=184;
}
static void expected_position(unsigned f,int *x,int *y)
{
    *x=136;*y=112;
    for(unsigned i=1;i<=f;i++)move(contacts(i),x,y);
}
static unsigned expected_fire(unsigned f)
{
    unsigned n=0;
    for(unsigned i=1;i<=f;i++)if(contacts(i)&A826_JOY_FIRE)n++;
    return n;
}
/* Derive the expected bolt entirely from the contact history. */
static unsigned expected_projectile(unsigned f,int *px,int *py)
{
    int x=136,y=112;unsigned shots=0;*px=136;*py=-16;
    for(unsigned i=1;i<=f;i++){
        unsigned mask=contacts(i);move(mask,&x,&y);
        if(*py>=0){if(*py<8)*py=-16;else *py-=8;}
        else if((mask&A826_JOY_FIRE)&&y>=16){*px=x;*py=y-16;shots++;}
    }
    return shots;
}
static void negative(void){
    a826_video_regs r;a826_video_regs_init(&r);
    a826_video v;a826_rainbow g;assert(a826_rainbow_init(&g,2,3));
    a826_video_init(&v);
    assert(a826_video_regs_read(&r,&v,A826_VREG_JOYSTICK)==31);
    assert(a826_video_regs_read(&r,&v,A826_VREG_JOYSTICK+1)==0);
    assert(a826_video_regs_read(&r,&v,A826_VREG_JOYSTICK_CAP)==1);
    assert(a826_video_regs_read(&r,&v,A826_VREG_JOYSTICK_CAP+1)==0);
    r.joystick_sample=21;
    assert(a826_video_regs_read(&r,&v,A826_VREG_JOYSTICK)==10);
    for(unsigned a=A826_VREG_JOYSTICK;a<A826_VREG_JOYSTICK_CAP+2;a++){
        a826_video_regs_write(&r,a,0);assert(r.error&&r.joystick_sample==21);
    }
    a826_video_regs_init(&r);assert(!r.error&&!r.joystick_sample);
    v.running=true;v.scan_y=0;v.frames=2;v.lines[0][0]=33;
    v.ready=true;v.ready_y=0;v.ready_frame=1; /* stale frame */
    a826_pixel p=a826_video_begin_edge(&v,&scene,&g);
    assert(p.valid&&p.index==0&&p.rgb555==0&&v.underruns==1&&v.discarded==1&&v.front==0&&v.lines[0][0]==33);
    v.scan_y=1;v.line_tick=0;g.bg.state=1;p=a826_video_begin_edge(&v,&scene,&g);
    assert(p.valid&&p.index==0&&v.skipped==1&&v.fetch_active&&v.front==0);
    assert(a826_video_nibble(0xcdab,0)==10&&a826_video_nibble(0xcdab,1)==11&&a826_video_nibble(0xcdab,2)==12&&a826_video_nibble(0xcdab,3)==13);
}
int main(int argc,char **argv){
    assert(argc==4||argc==3||argc==2);make_scene();negative();load_program(argv[1]);
    if(argc==2){for(unsigned f=1;f<=ANIM_FRAMES+1;f++)assert(fputc(contacts(f),stdout)!=EOF);return 0;}
    if(argc==3){
        FILE *f=fopen(argv[2],"wb");assert(f);
        for(unsigned i=0;i<A826_RAM_WORDS;i++){assert(fputc(ram[i]&255,f)!=EOF);assert(fputc(ram[i]>>8,f)!=EOF);}
        assert(!fclose(f));return 0;
    }
    FILE *out=fopen(argv[3],"wb");assert(out);
    unsigned frame_pixels=0,captured_frames=0;uint64_t prior_commits=0; unsigned input_frame=0,joylo=0,joyhi=0;
    unsigned offset=(unsigned)strtoul(argv[2],NULL,10);
    a826_machine *m=a826_machine_create(offset*A826_TIME_PER_NS);assert(m);
    static uint8_t image[A826_RAM_WORDS*2u];
    for(unsigned i=0;i<A826_RAM_WORDS;i++){image[i*2]=(uint8_t)ram[i];image[i*2+1]=(uint8_t)(ram[i]>>8);}
    assert(a826_machine_load(m,image,sizeof image));
    assert(!a826_machine_joystick(m,32)&&!a826_machine_joystick(NULL,0));
    uint16_t *ram=m->ram;
    uint64_t irq_start=0,irq_edge=0,max_entry=0,max_handler=0,entries=0,returns=0;
    uint16_t saved_pc=0,saved_acc=0,saved_s=0;uint8_t saved_bank=0;
    unsigned saved_flags=0;
    uint64_t work_stores=0,stack_reads=0,stack_writes=0,vector_reads=0,dummy_reads=0;
    uint64_t ticks=0,first=0,grants=0,retires=0,gfx_grants=0,refreshes=0,max_refresh=0,last[512]={0};
    uint64_t io_grants=0,io_retires=0,io_first=0,blank_pixels=0,lit_pixels=0,pre_enable_gfx=0;
    unsigned io_max=0,io_phi2_max=0;bool io_seen=false;
    unsigned max_grant=0,max_retire=0;bool seen=false,granted=false,stopping=false;
    for(;;){
        if(m->video.frames==ANIM_FRAMES+2&&!stopping){stopping=true;assert(a826_machine_fixture_stop(m));}
        if(stopping&&a826_machine_fixture_drained(m)&&!seen&&!io_seen)break;
        if(m->video.running&&m->video.frames>=1&&m->video.frames<=ANIM_FRAMES+1&&input_frame!=m->video.frames){
            input_frame=m->video.frames;
            assert(a826_machine_joystick(m,contacts(input_frame)));
        }
        a826_observation o;assert(!a826_machine_step(m,&o));
        a826_event e=o.event;
        assert(e.time<2200*1000*A826_TIME_PER_US);
        if(e.edges&A826_MEM_RISE){
            ticks++;assert(ticks==m->ticks);
            if(o.leading_blank){
                irq_edge=e.time;
                assert(m->regs.joystick_sample==contacts(input_frame));
                /* Toggle external contacts after the sample; no mid-blank change. */
                assert(a826_machine_joystick(m,contacts(input_frame)^31u));
            }
            if(m->regs.position_commits!=prior_commits){
                assert(o.leading_blank&&m->regs.position_commits==prior_commits+1);
                prior_commits=m->regs.position_commits;
            }
            a826_pixel p=o.pixel;
            if(p.valid){
                if(p.frame==1){assert(!m->regs.enabled&&p.index==0&&p.rgb555==0);blank_pixels++;}
                else {
                unsigned frame=p.frame-2;int x,y;expected_position(frame,&x,&y);
                /* Compare the whole frame to the expected pose, including
                   clipping/overlap. No expected pose from the live device. */
                assert(m->regs.position_commits==frame&&m->regs.scene.sprite[0].x==x&&m->regs.scene.sprite[0].y==y);
                scene.sprite[0].x=x;scene.sprite[0].y=y;
                int px,py;expected_projectile(frame,&px,&py);
                assert(m->regs.scene.sprite[1].x==px&&m->regs.scene.sprite[1].y==py);
                scene.sprite[1].x=px;scene.sprite[1].y=py;
                unsigned expected=oracle(p.x,p.y);lit_pixels++;
                if(p.index!=expected||p.rgb555!=scene.palette[expected]){fprintf(stderr,"pixel mismatch f%u (%u,%u) got %u expected %u underruns=%"PRIu64" fetch=%u\n",p.frame,p.x,p.y,p.index,expected,m->video.underruns,m->video.fetch_ticks);return 1;}
                unsigned o=(p.y*320+p.x)*3;uint8_t colors[3]={(uint8_t)expand(p.rgb555>>10),(uint8_t)expand((p.rgb555>>5)&31),(uint8_t)expand(p.rgb555&31)};
                assert(o==frame_pixels*3);
                memcpy(capture+o,colors,3);
                if(++frame_pixels==320*200){
                    assert(fwrite(capture,1,sizeof capture,out)==sizeof capture);
                    frame_pixels=0;captured_frames++;
                }
                }
            }
            a826_gfx_signals s=o.gfx; a826_request req=o.cpu_req;
            if(!o.reset){
                if(req.req&&!seen){seen=true;first=ticks;}
                if(s.bus.grant==1){assert(seen&&!granted);granted=true;grants++;unsigned d=(unsigned)(ticks-first);assert(d<=20);if(d>max_grant)max_grant=d;}
                if(s.bus.complete_now&&o.old_owner==1){assert(seen&&granted);seen=granted=false;retires++;
                    unsigned a=o.old_byte_addr;
                    if(o.old_write&&a==0x02000d){assert(ram[0x10006]==(uint16_t)work_stores);work_stores++;}
                    if(a>=0x1ffa&&a<=0x1fff){if(o.old_write)stack_writes++;else stack_reads++;}
                    if(a==0xffee||a==0xffef){assert(!o.old_write);vector_reads++;}
                    if(o.old_cpu_kind==A826_CPU_DUMMY){assert(!o.old_write);dummy_reads++;}
                    unsigned d=(unsigned)(ticks-first);assert(d<=25);if(d>max_retire)max_retire=d;}
                if(seen)assert(ticks-first<=25);
                if(s.bus.grant==2){gfx_grants++;if(!m->regs.enabled)pre_enable_gfx++;}
                if(s.rsp.valid)assert(s.rsp.data==ram[s.rsp.addr]);
                if(s.peek_take)assert(s.peek_data==ram[s.peek_addr]);
            }
            a826_request iq=o.io_req;
            if(iq.req){assert(!io_seen&&!req.req);io_seen=true;io_first=ticks;io_grants++;}
            if(o.old_io_inflight){
                if(o.old_io_addr==A826_VREG_JOYSTICK){assert(!o.old_io_write&&m->regs.bridge.response==(31u^contacts(input_frame)));joylo++;}
                if(o.old_io_addr==A826_VREG_JOYSTICK+1){assert(!o.old_io_write&&!m->regs.bridge.response);joyhi++;}
                assert(io_seen&&!iq.req);io_seen=false;io_retires++;unsigned d=(unsigned)(ticks-io_first);if(d>io_max)io_max=d;}
        }
        if((e.edges&A826_CPU_FALL)&&o.old_io_busy&&!o.old_stall&&o.old_cpu_active){unsigned d=o.old_cpu_wait+1;if(d>io_phi2_max)io_phi2_max=d;}
        if(o.refresh_retired){
            unsigned old_row=o.old_refresh_row;
            if(last[old_row]&&e.time-last[old_row]>max_refresh)max_refresh=e.time-last[old_row];
            last[old_row]=e.time;refreshes++;
        }
        if(e.edges&A826_DEADLINE){
            if(m->cpu.irq_entries!=entries){
                assert(m->cpu.irq_entries==entries+1&&entries==returns&&m->cpu.in_irq&&!m->cpu.i);
                entries++;irq_start=e.time;assert(irq_edge&&irq_start>=irq_edge);
                if(irq_start-irq_edge>max_entry)max_entry=irq_start-irq_edge;
                saved_pc=m->cpu.pc;saved_acc=m->cpu.acc;saved_s=m->cpu.s;saved_bank=m->cpu.pbr;
                saved_flags=(m->cpu.n?128:0)|(m->cpu.v?64:0)|(m->cpu.m?32:0)|(m->cpu.x?16:0)|(m->cpu.d?8:0)|(m->cpu.i?4:0)|(m->cpu.z?2:0)|(m->cpu.c?1:0);
            }
            if(m->cpu.irq_returns!=returns){
                unsigned flags=(m->cpu.n?128:0)|(m->cpu.v?64:0)|(m->cpu.m?32:0)|(m->cpu.x?16:0)|(m->cpu.d?8:0)|(m->cpu.i?4:0)|(m->cpu.z?2:0)|(m->cpu.c?1:0);
                assert(m->cpu.irq_returns==returns+1&&entries==returns+1&&!m->cpu.in_irq);
                assert(m->cpu.pc==saved_pc&&m->cpu.acc==saved_acc&&m->cpu.s==saved_s&&m->cpu.pbr==saved_bank&&flags==saved_flags);
                assert(m->video.scan_y>=A826_HEIGHT);returns++;
                assert(ram[0x10005]==returns&&ram[0x10007]==(31u^contacts((unsigned)returns))&&ram[0x10008]==expected_fire((unsigned)returns));
                int x,y;expected_position((unsigned)returns,&x,&y);
                assert(ram[0x10003]==x&&ram[0x10004]==y);
                int px,py;unsigned shots=expected_projectile((unsigned)returns,&px,&py);
                assert(ram[0x10009]==(uint16_t)px&&ram[0x1000a]==(uint16_t)py&&ram[0x1000b]==shots);if(e.time-irq_start>max_handler)max_handler=e.time-irq_start;
            }
        }
        assert(!m->rainbow.error&&!m->rainbow.bg.error&&!m->video.error&&!m->cpu.error&&!m->bus.dram.refresh_overrun);
    }
    assert(!fclose(out));
    assert(blank_pixels==64000&&lit_pixels==ANIM_FRAMES*64000u&&m->video.pixels==(ANIM_FRAMES+1)*64000u&&m->video.active_lines==(ANIM_FRAMES+1)*200u&&!m->video.underruns&&!m->video.skipped&&!m->video.discarded&&!m->video.late_budget&&m->video.completed==ANIM_FRAMES*200u+1);
    assert(captured_frames==ANIM_FRAMES&&frame_pixels==0&&m->regs.position_commits==ANIM_FRAMES&&m->regs.position_dirty==255&&m->regs.position_pending);
    assert(m->cpu.lifetime.loops&&m->cpu.lifetime.max_cycles<=12&&grants==retires&&retires+io_retires==m->cpu.lifetime.reads+m->cpu.lifetime.writes);
    assert(ram[0x10000]==0x1234&&ram[0x10001]==0xb76e&&refreshes>=1024&&max_refresh<=8000*A826_TIME_PER_US);
    assert(m->regs.enabled&&m->regs.pending&&!m->regs.error&&m->regs.enables==1&&!pre_enable_gfx&&io_grants==io_retires&&io_retires==m->regs.reads+m->regs.writes&&io_max==1&&io_phi2_max<=12);
    assert(ram[0x10002]==0x8260&&ram[0x10005]==ANIM_FRAMES+1&&ram[0x10006]>1000);
    assert(entries==ANIM_FRAMES+1&&returns==entries&&m->regs.irq_events==entries&&m->regs.irq_acks==entries&&m->regs.irq_mask&&!m->regs.irq_pending&&!a826_video_irq_asserted(&m->regs)&&m->cpu.s==0x1fff);
    assert(joylo==entries&&joyhi==entries);
    assert(ram[0x10008]==expected_fire(ANIM_FRAMES+1));
    assert(work_stores==1u+ram[0x10006]&&stack_reads==6*entries&&stack_writes==6*entries&&vector_reads==2*entries&&dummy_reads==entries);
    printf("PASS actual RAM retirements: stack writes/reads=%"PRIu64"/%"PRIu64" vector reads=%"PRIu64" dummy reads=%"PRIu64" work stores=%"PRIu64"\n",stack_writes,stack_reads,vector_reads,dummy_reads,work_stores);
    printf("PASS IRQ events=%"PRIu64" entries/RTI=%"PRIu64"/%"PRIu64" acks=%"PRIu64" foreground work=%u max edge-to-entry=%"PRIu64" ns max entry-to-RTI=%"PRIu64" ns\n",m->regs.irq_events,entries,returns,m->regs.irq_acks,ram[0x10006],max_entry/A826_TIME_PER_NS,max_handler/A826_TIME_PER_NS);
    for(unsigned a=0x80;a<0x200;a++)assert(ram[a]==0x5a5a);
    assert(m->regs.scene.atlas_tiles==scene.atlas_tiles&&m->regs.scene.sprite_page==scene.sprite_page);
    assert(!memcmp(m->regs.scene.layer_page,scene.layer_page,sizeof scene.layer_page));
    assert(!memcmp(m->regs.scene.palette,scene.palette,sizeof scene.palette));
    expected_position(ANIM_FRAMES,&scene.sprite[0].x,&scene.sprite[0].y);
    int px,py;unsigned shots=expected_projectile(ANIM_FRAMES,&px,&py);scene.sprite[1].x=px;scene.sprite[1].y=py;
    assert(shots>1);printf("PASS projectile launches=%u final committed pose=%d,%d\n",shots,px,py);
    for(unsigned i=0;i<4;i++){const a826_video_sprite *a=&m->regs.scene.sprite[i],*b=&scene.sprite[i];
        assert(a->x==b->x&&a->y==b->y&&a->id==b->id&&a->bank==b->bank&&a->enable==b->enable&&a->hflip==b->hflip&&a->vflip==b->vflip);}
    printf("PASS guest boot: blank pixels=%"PRIu64" lit pixels=%"PRIu64" IO reads/writes=%"PRIu64"/%"PRIu64" max IO grant-to-retire=%u tick, max IO PHI2=%u, enables=%"PRIu64"\n",blank_pixels,lit_pixels,m->regs.reads,m->regs.writes,io_max,io_phi2_max,m->regs.enables);
    printf("PASS phase=%u ns frames=%u commits=%"PRIu64" pixels=%"PRIu64" lines=%"PRIu64" underruns=%"PRIu64" max fetch=%u ticks historical-budget misses=%"PRIu64"\n",offset,captured_frames,m->regs.position_commits,lit_pixels,m->video.active_lines-200,m->video.underruns,m->video.max_fetch_ticks,m->video.late_budget);
    printf("PASS background words=%"PRIu64" sprite words=%"PRIu64" transparent=%"PRIu64" clipped=%"PRIu64" graphics grants=%"PRIu64" (includes next-frame prefetch)\n",m->video.background_words,m->video.sprite_words,m->video.transparent_pixels,m->video.clipped_pixels,gfx_grants);
    printf("PASS CPU grants/retires=%"PRIu64"/%"PRIu64" max grant/retire/PHI2=%u/%u/%u BRA count=%"PRIu64" signatures=%04x/%04x refreshes=%"PRIu64" max row gap=%"PRIu64" ns\n",grants,retires,max_grant,max_retire,m->cpu.lifetime.max_cycles,m->cpu.lifetime.loops,ram[0x10000],ram[0x10001],refreshes,max_refresh/A826_TIME_PER_NS);
    
    printf("PASS joystick reads=%u/%u fire samples=%u final committed pose=%d,%d\n",joylo,joyhi,ram[0x10008],m->regs.scene.sprite[0].x,m->regs.scene.sprite[0].y);
    a826_machine_destroy(m);
}
