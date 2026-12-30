#include "rsg09b.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned long seed=11;
static unsigned long rng(void) {seed=(seed*1664525UL+1013904223UL)&0xffffffffUL;return seed;}
static unsigned char src[4096],dst[4096],visited[4096];
static void atlas(void)
{
    unsigned int count,w,h,g,i,y,x;
    unsigned long a,k,bytes,walk,first,len;
    for(count=1;count<=32;count++)for(w=8;w<=16;w*=2)for(h=8;h<=16;h*=2)
    for(g=1;g<=count;g++) {
        bytes=(unsigned long)count*w*h/2;
        for(k=0;k<bytes;++k)src[k]=(unsigned char)(rng()>>24);
        memset(visited,0,(size_t)bytes);memset(dst,0,(size_t)bytes);
        /* Materialize independently by walking each group, then rows. */
        walk=0;
        for(first=0;first<count;first+=g) {
            len=count-first<g?count-first:g;
            for(y=0;y<h;y++)for(i=0;i<len;i++)for(x=0;x<w;x+=2)
                dst[walk++]=src[((first+i)*h+y)*w/2+x/2];
        }
        assert(walk==bytes);
        for(i=0;i<count;i++)for(y=0;y<h;y++)for(x=0;x<w;x+=2) {
            assert(rsg09b_offset(count,w,h,g,i,y,x,&a)==AGL_OK);
            assert(a<bytes && !visited[a]);visited[a]=1;
            assert(dst[a]==src[((unsigned long)i*h+y)*w/2+x/2]);
            assert(rsg09b_offset(count,w,h,g,i,y,x+1,&k)==AGL_OK && k==a);
        }
        for(k=0;k<bytes;k++)assert(visited[k]);
    }
    a=42;assert(rsg09b_offset(2,15,16,1,0,0,0,&a)==AGL_INVALID_ARGUMENT && a==42);
    assert(rsg09b_offset(2,16,16,3,0,0,0,&a)==AGL_INVALID_ARGUMENT && a==42);
}
int main(void)
{
    AGLRBMemProfile p={2,64,0,1024,4,2,160,4,8,0x20000UL,1143};
    RSG09Policy pol={8,4};RSG09Report r;
    RSG09Cache cache;
    AGLRBMemRequest t[12];
    unsigned int mode,i;
    atlas();
    /* Three pairs alias a conventional modulo-64 slot, full tag preserved. */
    for(i=0;i<12;++i){t[i].address=(i%2)*128UL;t[i].kind=AGL_RBM_ART;}
    for(mode=0;mode<3;++mode) {
        rsg09b_reset(&cache);assert(rsg09b_simulate(&p,t,12,&pol,mode,&cache,&r)==AGL_OK);
        assert(r.mem.deadline_met && r.mem.gfx_misses==(mode==0?12:2));
        assert(rsg09b_simulate(&p,t,12,&pol,mode,&cache,&r)==AGL_OK);
        assert(r.mem.gfx_misses==(mode==0?12:0));
        rsg09b_reset(&cache);assert(rsg09b_simulate(&p,t,12,&pol,mode,&cache,&r)==AGL_OK);
        assert(r.mem.gfx_misses==(mode==0?12:2));
    }
    /* LRU: A,B,A,C,A,B all alias same set; 4 misses. */
    {unsigned int seq[]={0,1,0,2,0,1};
     for(i=0;i<6;i++)t[i].address=seq[i]*128UL;}
    rsg09b_reset(&cache);assert(rsg09b_simulate(&p,t,6,&pol,2,&cache,&r)==AGL_OK);
    assert(r.mem.gfx_misses==4 && r.mem.gfx_hits==2);
    /* Split map/art capacity, same-index disjoint paths. */
    p.map_words=32;t[0].address=0;t[0].kind=AGL_RBM_MAP;t[1].address=128;t[1].kind=AGL_RBM_ART;
    t[2]=t[0];t[3]=t[1];
    for(i=0;i<3;i++) {
        rsg09b_reset(&cache);assert(rsg09b_simulate(&p,t,4,&pol,i,&cache,&r)==AGL_OK);
        assert(r.mem.gfx_misses==2 && r.mem.gfx_hits==2);
    }
    p.map_words=31;assert(rsg09b_simulate(&p,t,4,&pol,2,&cache,&r)==AGL_INVALID_ARGUMENT);
    puts("RSG-09B: 2112 atlas configurations, byte permutation, cache conflict, LRU, warm/reset and split checks PASS");
    return 0;
}
