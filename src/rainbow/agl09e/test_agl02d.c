#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long cases = 0;

static void compare_all(AGLFormat format, unsigned int color)
{
    unsigned char actual[160], expected[160];
    AGLSurface a, b;
    AGLContext ctx, ref;
    size_t sw, stride, pad, w,h;
    long x,y,i,j;
    int filled;
    const size_t sh=7;
    assert(agl_context_init(&ctx)==AGL_OK);
    assert(agl_context_init(&ref)==AGL_OK);
    for (sw=8;sw<=9;++sw)
        for (pad=0;pad<=2;++pad) {
            stride=(format==AGL_INDEX4?(sw+1)/2:
                    format==AGL_INDEX8?sw:sw*2)+pad;
            assert(agl_surface_init(&a,sw,sh,format,stride,actual+1,stride*sh)==AGL_OK);
            assert(agl_surface_init(&b,sw,sh,format,stride,expected+1,stride*sh)==AGL_OK);
            assert(agl_set_target(&ctx,&a)==AGL_OK);
            assert(agl_set_target(&ref,&b)==AGL_OK);
            for (y=0;y<(long)sh;++y)
                for (x=0;x<(long)sw;++x)
                    for (h=1;h<=sh-(size_t)y;++h)
                        for (w=1;w<=sw-(size_t)x;++w)
                            for (filled=0;filled<=1;++filled) {
                                memset(actual,0xa5,sizeof actual);
                                memset(expected,0xa5,sizeof expected);
                                assert((filled?agl_fill_rect(&ctx,x,y,w,h,color):
                                               agl_rect(&ctx,x,y,w,h,color))==AGL_OK);
                                /* Pixel-by-pixel area/edge membership oracle. */
                                for (j=0;j<(long)sh;++j)
                                    for (i=0;i<(long)sw;++i)
                                        if (i>=x && i<x+(long)w &&
                                            j>=y && j<y+(long)h &&
                                            (filled || i==x || j==y ||
                                             i==x+(long)w-1 || j==y+(long)h-1))
                                            assert(agl_put_pixel(&ref,i,j,color)==AGL_OK);
                                assert(memcmp(actual,expected,sizeof actual)==0);
                                ++cases;
                            }
        }
}

typedef AGLResult (*RectFn)(AGLContext *,long,long,size_t,size_t,unsigned int);
static void errors(RectFn draw, AGLFormat format, unsigned int invalid)
{
    unsigned char buf[64], before[64];
    AGLSurface s;
    AGLContext ctx;
    memset(buf,0x5a,sizeof buf);
    memcpy(before,buf,sizeof buf);
    assert(agl_context_init(&ctx)==AGL_OK);
    assert(draw(NULL,0,0,1,1,0)==AGL_INVALID_ARGUMENT);
    assert(draw(&ctx,0,0,1,1,0)==AGL_NO_TARGET);
    assert(agl_surface_init(&s,5,3,format,12,buf+1,36)==AGL_OK);
    assert(agl_set_target(&ctx,&s)==AGL_OK);
    assert(draw(&ctx,0,0,0,1,0)==AGL_INVALID_ARGUMENT);
    assert(draw(&ctx,0,0,1,0,0)==AGL_INVALID_ARGUMENT);
    assert(draw(&ctx,-1,0,1,1,0)==AGL_OUT_OF_BOUNDS);
    assert(draw(&ctx,0,-1,1,1,0)==AGL_OUT_OF_BOUNDS);
    assert(draw(&ctx,0,0,6,1,0)==AGL_OUT_OF_BOUNDS);
    assert(draw(&ctx,0,0,5,4,0)==AGL_OUT_OF_BOUNDS);
    assert(draw(&ctx,4,2,2,1,0)==AGL_OUT_OF_BOUNDS);
    assert(draw(&ctx,4,2,1,2,0)==AGL_OUT_OF_BOUNDS);
    assert(draw(&ctx,5,0,1,1,0)==AGL_OUT_OF_BOUNDS);
    assert(draw(&ctx,0,3,1,1,0)==AGL_OUT_OF_BOUNDS);
    assert(draw(&ctx,0,0,(size_t)-1,1,0)==AGL_OUT_OF_BOUNDS);
    assert(draw(&ctx,0,0,1,(size_t)-1,0)==AGL_OUT_OF_BOUNDS);
    assert(draw(&ctx,LONG_MAX,0,1,1,0)==AGL_OUT_OF_BOUNDS);
    assert(draw(&ctx,LONG_MIN,0,1,1,0)==AGL_OUT_OF_BOUNDS);
    assert(draw(&ctx,0,0,5,3,invalid)==AGL_INVALID_COLOR);
    assert(memcmp(buf,before,sizeof buf)==0);
}

static void example(void)
{
    unsigned char buf[12];
    const unsigned char outline[12]={0x05,0x55,0x50,0x05,0x00,0x50,
                                      0x05,0x00,0x50,0x05,0x55,0x50};
    const unsigned char filled[12]={0x05,0x55,0x50,0x05,0x55,0x50,
                                     0x05,0x55,0x50,0x05,0x55,0x50};
    AGLSurface s;
    AGLContext ctx;
    memset(buf,0,sizeof buf);
    assert(agl_surface_init(&s,6,4,AGL_INDEX4,0,buf,sizeof buf)==AGL_OK);
    assert(agl_context_init(&ctx)==AGL_OK);
    assert(agl_set_target(&ctx,&s)==AGL_OK);
    assert(agl_rect(&ctx,1,0,4,4,5)==AGL_OK);
    assert(memcmp(buf,outline,sizeof buf)==0);
    assert(agl_fill_rect(&ctx,1,0,4,4,5)==AGL_OK);
    assert(memcmp(buf,filled,sizeof buf)==0);
}
int main(void)
{
    example();
    compare_all(AGL_INDEX4,0); compare_all(AGL_INDEX4,3); compare_all(AGL_INDEX4,15);
    compare_all(AGL_INDEX8,0); compare_all(AGL_INDEX8,123); compare_all(AGL_INDEX8,255);
    compare_all(AGL_RGB555,0); compare_all(AGL_RGB555,0x1234); compare_all(AGL_RGB555,0x7fff);
    errors(agl_rect,AGL_INDEX4,16); errors(agl_fill_rect,AGL_INDEX4,16);
    errors(agl_rect,AGL_INDEX8,256); errors(agl_fill_rect,AGL_INDEX8,256);
    errors(agl_rect,AGL_RGB555,0x8000); errors(agl_fill_rect,AGL_RGB555,0x8000);
    printf("PASS: %lu rectangle/format/color/stride cases against pixel oracle\n",cases);
    puts("PASS: outlines, fills, single rows/columns/pixels, exact packed bytes, padding and guards");
    puts("PASS: invalid bounds/dimensions/colors, extreme sizes, null and unbound contexts; no partial writes");
    puts("AGL-02D: all tests passed");
    return 0;
}
