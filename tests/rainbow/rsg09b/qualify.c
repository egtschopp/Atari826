#include "rsg09b.h"
#include <stdio.h>
#include <assert.h>
#include <string.h>
static AGLRBMemRequest trace[4096];
static size_t n;
static unsigned int map_shift; /* optional layer-1 cache coloring; baseline zero */
static void req(unsigned long a,unsigned int kind)
{
    assert(n<sizeof trace/sizeof trace[0]);trace[n].address=a;trace[n++].kind=kind;
}
static unsigned long offset(unsigned int count,unsigned int width,unsigned int height,
    unsigned int group,unsigned int object,unsigned int row,unsigned int x)
{
    unsigned long a;
    assert(rsg09b_offset(count,width,height,group,object,row,x,&a)==AGL_OK);return a;
}
static unsigned int group(unsigned int layout,unsigned int count)
{
    return layout==0?1:layout==1?(count<4?count:4):layout==2?(count<8?count:8):count;
}
static void bg(unsigned int l,unsigned int tilew,int repeat,unsigned int y,unsigned int scroll,
    unsigned int layout,unsigned int align,unsigned int perm)
{
    unsigned int t,x,tile,count=repeat?4:320/tilew+1;
    unsigned long base=0x4000UL+l*0x4000UL+align;
    for(t=0;t<320/tilew+(scroll!=0);++t) {
        req(0x1000UL+l*0x400UL+l*map_shift+t*2,AGL_RBM_MAP);
        tile=repeat?t%4:perm?(t*2)%count:t;
        for(x=0;x<tilew;++x) if(t*tilew+x>=scroll && t*tilew+x<320+scroll)
            req(base+offset(count,tilew,tilew,group(layout,count),tile,y%tilew,x),AGL_RBM_ART);
    }
}
static void sprites(unsigned int count,unsigned int w,int repeat,unsigned int layout,
    unsigned int phase,unsigned int y,unsigned int align)
{
    unsigned int i,x,j,row,slots=repeat?4:count;
    for(i=0;i<count;++i){
        j=repeat?i%4:phase==2?(i*7)%count:i; /* 7 coprime to 8,16,20,32 */
        row=(y+(phase==1?i/4:phase==2?i*5:0))%16;
        for(x=0;x<w;++x) req(0x10000UL+align+offset(slots,w,16,group(layout,slots),j,row,x),AGL_RBM_ART);
    }
}
#define EQ(f) assert(a->f==b->f)
static void equal(const AGLRBMemReport *a,const AGLRBMemReport *b)
{
    EQ(gfx_done);EQ(gfx_hits);EQ(gfx_misses);EQ(gfx_finish);EQ(cpu_arrived);EQ(cpu_done);
    EQ(cpu_max_latency);EQ(cpu_pending_age);EQ(refresh_arrived);EQ(refresh_done);EQ(refresh_max_latency);
    EQ(gfx_bus_ticks);EQ(cpu_bus_ticks);EQ(refresh_bus_ticks);EQ(idle_ticks);EQ(deadline_met);
}
#undef EQ
int main(void)
{
    unsigned int b,tile,repeat,sl,bl,mode,split,c,phase,align,y,scroll,warm,line;
    unsigned int counts[]={16,20,32},widths[]={16,16,8},aligns[]={0,120,1000};
    RSG09Cache cache;RSG09Report r,control;RSG09Policy pol={8,4};
    AGLRBMemProfile p={2,64,0,1024,4,2,160,4,8,0x20000UL,1143};
    unsigned long maxfinish,maxlat,maxpending,miss,done,reqs,hits,random,page,cpumin,refreshmax;
    puts("bg,tile,repeat,sprite_layout,tile_layout,cache_mode,map_words,sprites,width,phase,align,scroll,warm,lines,pass,max_finish_ns,max_cpu_latency_ns,max_pending_ns,min_cpu_done,max_refresh_ns,requests,hits,miss,random,page");
    for(b=1;b<=2;++b)for(tile=8;tile<=16;tile*=2)for(repeat=0;repeat<=1;++repeat)
    for(sl=0;sl<4;++sl)for(bl=0;bl<4;bl+=3)for(mode=0;mode<3;++mode)for(split=0;split<=1;++split)
    for(c=0;c<3;++c)for(phase=0;phase<3;++phase)for(align=0;align<3;++align)
    for(scroll=0;scroll<tile;scroll+=tile-1)for(warm=0;warm<=1;++warm) {
        rsg09b_reset(&cache);p.map_words=split?32:0;
        maxfinish=maxlat=maxpending=miss=done=reqs=hits=random=page=refreshmax=0;cpumin=100000;
        for(line=0;line<8;++line) {
            y=line;
            if(!warm)rsg09b_reset(&cache);
            n=0;bg(0,tile,repeat,y,scroll,bl,aligns[align],phase==2);
            if(b==2)bg(1,tile,repeat,y,scroll,bl,aligns[align],phase==2);
            sprites(counts[c],widths[c],repeat,sl,phase,y,aligns[align]);
            assert(rsg09_pack(trace,&n,2)==AGL_OK);
            assert(rsg09b_simulate(&p,trace,n,&pol,mode,&cache,&r)==AGL_OK);
            if(mode==0 && !warm) {assert(rsg09_simulate(&p,trace,n,&pol,&control)==AGL_OK);equal(&control.mem,&r.mem);
                assert(control.gfx_page==r.gfx_page && control.gfx_random==r.gfx_random && control.cpu_page==r.cpu_page && control.cpu_random==r.cpu_random);}
            assert(r.mem.gfx_bus_ticks+r.mem.cpu_bus_ticks+r.mem.refresh_bus_ticks+r.mem.idle_ticks==p.deadline_ticks);
            assert(r.mem.gfx_done==r.mem.gfx_hits+r.mem.gfx_misses && r.mem.gfx_done<=n);
            assert(r.mem.cpu_done<=r.mem.cpu_arrived && r.mem.refresh_done<=r.mem.refresh_arrived);
            done+=r.mem.deadline_met;reqs+=n;hits+=r.mem.gfx_hits;miss+=r.mem.gfx_misses;random+=r.gfx_random;page+=r.gfx_page;
            if(r.mem.gfx_finish>maxfinish)maxfinish=r.mem.gfx_finish;
            if(r.mem.cpu_max_latency>maxlat)maxlat=r.mem.cpu_max_latency;
            if(r.mem.cpu_pending_age>maxpending)maxpending=r.mem.cpu_pending_age;
            if(r.mem.cpu_done<cpumin)cpumin=r.mem.cpu_done;
            if(r.mem.refresh_max_latency>refreshmax)refreshmax=r.mem.refresh_max_latency;
        }
        printf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,8,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu\n",
         b,tile,repeat,sl,bl,mode,p.map_words,counts[c],widths[c],phase,aligns[align],scroll,warm,
         done,maxfinish*50,maxlat*50,maxpending*50,cpumin,refreshmax*50,reqs,hits,miss,random,page);
    }
    return 0;
}
