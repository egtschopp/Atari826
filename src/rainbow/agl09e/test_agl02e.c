#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long lines=0,rects=0,spans=0;
static int visible(const AGLContext *c,long x,long y)
{
    return x>=c->clip_left && x<=c->clip_right &&
           y>=c->clip_top && y<=c->clip_bottom;
}
static void mark(AGLContext *ref,const AGLContext *c,long x,long y,unsigned int color)
{
    if (visible(c,x,y))
        assert(agl_put_pixel(ref,x,y,color)==AGL_OK);
}
/* Independent small-coordinate closed-form raster, then pixel filtering. */
static void oracle_line(AGLContext *ref,const AGLContext *c,
                        long x0,long y0,long x1,long y1,unsigned int col)
{
    long dx,dy,major,minor,i,n,t;
    int steep,sign;
    dx=x0>x1?x0-x1:x1-x0;
    dy=y0>y1?y0-y1:y1-y0;
    steep=dy>dx;
    if ((!steep && x0>x1)||(steep && y0>y1)) {
        t=x0;x0=x1;x1=t;t=y0;y0=y1;y1=t;
    }
    major=steep?dy:dx;minor=steep?dx:dy;
    sign=steep?(x1>=x0?1:-1):(y1>=y0?1:-1);
    for(i=0;i<=major;++i) {
        n=major?(i*minor+major/2)/major:0;
        mark(ref,c,steep?x0+sign*n:x0+i,steep?y0+i:y0+sign*n,col);
    }
}
static void compare(AGLFormat fmt,unsigned int col)
{
    unsigned char a[100],b[100];
    AGLSurface sa,sb;
    AGLContext c,ref;
    size_t stride,pad,w,h,n;
    long x,y,x1,y1,i,j;
    int region,filled;
    long cx[4]={0,1,2,5},cy[4]={0,1,2,4};
    size_t cw[4]={7,5,1,2},ch[4]={5,3,3,1};
    assert(agl_context_init(&c)==AGL_OK);
    assert(agl_context_init(&ref)==AGL_OK);
    for(pad=0;pad<=1;++pad) {
        stride=(fmt==AGL_INDEX4?4:fmt==AGL_INDEX8?7:14)+pad;
        assert(agl_surface_init(&sa,7,5,fmt,stride,a+1,stride*5)==AGL_OK);
        assert(agl_surface_init(&sb,7,5,fmt,stride,b+1,stride*5)==AGL_OK);
        assert(agl_set_target(&c,&sa)==AGL_OK);
        assert(agl_set_target(&ref,&sb)==AGL_OK);
        for(region=0;region<4;++region) {
            assert(agl_set_clip(&c,cx[region],cy[region],cw[region],ch[region])==AGL_OK);
            for (y=-3;y<=7;++y)
                for(x=-3;x<=9;++x) {
                    memset(a,0xa5,sizeof a);memset(b,0xa5,sizeof b);
                    assert(agl_put_pixel(&c,x,y,col)==AGL_OK);
                    mark(&ref,&c,x,y,col);
                    assert(memcmp(a,b,sizeof a)==0);
                    for(y1=-3;y1<=7;++y1)
                        for(x1=-3;x1<=9;++x1) {
                            memset(a,0xa5,sizeof a);memset(b,0xa5,sizeof b);
                            assert(agl_line(&c,x,y,x1,y1,col)==AGL_OK);
                            oracle_line(&ref,&c,x,y,x1,y1,col);
                            assert(memcmp(a,b,sizeof a)==0);
                            ++lines;
                        }
                    for(n=1;n<=11;++n) {
                        memset(a,0xa5,sizeof a);memset(b,0xa5,sizeof b);
                        assert(agl_hline(&c,x,y,n,col)==AGL_OK);
                        for(i=0;i<(long)n;++i) mark(&ref,&c,x+i,y,col);
                        assert(memcmp(a,b,sizeof a)==0);++spans;
                        memset(a,0xa5,sizeof a);memset(b,0xa5,sizeof b);
                        assert(agl_vline(&c,x,y,n,col)==AGL_OK);
                        for(i=0;i<(long)n;++i) mark(&ref,&c,x,y+i,col);
                        assert(memcmp(a,b,sizeof a)==0);++spans;
                    }
                    for(w=1;w<=10;++w)
                        for(h=1;h<=8;++h)
                            for(filled=0;filled<=1;++filled) {
                                memset(a,0xa5,sizeof a);memset(b,0xa5,sizeof b);
                                assert((filled?agl_fill_rect(&c,x,y,w,h,col):
                                               agl_rect(&c,x,y,w,h,col))==AGL_OK);
                                for(j=0;j<(long)h;++j)
                                    for(i=0;i<(long)w;++i)
                                        if(filled||i==0||j==0||i==(long)w-1||j==(long)h-1)
                                            mark(&ref,&c,x+i,y+j,col);
                                assert(memcmp(a,b,sizeof a)==0);++rects;
                            }
                }
        }
    }
}
static void states(void)
{
    AGLSurface s;
    AGLContext c,d;
    unsigned char a[42],before[42];
    unsigned int col=999;
    memset(a,0,sizeof a);
    assert(agl_context_init(&c)==AGL_OK);
    assert(agl_context_init(&d)==AGL_OK);
    assert(agl_set_clip(NULL,0,0,1,1)==AGL_INVALID_ARGUMENT);
    assert(agl_set_clip(&c,0,0,1,1)==AGL_NO_TARGET);
    assert(agl_reset_clip(NULL)==AGL_INVALID_ARGUMENT);
    assert(agl_surface_init(&s,7,5,AGL_INDEX4,8,a,sizeof a)==AGL_OK);
    assert(agl_set_target(&c,&s)==AGL_OK);
    assert(agl_set_target(&d,&s)==AGL_OK);
    assert(agl_set_clip(&c,1,1,5,3)==AGL_OK);
    assert(agl_set_clip(&c,-1,0,3,3)==AGL_OUT_OF_BOUNDS);
    assert(agl_set_clip(&c,1,1,0,3)==AGL_INVALID_ARGUMENT);
    assert(agl_set_clip(&c,1,1,7,3)==AGL_OUT_OF_BOUNDS);
    assert(c.clip_enabled && c.clip_left==1 && c.clip_top==1 &&
           c.clip_right==5 && c.clip_bottom==3);
    assert(!d.clip_enabled);
    assert(agl_put_pixel(&d,0,0,7)==AGL_OK);
    assert(agl_get_pixel(&c,0,0,&col)==AGL_OK && col==7);
    memcpy(before,a,sizeof a);
    assert(agl_put_pixel(&c,-1,0,16)==AGL_INVALID_COLOR);
    assert(agl_hline(&c,-1,-1,0,1)==AGL_INVALID_ARGUMENT);
    assert(agl_hline(&c,LONG_MAX,0,2,1)==AGL_OVERFLOW);
    assert(agl_vline(&c,0,LONG_MAX,2,1)==AGL_OVERFLOW);
    assert(agl_rect(&c,0,LONG_MAX,1,2,1)==AGL_OVERFLOW);
    assert(agl_fill_rect(&c,LONG_MAX,0,2,1,1)==AGL_OVERFLOW);
    assert(agl_rect(&c,-99,-99,3,3,16)==AGL_INVALID_COLOR);
    assert(agl_fill_rect(&c,-99,-99,3,3,16)==AGL_INVALID_COLOR);
    assert(agl_line(&c,-99,-99,-98,-98,16)==AGL_INVALID_COLOR);
    assert(agl_hline(&c,-99,-99,3,16)==AGL_INVALID_COLOR);
    assert(agl_vline(&c,-99,-99,3,16)==AGL_INVALID_COLOR);
    assert(memcmp(a,before,sizeof a)==0);
    assert(agl_reset_clip(&c)==AGL_OK);
    assert(agl_put_pixel(&c,-1,0,1)==AGL_OUT_OF_BOUNDS);
    assert(agl_set_clip(&c,0,0,7,5)==AGL_OK);
    assert(agl_set_target(&c,&s)==AGL_OK && !c.clip_enabled);
    assert(agl_set_clip(&c,0,0,7,5)==AGL_OK);
    assert(agl_set_target(&c,NULL)==AGL_OK && !c.clip_enabled);
    assert(agl_put_pixel(&c,0,0,1)==AGL_NO_TARGET);
}
static void extremes(void)
{
    unsigned char a[49],b[49];
    AGLSurface s;
    AGLContext c;
    int i;
    assert(agl_context_init(&c)==AGL_OK);
    assert(agl_surface_init(&s,7,7,AGL_INDEX8,0,a,sizeof a)==AGL_OK);
    assert(agl_set_target(&c,&s)==AGL_OK);
    assert(agl_set_clip(&c,0,0,7,7)==AGL_OK);
    memset(a,0,sizeof a);memset(b,0,sizeof b);
    for(i=0;i<7;++i) b[i*7+i]=1;
    assert(agl_line(&c,LONG_MIN,LONG_MIN,LONG_MAX,LONG_MAX,1)==AGL_OK);
    assert(memcmp(a,b,sizeof a)==0);
    memset(a,0,sizeof a);
    assert(agl_line(&c,LONG_MAX,LONG_MAX,LONG_MIN,LONG_MIN,1)==AGL_OK);
    assert(memcmp(a,b,sizeof a)==0);
    memset(a,0,sizeof a);memset(b,0,sizeof b);
    for(i=0;i<7;++i) b[3*7+i]=2;
    assert(agl_line(&c,LONG_MIN,3,LONG_MAX,3,2)==AGL_OK);
    assert(memcmp(a,b,sizeof a)==0);
    memset(a,0,sizeof a);memset(b,0,sizeof b);
    for(i=0;i<7;++i) b[i*7+2]=3;
    assert(agl_line(&c,2,LONG_MAX,2,LONG_MIN,3)==AGL_OK);
    assert(memcmp(a,b,sizeof a)==0);
    /* A line with vast major delta but tiny minor delta: at x=0 the
       normalized line has reached its middle minor pixel. */
    memset(a,0,sizeof a);memset(b,0,sizeof b);
    for(i=0;i<7;++i) b[3*7+i]=4;
    assert(agl_line(&c,LONG_MIN,2,LONG_MAX,4,4)==AGL_OK);
    assert(memcmp(a,b,sizeof a)==0);
    memset(a,0,sizeof a);
    assert(agl_line(&c,LONG_MAX,2,LONG_MIN,4,4)==AGL_OK);
    assert(memcmp(a,b,sizeof a)==0);
    memset(a,0,sizeof a);
    assert(agl_line(&c,LONG_MIN,LONG_MAX,LONG_MAX,LONG_MIN,5)==AGL_OK);
    memset(b,0,sizeof b);
    assert(memcmp(a,b,sizeof a)==0);
    /* On hosts whose size_t spans the full unsigned long range. */
    if ((unsigned long)(size_t)-1==ULONG_MAX) {
        memset(a,0,sizeof a);memset(b,6,sizeof b);
        assert(agl_fill_rect(&c,LONG_MIN,LONG_MIN,(size_t)-1,(size_t)-1,6)==AGL_OK);
        assert(memcmp(a,b,sizeof a)==0);
        memset(a,0,sizeof a);memset(b,0,sizeof b);
        assert(agl_rect(&c,LONG_MIN,LONG_MIN,(size_t)-1,(size_t)-1,7)==AGL_OK);
        assert(memcmp(a,b,sizeof a)==0);
    }
}
int main(void)
{
    compare(AGL_INDEX4,3);
    compare(AGL_INDEX8,123);
    compare(AGL_RGB555,0x1234);
    states();extremes();
    printf("PASS: %lu line, %lu rectangle and %lu span cases against pixel oracle\n",lines,rects,spans);
    puts("PASS: clip state, single-pixel and empty draws, raw reads, invalid inputs, padding and guards");
    puts("PASS: LONG_MIN/LONG_MAX lines, huge rectangles and overflow rejection");
    puts("AGL-02E: all tests passed");
    return 0;
}
