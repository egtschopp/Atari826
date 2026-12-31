/* RSG-09A isolated derivative of AGL-09D arbiter; original control unchanged.
 * Counters for page/random count starts, including possible unfinished final transaction.
 * Age threshold is escalation, not a guaranteed maximum response time.
 * CPU drain cap does not override urgent CPU service. Refresh always wins when free.
 */
#include "rsg09a.h"
#include <string.h>
AGLResult rsg09_pack(AGLRBMemRequest *req,size_t *count,unsigned int bus)
{
    size_t i,n,k=0;
    if(!count || (bus!=1 && bus!=2 && bus!=4)) return AGL_INVALID_ARGUMENT;
    n=*count;
    if((n && !req) || n>1000000UL) return AGL_INVALID_ARGUMENT;
    for(i=0;i<n;++i)
        if(req[i].address>0xffffffffUL || req[i].kind>AGL_RBM_ART) return AGL_INVALID_ARGUMENT;
    for(i=0;i<n;++i) {
        if(k && req[k-1].kind==req[i].kind &&
            req[k-1].address/bus==req[i].address/bus) continue;
        req[k++]=req[i];
    }
    *count=k;return AGL_OK;
}
AGLResult rsg09_simulate(const AGLRBMemProfile *p,
          const AGLRBMemRequest *req,size_t count,const RSG09Policy *policy,RSG09Report *report)
{
    unsigned long tags[AGL_RBM_CACHE_MAX],t,word,page=0,address=0,remaining=0;
    unsigned long cpu_old=0,refresh_old=0,latency,miss_word=0;
    unsigned int slot=0,miss_slot=0,base,ways,owner=0,last=2;
    unsigned long cpu_run=0;
    int open=0,hit,waiting;
    size_t i;
    AGLRBMemReport r;
    RSG09Report out;
    if(!p || !report || !policy || policy->cpu_age>1000000UL || (count && !req) ||
       (p->bus_bytes!=1 && p->bus_bytes!=2 && p->bus_bytes!=4) ||
       p->cache_words>AGL_RBM_CACHE_MAX || p->map_words>p->cache_words ||
       (p->map_words && p->map_words==p->cache_words) ||
       !p->page_bytes || p->page_bytes%p->bus_bytes ||
       !p->page_ticks || p->random_ticks<p->page_ticks ||
       !p->refresh_period || !p->refresh_ticks || p->refresh_ticks>=p->refresh_period ||
       !p->deadline_ticks || p->deadline_ticks>1000000UL ||
       p->cpu_period>1000000UL || p->refresh_period>1000000UL ||
       p->random_ticks>p->deadline_ticks || p->refresh_ticks>p->deadline_ticks ||
       p->cpu_base%p->bus_bytes || p->cpu_base>0xffffffffUL-256UL*p->bus_bytes ||
       count>1000000UL) return AGL_INVALID_ARGUMENT;
    for(i=0;i<count;++i)
        if(req[i].address>0xffffffffUL || req[i].kind>AGL_RBM_ART) return AGL_INVALID_ARGUMENT;
    memset(&r,0,sizeof r);
    memset(&out,0,sizeof out);
    {
        unsigned char valid[AGL_RBM_CACHE_MAX];
        memset(valid,0,sizeof valid);
        for(t=0;t<p->deadline_ticks;++t) {
            if(p->cpu_period && t%p->cpu_period==0) ++r.cpu_arrived;
            if(t%p->refresh_period==0) ++r.refresh_arrived;
            waiting=(r.gfx_done<(unsigned long)count && owner!=1);
            hit=0;word=0;slot=0;
            if(waiting) {
                word=req[r.gfx_done].address/p->bus_bytes;
                base=(p->map_words && req[r.gfx_done].kind==AGL_RBM_ART)?p->map_words:0;
                ways=p->map_words?(base?p->cache_words-base:p->map_words):p->cache_words;
                if(ways) {
                    slot=base+(unsigned int)(word%ways);
                    hit=valid[slot] && tags[slot]==word;
                }
                if(hit) {
                    ++r.gfx_done;++r.gfx_hits;waiting=0;
                    if(r.gfx_done==(unsigned long)count) r.gfx_finish=t+1;
                }
            }
            if(!remaining) {
                if(r.refresh_done<r.refresh_arrived) {
                    owner=3;remaining=p->refresh_ticks;open=0;cpu_run=0;
                } else if(r.cpu_done<r.cpu_arrived && (!waiting ||
                    (!policy->cpu_age && last==1) ||
                    (policy->cpu_age && (t-cpu_old>=policy->cpu_age ||
                     (last==2 && open &&
                      (!policy->cpu_run_limit || cpu_run<policy->cpu_run_limit) &&
                      page==(p->cpu_base+(r.cpu_done%256UL)*p->bus_bytes)/p->page_bytes))))) {
                    owner=2;last=2;++cpu_run;
                    address=p->cpu_base+(r.cpu_done%256UL)*p->bus_bytes;
                    remaining=p->random_ticks;
                } else if(waiting) {
                    owner=1;last=1;cpu_run=0;miss_word=word;miss_slot=slot;
                    address=word*p->bus_bytes;
                    remaining=p->random_ticks;
                }
                /* Transaction timing/open-page state handled here, before service. */
                if(owner==1 || owner==2) {
                    unsigned long next_page=address/p->page_bytes;
                    if(open && next_page==page) {
                        remaining=p->page_ticks;
                        if(owner==1) ++out.gfx_page; else ++out.cpu_page;
                    } else {
                        if(owner==1) ++out.gfx_random; else ++out.cpu_random;
                    }
                    page=next_page;open=1;
                }
            }
            if(!remaining) {++r.idle_ticks;continue;}
            if(owner==1) ++r.gfx_bus_ticks;
            else if(owner==2) ++r.cpu_bus_ticks;
            else ++r.refresh_bus_ticks;
            --remaining;
            if(!remaining) {
                if(owner==1) {
                    if(p->cache_words) {valid[miss_slot]=1;tags[miss_slot]=miss_word;}
                    ++r.gfx_done;++r.gfx_misses;
                    if(r.gfx_done==(unsigned long)count) r.gfx_finish=t+1;
                } else if(owner==2) {
                    ++r.cpu_done;latency=t+1-cpu_old;
                    if(latency>r.cpu_max_latency) r.cpu_max_latency=latency;
                    cpu_old+=p->cpu_period;
                } else {
                    ++r.refresh_done;latency=t+1-refresh_old;
                    if(latency>r.refresh_max_latency) r.refresh_max_latency=latency;
                    refresh_old+=p->refresh_period;
                }
                owner=0;
            }
        }
    }
    if(r.cpu_arrived>r.cpu_done) r.cpu_pending_age=p->deadline_ticks-cpu_old;
    r.deadline_met=(r.gfx_done==(unsigned long)count);
    out.mem=r;*report=out;return AGL_OK;
}
