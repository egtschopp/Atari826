#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long frames, points;
static unsigned int art(int which, long x, long y)
{
    unsigned int v=(unsigned int)((x+3*y)%7);
    if(which<2) return v;
    if(which==2) return v*31u;
    return v*4095u;
}

static unsigned int pal_color(unsigned int address,int which)
{
    return address*97u+(which==2?17u:0u);
}

/* Independent oracle enumerates objects in ordinary list order and
   selects a later contributor on equality. Art generated separately
   from production nibble decoding. */
static const AGLObject *oracle(const AGLObjectList *list,
    const AGLObject *all,long x,long y,unsigned int *raw,unsigned int *color)
{
    const AGLObject *winner=NULL,*o;
    unsigned int v,bank;
    int which, winwhich=0;
    size_t k;
    long sx,sy;
    *raw=0;
    *color=0x1234;
    for(k=0;k<list->count;++k) {
        o=list->objects[k];
        if(x<o->x || y<o->y || x>=o->x+(long)o->width ||
           y>=o->y+(long)o->height) continue;
        which=(int)(o-all);
        sx=o->sx+x-o->x;
        sy=o->sy+y-o->y;
        v=art(which,sx,sy);
        if(o->key_enabled && v==o->key) continue;
        if(winner==NULL || o->priority>=winner->priority) {
            winner=o; *raw=v; winwhich=which;
        }
    }
    if(winner!=NULL) {
        if(winwhich<2) {
            bank=winner->palette_bank;
            if(bank==AGL_PALETTE_INHERIT) bank=3;
            *color=pal_color(16u*bank+*raw,0);
        } else if(winwhich==2) *color=pal_color(*raw,2);
        else *color=*raw;
    }
    return winner;
}

static void matrix(void)
{
    unsigned char a[40],b[40],c[60],d[90],expected[90];
    unsigned char ac[40],bc[40],cc[60];
    AGLPalette p,q;
    AGLSurface s[3],dst;
    AGLContext ctx;
    AGLObject o[4];
    const AGLObject *refs[4],*winner;
    AGLObjectList list;
    AGLObjectPixel sample;
    unsigned int i,j,priority,mask,raw,color;
    int shift,order,n,which;
    long x,y;
    memset(a,0xa5,sizeof a);memset(b,0x5a,sizeof b);memset(c,0xa5,sizeof c);
    assert(agl_surface_init(&s[0],6,4,AGL_INDEX4,5,a+1,38)==AGL_OK);
    assert(agl_surface_init(&s[1],6,4,AGL_INDEX8,8,b+1,38)==AGL_OK);
    assert(agl_surface_init(&s[2],6,4,AGL_RGB555,14,c+1,58)==AGL_OK);
    assert(agl_surface_init(&dst,5,5,AGL_RGB555,15,d+1,88)==AGL_OK);
    assert(agl_palette_init(&p)==AGL_OK && agl_palette_init(&q)==AGL_OK);
    for(i=0;i<256;++i) {
        assert(agl_palette_set(&p,i,pal_color(i,0))==AGL_OK);
        assert(agl_palette_set(&q,i,pal_color(i,2))==AGL_OK);
    }
    assert(agl_surface_set_palette(&s[0],&p,3)==AGL_OK);
    assert(agl_surface_set_palette(&s[1],&q,0)==AGL_OK);
    assert(agl_context_init(&ctx)==AGL_OK);
    for(which=0;which<3;++which) {
        assert(agl_set_target(&ctx,&s[which])==AGL_OK);
        for(y=0;y<4;++y) for(x=0;x<6;++x)
            assert(agl_put_pixel(&ctx,x,y,art(which==0?0:which+1,x,y))==AGL_OK);
    }
    for(y=0;y<4;++y) for(x=0;x<6;++x) s[2].pixels[y*14+x*2+1]|=0x80u;
    memcpy(ac,a,sizeof a);memcpy(bc,b,sizeof b);memcpy(cc,c,sizeof c);
    assert(agl_object_init(&o[0],&s[0],1,0,4,4)==AGL_OK);
    assert(agl_object_init(&o[1],&s[0],0,1,6,3)==AGL_OK);
    assert(agl_object_init(&o[2],&s[1],2,0,4,4)==AGL_OK);
    assert(agl_object_init(&o[3],&s[2],0,0,5,4)==AGL_OK);
    assert(agl_object_set_palette_bank(&o[1],15)==AGL_OK);
    for(shift=-3;shift<=3;++shift) {
      assert(agl_object_set_position(&o[0],shift,0)==AGL_OK);
      assert(agl_object_set_position(&o[1],1,shift)==AGL_OK);
      assert(agl_object_set_position(&o[2],-shift,1)==AGL_OK);
      assert(agl_object_set_position(&o[3],2,2-shift)==AGL_OK);
      for(priority=0;priority<16;++priority) {
        for(i=0;i<4;++i)
          assert(agl_object_set_priority(&o[i],(priority>>i)&1u)==AGL_OK);
        for(mask=0;mask<16;++mask) {
          for(i=0;i<4;++i)
            assert(agl_object_set_transparency(&o[i],(int)((mask>>i)&1u),0)==AGL_OK);
          for(order=0;order<8;++order) {
            for(n=0;n<4;++n) {
              j=(unsigned int)((order<4?n:3-n)+order)%4u;
              refs[n]=&o[j];
            }
            assert(agl_object_list_init(&list,refs,4)==AGL_OK);
            memset(d,0xa5,sizeof d);memcpy(expected,d,sizeof d);
            for(y=0;y<5;++y) for(x=0;x<5;++x) {
              winner=oracle(&list,o,x,y,&raw,&color);
              assert(agl_object_list_sample(&list,x,y,&sample)==AGL_OK);
              assert(sample.object==winner && sample.raw==raw);
              expected[1+y*15+x*2]=(unsigned char)(color&255u);
              expected[2+y*15+x*2]=(unsigned char)(color>>8);
              ++points;
            }
            assert(agl_compose(&list,&dst,0x1234)==AGL_OK);
            assert(memcmp(d,expected,sizeof d)==0);
            assert(memcmp(a,ac,sizeof a)==0 && memcmp(b,bc,sizeof b)==0 &&
                   memcmp(c,cc,sizeof c)==0);
            ++frames;
          }
        }
      }
    }
}

