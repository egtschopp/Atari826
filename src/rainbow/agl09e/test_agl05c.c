#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long cases;
static unsigned int colors[3][4] = {
    {0,1,7,15}, {0,1,127,255}, {0,1,0x4210,0x7fff}
};
static AGLFormat formats[3] = {AGL_INDEX4,AGL_INDEX8,AGL_RGB555};

static unsigned int art(int which, int fmt, long sx, long sy)
{
    return colors[fmt][(sx+2*sy+which)%4];
}

/* Independent visibility oracle: enumerate each art pixel. */
static int oracle(const AGLObject *o,int which,int fmt,long x,long y,
                  unsigned int *raw)
{
    long i,j;
    unsigned int v;
    for(j=0;j<(long)o->height;++j)
        for(i=0;i<(long)o->width;++i)
            if(o->x+i==x && o->y+j==y) {
                v=art(which,fmt,o->sx+i,o->sy+j);
                if(o->key_enabled && v==o->key) return 0;
                *raw=v;
                return 1;
            }
    return 0;
}

static void compare(int fa,int fb)
{
    unsigned char ap[64],bp[64],ac[64],bc[64];
    AGLSurface as,bs;
    AGLContext c;
    AGLObject a,b,old_a,old_b;
    AGLObjectPixel p;
    long x,y,ax,ay,bx,by,i,j;
    unsigned int pa,pb,va,vb;
    int ka,kb,ha,hb;
    memset(ap,0xa5,sizeof ap); memset(bp,0x5a,sizeof bp);
    assert(agl_surface_init(&as,5,4,formats[fa],11,ap+1,62)==AGL_OK);
    assert(agl_surface_init(&bs,5,4,formats[fb],11,bp+1,62)==AGL_OK);
    assert(agl_context_init(&c)==AGL_OK);
    assert(agl_set_target(&c,&as)==AGL_OK);
    for(j=0;j<4;++j) for(i=0;i<5;++i)
        assert(agl_put_pixel(&c,i,j,art(0,fa,i,j))==AGL_OK);
    assert(agl_set_target(&c,&bs)==AGL_OK);
    for(j=0;j<4;++j) for(i=0;i<5;++i)
        assert(agl_put_pixel(&c,i,j,art(1,fb,i,j))==AGL_OK);
    if(fa==2) for(j=0;j<4;++j) for(i=0;i<5;++i)
        as.pixels[j*as.stride+i*2+1]|=0x80u;
    if(fb==2) for(j=0;j<4;++j) for(i=0;i<5;++i)
        bs.pixels[j*bs.stride+i*2+1]|=0x80u;
    memcpy(ac,ap,sizeof ap); memcpy(bc,bp,sizeof bp);
    assert(agl_object_init(&a,&as,1,1,3,3)==AGL_OK);
    assert(agl_object_init(&b,&bs,0,0,4,2)==AGL_OK);
    for(ay=-2;ay<=2;++ay) for(ax=-2;ax<=2;++ax)
      for(by=-1;by<=1;++by) for(bx=-1;bx<=1;++bx) {
        assert(agl_object_set_position(&a,ax,ay)==AGL_OK);
        assert(agl_object_set_position(&b,bx,by)==AGL_OK);
        for(pa=0;pa<=1;++pa) for(pb=0;pb<=1;++pb) {
          assert(agl_object_set_priority(&a,pa)==AGL_OK);
          assert(agl_object_set_priority(&b,pb)==AGL_OK);
          for(ka=-1;ka<4;++ka) for(kb=-1;kb<4;++kb) {
            assert(agl_object_set_transparency(&a,ka>=0,
                   colors[fa][ka<0?0:ka])==AGL_OK);
            assert(agl_object_set_transparency(&b,kb>=0,
                   colors[fb][kb<0?0:kb])==AGL_OK);
            old_a=a;old_b=b;
            for(y=0;y<5;++y) for(x=0;x<6;++x) {
                va=vb=0;
                ha=oracle(&a,0,fa,x,y,&va);
                hb=oracle(&b,1,fb,x,y,&vb);
                assert(agl_object_sample(&a,x,y,&p)==AGL_OK);
                assert(p.object==(ha?&a:NULL) && p.raw==(ha?va:0));
                assert(agl_object_pick(&a,&b,x,y,&p)==AGL_OK);
                if(hb && (!ha || pb>=pa))
                    assert(p.object==&b && p.raw==vb);
                else if(ha) assert(p.object==&a && p.raw==va);
                else assert(p.object==NULL && p.raw==0);
                ++cases;
            }
            assert(a.source==old_a.source && a.sx==old_a.sx &&
                   a.sy==old_a.sy && a.width==old_a.width &&
                   a.height==old_a.height && a.x==old_a.x &&
                   a.y==old_a.y && a.priority==old_a.priority &&
                   a.key==old_a.key && a.key_enabled==old_a.key_enabled);
            assert(b.source==old_b.source && b.sx==old_b.sx &&
                   b.sy==old_b.sy && b.width==old_b.width &&
                   b.height==old_b.height && b.x==old_b.x &&
                   b.y==old_b.y && b.priority==old_b.priority &&
                   b.key==old_b.key && b.key_enabled==old_b.key_enabled);
            assert(memcmp(ap,ac,sizeof ap)==0 && memcmp(bp,bc,sizeof bp)==0);
          }
        }
      }
}

