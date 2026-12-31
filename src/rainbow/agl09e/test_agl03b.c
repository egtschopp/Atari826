#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long cases=0,clears=0;

static void layout(void)
{
    size_t row=111,total=222,limit=(size_t)-1;
    assert(agl_bitmap_layout(320,240,AGL_INDEX4,&row,&total)==AGL_OK);
    assert(row==160 && total==38400);
    if (limit>=76800UL) {
        assert(agl_bitmap_layout(320,240,AGL_INDEX8,&row,&total)==AGL_OK);
        assert(row==320 && total==76800UL);
    } else {
        assert(agl_bitmap_layout(320,240,AGL_INDEX8,&row,&total)==AGL_OVERFLOW);
    }
    if (limit>=153600UL) {
        assert(agl_bitmap_layout(320,240,AGL_RGB555,&row,&total)==AGL_OK);
        assert(row==640 && total==153600UL);
    } else {
        assert(agl_bitmap_layout(320,240,AGL_RGB555,&row,&total)==AGL_OVERFLOW);
    }
    row=111;total=222;
    assert(agl_bitmap_layout(0,1,AGL_INDEX4,&row,&total)==AGL_INVALID_ARGUMENT);
    assert(agl_bitmap_layout(1,0,AGL_INDEX4,&row,&total)==AGL_INVALID_ARGUMENT);
    assert(agl_bitmap_layout(1,1,(AGLFormat)99,&row,&total)==AGL_UNSUPPORTED_FORMAT);
    assert(agl_bitmap_layout(limit,2,AGL_INDEX4,&row,&total)==AGL_OVERFLOW);
    assert(agl_bitmap_layout(limit,2,AGL_INDEX8,&row,&total)==AGL_OVERFLOW);
    assert(agl_bitmap_layout(limit/2+1,1,AGL_RGB555,&row,&total)==AGL_OVERFLOW);
    assert(agl_bitmap_layout(1,1,AGL_INDEX4,NULL,&total)==AGL_INVALID_ARGUMENT);
    assert(agl_bitmap_layout(1,1,AGL_INDEX4,&row,NULL)==AGL_INVALID_ARGUMENT);
    assert(agl_bitmap_layout(1,1,AGL_INDEX4,&row,&row)==AGL_INVALID_ARGUMENT);
    assert(row==111 && total==222);
}
static unsigned int packed_pixel(const unsigned char *row,size_t x,AGLFormat fmt)
{
    if(fmt==AGL_INDEX4)
        return x%2 ? row[x/2]&15u : row[x/2]>>4;
    if(fmt==AGL_INDEX8)
        return row[x];
    return (unsigned int)row[x*2] | ((unsigned int)(row[x*2+1]&127u)<<8);
}
static void compare(AGLFormat fmt,unsigned int color)
{
    unsigned char src[256],source_before[256],dst[256],refbuf[256],out[256],expected[256];
    AGLSurface s,ref;
    AGLContext ctx,rc;
    AGLPalette pal;
    size_t w,h,pad,row,total,stride,x,y,i;
    long cx,cy,cw,ch;
    unsigned int raw;
    assert(agl_context_init(&ctx)==AGL_OK && agl_context_init(&rc)==AGL_OK);
    assert(agl_palette_init(&pal)==AGL_OK);
    for(w=1;w<=17;++w)
        for(h=1;h<=6;++h)
            for(pad=0;pad<=3;++pad) {
                assert(agl_bitmap_layout(w,h,fmt,&row,&total)==AGL_OK);
                stride=row+pad;
                memset(dst,0xa5,sizeof dst);
                memset(refbuf,0xa5,sizeof refbuf);
                memset(src,0x5a,sizeof src);
                memset(out,0x6b,sizeof out);
                memset(expected,0x6b,sizeof expected);
                for(i=0;i<total;++i)
                    src[i+1]=(unsigned char)(i*37u+w*13u+h*19u);
                memcpy(source_before,src,sizeof src);
                assert(agl_surface_init(&s,w,h,fmt,stride,dst+1,stride*h)==AGL_OK);
                assert(agl_surface_init(&ref,w,h,fmt,stride,refbuf+1,stride*h)==AGL_OK);
                assert(agl_set_target(&ctx,&s)==AGL_OK && agl_set_target(&rc,&ref)==AGL_OK);
                if(fmt!=AGL_RGB555)
                    assert(agl_surface_set_palette(&s,&pal,fmt==AGL_INDEX4?5u:0u)==AGL_OK);
                assert(agl_set_clip(&ctx,0,0,1,1)==AGL_OK);
                assert(agl_bitmap_import(&s,src+1,sizeof src-1)==AGL_OK);
                for(y=0;y<h;++y)
                    for(x=0;x<w;++x) {
                        raw=packed_pixel(src+1+y*row,x,fmt);
                        assert(agl_put_pixel(&rc,(long)x,(long)y,raw)==AGL_OK);
                    }
                assert(memcmp(dst,refbuf,sizeof dst)==0);
                assert(memcmp(src,source_before,sizeof src)==0);
                assert(ctx.clip_enabled && ctx.clip_right==0 && ctx.clip_bottom==0);
                if(fmt!=AGL_RGB555) assert(s.palette==&pal && s.palette_bank==(fmt==AGL_INDEX4?5u:0u));
                assert(agl_bitmap_export(&s,out+1,total)==AGL_OK);
                /* Also exercise export from noncanonical source storage:
                   mark every RGB555 reserved high bit or odd unused
                   nibble as one, then verify source unchanged. */
                if(fmt==AGL_RGB555)
                    for(y=0;y<h;++y)
                        for(x=0;x<w;++x) dst[1+y*stride+x*2+1]|=0x80u;
                if(fmt==AGL_INDEX4 && w%2)
                    for(y=0;y<h;++y) dst[1+y*stride+row-1]|=0x0fu;
                memcpy(refbuf,dst,sizeof dst);
                assert(agl_bitmap_export(&s,out+1,sizeof out-1)==AGL_OK);
                assert(memcmp(dst,refbuf,sizeof dst)==0);
                memcpy(expected+1,src+1,total);
                for(y=0;y<h;++y) {
                    if(fmt==AGL_RGB555)
                        for(x=0;x<w;++x) expected[1+y*row+x*2+1]&=0x7fu;
                    if(fmt==AGL_INDEX4 && w%2) expected[1+y*row+row-1]&=0xf0u;
                }
                assert(memcmp(out,expected,sizeof out)==0);
                ++cases;
                /* Clear a clipped area, then whole surface, comparing
                   every byte to the prior pixel primitive. */
                cx=(long)(w/3);cy=(long)(h/3);
                cw=(long)w-cx;ch=(long)h-cy;
                assert(agl_set_clip(&ctx,cx,cy,(size_t)cw,(size_t)ch)==AGL_OK);
                assert(agl_clear(&ctx,color)==AGL_OK);
                for(y=(size_t)cy;y<h;++y)
                    for(x=(size_t)cx;x<w;++x)
                        assert(agl_put_pixel(&rc,(long)x,(long)y,color)==AGL_OK);
                assert(memcmp(dst,refbuf,sizeof dst)==0);++clears;
                assert(agl_reset_clip(&ctx)==AGL_OK);
                assert(agl_clear(&ctx,0)==AGL_OK);
                for(y=0;y<h;++y)
                    for(x=0;x<w;++x)
                        assert(agl_put_pixel(&rc,(long)x,(long)y,0)==AGL_OK);
                assert(memcmp(dst,refbuf,sizeof dst)==0);++clears;
            }
}
static void errors(void)
{
    unsigned char src[16],dst[24],out[16],before[24],beforeout[16];
    AGLSurface s;
    AGLContext c;
    memset(src,0xf5,sizeof src);memset(dst,0x91,sizeof dst);memset(out,0x77,sizeof out);
    memcpy(before,dst,sizeof dst);memcpy(beforeout,out,sizeof out);
    assert(agl_context_init(&c)==AGL_OK);
    assert(agl_clear(NULL,0)==AGL_INVALID_ARGUMENT);
    assert(agl_clear(&c,0)==AGL_NO_TARGET);
    assert(agl_surface_init(&s,5,3,AGL_INDEX4,4,dst+1,12)==AGL_OK);
    assert(agl_set_target(&c,&s)==AGL_OK);
    assert(agl_bitmap_import(&s,src,8)==AGL_INSUFFICIENT_STORAGE);
    assert(agl_bitmap_export(&s,out,8)==AGL_INSUFFICIENT_STORAGE);
    assert(agl_bitmap_import(NULL,src,sizeof src)==AGL_INVALID_ARGUMENT);
    assert(agl_bitmap_export(NULL,out,sizeof out)==AGL_INVALID_ARGUMENT);
    assert(agl_bitmap_import(&s,NULL,sizeof src)==AGL_INVALID_ARGUMENT);
    assert(agl_bitmap_export(&s,NULL,sizeof out)==AGL_INVALID_ARGUMENT);
    assert(agl_bitmap_import(&s,s.pixels,12)==AGL_INVALID_ARGUMENT);
    assert(agl_bitmap_export(&s,s.pixels,12)==AGL_INVALID_ARGUMENT);
    assert(agl_clear(&c,16)==AGL_INVALID_COLOR);
    assert(agl_set_clip(&c,0,0,1,1)==AGL_OK);
    assert(agl_clear(&c,16)==AGL_INVALID_COLOR);
    assert(memcmp(dst,before,sizeof dst)==0 && memcmp(out,beforeout,sizeof out)==0);
}
int main(void)
{
    layout();compare(AGL_INDEX4,7);compare(AGL_INDEX8,123);compare(AGL_RGB555,0x1234);errors();
    printf("PASS: %lu packed import/export round trips and %lu clear cases\n",cases,clears);
    puts("PASS: layout overflow, odd widths, raw/reserved bits, row padding, guards, clip and palette preservation");
    puts("PASS: error atomicity, null and undersized buffers, identical base rejection");
    puts("AGL-03B: all tests passed");
    return 0;
}
