#include <stdlib.h>
#define main old_qualification_main
#include "../rsg09b/qualify.c"
#undef main
/* File: group,count,width,period,y,scroll,phase,align,wide,tiles,
 * atlas_count,left_word,right_word,n,bg_words; expected ordered
 * requests then two arrays of actual 16-bit map entry fixtures. */
static unsigned int batch_limit=4;
static AGLRBMemRequest seq[4096];static size_t used;
static unsigned int mapdata[2][64];
static void append(AGLRBMemRequest r){assert(used<4096);seq[used++]=r;}
static void batch_layer(unsigned int l,unsigned int tilew,int repeat,unsigned int y,
 unsigned int scroll,unsigned int phase,unsigned int align,unsigned int tile_count,
 unsigned int atlas_count,unsigned int left,unsigned int right,int directed)
{
    size_t starts[64],count=0,k,b,e,i,t;unsigned int id,x;
    n=0;map_shift=0;
    if(!directed)bg(l,tilew,repeat,y,scroll,3,align,phase==2);
    else for(t=0;t<tile_count;t++){
        req(0x1000UL+l*0x400UL+t*2,AGL_RBM_MAP);
        id=(unsigned int)((t*3+l)%atlas_count);
        for(x=(t==0?left:0)*4;x<(t==tile_count-1?(right+1)*4:tilew);x++)
            req(0x4000UL+l*0x4000UL+align+offset(atlas_count,tilew,tilew,atlas_count,id,y%tilew,x),AGL_RBM_ART);
    }
    assert(rsg09_pack(trace,&n,2)==AGL_OK);
    k=n;
    for(i=0;i<k;i++)if(trace[i].kind==AGL_RBM_MAP){assert(count<63);starts[count++]=i;}
    assert(count==tile_count);starts[count]=k;
    for(t=0;t<count;t++){
        id=directed?(unsigned int)((t*3+l)%atlas_count):repeat?(unsigned int)(t%4):
           phase==2?(unsigned int)((t*2)%atlas_count):(unsigned int)t;
        mapdata[l][t]=id|(((unsigned int)t+3*l+y)%16<<12);
    }
    for(b=0;b<count;b+=batch_limit){e=b+batch_limit;if(e>count)e=count;
        for(t=b;t<e;t++)append(trace[starts[t]]);
        for(i=starts[b];i<starts[e];i++)append(trace[i]);
    }
}
static void emit(const char *name,unsigned int c,unsigned int w,unsigned int period,
 unsigned int y,unsigned int scroll,unsigned int phase,unsigned int align,unsigned int tilew,
 unsigned int tile_count,unsigned int atlas_count,unsigned int left,unsigned int right,int repeat,int directed)
{
    size_t bg_words,i;unsigned int l,t;
    used=0;
    for(l=0;l<2;l++)batch_layer(l,tilew,repeat,y,scroll,phase,align,tile_count,atlas_count,left,right,directed);
    bg_words=used;n=0;sprites(c,w,repeat,1,phase,y,align);assert(rsg09_pack(trace,&n,2)==AGL_OK);
    for(i=0;i<n;i++)append(trace[i]);
    assert(used-bg_words==c*w/4);
    printf("%s %u %u %u %u %u %u %u %u %u %u %u %u %lu %lu\n",name,c,w,period,y,scroll,phase,align,tilew==16,tile_count,atlas_count,left,right,(unsigned long)used,(unsigned long)bg_words);
    for(i=0;i<used;i++)printf("%lu %u\n",seq[i].address/2,seq[i].kind);
    for(l=0;l<2;l++)for(t=0;t<tile_count;t++)printf("%u\n",mapdata[l][t]);
}
int main(int argc,char **argv)
{
    unsigned int c[]={0,8,16,20,32,20,20},w[]={16,16,16,16,8,16,16},aligns[]={0,120,1000};
    unsigned int a,phase,ai,scroll,y,t,wide;
    if(argc!=2)return 2;
    batch_limit=(unsigned int)atoi(argv[1]);
    if(batch_limit!=4 && batch_limit!=8 && batch_limit!=16 && batch_limit!=32)return 2;
    for(a=0;a<7;a++)for(phase=0;phase<3;phase++)for(ai=0;ai<3;ai++)for(scroll=0;scroll<8;scroll+=7)for(y=0;y<8;y++)
        emit(a==5?"distinct-normal-b4-cpu400":a==6?"repeat-normal-b4-cpu800":"repeat-normal-b4-cpu400",
            c[a],w[a],a==6?16:8,y,scroll,phase,aligns[ai],8,40+(scroll!=0),a==5?41:4,scroll/4,1,a!=5,0);
    for(wide=0;wide<=1;wide++)for(t=1;t<=7;t++)
        emit("directed",0,16,8,wide?13:5,0,0,120,wide?16:8,t,7,t==1?0:1,wide?2:1,0,1);
    puts("END 0 0 0 0 0 0 0 0 0 0 0 0 0 0");
    return 0;
}
