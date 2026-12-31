#include "timing.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    AGLRBMemProfile p={2,0,0,1024,4,2,160,4,0,0x20000UL,1143};
    RSG09Policy pol={8,4};RSG09Cache c;TimingReport r;AGLRBMemRequest req[512];
    unsigned int i,m,l;unsigned long expected[3]={41,33,26};
    for(i=0;i<8;i++){req[i].address=i*2;req[i].kind=AGL_RBM_ART;}
    for(m=0;m<=2;m++)for(l=0;l<2;l++){
        rsg09b_reset(&c);assert(timing_sim(&p,req,8,&pol,0,&c,m,l,&r)==AGL_OK);
        assert(r.report.mem.gfx_done==8 && r.report.gfx_random==1 && r.report.gfx_page==7);
        assert(r.report.mem.gfx_finish==(m==2&&!l?33:expected[m]));
        assert(r.chain==(m==2&&l?7:0));
        assert(r.report.mem.gfx_bus_ticks==19);
        assert(r.report.mem.gfx_bus_ticks+r.report.mem.cpu_bus_ticks+r.report.mem.refresh_bus_ticks+r.report.mem.idle_ticks==p.deadline_ticks);
        assert(!r.refresh_overrun);
    }
    req[1].address=1024;req[2].address=2048;
    rsg09b_reset(&c);assert(timing_sim(&p,req,3,&pol,0,&c,2,1,&r)==AGL_OK);
    assert(r.chain==0 && r.report.gfx_random==3 && r.report.mem.gfx_finish==24);
    /* Long same-row stream crosses refresh epochs; refresh can never
     * be chained, and CPU completes while competing for same page. */
    p.cpu_period=8;p.cpu_base=0;p.deadline_ticks=3000;
    for(i=0;i<512;i++){req[i].address=i*2;req[i].kind=AGL_RBM_ART;}
    for(m=0;m<=2;m++){
        rsg09b_reset(&c);assert(timing_sim(&p,req,512,&pol,0,&c,m,1,&r)==AGL_OK);
        assert(r.report.mem.refresh_arrived==19 && r.report.mem.refresh_done==19 && !r.refresh_overrun);
        assert(r.report.mem.cpu_done>0 && r.report.mem.gfx_done>0);
        assert(r.report.mem.gfx_done==r.report.mem.gfx_hits+r.report.mem.gfx_misses);
        assert(r.report.mem.gfx_bus_ticks+r.report.mem.cpu_bus_ticks+r.report.mem.refresh_bus_ticks+r.report.mem.idle_ticks==p.deadline_ticks);
        assert(!r.chain || m==2);
    }
    /* A known cache hit does not require a physical transaction. */
    p.cpu_period=0;p.cache_words=64;p.deadline_ticks=1143;
    for(m=0;m<=2;m++){
        rsg09b_reset(&c);assert(timing_sim(&p,req,8,&pol,m,&c,2,1,&r)==AGL_OK);
        assert(r.report.mem.gfx_misses==8);
        assert(timing_sim(&p,req,8,&pol,m,&c,2,1,&r)==AGL_OK);
        assert(r.report.mem.gfx_hits==8 && r.report.mem.gfx_finish==8 && !r.chain);
    }
    puts("PASS: exact queued same-row spacing, conservative no-lookahead, row-change guard and tick accounting");
    return 0;
}
