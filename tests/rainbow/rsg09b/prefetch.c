#define main qualification_main
#include "qualify.c"
#undef main
/* Map-only prefetch in a separately available service window, then first
 * visible line. This is not a claim of free HBLANK or row-boundary service. */
int main(void)
{
    AGLRBMemProfile p={2,64,32,1024,4,2,160,4,8,0x20000UL,1143};
    RSG09Policy pol={8,4};RSG09Cache cache;RSG09Report pre,r;
    unsigned int mode,phase,align,scroll,c,l,t,pass,shift,line,allpass;
    unsigned int counts[]={16,20,32},widths[]={16,16,8},aligns[]={0,120,1000}, shifts[]={0,16,32,40,42,48,64};
    unsigned long maxpre,maxline,maxcpu,mincpu;
    puts("sprites,width,cache_mode,map_shift,first_pass,cases,all_pass,total_lines,worst_prefetch_ns,max_completed_line_ns,max_cpu_ns,min_cpu_done");
    for(c=0;c<3;c++)for(mode=0;mode<3;mode++)for(shift=0;shift<7;shift++){
        map_shift=shifts[shift];
        maxpre=maxline=maxcpu=pass=allpass=0;mincpu=1000;
        for(phase=0;phase<3;phase++)for(align=0;align<3;align++)for(scroll=0;scroll<16;scroll+=15){
            rsg09b_reset(&cache);n=0;
            for(l=0;l<2;l++)for(t=0;t<20+(scroll!=0);t++)req(0x1000UL+l*0x400UL+l*map_shift+t*2,AGL_RBM_MAP);
            assert(rsg09b_simulate(&p,trace,n,&pol,mode,&cache,&pre)==AGL_OK);
            assert(pre.mem.deadline_met);
            for(line=0;line<8;line++){
            n=0;bg(0,16,0,line,scroll,0,aligns[align],phase==2);bg(1,16,0,line,scroll,0,aligns[align],phase==2);
            sprites(counts[c],widths[c],0,0,phase,line,aligns[align]);
            assert(rsg09_pack(trace,&n,2)==AGL_OK);
            assert(rsg09b_simulate(&p,trace,n,&pol,mode,&cache,&r)==AGL_OK);
            if(!line)pass+=r.mem.deadline_met;
            allpass+=r.mem.deadline_met;
            if(pre.mem.gfx_finish>maxpre)maxpre=pre.mem.gfx_finish;
            if(r.mem.gfx_finish>maxline)maxline=r.mem.gfx_finish;
            if(r.mem.cpu_max_latency>maxcpu)maxcpu=r.mem.cpu_max_latency;
            if(r.mem.cpu_done<mincpu)mincpu=r.mem.cpu_done;
            }
        }
        printf("%u,%u,%u,%u,%u,18,%u,144,%lu,%lu,%lu,%lu\n",counts[c],widths[c],mode,map_shift,pass,allpass,maxpre*50,maxline*50,maxcpu*50,mincpu);
    }
    return 0;
}
