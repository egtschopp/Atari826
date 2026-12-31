#ifndef STUDY_H
#define STUDY_H
#include "timing.h"
typedef struct {
    unsigned long lines,pass,finish,cpu,pending,mincpu,refresh,chains,gchains,requests,completed,misses,pre,overrun,sprite_requests,sprite_done;
} Study;
static void simulate(const AGLRBMemProfile *p,const AGLRBMemRequest *q,size_t k,
    const RSG09Policy *policy,unsigned int cm,RSG09Cache *c,unsigned int v,TimingReport *r)
{
    memset(r,0,sizeof *r);
    if(!v)assert(rsg09b_simulate(p,q,k,policy,cm,c,&r->report)==AGL_OK);
    else assert(timing_sim(p,q,k,policy,cm,c,v==4?2:v-1,v==4,r)==AGL_OK);
    assert(r->report.mem.gfx_done==r->report.mem.gfx_hits+r->report.mem.gfx_misses);
    assert(r->report.mem.deadline_met==(r->report.mem.gfx_done==k));
    assert(r->report.mem.gfx_bus_ticks+r->report.mem.cpu_bus_ticks+r->report.mem.refresh_bus_ticks+r->report.mem.idle_ticks==p->deadline_ticks);
}
static void record(Study *s,const TimingReport *r,size_t k,size_t bg_words)
{
    const AGLRBMemReport *m=&r->report.mem;
    if(!s->lines || m->cpu_done<s->mincpu)s->mincpu=m->cpu_done;
    ++s->lines;s->pass+=m->deadline_met;s->requests+=k;s->completed+=m->gfx_done;s->misses+=m->gfx_misses;
    assert(bg_words<=k);s->sprite_requests+=k-bg_words;
    if(m->gfx_done>bg_words)s->sprite_done+=m->gfx_done-bg_words;
    if(m->deadline_met && m->gfx_finish>s->finish)s->finish=m->gfx_finish;
    if(m->cpu_max_latency>s->cpu)s->cpu=m->cpu_max_latency;
    if(m->cpu_pending_age>s->pending)s->pending=m->cpu_pending_age;
    if(m->refresh_max_latency>s->refresh)s->refresh=m->refresh_max_latency;
    s->chains+=r->chain;s->gchains+=r->gfx_chain;s->overrun+=r->refresh_overrun;
}
static void heading(void)
{
    puts("case,sprites,width,variant,lines,pass,worst_completed_ns,max_cpu_ns,max_pending_ns,min_cpu_done,max_refresh_ns,chains,gfx_chains,requests,completed,misses,worst_prefetch_ns,refresh_overruns,sprite_requests,sprite_done");
}
static void emit(const char *name,unsigned int count,unsigned int width,unsigned int v,const Study *s)
{
    const char *names[]={"legacy","mode0","mode1","mode2_serial","mode2_queued"};
    printf("%s,%u,%u,%s,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu\n",name,count,width,names[v],s->lines,s->pass,s->finish*50,s->cpu*50,s->pending*50,s->mincpu,s->refresh*50,s->chains,s->gchains,s->requests,s->completed,s->misses,s->pre*50,s->overrun,s->sprite_requests,s->sprite_done);
}
#endif
