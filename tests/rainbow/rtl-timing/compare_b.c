#define main original_b_main
#include "../rsg09b/qualify.c"
#undef main
#include "study.h"
int main(void)
{
    static const struct {const char *name;unsigned int b,tile,repeat,sl,bl,split,warm,prefetch,period;} cases[]={
        {"2bg-repeat-conventional",2,8,1,0,0,0,0,0,8},
        {"2bg-repeat-strip-split",2,8,1,1,3,1,0,0,8},
        {"1bg-distinct-conventional",1,8,0,0,0,0,0,0,8},
        {"2bg-distinct-conventional",2,8,0,0,0,0,0,0,8},
        {"2bg-distinct-strip-split",2,8,0,1,3,1,0,0,8},
        {"2bg-distinct-16tile-colored-prefetch",2,16,0,0,0,1,1,1,8},
        {"1bg-repeat-strip-split",1,8,1,1,3,1,0,0,8},
        {"2bg-repeat-strip-split-warm",2,8,1,1,3,1,1,0,8},
        {"2bg-repeat-strip-split-cpu800",2,8,1,1,3,1,0,0,16},
        {"2bg-distinct-16tile-colored-prefetch-cpu800",2,16,0,0,0,1,1,1,16}};
    unsigned int counts[]={0,8,16,20,24,32,32},widths[]={16,16,16,16,16,16,8},aligns[]={0,120,1000};
    AGLRBMemProfile p={2,64,0,1024,4,2,160,4,8,0x20000UL,1143};
    RSG09Policy pol={8,4};RSG09Cache cache;TimingReport r;Study s;
    unsigned int i,v,c,phase,align,scroll,line,l,t;size_t bg_words;
    heading();
    for(i=0;i<sizeof cases/sizeof cases[0];i++)for(c=0;c<7;c++)for(v=0;v<5;v++){
        memset(&s,0,sizeof s);p.map_words=cases[i].split?32:0;map_shift=cases[i].prefetch?32:0;p.cpu_period=cases[i].period;
        for(phase=0;phase<3;phase++)for(align=0;align<3;align++)for(scroll=0;scroll<cases[i].tile;scroll+=cases[i].tile-1){
            rsg09b_reset(&cache);
            if(cases[i].prefetch){
                n=0;for(l=0;l<2;l++)for(t=0;t<20+(scroll!=0);t++)req(0x1000UL+l*0x400UL+l*map_shift+t*2,AGL_RBM_MAP);
                simulate(&p,trace,n,&pol,0,&cache,v,&r);assert(r.report.mem.deadline_met);
                if(r.report.mem.gfx_finish>s.pre)s.pre=r.report.mem.gfx_finish;
            }
            for(line=0;line<8;line++){
                if(!cases[i].warm)rsg09b_reset(&cache);
                n=0;bg(0,cases[i].tile,cases[i].repeat,line,scroll,cases[i].bl,aligns[align],phase==2);
                if(cases[i].b==2)bg(1,cases[i].tile,cases[i].repeat,line,scroll,cases[i].bl,aligns[align],phase==2);
                bg_words=n;
                assert(rsg09_pack(trace,&bg_words,2)==AGL_OK);n=bg_words;
                sprites(counts[c],widths[c],cases[i].repeat,cases[i].sl,phase,line,aligns[align]);
                assert(rsg09_pack(trace,&n,2)==AGL_OK);
                simulate(&p,trace,n,&pol,0,&cache,v,&r);record(&s,&r,n,bg_words);
            }
        }
        emit(cases[i].name,counts[c],widths[c],v,&s);
    }
    return 0;
}
