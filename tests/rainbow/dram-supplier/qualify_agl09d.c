/* Synthetic one-scanline traces; no chip measurements or native claims. */
#include "atarigl.h"
#include <stdio.h>
#include <assert.h>
static AGLRBMemRequest trace[4096];
static size_t n;
static unsigned int bus;
static void req(unsigned long addr,unsigned int kind)
{
    assert(n<sizeof trace/sizeof trace[0]);trace[n].address=addr;trace[n++].kind=kind;
}
static void bytes(unsigned long addr,unsigned int count,unsigned int kind)
{
    unsigned long end=addr+count,word=addr/bus*bus;
    for(;word<end;word+=bus) req(word,kind);
}
static void layer(unsigned int layer,int repeat)
{
    unsigned int x,t;
    unsigned long tile;
    for(t=0;t<40;++t) {
        bytes(0x1000UL+layer*0x400UL+t*2,2,AGL_RBM_MAP);
        tile=repeat?t%4:t;
        for(x=0;x<8;++x) req(0x4000UL+layer*0x2000UL+tile*32UL+x/2,AGL_RBM_ART);
    }
}
static void sprites(unsigned int count,int repeat)
{
    unsigned int i,x;
    for(i=0;i<count;++i) for(x=0;x<16;++x)
        req(0x9000UL+(repeat?i%4:i)*128UL+x/2,AGL_RBM_ART);
}
static void affine(void)
{
    unsigned int x,k,l,dup;
    unsigned long u,v,a[4],word;
    for(x=0;x<320;++x) {
        u=3UL*x/4;v=x/8;
        a[0]=0x10000UL+v*256+u;a[1]=a[0]+1;a[2]=a[0]+256;a[3]=a[2]+1;
        /* Same bus word within one tap bundle need only be fetched once.
           One read-port request per remaining distinct word, conservative. */
        for(k=0;k<4;++k) {
            word=a[k]/bus;dup=0;
            for(l=0;l<k;++l) if(a[l]/bus==word) dup=1;
            if(!dup) req(a[k],AGL_RBM_ART);
        }
    }
}
static void build(unsigned int scenario,unsigned int resident)
{
    unsigned int descriptors;
    n=0;
    descriptors=scenario==0?44:scenario<=2?44*2+16*32:scenario==3?60:44+8*32;
    if(!resident) bytes(0x200UL,8+descriptors,AGL_RBM_MAP);
    if(scenario==0) layer(0,1);
    else if(scenario<=2) {layer(0,scenario==1);layer(1,scenario==1);sprites(16,scenario==1);}
    else if(scenario==3) affine();
    else {layer(0,1);sprites(8,1);}
}
int main(void)
{
    static const char *names[]={"one-bg-repeated","two-bg-sprites-repeated","two-bg-sprites-distinct","affine-bilinear","one-bg-eight-sprites"};
    unsigned int s,c,d,part,resident;
    AGLRBMemReport r;
    AGLRBMemProfile p={2,0,0,1024,3,1,160,3,8,0x20000UL,1270};
    puts("scenario,bus_bits,cpu_period,cache_words,map_words,resident_desc,requests,completed,hit_words,miss_words,finish_ns,deadline_met,cpu_arrived,cpu_completed,cpu_max_latency_ns,cpu_pending_age_ns,refresh_max_latency_ns,gfx_bus_ns,cpu_bus_ns,refresh_bus_ns,idle_ns");
    for(s=0;s<5;++s) for(bus=2;bus<=4;bus*=2) for(d=0;d<3;++d)
    for(resident=0;resident<2;++resident)
    for(c=0;c<=256;c=c==0?1:c==1?64:c*4) for(part=0;part<2;++part) {
        if(part && c<64) continue;
        p.bus_bytes=bus;p.cache_words=c;p.map_words=part?c/2:0;p.cpu_period=d==0?8:d==1?16:0;
        build(s,resident);assert(agl_rb_mem_simulate(&p,trace,n,&r)==AGL_OK);
        printf("%s,%u,%lu,%u,%u,%u,%lu,%lu,%lu,%lu,%lu,%d,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu\n",
            names[s],bus*8,p.cpu_period,c,p.map_words,resident,(unsigned long)n,r.gfx_done,r.gfx_hits,r.gfx_misses,r.gfx_finish*50,r.deadline_met,r.cpu_arrived,r.cpu_done,r.cpu_max_latency*50,r.cpu_pending_age*50,r.refresh_max_latency*50,r.gfx_bus_ticks*50,r.cpu_bus_ticks*50,r.refresh_bus_ticks*50,r.idle_ticks*50);
    }
    return 0;
}
