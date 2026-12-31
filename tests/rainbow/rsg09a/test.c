#include "rsg09a.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned long seed=17;
static unsigned long rand32(void) {seed=(1664525UL*seed+1013904223UL)&0xffffffffUL;return seed;}
static void pack_tests(void)
{
    AGLRBMemRequest a[64],saved[64];
    unsigned int bus,i,j,run;
    size_t k,n;
    for(bus=1;bus<=4;bus*=2)for(run=0;run<1000;++run) {
        for(i=0;i<64;++i){a[i].address=rand32()%37;a[i].kind=rand32()%7==0?AGL_RBM_MAP:AGL_RBM_ART;}
        memcpy(saved,a,sizeof a);n=64;assert(rsg09_pack(a,&n,bus)==AGL_OK);
        j=0;
        for(i=0;i<64;++i) {
            if(i && saved[i-1].address/bus==saved[i].address/bus && saved[i-1].kind==saved[i].kind)continue;
            assert(j<n && a[j].address==saved[i].address && a[j].kind==saved[i].kind);++j;
        }
        assert(j==n);
        k=n;assert(rsg09_pack(a,&k,bus)==AGL_OK && k==n);
    }
    n=0;assert(rsg09_pack(NULL,&n,2)==AGL_OK);
    n=64;a[63].kind=9;memcpy(saved,a,sizeof a);
    assert(rsg09_pack(a,&n,2)==AGL_INVALID_ARGUMENT && n==64 && !memcmp(a,saved,sizeof a));
    assert(rsg09_pack(a,&n,3)==AGL_INVALID_ARGUMENT && n==64);
}
int main(void)
{
    AGLRBMemRequest a[256];
    AGLRBMemProfile p={2,64,0,1024,4,2,160,4,8,0x20000UL,1143};
    RSG09Policy pol={8,4};RSG09Report r,old,control;
    unsigned int i,j,overloads=0;
    pack_tests();
    for(j=0;j<2000;++j) {
        for(i=0;i<256;++i) {a[i].address=rand32()%0x80000UL;a[i].kind=i%9==0?AGL_RBM_MAP:AGL_RBM_ART;}
        p.cpu_period=j%17;p.cache_words=j%65;p.map_words=0;p.deadline_ticks=100+j%500;
        pol.cpu_age=1+j%24;pol.cpu_run_limit=j%5;
        assert(rsg09_simulate(&p,a,256,&pol,&r)==AGL_OK);
        assert(r.mem.gfx_done==r.mem.gfx_hits+r.mem.gfx_misses && r.mem.gfx_done<=256);
        assert(r.mem.cpu_done<=r.mem.cpu_arrived && r.mem.refresh_done<=r.mem.refresh_arrived);
        assert(r.mem.gfx_bus_ticks+r.mem.cpu_bus_ticks+r.mem.refresh_bus_ticks+r.mem.idle_ticks==p.deadline_ticks);
        assert(r.mem.deadline_met==(r.mem.gfx_done==256));
        if(r.mem.cpu_done<r.mem.cpu_arrived)++overloads;
        assert(r.mem.refresh_max_latency<=p.refresh_ticks+p.random_ticks-1);
    }
    assert(overloads>0);
    /* Directed latency escalation; not a hard guarantee under overload. */
    p.cpu_period=8;p.cache_words=64;p.deadline_ticks=1143;
    for(i=0;i<256;++i) {a[i].address=0x4000UL+i*2;a[i].kind=AGL_RBM_ART;}
    pol.cpu_age=0;assert(rsg09_simulate(&p,a,256,&pol,&control)==AGL_OK);
    pol.cpu_age=8;pol.cpu_run_limit=4;
    assert(rsg09_simulate(&p,a,256,&pol,&r)==AGL_OK);
    assert(r.gfx_page>control.gfx_page);
    assert(r.mem.deadline_met && r.mem.cpu_done==r.mem.cpu_arrived);
    old=r;pol.cpu_age=1000001UL;assert(rsg09_simulate(&p,a,256,&pol,&r)==AGL_INVALID_ARGUMENT);
    assert(!memcmp(&old,&r,sizeof r));
    puts("RSG-09A: 3000 packed trace cases, 2000 stress profiles, directed checks PASS");
    return 0;
}
