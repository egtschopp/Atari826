/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_machine.h"
#include "atari826_cpu816.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

#define CSI11_PROJECTILE 1
#define CSI12_ENEMIES 1
#define CSI13_HUD 1
#define CSI14_RESTART 1
#define CSI15_HISCORE 1
#define CSI16_TITLE 1
#include "first_light_scene.h"
#include "atari826_video_regs.h"
static void load_program(const char *path){
    FILE *f=fopen(path,"r");assert(f);unsigned b,n=0,a,assets=0;
    bool code_seen[4096]={0},asset_seen[512]={0},vec_seen[2]={0};
    while(fscanf(f,"%x %x",&a,&b)==2){
        assert(b<256);
        if(a>=0x30000&&a<0x30200){assert(!asset_seen[a-0x30000]);asset_seen[a-0x30000]=true;assets++;}
        else if(a>=0xe000&&a<0xf000){assert(!code_seen[a-0xe000]);code_seen[a-0xe000]=true;n++;}
        else {assert(a==0xffee||a==0xffef);assert(!vec_seen[a-0xffee]);vec_seen[a-0xffee]=true;}
        unsigned shift=(a%2)*8;ram[a/2]=(uint16_t)((ram[a/2]&~(255u<<shift))|(b<<shift));
    }
    assert(n>34&&n<4096&&assets==512&&vec_seen[0]&&vec_seen[1]);fclose(f);
    fprintf(stderr,"PASS guest executable=%u bytes, source assets=%u bytes\n",n,assets);
    ram[0x10000]=0xdead;ram[0x10001]=0xbeef;
    for(unsigned a=0x80;a<0x200;a++)ram[a]=0x5a5a;
}
static unsigned expand(unsigned n){return (n<<3)|(n>>2);}
#define TITLE_FRAMES 6u
#define ANIM_FRAMES (120u+TITLE_FRAMES)
/* Independent input sequence and saturating movement oracle. */
static unsigned contacts(unsigned f)
{
    /* A fixed script, not adaptive input: three contacts consume three
       lives, hold fire on dead frames, release, then press to restart.
       Repeat the whole sequence, then play again after the second restart. */
    if(f<=TITLE_FRAMES){
        static const unsigned title_contacts[]={A826_JOY_FIRE|A826_JOY_LEFT,A826_JOY_FIRE|A826_JOY_DOWN,A826_JOY_UP,A826_JOY_RIGHT,A826_JOY_DOWN,A826_JOY_FIRE|A826_JOY_LEFT};
        return title_contacts[f-1];
    }
    unsigned n=(f-TITLE_FRAMES-1)%53+1;
    if(n<=7)return A826_JOY_LEFT|A826_JOY_UP|(n%2?A826_JOY_FIRE:0);
    if(n<=11)return A826_JOY_RIGHT|A826_JOY_DOWN;
    if(n<=40)return 0;
    if(n<=43)return A826_JOY_FIRE;
    if(n<=49)return A826_JOY_RIGHT|A826_JOY_DOWN|A826_JOY_FIRE;
    if(n==50)return A826_JOY_LEFT;
    if(n<=52)return A826_JOY_RIGHT|A826_JOY_DOWN;
    return A826_JOY_FIRE|A826_JOY_UP;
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
typedef struct {int x,y,cooldown;} enemy_pose;
typedef struct {int x,y,px,py;unsigned shots,fire,hits,damage;enemy_pose e[2];unsigned mode,restarts,reset_hud,base_score,high_score;} game_pose;
static game_pose expected[ANIM_FRAMES+2];
static unsigned score(const game_pose *g){return (g->base_score+100*g->hits)%10000;}
static unsigned lives(const game_pose *g){return g->damage>=3?0:3-g->damage;}
/* Independent inclusive rectangle oracle, not a transcription of the guest CMP
   sequence. Snapshot once per contact; no live hardware state supplies expected poses. */
static bool intersects(int ax,int ay,int aw,int ah,int bx,int by,int bw,int bh)
{
    return ax<bx+bw&&bx<ax+aw&&ay<by+bh&&by<ay+ah;
}
static void expected_game(bool edge)
{
    const int starts[2]={96,124},lanes[2]={52,88};
    const game_pose initial={136,112,136,-16,0,0,0,0,{{96,52,0},{124,88,0}},0,0,0,0,0};
    game_pose g=initial;g.mode=3;g.y=g.e[0].y=g.e[1].y=-16;
    if(edge)g.base_score=g.high_score=900;
    unsigned deaths=0,held=0,releases=0,armed_idle=0,restarts=0;
    unsigned title_held=0,title_release=0,title_idle=0,title_start=0;
    unsigned hits[2]={0},damage[2]={0},respawns[2]={0},wraps[2]={0};
    expected[0]=g;
    assert(intersects(0,0,16,16,15,15,16,16));
    assert(!intersects(0,0,16,16,16,15,16,16));
    assert(!intersects(0,0,16,16,15,16,16,16));
    for(unsigned i=1;i<=ANIM_FRAMES+1;i++){
        unsigned mask=contacts(i);
        g.reset_hud=0;
        if(g.mode>=3){
            if(g.mode==3){
                if(mask&A826_JOY_FIRE)title_held++;
                else {g.mode=4;title_release++;}
            }else if(mask&A826_JOY_FIRE){
                unsigned base=g.base_score,high=g.high_score;
                g=initial;g.base_score=base;g.high_score=high;title_start++;
            }else title_idle++;
            expected[i]=g;
            continue;
        }
        if(g.mode){
            if(g.mode==1){
                if(mask&A826_JOY_FIRE)held++;
                else {g.mode=2;releases++;}
            }else if(mask&A826_JOY_FIRE){
                unsigned high=g.high_score;g=initial;g.high_score=high;g.restarts=++restarts;g.reset_hud=1;
            }else armed_idle++;
            expected[i]=g;
            continue;
        }
        move(mask,&g.x,&g.y);
        if(mask&A826_JOY_FIRE)g.fire++;
        if(g.py>=0){g.py-=8;if(g.py<0)g.py=-16;}
        else if((mask&A826_JOY_FIRE)&&g.y>=16){g.px=g.x;g.py=g.y-16;g.shots++;}
        for(unsigned j=0;j<2;j++){
            enemy_pose *e=&g.e[j];
            if(e->cooldown){
                if(--e->cooldown==0){e->x=starts[j];e->y=lanes[j];respawns[j]++;}
            }else{
                int next=e->x+(j?-4:4);
                if(next<0||next>304){wraps[j]++;next=next<0?304:0;}
                e->x=next;
            }
        }
        for(unsigned j=0;j<2;j++){
            enemy_pose *e=&g.e[j];if(e->cooldown)continue;
            if(g.py>=0&&intersects(g.px+7,g.py+2,2,12,e->x,e->y,16,16)){
                g.py=-16;g.hits++;hits[j]++;
            }else if(intersects(g.x,g.y,16,16,e->x,e->y,16,16)){g.damage++;damage[j]++;}
            else continue;
            e->y=-16;e->cooldown=20;
        }
        if(score(&g)>g.high_score)g.high_score=score(&g);
        if(g.damage==3){g.mode=1;g.y=-16;g.py=-16;deaths++;assert(score(&g)==(edge&&!g.restarts?1000u:100u)&&(mask&A826_JOY_FIRE));}
        expected[i]=g;
    }
    assert(title_held==2&&title_release==1&&title_idle==2&&title_start==1);
    printf("PASS title: held-fire=%u release=%u armed-idle=%u start=%u; no movement/fire on start\n",title_held,title_release,title_idle,title_start);
    assert(deaths==2&&held==12&&releases==2&&armed_idle==4&&restarts==2);
    printf("PASS game over=%u held-fire dead updates=%u releases=%u armed idle=%u restarts=%u\n",deaths,held,releases,armed_idle,restarts);
    assert(hits[0]>=2&&damage[1]>=6&&respawns[0]&&respawns[1]);
    printf("PASS oracle coverage hits=%u/%u contact=%u/%u respawns=%u/%u wraps=%u/%u\n",hits[0],hits[1],damage[0],damage[1],respawns[0],respawns[1],wraps[0],wraps[1]);
}
/* Direct directed CMP long microcycle check: 4 opcode/operand bytes, two RAM
   data reads, C/Z/N semantics, accumulator/V/I preserved, waits counted. */
static void cmp_long_vectors(void)
{
    const uint16_t pairs[][2]={{0,0},{0,1},{1,0},{0x8000,1},{0x7fff,0xffff},{0xffff,0xffff},{0xffff,0},{0,0x8000}};
    for(unsigned i=0;i<sizeof pairs/sizeof *pairs;i++)for(unsigned stalls=0;stalls<2;stalls++){
        a826_cpu816 p;a826_cpu816_init(&p);a826_cpu816_guest_mode(&p);a826_cpu816_run(&p,true);
        uint16_t av=pairs[i][0],bv=pairs[i][1];
        uint8_t program[]={0x18,0xfb,0xc2,0x30,0xa9,(uint8_t)av,(uint8_t)(av>>8),0xcf,0x00,0x01,0x02};
        a826_cpu816_fall(&p,false,false,0);a826_cpu816_commit(&p);
        while(p.lifetime.instructions<4){
            bool read=p.kind!=A826_CPU_INTERNAL;uint8_t data=read?program[p.address-0xe000]:0;
            a826_cpu816_rise(&p);a826_cpu816_fall(&p,false,read,data);a826_cpu816_commit(&p);assert(!p.error);
        }
        assert(p.acc==av&&p.pc==0xe007);p.v=(i&1)!=0;
        const bool oldv=p.v,oldi=p.i,oldd=p.d;
        uint64_t phi=p.lifetime.phi2,reads=p.lifetime.reads,fetches=p.lifetime.fetches,data_reads=p.lifetime.data_reads;
        for(unsigned j=0;j<6;j++){
            uint32_t addr=j<4?0xe007+j:0x020100+j-4;
            a826_cpu_kind kind=j==0?A826_CPU_OPCODE:j<4?A826_CPU_OPERAND:A826_CPU_READ;
            assert(p.address==addr&&p.kind==kind&&p.pins.a==(uint16_t)addr&&p.pins.d==(uint8_t)(addr>>16)&&p.pins.rwb&&p.pins.select_ram);
            assert(p.pins.vpa==(j<4)&&p.pins.vda==(j==0||j>=4));
            uint8_t data=j<4?program[7+j]:(uint8_t)(bv>>(8*(j-4)));
            if(stalls&&j>=4){
                a826_cpu816_rise(&p);a826_cpu816_fall(&p,true,false,0);a826_cpu816_commit(&p);
                assert(!p.error&&p.address==addr&&p.kind==kind&&p.acc==av&&p.lifetime.instructions==4);
            }
            a826_cpu816_rise(&p);a826_cpu816_fall(&p,false,true,data);a826_cpu816_commit(&p);assert(!p.error);
        }
        assert(p.lifetime.instructions==5&&p.pc==0xe00b&&p.acc==av&&p.c==(av>=bv)&&p.z==(av==bv)&&p.n==(((uint16_t)(av-bv)&0x8000)!=0));
        assert(p.v==oldv&&p.i==oldi&&p.d==oldd&&p.lifetime.phi2-phi==6+2*stalls&&p.lifetime.reads-reads==6&&p.lifetime.fetches-fetches==4&&p.lifetime.data_reads-data_reads==2);
    }
    puts("PASS 16 native CMP long vectors: six nominal bus cycles, RDY stalls, C/Z/N and preserved A/V/I/D");
}
static void assert_guest(const uint16_t *ram,const game_pose *g)
{
    assert(ram[0x10003]==g->x&&ram[0x10004]==(uint16_t)g->y);
    assert(ram[0x10008]==g->fire&&ram[0x10009]==(uint16_t)g->px&&ram[0x1000a]==(uint16_t)g->py&&ram[0x1000b]==g->shots);
    for(unsigned j=0;j<2;j++){
        unsigned a=0x1000c+j*3;
        assert(ram[a]==(uint16_t)g->e[j].x&&ram[a+1]==(uint16_t)g->e[j].y&&ram[a+2]==g->e[j].cooldown);
    }
    assert(ram[0x10012]==g->hits&&ram[0x10013]==g->damage);
    assert(ram[0x10017]==g->mode&&ram[0x10018]==g->reset_hud&&ram[0x1001a]==g->restarts);
}
static void assert_hud(const uint16_t *mem,const game_pose *g){
    unsigned points=score(g);
    assert(mem[0x9001]==0x6000u+points/1000&&mem[0x9002]==0x6000u+points/100%10);
    assert(mem[0x9003]==0x6000&&mem[0x9004]==0x6000&&mem[0x9007]==0x600b);
    assert(mem[0x9008]==0x6000u+lives(g));
    assert(mem[0x900e]==0x6000u+g->high_score/1000&&mem[0x900f]==0x6000u+g->high_score/100%10);
    assert(mem[0x9010]==0x6000&&mem[0x9011]==0x6000);
    assert(mem[0x10019]==(g->mode>=3?2u:g->mode!=0));
    for(unsigned tx=0;tx<20;tx++)
        assert(mem[0xb800+tx]==(0x8000u|(g->mode>=3?title_tiles[tx]:g->mode?over_tiles[tx]:0)));
}
static void apply_pose(const game_pose *g,const a826_video_scene *active)
{
    hud_score=score(g);hud_high_score=g->high_score;hud_lives=lives(g);game_over=g->mode==1||g->mode==2;title_screen=g->mode>=3;
    int x[4]={g->x,g->px,g->e[0].x,g->e[1].x},y[4]={g->y,g->py,g->e[0].y,g->e[1].y};
    for(unsigned j=0;j<4;j++){
        assert(active->sprite[j].x==x[j]&&active->sprite[j].y==y[j]);
        scene.sprite[j].x=x[j];scene.sprite[j].y=y[j];
    }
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
/* Independent C fixture geometry from CSI-16 is retained as reference only.
   Poison all sprite artwork bytes and protect the unused half of its page. */
static uint16_t expected_art[256];
static void poison_art(void){
    for(unsigned i=0;i<256;i++){
        expected_art[i]=ram[0xd000+i];
        assert(ram[0x18000+i]==expected_art[i]);
        ram[0xd000+i]=0xeeee;
        ram[0xd100+i]=0x5a5a;
    }
}
int main(int argc,char **argv){
    assert(argc>=2&&argc<=5);make_scene();negative();load_program(argv[1]);poison_art();
    if(argc==2){for(unsigned f=1;f<=ANIM_FRAMES+1;f++)assert(fputc(contacts(f),stdout)!=EOF);return 0;}
    if(argc==3){
        FILE *f=fopen(argv[2],"wb");assert(f);
        for(unsigned i=0;i<A826_RAM_WORDS;i++){assert(fputc(ram[i]&255,f)!=EOF);assert(fputc(ram[i]>>8,f)!=EOF);}
        assert(!fclose(f));return 0;
    }
    bool edge=argc==5;
    expected_game(edge);cmp_long_vectors();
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
    unsigned hud_writes=0,high_writes=0;
    unsigned art_writes=0,art_reads=0,source_reads=0;bool art_seen[512]={false},upload_checked=false;
    uint64_t first_art=0,last_art=0,enable_request_time=0;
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
            if(m->regs.pending&&!upload_checked){
                assert(!m->regs.enabled&&art_writes==512&&art_reads==8&&source_reads==512);
                for(unsigned i=0;i<256;i++){assert(ram[0xd000+i]==expected_art[i]&&ram[0x18000+i]==expected_art[i]);assert(ram[0xd100+i]==0x5a5a);}
                for(unsigned i=0;i<512;i++)assert(art_seen[i]);
                upload_checked=true;enable_request_time=e.time;
            }
            if(o.leading_blank){
                irq_edge=e.time;
                assert(m->regs.joystick_sample==contacts(input_frame));
                /* Toggle external contacts after the sample; no mid-blank change. */
                assert(a826_machine_joystick(m,contacts(input_frame)^31u));
            }
            if(m->regs.position_commits!=prior_commits){
                assert(o.leading_blank&&m->regs.position_commits==prior_commits+1);
                prior_commits=m->regs.position_commits;
                assert(prior_commits<=ANIM_FRAMES);apply_pose(&expected[prior_commits],&m->regs.scene);
            }
            a826_pixel p=o.pixel;
            if(p.valid){
                if(p.frame==1){assert(!m->regs.enabled&&p.index==0&&p.rgb555==0);blank_pixels++;}
                else {
                unsigned frame=p.frame-2;
                assert(m->regs.position_commits==frame);
                if(!frame_pixels)apply_pose(&expected[frame],&m->regs.scene);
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
                    if(a>=0x30000&&a<0x30200){
                        assert(!o.old_write&&!upload_checked&&a==0x30000+source_reads&&source_reads==art_writes);
                        source_reads++;
                    }
                    if(a>=0x1a000&&a<0x1a200){
                        unsigned i=a-0x1a000;
                        assert(!m->regs.enabled&&!m->regs.pending&&!upload_checked);
                        if(o.old_write){
                            assert(!art_seen[i]&&i==art_writes&&source_reads==art_writes+1);art_seen[i]=true;art_writes++;
                            unsigned shift=(i&1)*8;
                            assert(((ram[0xd000+i/2]>>shift)&255u)==((expected_art[i/2]>>shift)&255u));
                            if(art_writes==1)first_art=e.time;
                            last_art=e.time;
                        }else {
                            assert(art_writes==512&&art_seen[i]);art_reads++;
                        }
                    }
                    if(o.old_write&&a>=0x1a200&&a<0x1a400)assert(false);
                    if(o.old_write&&a>=0x1201c&&a<=0x1201f)high_writes++;
                    if(o.old_write&&((a>=0x1201c&&a<=0x1201f)||a==0x12002||a==0x12003||a==0x12004||a==0x12005||a==0x12010||a==0x12011||(a>=0x1700a&&a<=0x1701d))){
                        assert(!m->regs.enabled||m->video.scan_y>=A826_HEIGHT);
                        hud_writes++;
                    }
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
                assert(ram[0x10005]==returns&&ram[0x10007]==(31u^contacts((unsigned)returns)));
                assert_guest(ram,&expected[returns]);assert_hud(ram,&expected[returns-1]);if(e.time-irq_start>max_handler)max_handler=e.time-irq_start;
            }
        }
        assert(!m->rainbow.error&&!m->rainbow.bg.error&&!m->video.error&&!m->cpu.error&&!m->bus.dram.refresh_overrun);
    }
    assert(!fclose(out));
    assert(blank_pixels==64000&&lit_pixels==ANIM_FRAMES*64000u&&m->video.pixels==(ANIM_FRAMES+1)*64000u&&m->video.active_lines==(ANIM_FRAMES+1)*200u&&!m->video.underruns&&!m->video.skipped&&!m->video.discarded&&!m->video.late_budget&&m->video.completed==ANIM_FRAMES*200u+1);
    assert(captured_frames==ANIM_FRAMES&&frame_pixels==0&&m->regs.position_commits==ANIM_FRAMES&&m->regs.position_dirty==65535&&m->regs.position_pending);
    assert(m->cpu.lifetime.loops&&m->cpu.lifetime.max_cycles<=12&&grants==retires&&retires+io_retires==m->cpu.lifetime.reads+m->cpu.lifetime.writes);
    assert(ram[0x10000]==0x1234&&ram[0x10001]==0xb76e&&refreshes>=1024&&max_refresh<=8000*A826_TIME_PER_US);
    assert(m->regs.enabled&&m->regs.pending&&!m->regs.error&&m->regs.enables==1&&!pre_enable_gfx&&io_grants==io_retires&&io_retires==m->regs.reads+m->regs.writes&&io_max==1&&io_phi2_max<=12);
    assert(ram[0x10002]==0x8260&&ram[0x10005]==ANIM_FRAMES+1&&ram[0x10006]>1000);
    assert(entries==ANIM_FRAMES+1&&returns==entries&&m->regs.irq_events==entries&&m->regs.irq_acks==entries&&m->regs.irq_mask&&!m->regs.irq_pending&&!a826_video_irq_asserted(&m->regs)&&m->cpu.s==0x1fff);
    assert(joylo==entries&&joyhi==entries);
    assert_guest(ram,&expected[ANIM_FRAMES+1]);
    assert_hud(ram,&expected[ANIM_FRAMES]);
    assert(score(&expected[ANIM_FRAMES])==100&&lives(&expected[ANIM_FRAMES])==2&&expected[ANIM_FRAMES].restarts==2);
    assert(hud_writes==(edge?148u:146u)&&high_writes==8);
    assert(upload_checked&&art_writes==512&&art_reads==8&&source_reads==512&&first_art&&last_art>=first_art&&enable_request_time>last_art);
    for(unsigned i=0;i<256;i++){assert(ram[0xd000+i]==expected_art[i]&&ram[0x18000+i]==expected_art[i]);assert(ram[0xd100+i]==0x5a5a);}
    printf("PASS guest MVN sprite upload source reads=512 words=256 writes=%u readback bytes=%u protected words=256 first-to-last write=%"PRIu64" ns enable-request=%"PRIu64" ns\n",art_writes,art_reads,(last_art-first_art)/A826_TIME_PER_NS,enable_request_time/A826_TIME_PER_NS);
    assert(expected[ANIM_FRAMES].high_score==(edge?1000u:100u));
    printf("PASS session high score=%u byte writes=%u (boot + one new record; ties/lower/restart unchanged)\n",expected[ANIM_FRAMES].high_score,high_writes);
    printf("PASS HUD score=%u lives=%u guest map byte writes=%u restarts=%u\n",score(&expected[ANIM_FRAMES]),lives(&expected[ANIM_FRAMES]),hud_writes,expected[ANIM_FRAMES].restarts);
    assert(work_stores==1u+ram[0x10006]&&stack_reads==6*entries&&stack_writes==6*entries&&vector_reads==2*entries&&dummy_reads==entries);
    printf("PASS actual RAM retirements: stack writes/reads=%"PRIu64"/%"PRIu64" vector reads=%"PRIu64" dummy reads=%"PRIu64" work stores=%"PRIu64"\n",stack_writes,stack_reads,vector_reads,dummy_reads,work_stores);
    printf("PASS IRQ events=%"PRIu64" entries/RTI=%"PRIu64"/%"PRIu64" acks=%"PRIu64" foreground work=%u max edge-to-entry=%"PRIu64" ns max entry-to-RTI=%"PRIu64" ns\n",m->regs.irq_events,entries,returns,m->regs.irq_acks,ram[0x10006],max_entry/A826_TIME_PER_NS,max_handler/A826_TIME_PER_NS);
    for(unsigned a=0x80;a<0x200;a++)assert(ram[a]==0x5a5a);
    assert(m->regs.scene.atlas_tiles==scene.atlas_tiles&&m->regs.scene.sprite_page==scene.sprite_page);
    assert(!memcmp(m->regs.scene.layer_page,scene.layer_page,sizeof scene.layer_page));
    assert(!memcmp(m->regs.scene.palette,scene.palette,sizeof scene.palette));
    apply_pose(&expected[ANIM_FRAMES],&m->regs.scene);
    printf("PASS committed launches=%u hits=%u contacts=%u final bolt=%d,%d\n",expected[ANIM_FRAMES].shots,expected[ANIM_FRAMES].hits,expected[ANIM_FRAMES].damage,expected[ANIM_FRAMES].px,expected[ANIM_FRAMES].py);
    for(unsigned i=0;i<4;i++){const a826_video_sprite *a=&m->regs.scene.sprite[i],*b=&scene.sprite[i];
        assert(a->x==b->x&&a->y==b->y&&a->id==b->id&&a->bank==b->bank&&a->enable==b->enable&&a->hflip==b->hflip&&a->vflip==b->vflip);}
    printf("PASS guest boot: blank pixels=%"PRIu64" lit pixels=%"PRIu64" IO reads/writes=%"PRIu64"/%"PRIu64" max IO grant-to-retire=%u tick, max IO PHI2=%u, enables=%"PRIu64"\n",blank_pixels,lit_pixels,m->regs.reads,m->regs.writes,io_max,io_phi2_max,m->regs.enables);
    printf("PASS phase=%u ns frames=%u commits=%"PRIu64" pixels=%"PRIu64" lines=%"PRIu64" underruns=%"PRIu64" max fetch=%u ticks historical-budget misses=%"PRIu64"\n",offset,captured_frames,m->regs.position_commits,lit_pixels,m->video.active_lines-200,m->video.underruns,m->video.max_fetch_ticks,m->video.late_budget);
    printf("PASS background words=%"PRIu64" sprite words=%"PRIu64" transparent=%"PRIu64" clipped=%"PRIu64" graphics grants=%"PRIu64" (includes next-frame prefetch)\n",m->video.background_words,m->video.sprite_words,m->video.transparent_pixels,m->video.clipped_pixels,gfx_grants);
    printf("PASS CPU grants/retires=%"PRIu64"/%"PRIu64" max grant/retire/PHI2=%u/%u/%u BRA count=%"PRIu64" signatures=%04x/%04x refreshes=%"PRIu64" max row gap=%"PRIu64" ns\n",grants,retires,max_grant,max_retire,m->cpu.lifetime.max_cycles,m->cpu.lifetime.loops,ram[0x10000],ram[0x10001],refreshes,max_refresh/A826_TIME_PER_NS);
    
    printf("PASS joystick reads=%u/%u fire samples=%u final committed pose=%d,%d\n",joylo,joyhi,ram[0x10008],m->regs.scene.sprite[0].x,m->regs.scene.sprite[0].y);
    a826_machine_destroy(m);
}
