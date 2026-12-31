#define main original_b_main
#include "../rsg09b/qualify.c"
#undef main
#include "trace.h"
int main(void)
{
    static const struct {const char *name;unsigned int b,tile,repeat,sl,bl,split,warm,pre,period,c,w;} cases[]={
        {"2bg-repeat-conventional",2,8,1,0,0,0,0,0,8,20,16},
        {"2bg-repeat-strip-split",2,8,1,1,3,1,0,0,8,0,16},
        {"2bg-repeat-strip-split",2,8,1,1,3,1,0,0,8,20,16},
        {"2bg-repeat-strip-split",2,8,1,1,3,1,0,0,8,32,8},
        {"1bg-repeat-strip-split",1,8,1,1,3,1,0,0,8,8,16},
        {"1bg-repeat-strip-split",1,8,1,1,3,1,0,0,8,16,16},
        {"1bg-repeat-strip-split",1,8,1,1,3,1,0,0,8,20,16},
        {"1bg-repeat-strip-split",1,8,1,1,3,1,0,0,8,32,8},
        {"1bg-distinct-conventional",1,8,0,0,0,0,0,0,8,20,16},
        {"2bg-distinct-conventional",2,8,0,0,0,0,0,0,8,20,16},
        {"2bg-repeat-strip-split-warm",2,8,1,1,3,1,1,0,8,20,16},
        {"2bg-repeat-strip-split-cpu800",2,8,1,1,3,1,0,0,16,8,16},
        {"2bg-repeat-strip-split-cpu800",2,8,1,1,3,1,0,0,16,20,16},
        {"2bg-distinct-16tile-colored-prefetch",2,16,0,0,0,1,1,1,8,16,16}};
    unsigned int aligns[]={0,120,1000};
    unsigned int i,phase,align,scroll,line,l,t;size_t bg_words;
    for(i=0;i<sizeof cases/sizeof cases[0];i++){
        map_shift=cases[i].pre?32:0;
        for(phase=0;phase<3;phase++)for(align=0;align<3;align++)
        for(scroll=0;scroll<cases[i].tile;scroll+=cases[i].tile-1){
            if(cases[i].pre){
                n=0;for(l=0;l<2;l++)for(t=0;t<20+(scroll!=0);t++)
                    req(0x1000UL+l*0x400UL+l*map_shift+t*2,AGL_RBM_MAP);
                write_trace(cases[i].name,cases[i].c,cases[i].w,trace,n,n,32,cases[i].period,1,1);
            }
            for(line=0;line<8;line++){
                n=0;bg(0,cases[i].tile,cases[i].repeat,line,scroll,cases[i].bl,aligns[align],phase==2);
                if(cases[i].b==2)bg(1,cases[i].tile,cases[i].repeat,line,scroll,cases[i].bl,aligns[align],phase==2);
                bg_words=n;assert(rsg09_pack(trace,&bg_words,2)==AGL_OK);n=bg_words;
                sprites(cases[i].c,cases[i].w,cases[i].repeat,cases[i].sl,phase,line,aligns[align]);
                assert(rsg09_pack(trace,&n,2)==AGL_OK);
                write_trace(cases[i].name,cases[i].c,cases[i].w,trace,n,bg_words,cases[i].split?32:0,
                    cases[i].period,!cases[i].warm||(!line&&!cases[i].pre),0);
            }
        }
    }
    puts("END 0 0 0 0 0 0 0 0");
    return 0;
}