static void boundaries(void)
{
    unsigned char art_data[2]={0x01,0x10};
    AGLSurface s;
    AGLPalette pal;
    AGLObject a,b;
    AGLObjectPixel p;
    assert(agl_surface_init(&s,4,1,AGL_INDEX4,0,art_data,2)==AGL_OK);
    assert(agl_palette_init(&pal)==AGL_OK);
    assert(agl_surface_set_palette(&s,&pal,0)==AGL_OK);
    assert(agl_object_init(&a,&s,0,0,2,1)==AGL_OK);
    assert(agl_object_init(&b,&s,2,0,2,1)==AGL_OK);
    assert(a.priority==0 && a.key_enabled==0 && a.key==0);
    assert(agl_object_pick(&a,&b,0,0,&p)==AGL_OK && p.object==&b && p.raw==1);
    assert(agl_object_set_priority(&a,255)==AGL_OK);
    assert(agl_object_pick(&a,&b,0,0,&p)==AGL_OK && p.object==&a && p.raw==0);
    assert(agl_object_set_transparency(&a,1,0)==AGL_OK);
    /* Both indices resolve to black, but only zero is keyed. */
    assert(agl_object_pick(&a,&b,0,0,&p)==AGL_OK && p.object==&b && p.raw==1);
    assert(agl_object_set_transparency(&b,1,1)==AGL_OK);
    assert(agl_object_pick(&a,&b,0,0,&p)==AGL_OK && p.object==NULL && p.raw==0);
    assert(agl_object_set_transparency(&a,0,0)==AGL_OK);
    assert(agl_object_pick(&a,&b,0,0,&p)==AGL_OK && p.object==&a && p.raw==0);
    assert(agl_object_set_priority(&a,256)==AGL_OUT_OF_BOUNDS && a.priority==255);
    assert(agl_object_set_priority(NULL,1)==AGL_INVALID_ARGUMENT);
    assert(agl_object_set_transparency(&a,2,0)==AGL_INVALID_ARGUMENT);
    assert(agl_object_set_transparency(&a,0,16)==AGL_INVALID_COLOR);
    assert(agl_object_set_transparency(NULL,1,0)==AGL_INVALID_ARGUMENT);
    assert(a.key_enabled==0 && a.key==0);
    assert(agl_object_sample(&a,-1,0,&p)==AGL_OUT_OF_BOUNDS);
    assert(agl_object_pick(&a,NULL,0,0,&p)==AGL_INVALID_ARGUMENT);
    assert(agl_object_pick(NULL,&b,0,0,&p)==AGL_INVALID_ARGUMENT);
    assert(agl_object_sample(NULL,0,0,&p)==AGL_INVALID_ARGUMENT);
    assert(agl_object_sample(&a,0,0,NULL)==AGL_INVALID_ARGUMENT);
    assert(agl_object_pick(&a,&b,0,0,NULL)==AGL_INVALID_ARGUMENT);
    assert(p.object==&a && p.raw==0);
    assert(agl_object_set_position(&a,LONG_MIN,0)==AGL_OK);
    assert(agl_object_sample(&a,LONG_MAX,0,&p)==AGL_OK && p.object==NULL);
    assert(agl_object_init(&a,&s,0,0,1,1)==AGL_OK);
    assert(a.priority==0 && a.key_enabled==0 && a.key==0 && a.x==0);
    assert(agl_object_set_position(&a,LONG_MAX,0)==AGL_OK);
    assert(agl_object_sample(&a,LONG_MAX,0,&p)==AGL_OK && p.object==&a);
}

int main(void)
{
    int a,b;
    for(a=0;a<3;++a) for(b=0;b<3;++b) compare(a,b);
    boundaries();
    printf("AGL-05C: %lu pair/sample cases passed; boundary tests passed.\n",cases);
    return 0;
}
