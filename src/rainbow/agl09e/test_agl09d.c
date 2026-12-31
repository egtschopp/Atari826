#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static AGLRBMemProfile profile(void)
{
    AGLRBMemProfile p={2,0,0,16,3,1,100,2,0,0x1000,30};
    return p;
}

static void directed(void)
{
    AGLRBMemProfile p=profile();
    AGLRBMemRequest a[]={{0,1},{1,1},{2,1},{16,1},{0,1}};
    AGLRBMemReport r,old;
    assert(agl_rb_mem_simulate(&p,a,5,&r)==AGL_OK);
    assert(r.gfx_finish==13 && r.gfx_misses==5 && r.gfx_bus_ticks==11);
    assert(r.refresh_done==1 && r.refresh_bus_ticks==2 && r.idle_ticks==17);
    p.cache_words=16;
    assert(agl_rb_mem_simulate(&p,a,5,&r)==AGL_OK);
    assert(r.gfx_finish==11 && r.gfx_hits==2 && r.gfx_misses==3);
    p.cache_words=1;
    assert(agl_rb_mem_simulate(&p,a,5,&r)==AGL_OK);
    assert(r.gfx_finish==13 && r.gfx_hits==1 && r.gfx_misses==4);
    /* Same address modulo cache size conflicts unless partitioned. */
    a[0].address=0;a[0].kind=0;a[1].address=4;a[1].kind=1;
    a[2]=a[0];a[3]=a[1];
    p.cache_words=2;
    assert(agl_rb_mem_simulate(&p,a,4,&r)==AGL_OK && r.gfx_hits==0);
    p.map_words=1;
    assert(agl_rb_mem_simulate(&p,a,4,&r)==AGL_OK && r.gfx_hits==2);
    /* Both pending at reset: refresh, graphics, CPU, graphics, CPU. */
    p=profile();p.cpu_period=1;p.deadline_ticks=14;
    assert(agl_rb_mem_simulate(&p,a,4,&r)==AGL_OK);
    assert(r.cpu_done==2 && r.gfx_done==2 && r.gfx_bus_ticks==6 && r.cpu_bus_ticks==6);
    assert(r.cpu_max_latency==13 && r.cpu_pending_age==12);
    p=profile();p.deadline_ticks=3;
    assert(agl_rb_mem_simulate(&p,a,1,&r)==AGL_OK);
    assert(!r.deadline_met && r.gfx_done==0 && r.gfx_bus_ticks==1);
    p=profile();p.refresh_period=4;p.deadline_ticks=20;
    assert(agl_rb_mem_simulate(&p,a,1,&r)==AGL_OK && r.refresh_max_latency==3);
    p=profile();
    assert(agl_rb_mem_simulate(&p,NULL,0,&r)==AGL_OK && r.deadline_met && !r.gfx_finish);
    old=r;p.cache_words=257;
    assert(agl_rb_mem_simulate(&p,a,1,&r)==AGL_INVALID_ARGUMENT && !memcmp(&old,&r,sizeof r));
    p=profile();a[0].kind=2;
    assert(agl_rb_mem_simulate(&p,a,1,&r)==AGL_INVALID_ARGUMENT && !memcmp(&old,&r,sizeof r));
    p=profile();p.bus_bytes=1;a[0].kind=1;a[0].address=0xffffffffUL;
    p.cache_words=2;a[1]=a[0];
    assert(agl_rb_mem_simulate(&p,a,2,&r)==AGL_OK && r.gfx_hits==1);
}

/* Independent no-contention direct-mapped word-cache oracle. All
   addresses same page, refresh only at tick zero, always ample deadline.
   Separate from transaction state machine. */
static void matrix(void)
{
    AGLRBMemProfile p=profile();
    AGLRBMemRequest a[6];
    AGLRBMemReport r;
    unsigned long cases=0,pattern,n,word,tag[8],hits,misses,expected;
    unsigned int b,c,i,valid[8],slot;
    p.page_bytes=1024;p.refresh_period=1000;p.deadline_ticks=100;
    for(b=1;b<=4;b*=2) for(c=0;c<=8;c=c?c*2:1)
    for(pattern=0;pattern<4096;++pattern) {
        p.bus_bytes=b;p.cache_words=c;
        n=pattern;hits=misses=0;memset(valid,0,sizeof valid);
        for(i=0;i<6;++i) {
            a[i].address=n%4;n/=4;a[i].kind=1;
            word=a[i].address/b;slot=c?(unsigned int)(word%c):0;
            if(c && valid[slot] && tag[slot]==word) ++hits;
            else {++misses;if(c) {valid[slot]=1;tag[slot]=word;}}
        }
        assert(agl_rb_mem_simulate(&p,a,6,&r)==AGL_OK);
        expected=2+2+misses+hits;
        assert(r.deadline_met && r.gfx_finish==expected);
        assert(r.gfx_hits==hits && r.gfx_misses==misses && r.gfx_bus_ticks==misses+2);
        ++cases;
    }
    printf("AGL-09D: %lu independent cache/page timing comparisons passed\n",cases);
}

static void stress(void)
{
    AGLRBMemProfile p=profile();
    AGLRBMemRequest a[64];
    AGLRBMemReport r;
    unsigned int c,interval,refresh,i,n;
    unsigned long cases=0;
    for(i=0;i<64;++i) {a[i].address=(i*37u)%128u;a[i].kind=i%2;}
    for(c=0;c<=16;c=c?c*2:1) for(interval=0;interval<16;++interval)
    for(refresh=4;refresh<16;++refresh) for(n=1;n<=64;n+=7) {
        p.cache_words=c;p.cpu_period=interval;p.refresh_period=refresh;
        p.deadline_ticks=100;
        assert(agl_rb_mem_simulate(&p,a,n,&r)==AGL_OK);
        assert(r.gfx_bus_ticks+r.cpu_bus_ticks+r.refresh_bus_ticks+r.idle_ticks==100);
        assert(r.gfx_hits+r.gfx_misses==r.gfx_done && r.gfx_done<=n);
        assert(r.cpu_done<=r.cpu_arrived && r.refresh_done<=r.refresh_arrived);
        assert(r.deadline_met==(r.gfx_done==n));
        if(r.deadline_met) assert(r.gfx_finish<=100);
        assert(r.refresh_max_latency<=p.random_ticks+p.refresh_ticks);
        ++cases;
    }
    printf("AGL-09D: %lu contention/accounting schedules passed\n",cases);
}
int main(void)
{
    directed();matrix();stress();puts("AGL-09D directed arbitration, cache and deadline tests passed");return 0;
}
