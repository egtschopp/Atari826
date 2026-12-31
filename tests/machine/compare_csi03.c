/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_cpu816.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {char tag;uint64_t time,v[24];unsigned n;} row;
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
        fprintf(stderr,"CSI-03 mismatch window=%u ps=%"PRIu64" %s RTL=%"PRIu64" C=%"PRIu64" (PC=%04x opcode=%02x state=%u kind=%u wait=%u)\n",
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
        assert(r->n<24);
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
static void memory(const row *r,a826_request gfx)
{
    assert(r->n==21);
    const a826_dram *d=&bus.dram;
    a826_request req=a826_bridge_request(&bus.bridge,reset);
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
        assert(!(ev.edges&(A826_MEM_RISE|A826_CPU_RISE|A826_CPU_FALL)));
        a826_bus_advance(&bus,ev.time);
        if(ev.edges&A826_DEADLINE){assert(cpu.pending!=3);commit();}
    }
    eq(t,ev.time,"scheduled timestamp",t);
    unsigned observed=0;
    a826_request gfx={0};
    a826_bus_advance(&bus,t);
    for(unsigned i=0;i<n;i++){
        row *r=&group[i];
        if(r->tag=='M'){
            assert(!(observed&A826_MEM_RISE));observed|=A826_MEM_RISE;
            gfx=(a826_request){r->v[1]==1,false,(uint32_t)(r->v[1]==1?r->v[2]:0),3,0};
            memory(r,gfx);
        }else if(r->tag=='U'){
            unsigned edge=(unsigned)r->v[0];
            assert(!(observed&edge));observed|=edge;cpu_edge(r);
        }
    }
    eq(observed,ev.edges&(A826_MEM_RISE|A826_CPU_RISE|A826_CPU_FALL),"edge batch",t);
    bool stall=bus.bridge.rdy_low,oe=a826_bridge_oe(&bus.bridge,reset,true);
    uint8_t data=bus.bridge.cpu_d_out;
    a826_bus_step(&bus,ev,reset,a826_cpu816_pins(&cpu),gfx);
    if(ev.edges&A826_CPU_RISE)a826_cpu816_rise(&cpu);
    if(ev.edges&A826_CPU_FALL){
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
        case 'M':case 'U':break;
        case 'R':reset=false;break;
        case 'P':
            assert(r->n==2&&r->v[0]<A826_RAM_WORDS&&r->v[1]<65536);
            assert(!cpu.active&&!seen&&bus.dram.owner!=A826_OWNER_CPU&&bus.dram.owner!=A826_OWNER_GFX);
            ram[r->v[0]]=(uint16_t)r->v[1];break;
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
            stats(r);assert(r->n==20&&!cpu.active&&!seen&&!cpu.pending);
            eq(r->v[18],ram[0x10000],"signature 0",t);eq(r->v[19],ram[0x10001],"signature 1",t);
            assert(ram[0x10000]==0x1234&&ram[0x10001]==0xb76e&&cpu.count.loops>=1);
            assert(grants==retires&&retires==cpu.count.reads+cpu.count.writes&&write_grants==cpu.count.writes);
            windows++;break;
        case 'Z':{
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
    assert(argc==4);
    for(unsigned i=0;i<A826_RAM_WORDS;i++)ram[i]=(uint16_t)(0xb37d^(i&0xffff)^(i>>16));
    FILE *f=fopen(argv[2],"r");assert(f);
    unsigned program[34],i=0,v;
    while(fscanf(f,"%x",&v)==1){assert(i<34&&v<256);program[i++]=v;}
    assert(i==34);fclose(f);
    for(i=0;i<17;i++)ram[0x7000+i]=(uint16_t)(program[i*2]|(program[i*2+1]<<8));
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
    assert(ended&&windows==302&&cutoffs==302&&lifetime_grants==lifetime_retires&&
           lifetime_retires==transactions&&transactions==cpu.lifetime.reads+cpu.lifetime.writes);
    printf("CSI03_PASS offset=%s windows=%u edge_samples=%"PRIu64" microcycles=%"PRIu64
        " byte_transactions=%"PRIu64" cutoff_ins=%"PRIu64" cutoff_loops=%"PRIu64
        " cutoff_reads=%"PRIu64" cutoff_writes=%"PRIu64" cutoff_phi2=%"PRIu64
        " lifetime_ins=%"PRIu64" lifetime_loops=%"PRIu64" lifetime_reads=%"PRIu64
        " lifetime_writes=%"PRIu64" max_grant=%u max_retire=%u max_phi2=%u\n",
        argv[3],windows,clock_samples,microcycles,transactions,cutoff_ins,cutoff_loops,cutoff_reads,cutoff_writes,cutoff_phi2,
        cpu.lifetime.instructions,cpu.lifetime.loops,cpu.lifetime.reads,cpu.lifetime.writes,life_grant,life_retire,cpu.lifetime.max_cycles);
    return 0;
}
