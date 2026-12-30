#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long cases = 0;

/* Independent small-coordinate oracle uses the closed-form nearest
   integer on the minor axis, not an incremental error accumulator. */
static void expected_line(AGLContext *ctx, long x0, long y0,
                          long x1, long y1, unsigned int color)
{
    long dx, dy, major, minor, i, rounded, t;
    int steep, sign;
    dx = x1 >= x0 ? x1-x0 : x0-x1;
    dy = y1 >= y0 ? y1-y0 : y0-y1;
    steep = dy > dx;
    if ((!steep && x0 > x1) || (steep && y0 > y1)) {
        t=x0; x0=x1; x1=t;
        t=y0; y0=y1; y1=t;
    }
    major = steep ? dy : dx;
    minor = steep ? dx : dy;
    sign = steep ? (x1 >= x0 ? 1 : -1) : (y1 >= y0 ? 1 : -1);
    for (i=0; i<=major; ++i) {
        rounded = major == 0 ? 0 : (i*minor + major/2)/major;
        assert(agl_put_pixel(ctx, steep ? x0+sign*rounded : x0+i,
                             steep ? y0+i : y0+sign*rounded,
                             color) == AGL_OK);
    }
}

static void compare_all(AGLFormat format, unsigned int color)
{
    unsigned char actual[160], expected[160], reversed[160];
    AGLSurface a, b, c;
    AGLContext ctx, ref, rev;
    size_t stride, pad;
    long x0,y0,x1,y1;
    const size_t w = 9, h = 7;
    assert(agl_context_init(&ctx) == AGL_OK);
    assert(agl_context_init(&ref) == AGL_OK);
    assert(agl_context_init(&rev) == AGL_OK);
    for (pad=0; pad<=2; ++pad) {
        stride = (format == AGL_INDEX4 ? (w+1)/2 :
                  format == AGL_INDEX8 ? w : w*2) + pad;
        assert(agl_surface_init(&a,w,h,format,stride,actual+1,stride*h)==AGL_OK);
        assert(agl_surface_init(&b,w,h,format,stride,expected+1,stride*h)==AGL_OK);
        assert(agl_surface_init(&c,w,h,format,stride,reversed+1,stride*h)==AGL_OK);
        assert(agl_set_target(&ctx,&a)==AGL_OK);
        assert(agl_set_target(&ref,&b)==AGL_OK);
        assert(agl_set_target(&rev,&c)==AGL_OK);
        for (y0=0;y0<(long)h;++y0)
            for (x0=0;x0<(long)w;++x0)
                for (y1=0;y1<(long)h;++y1)
                    for (x1=0;x1<(long)w;++x1) {
                        memset(actual,0xa5,sizeof actual);
                        memset(expected,0xa5,sizeof expected);
                        memset(reversed,0xa5,sizeof reversed);
                        assert(agl_line(&ctx,x0,y0,x1,y1,color)==AGL_OK);
                        expected_line(&ref,x0,y0,x1,y1,color);
                        assert(agl_line(&rev,x1,y1,x0,y0,color)==AGL_OK);
                        assert(memcmp(actual,expected,sizeof actual)==0);
                        assert(memcmp(actual,reversed,sizeof actual)==0);
                        ++cases;
                    }
    }
}

static void errors(AGLFormat format, unsigned int invalid)
{
    unsigned char buf[64], before[64];
    AGLSurface s;
    AGLContext ctx;
    memset(buf,0x5a,sizeof buf);
    memcpy(before,buf,sizeof buf);
    assert(agl_context_init(&ctx)==AGL_OK);
    assert(agl_line(NULL,0,0,1,1,0)==AGL_INVALID_ARGUMENT);
    assert(agl_line(&ctx,0,0,1,1,0)==AGL_NO_TARGET);
    assert(agl_surface_init(&s,5,3,format,12,buf+1,36)==AGL_OK);
    assert(agl_set_target(&ctx,&s)==AGL_OK);
    assert(agl_line(&ctx,-1,0,1,1,0)==AGL_OUT_OF_BOUNDS);
    assert(agl_line(&ctx,0,-1,1,1,0)==AGL_OUT_OF_BOUNDS);
    assert(agl_line(&ctx,0,0,5,2,0)==AGL_OUT_OF_BOUNDS);
    assert(agl_line(&ctx,0,0,4,3,0)==AGL_OUT_OF_BOUNDS);
    assert(agl_line(&ctx,0,0,LONG_MAX,2,0)==AGL_OUT_OF_BOUNDS);
    assert(agl_line(&ctx,LONG_MIN,0,4,2,0)==AGL_OUT_OF_BOUNDS);
    assert(agl_line(&ctx,0,0,4,2,invalid)==AGL_INVALID_COLOR);
    assert(memcmp(buf,before,sizeof buf)==0);
}

static void example(void)
{
    unsigned char buf[32];
    AGLSurface s;
    AGLContext ctx;
    long x,y;
    const long ys[8]={0,0,1,1,2,2,3,3};
    unsigned int color;
    memset(buf,0,sizeof buf);
    assert(agl_surface_init(&s,8,4,AGL_INDEX8,0,buf,sizeof buf)==AGL_OK);
    assert(agl_context_init(&ctx)==AGL_OK);
    assert(agl_set_target(&ctx,&s)==AGL_OK);
    assert(agl_line(&ctx,0,0,7,3,5)==AGL_OK);
    for (y=0;y<4;++y)
        for (x=0;x<8;++x) {
            assert(agl_get_pixel(&ctx,x,y,&color)==AGL_OK);
            assert(color==(ys[x]==y?5u:0u));
        }
}

int main(void)
{
    example();
    compare_all(AGL_INDEX4,0); compare_all(AGL_INDEX4,3); compare_all(AGL_INDEX4,15);
    compare_all(AGL_INDEX8,0); compare_all(AGL_INDEX8,123); compare_all(AGL_INDEX8,255);
    compare_all(AGL_RGB555,0); compare_all(AGL_RGB555,0x1234); compare_all(AGL_RGB555,0x7fff);
    errors(AGL_INDEX4,16); errors(AGL_INDEX8,256); errors(AGL_RGB555,0x8000);
    printf("PASS: %lu endpoint/format/color/stride cases against rational oracle and reversal\n",cases);
    puts("PASS: all octants, axis and single-pixel lines, exact example, padding and guards");
    puts("PASS: invalid endpoints/colors, extreme coordinates, null and unbound contexts; no partial writes");
    puts("AGL-02C: all tests passed");
    return 0;
}
