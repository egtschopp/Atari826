#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long cases;
static unsigned int raw_at(AGLFormat f,size_t x,size_t y)
{
    unsigned int r=(unsigned int)(x+3*y+1);
    return f==AGL_RGB555?r*397u:r%16u;
}
static unsigned int resolve(AGLFormat f,unsigned int raw)
{
    if(f==AGL_RGB555) return raw;
    return f==AGL_INDEX4?3000u+raw*3u:raw*3u;
}

static void matrix(AGLFormat f)
{
    unsigned char art[102],line[16],saved[102];
    AGLSurface src;
    AGLContext ctx;
    AGLPalette pal;
    AGLObject o;
    AGLScaledObject s;
    AGLObjectPixel px;
    size_t sw,sh,dw,dh,x,y,sx,sy,stride;
    long ox,oy,dx,dy;
    unsigned int raw,want,c,i,key;
    int visible;
    stride=f==AGL_INDEX4?5:f==AGL_INDEX8?9:17;
    memset(art,0xa5,sizeof art);
    memset(&pal,0,sizeof pal);
    assert(agl_surface_init(&src,7,6,f,stride,art,sizeof art)==AGL_OK);
    assert(agl_context_init(&ctx)==AGL_OK);
    assert(agl_set_target(&ctx,&src)==AGL_OK);
    for(y=0;y<6;++y) for(x=0;x<7;++x)
        assert(agl_put_pixel(&ctx,(long)x,(long)y,raw_at(f,x,y))==AGL_OK);
    if(f!=AGL_RGB555) {
        for(i=0;i<256;++i) assert(agl_palette_set(&pal,i,i*3u)==AGL_OK);
        if(f==AGL_INDEX4) for(i=0;i<16;++i)
            assert(agl_palette_set_banked(&pal,3,i,3000u+i*3u)==AGL_OK);
        assert(agl_surface_set_palette(&src,&pal,0)==AGL_OK);
    }
    memcpy(saved,art,sizeof art);
    key=raw_at(f,1,1);
    for(sw=1;sw<=5;++sw) for(sh=1;sh<=4;++sh) {
        assert(agl_object_init(&o,&src,1,1,sw,sh)==AGL_OK);
        assert(agl_object_set_transparency(&o,1,key)==AGL_OK);
        if(f==AGL_INDEX4) assert(agl_object_set_palette_bank(&o,3)==AGL_OK);
        for(dw=1;dw<=9;++dw) for(dh=1;dh<=7;++dh) {
            assert(agl_scaled_object_init(&s,&o,dw,dh)==AGL_OK);
            for(ox=-3;ox<=3;ox+=3) for(oy=-2;oy<=2;oy+=2) {
                assert(agl_scaled_object_set_position(&s,ox,oy)==AGL_OK);
                for(y=0;y<6;++y) {
                    memset(line,0x99,sizeof line);
                    assert(agl_scaled_scanline_render(&s,7,6,y,0x1234,line,sizeof line)==AGL_OK);
                    for(x=0;x<7;++x) {
                        dx=(long)x-ox;dy=(long)y-oy;
                        visible=dx>=0 && dy>=0 &&
                          (unsigned long)dx<dw && (unsigned long)dy<dh;
                        raw=0;
                        if(visible) {
                            sx=1+(size_t)dx*sw/dw;sy=1+(size_t)dy*sh/dh;
                            raw=raw_at(f,sx,sy);
                            if(raw==key) visible=0;
                        }
                        want=visible?resolve(f,raw):0x1234;
                        assert(agl_scaled_object_sample(&s,(long)x,(long)y,&px)==AGL_OK);
                        assert(px.object==(visible?&o:NULL));
                        assert(px.raw==(visible?raw:0));
                        if(visible) {
                            assert(agl_object_resolve_rgb555(&px,&c)==AGL_OK && c==want);
                        }
                        assert(((unsigned int)line[2*x]|((unsigned int)line[2*x+1]<<8))==want);
                        ++cases;
                    }
                    assert(line[14]==0x99 && line[15]==0x99);
                }
            }
        }
    }
    assert(!memcmp(art,saved,sizeof art));
}

