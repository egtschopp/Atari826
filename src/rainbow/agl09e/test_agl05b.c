#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long cases;

static void expect(const AGLObjectRegion *r,long sx,long sy,long x,long y,
                   size_t w,size_t h)
{
    assert(r->sx==sx && r->sy==sy && r->x==x && r->y==y);
    assert(r->width==w && r->height==h);
}
static void same(const AGLObject *a,const AGLObject *b)
{
    assert(a->source==b->source && a->sx==b->sx && a->sy==b->sy);
    assert(a->width==b->width && a->height==b->height);
    assert(a->x==b->x && a->y==b->y);
}

static void windows(AGLFormat fmt)
{
    unsigned char pixels[128], snapshot[128], metadata[sizeof(AGLSurface)];
    AGLSurface s;
    AGLObject o,before;
    AGLObjectRegion r;
    long sx,sy,x,y,i,j,minx,miny,maxx,maxy;
    size_t w,h,sw,sh,n;
    memset(pixels,0xa5,sizeof pixels);
    memcpy(snapshot,pixels,sizeof pixels);
    assert(agl_surface_init(&s,5,4,fmt,12,pixels+1,126)==AGL_OK);
    memcpy(metadata,&s,sizeof s);
    for (sy=0;sy<4;++sy) for (sx=0;sx<5;++sx)
      for(h=1;h<=4-(size_t)sy;++h) for(w=1;w<=5-(size_t)sx;++w) {
        assert(agl_object_init(&o,&s,sx,sy,w,h)==AGL_OK);
        assert(o.x==0 && o.y==0);
        for(y=-5;y<=5;++y) for(x=-6;x<=6;++x) {
          assert(agl_object_set_position(&o,x,y)==AGL_OK);
          assert(o.x==x && o.y==y && o.source==&s);
          assert(o.sx==sx && o.sy==sy && o.width==w && o.height==h);
          before=o;
          for(sh=1;sh<=4;++sh) for(sw=1;sw<=5;++sw) {
            /* Independent oracle: enumerate every individual source pixel. */
            n=0; minx=LONG_MAX;miny=LONG_MAX;maxx=-1;maxy=-1;
            for(j=0;j<(long)h;++j) for(i=0;i<(long)w;++i) {
              if(x+i>=0 && x+i<(long)sw && y+j>=0 && y+j<(long)sh) {
                if(x+i<minx) minx=x+i;
                if(x+i>maxx) maxx=x+i;
                if(y+j<miny) miny=y+j;
                if(y+j>maxy) maxy=y+j;
                ++n;
              }
            }
            assert(agl_object_clip(&o,sw,sh,&r)==AGL_OK);
            if(n==0) expect(&r,0,0,0,0,0,0);
            else {
              expect(&r,sx+minx-x,sy+miny-y,minx,miny,
                     (size_t)(maxx-minx+1),(size_t)(maxy-miny+1));
              assert(r.width*r.height==n);
            }
            same(&o,&before);
            assert(memcmp(pixels,snapshot,sizeof pixels)==0);
            assert(memcmp(metadata,&s,sizeof s)==0);
            ++cases;
          }
        }
      }
}

static void boundaries(void)
{
    unsigned char art[512];
    AGLSurface s;
    AGLObject a,b,before;
    AGLObjectRegion r;
    assert(agl_surface_init(&s,32,32,AGL_INDEX4,0,art,sizeof art)==AGL_OK);
    assert(agl_object_init(&a,&s,0,0,32,32)==AGL_OK);
    assert(agl_object_init(&b,&s,0,0,32,32)==AGL_OK);
    assert(agl_object_set_position(&a,-8,100)==AGL_OK);
    assert(agl_object_clip(&a,320,240,&r)==AGL_OK);
    expect(&r,8,0,0,100,24,32);
    assert(agl_object_set_position(&a,310,230)==AGL_OK);
    assert(agl_object_clip(&a,320,240,&r)==AGL_OK);
    expect(&r,0,0,310,230,10,10);
    assert(b.x==0 && b.y==0);
    before=a;
    assert(agl_object_set_position(&a,LONG_MAX,0)==AGL_OVERFLOW);
    assert(agl_object_set_position(&a,0,LONG_MAX)==AGL_OVERFLOW);
    same(&a,&before);
    assert(agl_object_set_position(NULL,0,0)==AGL_INVALID_ARGUMENT);
    assert(agl_object_clip(NULL,320,240,&r)==AGL_INVALID_ARGUMENT);
    assert(agl_object_clip(&a,0,240,&r)==AGL_INVALID_ARGUMENT);
    assert(agl_object_clip(&a,320,0,&r)==AGL_INVALID_ARGUMENT);
    assert(agl_object_clip(&a,320,240,NULL)==AGL_INVALID_ARGUMENT);
    if ((unsigned long)(size_t)-1 > (unsigned long)LONG_MAX+1UL)
      assert(agl_object_clip(&a,(size_t)-1,240,&r)==AGL_OVERFLOW);
    expect(&r,0,0,310,230,10,10);
    assert(agl_object_set_position(&a,LONG_MIN,LONG_MIN)==AGL_OK);
    assert(agl_object_clip(&a,320,240,&r)==AGL_OK);
    expect(&r,0,0,0,0,0,0);
    assert(agl_object_init(&a,&s,31,31,1,1)==AGL_OK);
    assert(a.x==0 && a.y==0);
    assert(agl_object_set_position(&a,LONG_MAX,LONG_MAX)==AGL_OK);
    assert(agl_object_clip(&a,320,240,&r)==AGL_OK);
    expect(&r,0,0,0,0,0,0);
    if ((unsigned long)(size_t)-1 > (unsigned long)LONG_MAX) {
      assert(agl_object_clip(&a,(size_t)((unsigned long)LONG_MAX+1UL),
              (size_t)((unsigned long)LONG_MAX+1UL),&r)==AGL_OK);
      expect(&r,31,31,LONG_MAX,LONG_MAX,1,1);
    }
    assert(agl_object_set_position(&a,-1,0)==AGL_OK);
    assert(agl_object_clip(&a,320,240,&r)==AGL_OK);
    expect(&r,0,0,0,0,0,0);
    assert(agl_object_set_position(&a,319,239)==AGL_OK);
    assert(agl_object_clip(&a,320,240,&r)==AGL_OK);
    expect(&r,31,31,319,239,1,1);
}

int main(void)
{
    windows(AGL_INDEX4); windows(AGL_INDEX8); windows(AGL_RGB555);
    boundaries();
    printf("AGL-05B: %lu position/clip cases passed; boundary tests passed.\n",cases);
    return 0;
}
