/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_cpu816.h"
#include "atari826_rainbow.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {char tag;uint64_t time,v[64];unsigned n;} row;
static row group[8192];
static uint16_t ram[A826_RAM_WORDS];
static a826_bus bus;
static a826_clock clk;
static a826_cpu816 cpu;
static bool reset=true,seen,granted;
static uint64_t post=A826_NO_DEADLINE,mem_edges,first_req,grants,retires,write_grants;
static uint64_t lifetime_grants,lifetime_retires,transactions,clock_samples,microcycles;
static unsigned max_grant,max_retire,life_grant,life_retire,windows,cutoffs;
static uint64_t cutoff_ins,cutoff_loops,cutoff_reads,cutoff_writes,cutoff_phi2;
static bool ended;
static void eq(uint64_t rtl,uint64_t c,const char *name,uint64_t t)
{
    if(rtl!=c){
        fprintf(stderr,"CSI-04 mismatch window=%u ps=%"PRIu64" %s RTL=%"PRIu64" C=%"PRIu64" (PC=%04x opcode=%02x state=%u kind=%u wait=%u)\n",
            windows,t/A826_TIME_PER_PS,name,rtl,c,cpu.pc,cpu.opcode,cpu.state,cpu.kind,cpu.wait_cycles);
        exit(1);
    }
}
static int getrow(FILE *f,row *r)
{
    char line[2048],*p,*end;
    if(!fgets(line,sizeof line,f))return 0;
    memset(r,0,sizeof *r);
    p=strtok(line," \t\r\n");assert(p&&strlen(p)==1);r->tag=*p;
    p=strtok(NULL," \t\r\n");assert(p);
    r->time=strtoull(p,&end,10)*A826_TIME_PER_PS;assert(!*end);
    while((p=strtok(NULL," \t\r\n"))!=NULL){
        assert(r->n<64);
        uint64_t x=strtoull(p,&end,10);
        if(*end){assert(!strcmp(p,"x")||!strcmp(p,"z")||!strcmp(p,"X")||!strcmp(p,"Z"));x=UINT64_MAX;}
        r->v[r->n++]=x;
    }
    return 1;
}
static void stats(const row *r)
{
    const a826_cpu_counts *c=&cpu.count;
    uint64_t actual[]={c->instructions,c->loops,c->reads,c->writes,c->data_reads,c->phi2,c->max_cycles,
        cpu.pc,cpu.acc,cpu.e,cpu.m,cpu.x,cpu.c,cpu.z,cpu.n,max_grant,max_retire,retires};
    const char *names[]={"instructions","loops","reads","writes","data_reads","phi2","max_cpu_cycles",
        "PC","A","E","M","X","C","Z","N","max_grant","max_retire","retired"};
    assert(r->n>=18);
    for(unsigned i=0;i<18;i++)eq(r->v[i],actual[i],names[i],r->time);
}
static a826_rainbow g;
static a826_gfx_cache snapshot;
static bool fixed,window_active;
static unsigned period,bg_words,word_count,case_id,tick,accepted,retired,spr_sent,art_count;
static unsigned bg_finish,hits,misses,overlaps,chains,bus_ticks[5];
static bool early_reserved;
static uint64_t sprites[5],backgrounds[5],bg_pass[5],full_pass[5],line_counts[5];
static uint64_t gfx_edges,logical_drained,physical_grants,spec_grants;
static uint64_t fixed_grants,fixed_retires,fixed_first,fixed_inflight_first;
static bool fixed_wait,fixed_inflight;
static unsigned fixed_max_arrival,fixed_life_arrival;
static a826_gfx_input graphics_input(const row *r)
{
    assert(r->n==63);
    const uint64_t *v=r->v;
    a826_gfx_input in={.start=v[1]==1,.invalidate=v[2]==1,.invalidate_art=v[3]==1,
        .layer=v[4]==1,.wide=v[9]==1,.select_bg=v[12]==1,.spr_valid=v[13]==1,
        .map_base=(uint32_t)v[5],.row_base=(uint32_t)v[6],.atlas_tiles=(unsigned)v[7],
        .tile_count=(unsigned)v[8],.first_word=(unsigned)v[10],.last_word=(unsigned)v[11]};
    if(in.start){
        uint32_t map,art;
        assert(a826_rainbow_layer((unsigned)(in.layer?0x4000:0x2000)+(unsigned)v[17],
               (unsigned)v[21],v[22]==1,(unsigned)v[19],(unsigned)v[20],&map,&art));
        eq(in.map_base,map,"page layout map",r->time);eq(in.row_base,art,"page layout art",r->time);
        in.map_base=map;in.row_base=art;
    }
    if(in.spr_valid)
        assert(a826_rainbow_sprite(0x8000+(unsigned)v[17],(unsigned)v[18],(unsigned)v[14],
                    (unsigned)v[15],(unsigned)v[16],&in.sprite_addr));
    return in;
}
static void graphics_check(const row *r,a826_gfx_input in,a826_gfx_signals s)
{
    const uint64_t *v=r->v;uint64_t t=r->time;
    gfx_edges++;
    eq(v[0],reset,"graphics reset",t);
    if(reset)return;
#define E(i,x) eq(v[i],(x),#x,t)
    E(23,g.bg.state!=0);E(24,g.bg.done);E(25,g.bg.error);
    E(26,s.bg_req.valid);if(s.bg_req.valid){E(27,s.bg_req.art);E(28,s.bg_req.addr);}
    E(29,s.peek_en);if(s.peek_en)E(30,s.peek_addr);
    E(31,s.peek_valid);if(s.peek_valid)E(32,s.peek_data);
    E(33,s.peek_take);E(34,s.early_offer);E(35,s.prefetch_offer);E(36,s.boundary);
    E(37,s.prepared);E(38,s.speculative);E(39,s.blocked);
    E(40,s.src_ready);E(41,s.src_valid);if(s.src_valid)E(42,s.req.addr);
    E(43,s.req.valid);if(s.req.valid){E(44,s.req.art);E(45,s.req.addr);}
    E(46,s.req_ready);E(47,s.rsp.valid);if(s.rsp.valid){E(48,s.rsp.art);E(49,s.rsp.addr);E(50,s.rsp.data);}
    E(51,s.dependency);E(52,s.art_valid);
    if(s.art_valid){E(53,s.rsp.data);E(54,s.art_tile);E(55,s.art_bank);E(56,s.art_pos);E(57,s.art_word);}
    E(58,g.cache.count);E(59,g.cache.valid);E(60,g.admission.valid);
    E(61,g.admission.transition);E(62,g.admission.release_d);
#undef E
    assert(!g.error&&!g.bg.error);
    if(s.rsp.valid)assert(s.rsp.data==ram[s.rsp.addr]);
    if(s.peek_take)assert(s.peek_data==ram[s.peek_addr]);
    if(s.bus.grant==2){physical_grants++;if(s.speculative){spec_grants++;assert(g.policy!=3||(!s.blocked&&bus.dram.owner==2));}}
    if(!window_active)return;
    if(tick<1143){
        unsigned owner=bus.dram.owner?bus.dram.owner:s.bus.grant;
        assert(owner==0||owner==1||owner==2||owner==4);bus_ticks[owner]++;
    }
    if(tick<=1143&&s.bus.grant==2&&bus.dram.owner==2)chains++;
    if(s.req.valid&&s.req_ready){
        if(in.select_bg&&s.early_offer){assert(!early_reserved);early_reserved=true;accepted++;}
        accepted++;if(!in.select_bg)spr_sent++;
    }
    if(s.rsp.valid){
        assert(retired<accepted);retired++;
        if(s.art_valid)art_count++;
        if(tick<=1143){if(s.pop)misses++;else hits++;}
    }
    if(s.peek_take){
        if(!early_reserved)accepted++;
        early_reserved=false;retired++;
        if(tick<=1143){hits++;overlaps++;}
    }
    if(tick<=1143&&retired>=bg_words&&!bg_finish)bg_finish=tick;
    tick++;
}
static void window_start(const row *r)
{
    assert(r->n==6&&!window_active);
    eq(r->v[0],windows,"graphics window",r->time);
    case_id=(unsigned)r->v[1];assert(case_id<5);
    period=(unsigned)r->v[2];word_count=(unsigned)r->v[3];bg_words=(unsigned)r->v[4];
    window_active=true;tick=accepted=retired=spr_sent=art_count=bg_finish=hits=misses=overlaps=chains=0;
    memset(bus_ticks,0,sizeof bus_ticks);early_reserved=false;
    if(fixed){fixed_grants=fixed_retires=0;fixed_wait=fixed_inflight=false;fixed_max_arrival=0;}
}
static void cutoff(const row *r)
{
    assert(r->n==11&&window_active&&tick==1144);
    unsigned sprite=retired>bg_words?retired-bg_words:0;
    unsigned actual[]={retired,sprite,bg_finish,hits,misses,overlaps,chains,bus_ticks[2],bus_ticks[1],bus_ticks[4],bus_ticks[0]};
    for(unsigned i=0;i<11;i++)eq(r->v[i],actual[i],"graphics cutoff metric",r->time);
    assert(retired==hits+misses);
    snapshot=g.cache;
    sprites[case_id]+=sprite;backgrounds[case_id]+=retired-sprite;line_counts[case_id]++;
    bg_pass[case_id]+=retired>=bg_words;full_pass[case_id]+=retired==word_count;
    if(case_id==4)assert(retired==word_count);
}
static void fixed_service(const row *r,a826_request req,a826_bus_signals s)
{
    if(reset)return;
    if(req.req&&!fixed_wait){fixed_wait=true;fixed_first=mem_edges;}
    if(s.complete_now&&bus.dram.owner==1){
        assert(fixed_inflight);fixed_inflight=false;
        unsigned delay=(unsigned)(mem_edges-fixed_inflight_first);
        assert(delay<=25);if(delay>life_retire)life_retire=delay;
        assert(s.dq==ram[0x10000+(fixed_retires%256)]);
        assert(window_active);
        unsigned arrival=(tick-1)-(unsigned)fixed_retires*period;
        if(tick<=1144&&arrival>fixed_max_arrival)fixed_max_arrival=arrival;
        if(arrival>fixed_life_arrival)fixed_life_arrival=arrival;
        fixed_retires++;lifetime_retires++;
    }
    if(s.grant==1){
        assert(fixed_wait&&!fixed_inflight&&req.req);fixed_wait=false;fixed_inflight=true;
        fixed_inflight_first=fixed_first;unsigned delay=(unsigned)(mem_edges-fixed_first);
        assert(delay<=20);if(delay>life_grant)life_grant=delay;
        fixed_grants++;lifetime_grants++;
    }
    (void)r;
}