static void boundaries(void)
{
    unsigned char data[8]={1,1,1,1,1,1,1,1};
    unsigned char dstdata[14],before[14],rgb[12];
    AGLSurface missing,dst,front;
    AGLObject a,b;
    AGLObjectList list;
    AGLObjectPixel pixel;
    const AGLObject *refs[3];
    size_t i;
    memset(dstdata,0xa5,sizeof dstdata);memcpy(before,dstdata,sizeof dstdata);
    memset(rgb,0,sizeof rgb);
    assert(agl_surface_init(&missing,2,2,AGL_INDEX8,0,data,8)==AGL_OK);
    assert(agl_surface_init(&dst,2,2,AGL_RGB555,6,dstdata+1,12)==AGL_OK);
    assert(agl_surface_init(&front,2,2,AGL_RGB555,6,rgb,12)==AGL_OK);
    assert(agl_object_init(&a,&missing,0,0,2,2)==AGL_OK);
    assert(agl_object_init(&b,&front,0,0,2,2)==AGL_OK);
    refs[0]=&a;refs[1]=&b;refs[2]=&b;
    assert(agl_object_list_init(&list,refs,3)==AGL_OK);
    assert(agl_object_list_sample(&list,0,0,&pixel)==AGL_OK && pixel.object==&b);
    assert(agl_object_set_priority(&b,255)==AGL_OK);
    assert(agl_compose(&list,&dst,0x7fff)==AGL_OK); /* hidden missing palette */
    assert(dstdata[1]==0 && dstdata[2]==0);
    memcpy(dstdata,before,sizeof before);
    assert(agl_object_set_position(&b,-1,0)==AGL_OK); /* missing wins later */
    assert(agl_compose(&list,&dst,0)==AGL_NO_PALETTE);
    assert(memcmp(dstdata,before,sizeof before)==0);
    assert(agl_object_set_transparency(&a,1,1)==AGL_OK);
    assert(agl_compose(&list,&dst,0x7fff)==AGL_OK);
    assert(dstdata[1]==0 && dstdata[2]==0 && dstdata[3]==255 && dstdata[4]==127);
    assert(agl_object_list_init(&list,NULL,0)==AGL_OK);
    assert(agl_object_list_sample(&list,0,0,&pixel)==AGL_OK &&
           pixel.object==NULL && pixel.raw==0);
    assert(agl_compose(&list,&dst,0x1234)==AGL_OK);
    for(i=0;i<2;++i) {
      assert(dstdata[1+6*i]==0x34 && dstdata[2+6*i]==0x12);
      assert(dstdata[3+6*i]==0x34 && dstdata[4+6*i]==0x12);
      assert(dstdata[5+6*i]==0xa5 && dstdata[6+6*i]==0xa5);
    }
    memcpy(before,dstdata,sizeof before);
    assert(agl_object_list_init(&list,NULL,1)==AGL_INVALID_ARGUMENT);
    assert(list.objects==NULL && list.count==0);
    assert(agl_object_list_init(NULL,refs,3)==AGL_INVALID_ARGUMENT);
    assert(agl_object_list_sample(NULL,0,0,&pixel)==AGL_INVALID_ARGUMENT);
    assert(agl_object_list_sample(&list,0,0,NULL)==AGL_INVALID_ARGUMENT);
    assert(agl_object_list_sample(&list,-1,0,&pixel)==AGL_OUT_OF_BOUNDS);
    assert(pixel.object==NULL && pixel.raw==0);
    assert(agl_compose(NULL,&dst,0)==AGL_INVALID_ARGUMENT);
    assert(agl_compose(&list,NULL,0)==AGL_INVALID_ARGUMENT);
    assert(agl_compose(&list,&dst,0x8000u)==AGL_INVALID_COLOR);
    assert(agl_compose(&list,&missing,0)==AGL_UNSUPPORTED_FORMAT);
    refs[1]=NULL;
    assert(agl_object_list_init(&list,refs,3)==AGL_INVALID_ARGUMENT);
    assert(list.objects==NULL && list.count==0);
    refs[1]=&b;
    assert(agl_object_list_init(&list,refs,3)==AGL_OK);
    refs[1]=NULL; /* array is live; changed between operations */
    assert(agl_object_list_sample(&list,0,0,&pixel)==AGL_INVALID_ARGUMENT);
    assert(agl_compose(&list,&dst,0)==AGL_INVALID_ARGUMENT);
    refs[1]=&b;
    assert(agl_compose(&list,&front,0)==AGL_INVALID_ARGUMENT);
    assert(memcmp(dstdata,before,sizeof before)==0);
}

int main(void)
{
    matrix();boundaries();
    printf("AGL-05E: %lu frames, %lu raw winner/color points passed; boundaries passed.\n",
           frames,points);
    return 0;
}
