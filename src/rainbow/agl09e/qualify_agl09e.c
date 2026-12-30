/* Reuse 09D synthetic trace generator without altering previous results. */
#define main qualify09d_main
#include "qualify_agl09d.c"
#undef main
int main(void)
{
    static const char *names[]={"one-bg-repeated","two-bg-sprites-repeated","two-bg-sprites-distinct","affine-bilinear","one-bg-eight-sprites","640-index4-linear"};
    static const char *profiles[]={"optimistic","rounded","guarded","slow"};
    static const unsigned long random_ticks[]={3,4,4,5},page_ticks[]={1,1,2,2},refresh_ticks[]={3,4,4,5};
    unsigned int s,t,cfg,margin,packed;
    size_t i,k;
    unsigned long horizon;
    AGLRBMemReport r;
    AGLRBMemProfile p={2,64,0,1024,3,1,160,3,8,0x20000UL,1270};
    puts("scenario,config,bus_bits,cpu_period,cache_words,map_words,timing,packed_run,random_ns,page_ns,refresh_ns,window_ns,requests,complete,finish_ns,pass,cpu_arrived,cpu_done,cpu_peak_ns,cpu_pending_ns");
    for(s=0;s<6;++s) for(cfg=0;cfg<5;++cfg) for(t=0;t<4;++t) for(margin=0;margin<2;++margin) for(packed=0;packed<2;++packed) {
        static const char *configs[]={"lite8-shared","lite16-shared","lite16-dedicated","full32-shared","full32-dedicated"};
        if(packed && s>=3 && s!=4) continue;
        bus=cfg==0?1:cfg<3?2:4;p.bus_bytes=bus;
        p.cache_words=cfg==0?128:cfg<3?64:256;p.map_words=cfg>=3?128:0;
        p.cpu_period=(cfg==2 || cfg==4)?0:8;
        p.random_ticks=random_ticks[t];p.page_ticks=page_ticks[t];p.refresh_ticks=refresh_ticks[t];
        /* A 512-word page is a candidate, byte geometry varies by bus. */
        p.page_bytes=512UL*bus;
        horizon=s==5?635:1270;p.deadline_ticks=margin?horizon*9/10:horizon;
        if(s==5) {n=0;bytes(0x4000UL,320,AGL_RBM_ART);}
        else build(s,1);
        /* Candidate local word latch: suppress consecutive equal bus
           word requests of same type. Not a full compute schedule; no
           pipeline issue/read-after-write hazards modeled. */
        if(packed && s!=3) {
            k=0;
            for(i=0;i<n;++i) {
                if(k && trace[k-1].kind==trace[i].kind &&
                   trace[k-1].address/bus==trace[i].address/bus) continue;
                trace[k++]=trace[i];
            }
            n=k;
        }
        assert(agl_rb_mem_simulate(&p,trace,n,&r)==AGL_OK);
        printf("%s,%s,%u,%lu,%u,%u,%s,%u,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%d,%lu,%lu,%lu,%lu\n",
            names[s],configs[cfg],bus*8,p.cpu_period,p.cache_words,p.map_words,profiles[t],packed,
            p.random_ticks*50,p.page_ticks*50,p.refresh_ticks*50,p.deadline_ticks*50,(unsigned long)n,
            r.gfx_done,r.gfx_finish*50,r.deadline_met,r.cpu_arrived,r.cpu_done,r.cpu_max_latency*50,r.cpu_pending_age*50);
    }
    return 0;
}