static void boundaries(void)
{
    unsigned char art[3]={1,2,3},line[8];
    AGLSurface src;
    AGLObject o;
    AGLScaledObject s,before;
    AGLObjectPixel px;
    AGLPalette pal;
    assert(agl_surface_init(&src,3,1,AGL_INDEX8,0,art,sizeof art)==AGL_OK);
    assert(agl_object_init(&o,&src,0,0,3,1)==AGL_OK);
    assert(agl_scaled_object_init(&s,&o,6,1)==AGL_OK);
    before=s;
    assert(agl_scaled_object_set_size(&s,0,1)==AGL_INVALID_ARGUMENT);
    assert(s.width==before.width && s.height==before.height);
    assert(agl_scaled_object_set_position(&s,LONG_MAX,0)==AGL_OVERFLOW);
    assert(s.x==before.x && s.y==before.y);
    px.raw=999;
    assert(agl_scaled_object_sample(&s,-1,0,&px)==AGL_OUT_OF_BOUNDS && px.raw==999);
    memset(line,0x77,sizeof line);
    assert(agl_scaled_scanline_render(&s,3,1,0,0,line,sizeof line)==AGL_NO_PALETTE);
    assert(!memcmp(line,"wwwwwwww",8));
    assert(agl_scaled_scanline_render(&s,3,1,0,0,art,6)==AGL_INVALID_ARGUMENT);
    assert(agl_scaled_scanline_render(&s,3,1,0,0,line,5)==AGL_INSUFFICIENT_STORAGE);
    assert(agl_scaled_scanline_render(&s,3,1,1,0,line,8)==AGL_OUT_OF_BOUNDS);
    assert(agl_scaled_scanline_render(&s,3,1,0,0x8000,line,8)==AGL_INVALID_COLOR);
    memset(&pal,0,sizeof pal);
    assert(agl_palette_set(&pal,1,11)==AGL_OK);
    assert(agl_palette_set(&pal,2,22)==AGL_OK);
    assert(agl_palette_set(&pal,3,33)==AGL_OK);
    assert(agl_surface_set_palette(&src,&pal,0)==AGL_OK);
    /* Source display position is not the scaled instance position. */
    assert(agl_object_set_position(&o,100,100)==AGL_OK);
    assert(agl_scaled_object_sample(&s,0,0,&px)==AGL_OK && px.raw==1);
    assert(agl_scaled_object_set_size(&s,3,1)==AGL_OK);
    assert(agl_scaled_scanline_render(&s,3,1,0,0,line,8)==AGL_OK);
    assert(line[0]==11 && line[2]==22 && line[4]==33);
    if((unsigned long)(size_t)ULONG_MAX==ULONG_MAX) {
        assert(agl_scaled_object_set_position(&s,LONG_MIN,0)==AGL_OK);
        assert(agl_scaled_object_set_size(&s,(size_t)ULONG_MAX,1)==AGL_OK);
        /* d=LONG_MAX+1; d*n overflows, exact quotient =1. */
        assert(agl_scaled_object_sample(&s,0,0,&px)==AGL_OK && px.raw==2);
        assert(agl_scaled_object_sample(&s,LONG_MAX-1,0,&px)==AGL_OK && px.raw==3);
        assert(agl_scaled_object_sample(&s,LONG_MAX,0,&px)==AGL_OK && !px.object);
        assert(agl_scaled_scanline_render(&s,3,1,0,0,line,8)==AGL_OK);
        assert(line[0]==22 && line[2]==22 && line[4]==22);
    }
    /* Fully keyed/invisible coverage requires no palette. */
    assert(agl_surface_set_palette(&src,NULL,0)==AGL_OK);
    assert(agl_object_init(&o,&src,0,0,1,1)==AGL_OK);
    assert(agl_object_set_transparency(&o,1,1)==AGL_OK);
    assert(agl_scaled_object_init(&s,&o,3,1)==AGL_OK);
    assert(agl_scaled_scanline_render(&s,3,1,0,0x1234,line,8)==AGL_OK);
    assert(line[0]==0x34 && line[1]==0x12 && line[2]==0x34 && line[4]==0x34);
}

int main(void)
{
    matrix(AGL_INDEX4);matrix(AGL_INDEX8);matrix(AGL_RGB555);boundaries();
    printf("AGL-08A: %lu point/scanline comparisons passed; boundary cases passed.\n",cases);
    return 0;
}
