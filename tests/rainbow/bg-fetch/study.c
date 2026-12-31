#define main original_b_main
#include "../rsg09b/qualify.c"
#undef main
#include "../rtl-timing/timing.h"
#include "../rtl-replay/trace.h"
/* Keep original map/art sequence. Extra prefetches are counted explicitly.
 * Page-pack variant changes only physical addresses, not logical image IDs,
 * map entries, scroll, sprite layout or number of original requests. */
static AGLRBMemRequest out[4096],layer[4096];
static size_t outn,extra;
static void push(AGLRBMemRequest q)
{
    assert(outn<sizeof out/sizeof out[0]);out[outn++]=q;
}
static void make_layer(unsigned int l,unsigned int repeat,unsigned int y,
  unsigned int scroll,unsigned int align,unsigned int ai,unsigned int perm,
  unsigned int batch,int pagepack)
{
    size_t offsets[64],tiles=0,k,i,j,b,e,start;
    unsigned long map=0x1000UL+l*0x400UL,art=0x4000UL+l*0x4000UL;
    n=0;map_shift=0;
    /* Fully packed repeated atlas 4*32=128 bytes. Page-contained
     * map row at 128 + row*82; choose different row positions per
     * sample. Different physical page per BG. Sprite alignment unchanged. */
    bg(l,8,repeat,y,scroll,3,pagepack?0:align,perm);
    assert(rsg09_pack(trace,&n,2)==AGL_OK);
    memcpy(layer,trace,n*sizeof trace[0]);k=n;
    for(i=0;i<k;i++){
        if(layer[i].kind==AGL_RBM_MAP){
            assert(tiles<63);offsets[tiles++]=i;
            if(pagepack){
                assert(repeat && layer[i].address>=map && layer[i].address<map+82);
                layer[i].address=art+128UL+ai*4UL*82+(layer[i].address-map);
            }
        }else if(pagepack){
            assert(layer[i].address>=art && layer[i].address<art+128);
        }
    }
    assert(tiles==40+(scroll!=0));offsets[tiles]=k;
    /* Batch <=32 distinct contiguous words, so all can live in existing
     * map partition at once. Re-read each entry before using it. */
    if(!batch){for(i=0;i<k;i++)push(layer[i]);return;}
    assert(batch<=32);
    start=outn;
    for(b=0;b<tiles;b+=batch){
        e=b+batch;if(e>tiles)e=tiles;
        for(j=b;j<e;j++){push(layer[offsets[j]]);extra++;}
        for(i=offsets[b];i<offsets[e];i++)push(layer[i]);
    }
    /* Verify exact dependency-preserving subsequence, including repeated
     * art words, and prefetched map identity; no original work deleted. */
    for(b=0;b<tiles;b+=batch){
        e=b+batch;if(e>tiles)e=tiles;
        for(j=b;j<e;j++){
            assert(out[start].kind==AGL_RBM_MAP && out[start].address==layer[offsets[j]].address);
            start++;
        }
        for(i=offsets[b];i<offsets[e];i++){
            assert(out[start].kind==layer[i].kind && out[start].address==layer[i].address);start++;
        }
    }
    assert(start==outn);
}
static void make_trace(unsigned int repeat,unsigned int count,unsigned int width,
    unsigned int y,unsigned int scroll,unsigned int phase,unsigned int ai,
    unsigned int batch,int pagepack,size_t *bg_words)
{
    unsigned int aligns[]={0,120,1000};size_t i;
    outn=0;extra=0;
    make_layer(0,repeat,y,scroll,aligns[ai],ai,phase==2,batch,pagepack);
    make_layer(1,repeat,y,scroll,aligns[ai],ai,phase==2,batch,pagepack);
    *bg_words=outn;
    n=0;sprites(count,width,repeat,1,phase,y,aligns[ai]);
    assert(rsg09_pack(trace,&n,2)==AGL_OK);
    for(i=0;i<n;i++)push(trace[i]);
    assert(outn-*bg_words==count*width/4); /* all sprite words visible */
}
typedef struct {unsigned int repeat,count,width,period;} Scene;
static const Scene scenes[]={{1,0,16,8},{1,8,16,8},{1,16,16,8},{1,20,16,8},{1,32,8,8},
                             {0,20,16,8},{1,20,16,16}};
