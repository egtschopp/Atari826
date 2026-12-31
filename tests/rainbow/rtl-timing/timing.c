#include "timing.h"
#include <string.h>
static unsigned int fold(unsigned long w,unsigned int n)
{
    unsigned int i=0;if(n<=1)return 0;while(w){i^=(unsigned int)(w&(n-1));w/=n;}return i;
}
static int power2(unsigned int n){return n>1 && !(n&(n-1));}
static unsigned int lookup(const AGLRBMemProfile *p,RSG09Cache *c,
    unsigned long word,unsigned int kind,unsigned int mode,int *hit)
{
    unsigned int base=(p->map_words && kind==AGL_RBM_ART)?p->map_words:0;
    unsigned int ways=p->map_words?(base?p->cache_words-base:p->map_words):p->cache_words;
    unsigned int slot,set;
    *hit=0;if(!ways)return 0;
    if(mode==2){
        set=base+2*(unsigned int)(word%(ways/2));
        if(c->valid[set] && c->tag[set]==word){*hit=1;return set;}
        if(c->valid[set+1] && c->tag[set+1]==word){*hit=1;return set+1;}
        return !c->valid[set]?set:!c->valid[set+1]?set+1:set+c->next[set];
    }
    slot=base+(mode==1?fold(word,ways):(unsigned int)(word%ways));
    *hit=c->valid[slot] && c->tag[slot]==word;return slot;
}
static void touch(RSG09Cache *c,unsigned int slot,unsigned int mode)
{
    if(mode==2)c->next[slot&~1u]=(unsigned char)((slot&1u)==0);
}
AGLResult timing_sim(const AGLRBMemProfile *p,const AGLRBMemRequest *req,size_t n,
    const RSG09Policy *policy,unsigned int cm,RSG09Cache *cache,unsigned int mode,int lookahead,TimingReport *out)
{
    TimingReport a;AGLRBMemReport *r=&a.report.mem;
    unsigned long t,finish=0,free_at=0,word=0,miss_word=0,page=0,row_start=0,
        ca=0,ra=0,cpu_addr,req_page,lat;
    unsigned int owner=0,retired=0,selected,granted,slot=0,miss_slot=0,wait=0,run=0;
    int page_valid=0,hit=0,gfx=0,cpu=0,refresh=0,last_cpu=1,chain,blocked,closed;
    size_t i;
    if(!p||!policy||!cache||!out||(!req&&n)||mode>2||cm>2||
      p->bus_bytes!=2||p->page_bytes!=1024||p->refresh_period!=160||
      p->cache_words>AGL_RBM_CACHE_MAX||p->map_words>p->cache_words||
      (p->map_words&&p->map_words==p->cache_words)||!p->deadline_ticks||
      p->deadline_ticks>1000000UL||n>1000000UL||p->cpu_base%2||p->cpu_base>524288UL-512||
      p->cpu_period>1000000UL||policy->cpu_age>15||policy->cpu_run_limit>7||
      (cm==1&&(!power2(p->cache_words-p->map_words)||(p->map_words&&!power2(p->map_words))))||
      (cm==2&&(!p->cache_words||p->cache_words%2||p->map_words%2)))return AGL_INVALID_ARGUMENT;
    for(i=0;i<n;i++)if(req[i].address>=524288UL||req[i].kind>AGL_RBM_ART)return AGL_INVALID_ARGUMENT;
    memset(&a,0,sizeof a);
    for(t=0;t<=p->deadline_ticks;t++){
        retired=0;
        /* completion at the sampled edge; ordinary grant cannot occur on
         * this edge. A prequeued read may chain on this edge in mode 2. */
        if(owner && t==finish){
            retired=owner;owner=0;free_at=t+(mode==0?2:1);
            if(retired==1){
                if(p->cache_words){cache->valid[miss_slot]=1;cache->tag[miss_slot]=miss_word;touch(cache,miss_slot,cm);}
                ++r->gfx_done;++r->gfx_misses;if(r->gfx_done==n)r->gfx_finish=t;
            }else if(retired==2){
                lat=t-r->cpu_done*p->cpu_period;++r->cpu_done;
                if(lat>r->cpu_max_latency)r->cpu_max_latency=lat;
            }else{
                lat=t-r->refresh_done*p->refresh_period;++r->refresh_done;
                if(lat>r->refresh_max_latency)r->refresh_max_latency=lat;
            }
        }
        if(t==p->deadline_ticks)break;
        /* Preserve original synthetic refresh-at-zero and CPU arrival phase.
         * pending requests are counted separately from accepted/active. */
        if(p->cpu_period && t%p->cpu_period==0)++r->cpu_arrived;
        if(t%p->refresh_period==0){if(ra<r->refresh_arrived)++a.refresh_overrun;++r->refresh_arrived;}
        cpu=ca<r->cpu_arrived;refresh=ra<r->refresh_arrived;
        cpu_addr=p->cpu_base+(ca%256UL)*2;
        closed=0;
        if(page_valid && !owner && !retired && t>=row_start+150){
            page_valid=0;closed=1;++a.page_timeout;
        }
        gfx=0;hit=0;
        if(r->gfx_done<n && owner!=1 && (retired!=1||lookahead)){
            word=req[r->gfx_done].address/2;
            slot=lookup(p,cache,word,req[r->gfx_done].kind,cm,&hit);
            /* If prior GFX completes now, next hit cannot also complete
             * now. Only a predecoded next miss is eligible for chaining. */
            if(hit && retired!=1){
                touch(cache,slot,cm);++r->gfx_done;++r->gfx_hits;
                if(r->gfx_done==n)r->gfx_finish=t+1;
            }else if(!hit)gfx=1;
        }
        selected=0;granted=0;
        if(refresh)selected=3;
        else if(cpu && (!gfx || (!policy->cpu_age&&!last_cpu) ||
              (policy->cpu_age && (wait>=policy->cpu_age ||
               (last_cpu&&page_valid&&page==cpu_addr/1024&&
                (!policy->cpu_run_limit||run<policy->cpu_run_limit))))))selected=2;
        else if(gfx)selected=1;
        req_page=(selected==2?cpu_addr:word*2)/1024;
        chain=mode==2 && retired && retired!=3 && selected && selected!=3 &&
            page_valid && page==req_page && t<row_start+150;
        blocked=!chain && (t<free_at||closed);
        if(!owner && selected && !blocked){
            owner=selected;granted=selected;
            if(chain){++a.chain;if(owner==1)++a.gfx_chain;else ++a.cpu_chain;}
            if(owner==3){++ra;page_valid=0;finish=t+6;run=0;}
            else{
                if(owner==1){miss_word=word;miss_slot=slot;last_cpu=0;run=0;}
                else{++ca;last_cpu=1;if(run<policy->cpu_run_limit)++run;}
                if(page_valid && page==req_page){
                    finish=t+2;if(owner==1)++a.report.gfx_page;else ++a.report.cpu_page;
                }else{
                    /* RAS opens two ticks after grant. While busy page
                     * metadata is not used for new grants until completion. */
                    page_valid=1;page=req_page;row_start=t+2;finish=t+5;
                    if(owner==1)++a.report.gfx_random;else ++a.report.cpu_random;
                }
            }
        }else if(!owner && blocked && selected && !closed)++a.idle_handoff;
        /* RTL counts denied edges, not oldest-arrival latency. */
        if(!cpu || granted==2 || !policy->cpu_age)wait=0;
        else if(wait<policy->cpu_age)++wait;
        if(owner==1)++r->gfx_bus_ticks;
        else if(owner==2)++r->cpu_bus_ticks;
        else if(owner==3)++r->refresh_bus_ticks;
        else ++r->idle_ticks;
    }
    if(r->cpu_arrived>r->cpu_done)r->cpu_pending_age=p->deadline_ticks-r->cpu_done*p->cpu_period;
    r->deadline_met=r->gfx_done==n;
    *out=a;return AGL_OK;
}