static void memory(const row *r,a826_request gfx,a826_request req)
{
    assert(r->n==21);
    const a826_dram *d=&bus.dram;
    a826_bus_signals s=a826_bus_eval(&bus,reset,req,gfx);
    eq(r->v[0],reset,"reset",r->time);
    mem_edges++;clock_samples++;
    if(reset)return;
    eq(r->v[3],req.req,"cpu_req",r->time);
    if(req.req){
        eq(r->v[4],req.write,"cpu_write",r->time);
        eq(r->v[5],req.addr,"cpu_word_address",r->time);
        eq(r->v[6],req.lanes,"cpu_lanes",r->time);
        eq(r->v[7],req.data,"cpu_write_payload",r->time);
    }
    uint64_t actual[]={s.grant,d->owner,s.complete_now,d->done,d->completed_owner,d->rdata,
        d->page_valid,d->open_page,d->refresh_pending,d->refresh_row,d->cpu_wait,d->cpu_run,d->refresh_overrun};
    const char *names[]={"grant","owner","complete_now","done","completed_owner","rdata","page_valid",
        "open_page","refresh_pending","refresh_row","cpu_wait","cpu_run","refresh_overrun"};
    for(unsigned i=0;i<13;i++)eq(r->v[8+i],actual[i],names[i],r->time);
    assert(!d->refresh_overrun);
    if(fixed){fixed_service(r,req,s);return;}
    if(req.req&&!seen){seen=true;first_req=mem_edges;}
    if(s.grant==1){
        assert(seen&&!granted&&req.req);granted=true;grants++;lifetime_grants++;
        if(req.write)write_grants++;
        unsigned latency=(unsigned)(mem_edges-first_req);
        assert(latency<=20);if(latency>max_grant)max_grant=latency;
        if(latency>life_grant)life_grant=latency;
    }
    if(s.complete_now&&d->owner==1){
        assert(seen&&granted);seen=granted=false;retires++;lifetime_retires++;
        unsigned latency=(unsigned)(mem_edges-first_req);
        assert(latency<=25);if(latency>max_retire)max_retire=latency;
        if(latency>life_retire)life_retire=latency;
    }
    if(seen)assert(mem_edges-first_req<=25);
}
static void cpu_edge(const row *r)
{
    assert(r->n==11);clock_samples++;
    eq(r->v[1],reset,"reset phi2",r->time);
    if(reset)return;
    a826_cpu_pins p=a826_cpu816_pins(&cpu);
    eq(r->v[2],cpu.active,"CPU active",r->time);
    if(cpu.active){
        eq(r->v[3],p.a,"CPU address pins",r->time);
        eq(r->v[4],p.d,"CPU multiplexed data pins",r->time);
        eq(r->v[7],p.rwb,"CPU RWB",r->time);
    }
    eq(r->v[5],p.vda,"VDA",r->time);
    eq(r->v[6],p.vpa,"VPA",r->time);
    eq(r->v[8],p.select_ram,"DRAM select",r->time);
    eq(r->v[9],bus.bridge.rdy_low,"RDY",r->time);
    eq(r->v[10],bus.bridge.cpu_d_out,"CPU read/response register",r->time);
}
static void check_microcycle(const row *r)
{
    assert(r->n==5&&cpu.pending==3);
    eq(r->v[0],cpu.address,"retired byte address",r->time);
    eq(r->v[1],cpu.kind,"retired cycle kind",r->time);
    if(cpu.kind==A826_CPU_WRITE)eq(r->v[2],cpu.value,"retired write",r->time);
    if(cpu.kind!=A826_CPU_WRITE&&cpu.kind!=A826_CPU_INTERNAL)
        eq(r->v[3],cpu.result,"retired read",r->time);
    eq(r->v[4],cpu.wait_cycles,"retired PHI2 count",r->time);
    microcycles++;
    if(cpu.kind!=A826_CPU_INTERNAL)transactions++;
}
static void commit(void)
{
    a826_cpu816_commit(&cpu);post=A826_NO_DEADLINE;assert(!cpu.error);
}
/* Clock edges are predicted by the integer scheduler, not supplied by RTL.
 * A fixture event may share a timestamp with a scheduler edge. Group first,
 * sample all pre-edge outputs, then commit. The +1ps falling-edge fixture
 * action is ordered with control snapshots using the emitted T marker. */
