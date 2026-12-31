#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long cases;

static void expect(const AGLObject *o, const AGLSurface *s,
                   long x, long y, size_t w, size_t h)
{
    assert(o->source == s && o->sx == x && o->sy == y);
    assert(o->width == w && o->height == h);
}

/* All possible small source windows, including invalid ones, across
   formats. Use an independent subtraction-free small-coordinate oracle. */
static void windows(AGLFormat fmt, size_t stride)
{
    AGLSurface source;
    AGLObject object, previous;
    unsigned char pixels[128], snapshot[128], metadata[sizeof source];
    long x, y;
    size_t w, h;
    AGLResult result;
    int valid;

    memset(pixels, 0xa5, sizeof pixels);
    memcpy(snapshot, pixels, sizeof pixels);
    assert(agl_surface_init(&source, 7, 5, fmt, stride,
                            pixels+1, sizeof pixels-2) == AGL_OK);
    memcpy(metadata, &source, sizeof source);
    assert(agl_object_init(&object, &source, 0, 0, 7, 5) == AGL_OK);
    for (y=-1; y<=5; ++y)
        for (x=-1; x<=7; ++x)
            for (h=0; h<=6; ++h)
                for (w=0; w<=8; ++w) {
                    previous=object;
                    result=agl_object_init(&object,&source,x,y,w,h);
                    valid=x>=0 && y>=0 && w>0 && h>0 &&
                          x+(long)w<=7 && y+(long)h<=5;
                    if (valid) {
                        assert(result==AGL_OK);
                        expect(&object,&source,x,y,w,h);
                    } else {
                        assert(result==(w==0 || h==0 ?
                               AGL_INVALID_ARGUMENT : AGL_OUT_OF_BOUNDS));
                        expect(&object,previous.source,previous.sx,
                               previous.sy,previous.width,previous.height);
                    }
                    assert(memcmp(snapshot,pixels,sizeof pixels)==0);
                    assert(memcmp(metadata,&source,sizeof source)==0);
                    ++cases;
                }
}

static void sharing(void)
{
    AGLSurface art, other;
    AGLObject a,b;
    AGLContext c;
    unsigned char pixels[32], second[8];
    unsigned int color;
    memset(pixels,0,sizeof pixels);
    memset(second,0,sizeof second);
    assert(agl_surface_init(&art,8,8,AGL_INDEX4,0,pixels,sizeof pixels)==AGL_OK);
    assert(agl_surface_init(&other,4,4,AGL_INDEX4,0,second,sizeof second)==AGL_OK);
    assert(agl_object_init(&a,&art,1,2,3,4)==AGL_OK);
    assert(agl_object_init(&b,&art,1,2,3,4)==AGL_OK);
    assert(a.source==b.source && a.source->pixels==b.source->pixels);
    assert(agl_context_init(&c)==AGL_OK);
    assert(agl_set_target(&c,&art)==AGL_OK);
    assert(agl_put_pixel(&c,1,2,13)==AGL_OK);
    assert(agl_get_pixel(&c,a.sx,a.sy,&color)==AGL_OK && color==13);
    assert(a.source->pixels[2*art.stride]==13u);
    assert(b.source->pixels[2*art.stride]==13u);
    assert(agl_object_init(&a,&other,0,0,4,4)==AGL_OK);
    expect(&b,&art,1,2,3,4);
    expect(&a,&other,0,0,4,4);
    assert(c.target==&art);
    assert(agl_object_init(NULL,&art,0,0,1,1)==AGL_INVALID_ARGUMENT);
    assert(agl_object_init(&b,NULL,0,0,1,1)==AGL_INVALID_ARGUMENT);
    assert(agl_object_init(&b,&art,LONG_MAX,0,2,1)==AGL_OVERFLOW);
    assert(agl_object_init(&b,&art,0,LONG_MAX,1,2)==AGL_OVERFLOW);
    assert(agl_object_init(&b,&art,LONG_MIN,0,1,1)==AGL_OUT_OF_BOUNDS);
    assert(agl_object_init(&b,&art,0,LONG_MIN,1,1)==AGL_OUT_OF_BOUNDS);
    expect(&b,&art,1,2,3,4);
}

int main(void)
{
    windows(AGL_INDEX4,0); windows(AGL_INDEX4,5);
    windows(AGL_INDEX8,0); windows(AGL_INDEX8,8);
    windows(AGL_RGB555,0); windows(AGL_RGB555,15);
    sharing();
    printf("AGL-05A: %lu source-window cases passed; sharing and failure tests passed.\n",cases);
    return 0;
}
