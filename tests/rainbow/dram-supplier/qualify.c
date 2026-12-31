/* Uses AGL-09E synthetic memory arbiter, NOT a physical chip model. */
#define main original_qualification
#include "qualify_agl09d.c"
#undef main
int main(void) {
    static const char *names[]={"single-bg","two-bg-16-sprites-repeated","two-bg-16-sprites-distinct","one-bg-eight-sprites"};
    static const unsigned int cases[]={0,1,2,4};
    static const char *parts[]={"NEC-minimum-rounded","Hitachi-minimum-rounded","both-guarded"};
    static const unsigned long random[]={3,3,4},page[]={1,2,2};
    AGLRBMemProfile p={2,64,0,1024,3,1,160,3,8,0x20000UL,1143};
    AGLRBMemReport r;
    unsigned int a,b,packed;
    size_t i,k;
    bus=2;
    puts("profile,scene,packed,requests,completed,finish_ns,meet_deadline");
    for(a=0;a<3;a++) for(b=0;b<4;b++) for(packed=0;packed<2;packed++) {
        p.random_ticks=random[a]; p.page_ticks=page[a]; p.refresh_ticks=random[a];
        build(cases[b],1);
        if(packed) {
            k=0;
            for(i=0;i<n;i++) {
                if(k && trace[k-1].kind==trace[i].kind && trace[k-1].address/bus==trace[i].address/bus) continue;
                trace[k++]=trace[i];
            }
            n=k;
        }
        assert(agl_rb_mem_simulate(&p,trace,n,&r)==AGL_OK);
        printf("%s,%s,%u,%lu,%lu,%lu,%d\n",parts[a],names[b],packed,(unsigned long)n,r.gfx_done,r.gfx_finish*50,r.deadline_met);
    }
    return 0;
}