static const unsigned int batches[]={0,2,3,4,5,6,7,8,10,12,16,24,32};
static void label(char *name,const Scene *s,unsigned int batch,int pagepack)
{
    sprintf(name,"%s-%s-b%u-cpu%u",s->repeat?"repeat":"distinct",pagepack?"pagepack":"normal",batch,s->period*50);
}
int main(int argc,char **argv)
{
    unsigned int a,b,p,phase,ai,scroll,y,outtrace=argc==2 && strcmp(argv[1],"--trace")==0;
    size_t bg_words;
    AGLRBMemProfile profile={2,64,32,1024,4,2,160,4,8,0x20000UL,1143};
    RSG09Policy pol={8,4};RSG09Cache cache;TimingReport r;
    unsigned long pass,finish,requests,done,spreq,spdone,add,misses,chains,cpu_min,cpu_max;
    char name[96];
    if(!outtrace)puts("case,sprites,width,lines,pass,finish_ns,requests,completed,sprite_requests,sprite_done,extra_map,misses,chains,min_cpu_done,max_cpu_ns");
    for(a=0;a<sizeof scenes/sizeof scenes[0];a++)for(p=0;p<=1;p++)for(b=0;b<sizeof batches/sizeof batches[0];b++){
        const Scene *s=&scenes[a];unsigned int batch=batches[b];
        if(p && !s->repeat)continue;
        /* RTL replay selection set: baseline, map batch4/32 and
         * conditional page locality; C screening explores all sizes. */
        if(outtrace && !(batch==0 || batch==4 || (!p&&batch==32)))continue;
        if(outtrace && p && !(s->period==8 && (s->count==20||s->count==32)))continue;
        /* CPU800 sensitivity only for 20 medium sprites. */
        label(name,s,batch,p);
        profile.cpu_period=s->period;
        pass=finish=requests=done=spreq=spdone=add=misses=chains=cpu_max=0;cpu_min=10000;
        for(phase=0;phase<3;phase++)for(ai=0;ai<3;ai++)for(scroll=0;scroll<8;scroll+=7)for(y=0;y<8;y++){
            make_trace(s->repeat,s->count,s->width,y,scroll,phase,ai,batch,p,&bg_words);
            if(outtrace){write_trace(name,s->count,s->width,out,outn,bg_words,32,s->period,1,0);continue;}
            rsg09b_reset(&cache);
            assert(timing_sim(&profile,out,outn,&pol,0,&cache,2,1,&r)==AGL_OK);
            assert(r.report.mem.gfx_done<=outn);assert(!r.refresh_overrun);
            pass+=r.report.mem.deadline_met;
            if(r.report.mem.deadline_met&&r.report.mem.gfx_finish>finish)finish=r.report.mem.gfx_finish;
            requests+=outn;done+=r.report.mem.gfx_done;add+=extra;
            spreq+=outn-bg_words;if(r.report.mem.gfx_done>bg_words)spdone+=r.report.mem.gfx_done-bg_words;
            misses+=r.report.mem.gfx_misses;chains+=r.gfx_chain;
            if(r.report.mem.cpu_done<cpu_min)cpu_min=r.report.mem.cpu_done;
            if(r.report.mem.cpu_max_latency>cpu_max)cpu_max=r.report.mem.cpu_max_latency;
        }
        if(!outtrace)printf("%s,%u,%u,144,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu\n",
            name,s->count,s->width,pass,finish*50,requests,done,spreq,spdone,add,misses,chains,cpu_min,cpu_max*50);
    }
    if(outtrace)puts("END 0 0 0 0 0 0 0 0");
    return 0;
}
