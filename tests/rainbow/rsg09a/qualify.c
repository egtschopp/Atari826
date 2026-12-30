#include "rsg09a.h"
#include <stdio.h>
#include <assert.h>
#include <string.h>
static AGLRBMemRequest raw[4096], trace[4096];
static size_t n;
static void req(unsigned long a,unsigned int kind)
{
    assert(n<sizeof raw/sizeof raw[0]);raw[n].address=a;raw[n++].kind=kind;
}
static void bg(unsigned int l,int repeat,unsigned int y,unsigned int scroll)
{
    unsigned int t,x,tile;
    for(t=0;t<40+(scroll!=0);++t) {
        req(0x1000UL+l*0x400UL+t*2,AGL_RBM_MAP);
        tile=repeat?t%4:t;
        for(x=0;x<8;++x) if(t*8+x>=scroll && t*8+x<320+scroll)
            req(0x4000UL+l*0x2000UL+tile*32UL+(y%8)*4+x/2,AGL_RBM_ART);
    }
}
static void spr(unsigned int count,unsigned int w,int repeat,int atlas,int stagger,unsigned int y)
{
    unsigned int i,x,j,row,slots=repeat?4:count;
    unsigned long a;
    for(i=0;i<count;++i) {
        j=repeat?i%4:i;row=(y+(stagger?i/4:0))%16;
        a=0x10000UL+(atlas?row*slots*w/2+j*w/2:j*w*16/2+row*w/2);
        for(x=0;x<w;++x) req(a+x/2,AGL_RBM_ART);
    }
}
#define EQ(f) assert(a->f==b->f)
static void equal(const AGLRBMemReport *a,const AGLRBMemReport *b)
{
    EQ(gfx_done);EQ(gfx_hits);EQ(gfx_misses);EQ(gfx_finish);
    EQ(cpu_arrived);EQ(cpu_done);EQ(cpu_max_latency);EQ(cpu_pending_age);
    EQ(refresh_arrived);EQ(refresh_done);EQ(refresh_max_latency);
    EQ(gfx_bus_ticks);EQ(cpu_bus_ticks);EQ(refresh_bus_ticks);EQ(idle_ticks);EQ(deadline_met);
}
#undef EQ
static void check(const AGLRBMemProfile *p,const RSG09Report *r,size_t count)
{
    const AGLRBMemReport *m=&r->mem;
    assert(m->gfx_done==m->gfx_hits+m->gfx_misses && m->gfx_done<=count);
    assert(m->cpu_done<=m->cpu_arrived && m->refresh_done<=m->refresh_arrived);
    assert(m->gfx_bus_ticks+m->cpu_bus_ticks+m->refresh_bus_ticks+m->idle_ticks==p->deadline_ticks);
    assert(m->deadline_met==(m->gfx_done==count));
    assert(r->gfx_page+r->gfx_random>=m->gfx_misses && r->gfx_page+r->gfx_random<=m->gfx_misses+1);
    assert(r->cpu_page+r->cpu_random>=m->cpu_done && r->cpu_page+r->cpu_random<=m->cpu_done+1);
    assert(m->gfx_bus_ticks<=r->gfx_page*p->page_ticks+r->gfx_random*p->random_ticks);
}
int main(void)
{
    unsigned int b,repeat,atlas,stagger,c,w,y,scroll,packed,period,pol;
    unsigned int counts[]={8,16,20,32};
    size_t k;RSG09Report r;AGLRBMemReport control;
    AGLRBMemProfile p={2,64,0,1024,4,2,160,4,8,0x20000UL,1143};
    RSG09Policy policy;
    puts("bg,repeat,atlas,stagger,count,width,y,scroll,packed,cpu_period_ns,age_ns,requests,completed,miss,deadline_met,finish_ns,cpu_arrived,cpu_done,cpu_max_ns,cpu_pending_ns,refresh_arrived,refresh_done,refresh_max_ns,gfx_page,gfx_random,cpu_page,cpu_random,gfx_bus_ns,cpu_bus_ns");
    for(b=1;b<=2;++b)for(repeat=0;repeat<=1;++repeat)for(atlas=0;atlas<=1;++atlas)
    for(stagger=0;stagger<=1;++stagger)for(c=0;c<4;++c)for(w=8;w<=16;w*=2)
    for(y=0;y<16;y+=5)for(scroll=0;scroll<=1;++scroll)
    for(packed=0;packed<=1;++packed)for(period=8;period<=16;period+=8)
    for(pol=0;pol<=24;pol+=8) {
        n=0;bg(0,repeat,y,scroll);if(b==2)bg(1,repeat,y,scroll);
        spr(counts[c],w,repeat,atlas,stagger,y);
        memcpy(trace,raw,n*sizeof raw[0]);k=n;
        if(packed)assert(rsg09_pack(trace,&k,p.bus_bytes)==AGL_OK);
        p.cpu_period=period;policy.cpu_age=pol;policy.cpu_run_limit=4;
        assert(rsg09_simulate(&p,trace,k,&policy,&r)==AGL_OK);
        if(pol==0) {assert(agl_rb_mem_simulate(&p,trace,k,&control)==AGL_OK);equal(&control,&r.mem);}
        check(&p,&r,k);
        printf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%lu,%lu,%lu,%d,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu\n",
          b,repeat,atlas,stagger,counts[c],w,y,scroll,packed,period*50,pol*50,(unsigned long)k,
          r.mem.gfx_done,r.mem.gfx_misses,r.mem.deadline_met,r.mem.gfx_finish*50,r.mem.cpu_arrived,r.mem.cpu_done,
          r.mem.cpu_max_latency*50,r.mem.cpu_pending_age*50,r.mem.refresh_arrived,r.mem.refresh_done,r.mem.refresh_max_latency*50,
          r.gfx_page,r.gfx_random,r.cpu_page,r.cpu_random,r.mem.gfx_bus_ticks*50,r.mem.cpu_bus_ticks*50);
    }
    return 0;
}
