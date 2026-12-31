#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long opaque=0,keyed_cases=0;
static unsigned int pattern(size_t x,size_t y,AGLFormat fmt)
{
    unsigned int n=(unsigned int)((x*3+y*5)%7);
    if(fmt==AGL_INDEX4) return n;
    if(fmt==AGL_INDEX8) return n*31u;
    return n*4095u;
}
static int inside(const AGLContext *c,long x,long y)
{
    return x>=0 && y>=0 && (size_t)x<c->target->width &&
           (size_t)y<c->target->height &&
           (!c->clip_enabled || (x>=c->clip_left && x<=c->clip_right &&
                                 y>=c->clip_top && y<=c->clip_bottom));
}
static void compare(AGLFormat fmt,int shared)
{
    unsigned char srcbuf[128],dstbuf[128],expected[128],snapshot[128],original[128],src_before[128];
    AGLSurface src,dst,ref,old;
    AGLContext c,rc,sc,oc;
    size_t stride,src_stride,pad,sw,sh,w,h,x,y;
    long sx,sy,dx,dy,i,j;
    unsigned int value,key;
    int region,keyed;
    const size_t dw=7,dh=5;
    sw=shared?dw:8;sh=shared?dh:6;
    key=pattern(1,1,fmt);
    assert(agl_context_init(&c)==AGL_OK && agl_context_init(&rc)==AGL_OK);
    assert(agl_context_init(&sc)==AGL_OK && agl_context_init(&oc)==AGL_OK);
    for(pad=0;pad<=1;++pad) {
        stride=(fmt==AGL_INDEX4?4:fmt==AGL_INDEX8?dw:dw*2)+pad;
        src_stride=shared?stride:(fmt==AGL_INDEX4?4:fmt==AGL_INDEX8?sw:sw*2)+(1-pad);
        assert(agl_surface_init(&src,sw,sh,fmt,src_stride,
                  shared?dstbuf+1:srcbuf+1,src_stride*sh)==AGL_OK);
        assert(agl_surface_init(&dst,dw,dh,fmt,stride,dstbuf+1,stride*dh)==AGL_OK);
        assert(agl_surface_init(&ref,dw,dh,fmt,stride,expected+1,stride*dh)==AGL_OK);
        assert(agl_surface_init(&old,sw,sh,fmt,src_stride,snapshot+1,src_stride*sh)==AGL_OK);
        assert(agl_set_target(&c,&dst)==AGL_OK && agl_set_target(&rc,&ref)==AGL_OK);
        assert(agl_set_target(&sc,&src)==AGL_OK && agl_set_target(&oc,&old)==AGL_OK);
        memset(srcbuf,0xa5,sizeof srcbuf);memset(dstbuf,0x5a,sizeof dstbuf);
        for(y=0;y<sh;++y) for(x=0;x<sw;++x)
            assert(agl_put_pixel(&sc,(long)x,(long)y,pattern(x,y,fmt))==AGL_OK);
        /* Deliberately set reserved bits to ensure non-key RGB writes clear
           them and skipped pixels/padding are not touched. */
        if(fmt==AGL_RGB555)
            for(y=0;y<sh;++y) for(x=0;x<sw;++x)
                src.pixels[y*src_stride+x*2+1]|=0x80u;
        memcpy(original,dstbuf,sizeof original);
        memcpy(src_before,srcbuf,sizeof src_before);
        for(region=0;region<3;++region) {
            if(region==0) assert(agl_reset_clip(&c)==AGL_OK);
            if(region==1) assert(agl_set_clip(&c,0,0,dw,dh)==AGL_OK);
            if(region==2) assert(agl_set_clip(&c,1,1,5,3)==AGL_OK);
            for(sy=0;sy<(long)sh;++sy) for(sx=0;sx<(long)sw;++sx)
                for(h=1;h<=sh-(size_t)sy;++h) for(w=1;w<=sw-(size_t)sx;++w)
                    for(dy=-2;dy<=(long)dh;++dy) for(dx=-2;dx<=(long)dw;++dx) {
                        if(region==0 && (dx<0 || dy<0 || dx+(long)w>(long)dw ||
                                        dy+(long)h>(long)dh)) continue;
                        for(keyed=0;keyed<=1;++keyed) {
                            memcpy(dstbuf,original,sizeof dstbuf);
                            memcpy(expected,original,sizeof expected);
                            memcpy(snapshot,shared?original:src_before,sizeof snapshot);
                            assert((keyed?agl_blit_key(&c,&src,sx,sy,dx,dy,w,h,key):
                                           agl_blit(&c,&src,sx,sy,dx,dy,w,h))==AGL_OK);
                            /* Independent snapshot oracle: all reads use
                               original pixels, never already-written ones. */
                            for(j=0;j<(long)h;++j) for(i=0;i<(long)w;++i)
                                if(inside(&c,dx+i,dy+j)) {
                                    assert(agl_get_pixel(&oc,sx+i,sy+j,&value)==AGL_OK);
                                    if(!keyed || value!=key)
                                        assert(agl_put_pixel(&rc,dx+i,dy+j,value)==AGL_OK);
                                }
                            assert(memcmp(dstbuf,expected,sizeof dstbuf)==0);
                            assert(memcmp(srcbuf,src_before,sizeof srcbuf)==0);
                            if(keyed) ++keyed_cases; else ++opaque;
                        }
                    }
        }
    }
}
static void errors(void)
{
    unsigned char a[64],b[64],before[64],src_before[64];
    AGLSurface s,d,diff,alias;
    AGLContext c;
    memset(a,0x75,sizeof a);memset(b,0x53,sizeof b);
    memcpy(before,b,sizeof before);memcpy(src_before,a,sizeof src_before);
    assert(agl_context_init(&c)==AGL_OK);
    assert(agl_surface_init(&s,7,5,AGL_INDEX4,4,a,20)==AGL_OK);
    assert(agl_surface_init(&d,7,5,AGL_INDEX4,4,b,20)==AGL_OK);
    assert(agl_surface_init(&diff,7,5,AGL_INDEX8,7,a,35)==AGL_OK);
    assert(agl_surface_init(&alias,7,5,AGL_INDEX4,5,b,25)==AGL_OK);
    assert(agl_blit(NULL,&s,0,0,0,0,1,1)==AGL_INVALID_ARGUMENT);
    assert(agl_blit(&c,&s,0,0,0,0,1,1)==AGL_NO_TARGET);
    assert(agl_set_target(&c,&d)==AGL_OK);
    assert(agl_blit(&c,NULL,0,0,0,0,1,1)==AGL_INVALID_ARGUMENT);
    assert(agl_blit(&c,&s,0,0,0,0,0,1)==AGL_INVALID_ARGUMENT);
    assert(agl_blit(&c,&s,0,0,0,0,1,0)==AGL_INVALID_ARGUMENT);
    assert(agl_blit(&c,&s,-1,0,0,0,1,1)==AGL_OUT_OF_BOUNDS);
    assert(agl_blit(&c,&s,0,0,0,-1,1,1)==AGL_OUT_OF_BOUNDS);
    assert(agl_blit(&c,&s,6,0,0,0,2,1)==AGL_OUT_OF_BOUNDS);
    assert(agl_blit(&c,&s,0,0,0,4,2,2)==AGL_OUT_OF_BOUNDS);
    assert(agl_blit(&c,&s,0,0,LONG_MAX,0,2,1)==AGL_OVERFLOW);
    assert(agl_blit(&c,&s,LONG_MAX,0,0,0,2,1)==AGL_OVERFLOW);
    assert(agl_blit(&c,&diff,0,0,0,0,1,1)==AGL_UNSUPPORTED_FORMAT);
    assert(agl_blit(&c,&alias,0,0,0,0,1,1)==AGL_INVALID_ARGUMENT);
    assert(agl_blit_key(&c,&s,0,0,0,0,1,1,16)==AGL_INVALID_COLOR);
    assert(agl_set_clip(&c,0,0,7,5)==AGL_OK);
    assert(agl_blit(&c,&s,0,0,LONG_MIN,LONG_MIN,7,5)==AGL_OK);
    assert(agl_blit(&c,&s,0,0,LONG_MAX,LONG_MAX,1,1)==AGL_OK);
    assert(agl_blit(&c,&s,0,0,LONG_MAX,0,2,1)==AGL_OVERFLOW);
    assert(agl_blit(&c,&s,0,0,-99,-99,8,5)==AGL_OUT_OF_BOUNDS);
    assert(agl_blit_key(&c,&s,0,0,-99,-99,7,5,16)==AGL_INVALID_COLOR);
    assert(memcmp(before,b,sizeof b)==0 && memcmp(src_before,a,sizeof a)==0);
}
static void palette_and_zero(void)
{
    unsigned char a[2]={0x07,0x70},b[2]={0xab,0xcd};
    AGLPalette p;
    AGLSurface s,d;
    AGLContext c;
    unsigned int value;
    assert(agl_palette_init(&p)==AGL_OK);
    assert(agl_palette_set_banked(&p,1,7,0x7c00)==AGL_OK);
    assert(agl_palette_set_banked(&p,2,7,0x001f)==AGL_OK);
    assert(agl_surface_init(&s,4,1,AGL_INDEX4,0,a,sizeof a)==AGL_OK);
    assert(agl_surface_init(&d,4,1,AGL_INDEX4,0,b,sizeof b)==AGL_OK);
    assert(agl_surface_set_palette(&s,&p,1)==AGL_OK);
    assert(agl_surface_set_palette(&d,&p,2)==AGL_OK);
    assert(agl_context_init(&c)==AGL_OK && agl_set_target(&c,&d)==AGL_OK);
    assert(agl_blit_key(&c,&s,0,0,0,0,4,1,0)==AGL_OK);
    assert(b[0]==0xa7 && b[1]==0x7d);
    assert(agl_get_rgb555(&c,1,0,&value)==AGL_OK && value==0x001f);
    assert(agl_blit(&c,&s,0,0,0,0,4,1)==AGL_OK);
    assert(b[0]==0x07 && b[1]==0x70);
    assert(d.palette==&p && d.palette_bank==2 && s.palette_bank==1);
}
int main(void)
{
    compare(AGL_INDEX4,0);compare(AGL_INDEX4,1);
    compare(AGL_INDEX8,0);compare(AGL_INDEX8,1);
    compare(AGL_RGB555,0);compare(AGL_RGB555,1);
    errors();palette_and_zero();
    printf("PASS: %lu opaque and %lu keyed blits against original-pixel snapshot oracle\n",opaque,keyed_cases);
    puts("PASS: all overlap directions, clipping/source offsets, nibble alignment, reserved bit, padding and guards");
    puts("PASS: raw key/zero, palette binding, strict errors, invalid source and dimensions, atomic rejection");
    puts("AGL-04: all tests passed");
    return 0;
}
