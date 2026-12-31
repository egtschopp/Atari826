#define main original_a_main
#include "../rsg09a/qualify.c"
#undef main
#include "trace.h"
int main(void)
{
    static const struct {const char *name;unsigned int b,c,w,repeat,atlas,stagger;} cases[]={
        {"1bg-repeat-conventional",1,8,16,1,0,0},
        {"2bg-repeat-conventional",2,16,16,1,0,0},
        {"2bg-repeat-atlas-equal",2,20,16,1,1,0},
        {"2bg-repeat-atlas-stagger",2,20,16,1,1,1},
        {"2bg-repeat-atlas-stagger",2,32,8,1,1,1},
        {"1bg-distinct-atlas-stagger",1,20,16,0,1,1},
        {"2bg-distinct-atlas-stagger",2,20,16,0,1,1}};
    unsigned int i,y,scroll;size_t k,bg_words;
    for(i=0;i<sizeof cases/sizeof cases[0];i++)
        for(y=0;y<16;y+=5)for(scroll=0;scroll<2;scroll++){
            n=0;bg(0,cases[i].repeat,y,scroll);if(cases[i].b==2)bg(1,cases[i].repeat,y,scroll);
            memcpy(trace,raw,n*sizeof raw[0]);bg_words=n;assert(rsg09_pack(trace,&bg_words,2)==AGL_OK);
            spr(cases[i].c,cases[i].w,cases[i].repeat,cases[i].atlas,cases[i].stagger,y);
            memcpy(trace,raw,n*sizeof raw[0]);k=n;assert(rsg09_pack(trace,&k,2)==AGL_OK);
            write_trace(cases[i].name,cases[i].c,cases[i].w,trace,k,bg_words,0,8,1,0);
        }
    puts("END 0 0 0 0 0 0 0 0");
    return 0;
}