static void process(unsigned n)
{
    uint64_t t=group[0].time;
    a826_event ev;
    for(;;){
        assert(!a826_clock_next(&clk,post,&ev));
        if(ev.time>=t)break;
        assert(!(ev.edges&(fixed?A826_MEM_RISE:(A826_MEM_RISE|A826_CPU_RISE|A826_CPU_FALL))));
        a826_bus_advance(&bus,ev.time);
        if(ev.edges&A826_DEADLINE){assert(cpu.pending!=3);commit();}
    }
    eq(t,ev.time,"scheduled timestamp",t);
    unsigned observed=0;
    a826_request gfx={0},req=a826_bridge_request(&bus.bridge,reset);
    a826_gfx_input in={0};a826_gfx_signals gs={0};
    row *mr=NULL,*gr=NULL;
    a826_bus_advance(&bus,t);
    for(unsigned i=0;i<n;i++){
        row *r=&group[i];
        if(r->tag=='M'){assert(!mr);mr=r;observed|=A826_MEM_RISE;}
        else if(r->tag=='G'){assert(!gr);gr=r;}
        else if(r->tag=='U'){
            unsigned edge=(unsigned)r->v[0];assert(!(observed&edge));observed|=edge;cpu_edge(r);
        }
    }
    eq(observed,ev.edges&(fixed?A826_MEM_RISE:(A826_MEM_RISE|A826_CPU_RISE|A826_CPU_FALL)),"edge batch",t);
    assert((mr!=NULL)==(gr!=NULL));
    if(mr){
        if(fixed){
            unsigned arrived=window_active?(tick<1143?tick/period+1:1142/period+1):0;
            req=(a826_request){window_active&&fixed_grants<arrived,false,0x10000u+(uint32_t)(fixed_grants%256),3,0};
        }
        in=graphics_input(gr);gs=a826_rainbow_eval(&g,&bus,reset,req,in);
        gfx=gs.gfx;
        if(!reset){eq(mr->v[1],gfx.req,"native graphics DRAM request",t);
            if(gs.prepared)eq(mr->v[2],gfx.addr,"native graphics DRAM address",t);}
        graphics_check(gr,in,gs);
        memory(mr,gfx,req);
    }
    bool stall=bus.bridge.rdy_low,oe=a826_bridge_oe(&bus.bridge,reset,true);
    uint8_t data=bus.bridge.cpu_d_out;
    if(fixed){if(mr)a826_bus_memory_edge(&bus,reset,req,gs.bus);}
    else a826_bus_step(&bus,ev,reset,a826_cpu816_pins(&cpu),gfx);
    if(mr)a826_rainbow_edge(&g,reset,in,gs);
    if(!fixed&&(ev.edges&A826_CPU_RISE))a826_cpu816_rise(&cpu);
    if(!fixed&&(ev.edges&A826_CPU_FALL)){
        a826_cpu816_fall(&cpu,stall,oe,data);
        if(cpu.pending)post=t+A826_TIME_PER_PS;
    }
    assert(!cpu.error);
    bool due=(ev.edges&A826_DEADLINE)!=0;
    /* A start/wait has no architectural-retirement trace. */
    if(due&&cpu.pending!=3){commit();due=false;}
    for(unsigned i=0;i<n;i++){
        row *r=&group[i];
        switch(r->tag){
        case 'M':case 'U':case 'G':break;
        case 'R':reset=false;break;
        case 'P':
            assert(r->n==2&&r->v[0]<A826_RAM_WORDS&&r->v[1]<65536);
            assert(!cpu.active&&!seen&&bus.dram.owner!=A826_OWNER_CPU&&bus.dram.owner!=A826_OWNER_GFX);
            ram[r->v[0]]=(uint16_t)r->v[1];break;
        case 'W':window_start(r);break;
        case 'K':cutoff(r);if(fixed)cutoffs++;break;
        case 'I':
            assert(g.cache.count==0);
            g.cache.valid=(g.cache.valid&UINT64_C(0xffffffff00000000))|(snapshot.valid&UINT64_C(0xffffffff));
            memcpy(g.cache.map_data,snapshot.map_data,sizeof g.cache.map_data);
            memcpy(g.cache.map_tag,snapshot.map_tag,sizeof g.cache.map_tag);break;
        case 'F':{
            assert(fixed&&r->n==4);
            unsigned arrivals=1142/period+1;
            eq(r->v[0],fixed_retires,"fixed CPU cutoff",t);
            eq(r->v[1],fixed_max_arrival,"arrival latency max",t);
            eq(r->v[2],fixed_retires<arrivals?1143-fixed_retires*period:0,"pending age",t);
            eq(r->v[3],arrivals,"arrivals",t);break;
        }
        case 'L':
            eq(r->v[0],accepted,"drain accepted",t);eq(r->v[1],retired,"drain retired",t);
            eq(r->v[2],spr_sent,"drain sprites",t);eq(r->v[3],art_count,"drain artwork",t);
            assert(retired==word_count&&accepted==word_count&&g.cache.count==0&&!g.admission.valid&&g.bg.state==0);
            logical_drained+=retired;window_active=false;break;
        case 'S':
            assert(r->n==1&&!cpu.active&&!seen&&!cpu.pending);
            eq(r->v[0],windows,"window number",t);
            grants=retires=write_grants=0;max_grant=max_retire=0;
            a826_cpu816_run(&cpu,true);break;
        case 'T':
            assert(due);check_microcycle(r);commit();due=false;break;
        case 'C':
            a826_cpu816_run(&cpu,false);stats(r);cutoffs++;
            cutoff_ins+=cpu.count.instructions;cutoff_loops+=cpu.count.loops;
            cutoff_reads+=cpu.count.reads;cutoff_writes+=cpu.count.writes;
            cutoff_phi2+=cpu.count.phi2;
            break;
        case 'D':
            if(fixed){
                assert(r->n==3&&!fixed_wait&&!fixed_inflight);
                eq(r->v[0],fixed_retires,"fixed CPU drain done",t);
                eq(r->v[1],fixed_retires,"fixed CPU drain arrivals",t);
                eq(r->v[2],fixed_grants,"fixed CPU drain grants",t);
                windows++;break;
            }
            stats(r);assert(r->n==20&&!cpu.active&&!seen&&!cpu.pending);
            eq(r->v[18],ram[0x10000],"signature 0",t);eq(r->v[19],ram[0x10001],"signature 1",t);
            assert(ram[0x10000]==0x1234&&ram[0x10001]==0xb76e&&cpu.count.loops>=1);
            assert(grants==retires&&retires==cpu.count.reads+cpu.count.writes&&write_grants==cpu.count.writes);
            windows++;break;
        case 'Z':{
            if(fixed){eq(r->v[0],windows,"fixed window count",t);ended=true;break;}
            uint64_t actual[]={windows,cpu.lifetime.instructions,cpu.lifetime.loops,cpu.lifetime.reads,
                cpu.lifetime.writes,cpu.lifetime.max_cycles,life_grant,life_retire};
            assert(r->n==8);
            for(unsigned j=0;j<8;j++)eq(r->v[j],actual[j],"lifetime summary",t);
            ended=true;break;
        }
        default:assert(0);
        }
    }
    assert(!due);
}
int main(int argc,char **argv)
{
    assert(argc==7);
    fixed=!strcmp(argv[4],"fixed");
    assert(a826_rainbow_init(&g,(unsigned)atoi(argv[5]),(unsigned)atoi(argv[6])));
    for(unsigned i=0;i<A826_RAM_WORDS;i++)ram[i]=(uint16_t)(0xb37d^(i&0xffff)^(i>>16));
    FILE *f=NULL;unsigned i;
    if(!fixed){f=fopen(argv[2],"r");assert(f);
    unsigned program[34],v;i=0;
    while(fscanf(f,"%x",&v)==1){assert(i<34&&v<256);program[i++]=v;}
    assert(i==34);fclose(f);
    for(i=0;i<17;i++)ram[0x7000+i]=(uint16_t)(program[i*2]|(program[i*2+1]<<8));
    }
    f=fopen(argv[1],"r");assert(f);
    a826_bus_init(&bus,ram);a826_cpu816_init(&cpu);
    assert(!a826_clock_init(&clk,A826_CLOCK_RTL_FIXTURE,strtoull(argv[3],NULL,10)*A826_TIME_PER_NS));
    row next;unsigned n=0;
    while(getrow(f,&next)){
        if(n&&next.time!=group[0].time){assert(next.time>group[0].time);process(n);n=0;}
        assert(n<sizeof group/sizeof *group);group[n++]=next;
    }
    if(n)process(n);
    fclose(f);
    assert(ended&&!window_active&&windows==(fixed?590u:302u)&&cutoffs==windows&&lifetime_grants==lifetime_retires);
    if(!fixed)assert(lifetime_retires==transactions&&transactions==cpu.lifetime.reads+cpu.lifetime.writes);
    printf("CSI04_PASS mode=%s opt=%s policy=%s offset=%s windows=%u gfx_edges=%"PRIu64" logical_drained=%"PRIu64" physical_grants=%"PRIu64" spec_grants=%"PRIu64" cpu_transactions=%"PRIu64" max_grant=%u max_retire=%u max_phi2=%u max_arrival=%u\n",
       argv[4],argv[5],argv[6],argv[3],windows,gfx_edges,logical_drained,physical_grants,spec_grants,lifetime_retires,life_grant,life_retire,cpu.lifetime.max_cycles,fixed_life_arrival);
    for(i=0;i<5;i++)if(line_counts[i])printf("CSI04_CASE case=%u lines=%"PRIu64" background_words=%"PRIu64" sprite_words=%"PRIu64" bg_pass=%"PRIu64" full_pass=%"PRIu64"\n",
        i,line_counts[i],backgrounds[i],sprites[i],bg_pass[i],full_pass[i]);
    if(fixed)return 0;
    printf("CSI03_PASS offset=%s windows=%u edge_samples=%"PRIu64" microcycles=%"PRIu64
        " byte_transactions=%"PRIu64" cutoff_ins=%"PRIu64" cutoff_loops=%"PRIu64
        " cutoff_reads=%"PRIu64" cutoff_writes=%"PRIu64" cutoff_phi2=%"PRIu64
        " lifetime_ins=%"PRIu64" lifetime_loops=%"PRIu64" lifetime_reads=%"PRIu64
        " lifetime_writes=%"PRIu64" max_grant=%u max_retire=%u max_phi2=%u\n",
        argv[3],windows,clock_samples,microcycles,transactions,cutoff_ins,cutoff_loops,cutoff_reads,cutoff_writes,cutoff_phi2,
        cpu.lifetime.instructions,cpu.lifetime.loops,cpu.lifetime.reads,cpu.lifetime.writes,life_grant,life_retire,cpu.lifetime.max_cycles);
    return 0;
}
