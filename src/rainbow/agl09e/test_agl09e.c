/* Executable clocked C oracle and independently encoded priority table.
   Generates compact RTL test vectors; C pass does not mean RTL passed. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {unsigned int owner,last_cpu;} Arb;
static unsigned int step(Arb *s,unsigned int req,unsigned int ready,
                         unsigned int done,unsigned int reset)
{
    unsigned int grant=0;
    if(!reset && !s->owner && ready) {
        if(req&4u) grant=4;
        else if((req&2u) && (!(req&1u) || s->last_cpu)) grant=2;
        else if(req&1u) grant=1;
    }
    if(reset) {s->owner=0;s->last_cpu=1;}
    else if(s->owner) {if(done) s->owner=0;}
    else if(grant) {
        s->owner=grant;
        if(grant!=4) s->last_cpu=(grant==1);
    }
    return grant;
}
static unsigned int oracle(Arb *s,unsigned int req,unsigned int ready,
                           unsigned int done,unsigned int reset)
{
    static const unsigned int cpu_last[8]={0,1,2,2,4,4,4,4};
    static const unsigned int gfx_last[8]={0,1,2,1,4,4,4,4};
    unsigned int g=0;
    if(reset) {s->owner=0;s->last_cpu=1;return 0;}
    if(s->owner!=0) {if(done) s->owner=0;return 0;}
    if(ready) g=(s->last_cpu?cpu_last:gfx_last)[req];
    s->owner=g;
    if(g==1) s->last_cpu=1;
    if(g==2) s->last_cpu=0;
    return g;
}
int main(int argc,char **argv)
{
    static const unsigned int owners[]={0,1,2,4};
    unsigned int a,b,i,req,ready,done,reset,g,h;
    unsigned long transitions=0,seed=1;
    Arb s,o,prior;
    FILE *out=NULL;
    /* Enumerate every legal internal state and all input combinations. */
    for(a=0;a<4;++a) for(b=0;b<2;++b) for(i=0;i<64;++i) {
        s.owner=owners[a];s.last_cpu=b;o=s;prior=s;
        req=i&7;ready=(i>>3)&1;done=(i>>4)&1;reset=(i>>5)&1;
        g=step(&s,req,ready,done,reset);h=oracle(&o,req,ready,done,reset);
        assert(g==h && s.owner==o.owner && s.last_cpu==o.last_cpu);
        assert((g&req)==g && (g==0 || g==1 || g==2 || g==4));
        if(prior.owner && !reset) assert(g==0 && s.owner==(done?0:prior.owner));
        ++transitions;
    }
    if(argc==2) {out=fopen(argv[1],"w");assert(out);}
    s.owner=o.owner=0;s.last_cpu=o.last_cpu=1;
    for(i=0;i<16384;++i) {
        seed=(seed*1664525UL+1013904223UL)&0xffffffffUL;
        req=(unsigned int)((seed>>16)&7UL);
        ready=(unsigned int)((seed>>19)&1UL);
        done=(unsigned int)((seed>>20)&1UL);
        reset=i%127==0;
        /* Directed persistent CPU/GFX contest and refresh runs. */
        if(i<32) {req=(i>=16 && i<20)?7:3;ready=done=1;reset=i==0;}
        g=step(&s,req,ready,done,reset);h=oracle(&o,req,ready,done,reset);
        assert(g==h && s.owner==o.owner && s.last_cpu==o.last_cpu);
        if(out) fprintf(out,"%u %u %u %u %u %u\n",req,ready,done,reset,g,s.owner);
        ++transitions;
    }
    if(out) assert(fclose(out)==0);
    printf("AGL-09E: %lu clocked C arbitration transitions matched priority-table oracle\n",transitions);
    return 0;
}
