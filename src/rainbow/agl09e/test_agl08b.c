#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long points;
static unsigned int raw_at(AGLFormat f,size_t x,size_t y)
{
    unsigned int n=(unsigned int)(x+5*y+1);
    return f==AGL_RGB555?n*541u:n%16u;
}
static unsigned int resolved(AGLFormat f,unsigned int raw)
{
    if(f==AGL_RGB555) return raw;
    return f==AGL_INDEX4?1000u+raw*5u:raw*5u;
}

/* Independent forward oracle materializes oriented source grid, then
   scales from that grid. Does not duplicate inverse coordinate formula. */
static void matrix(AGLFormat f)
{
    AGLSurface src;
    AGLContext ctx;
    AGLPalette pal;
    AGLObject o;
    AGLScaledObject s;
    AGLObjectPixel px;
    unsigned char art[90],saved[90],line[14];
    unsigned int grid[16],turn,flags,i,key,raw,want,c;
    size_t sw,sh,dw,dh,x,y,u,v,ow,oh,w,h;
    long ox,oy,dx,dy;
    int visible;
    memset(art,0xa5,sizeof art);memset(&pal,0,sizeof pal);
    assert(agl_surface_init(&src,6,5,f,
                   f==AGL_INDEX4?5:f==AGL_INDEX8?7:15,art,sizeof art)==AGL_OK);
    assert(agl_context_init(&ctx)==AGL_OK);
    assert(agl_set_target(&ctx,&src)==AGL_OK);
    for(y=0;y<5;++y) for(x=0;x<6;++x)
        assert(agl_put_pixel(&ctx,(long)x,(long)y,raw_at(f,x,y))==AGL_OK);
    if(f!=AGL_RGB555) {
        for(i=0;i<256;++i) assert(agl_palette_set(&pal,i,i*5u)==AGL_OK);
        if(f==AGL_INDEX4) for(i=0;i<16;++i)
            assert(agl_palette_set_banked(&pal,2,i,1000u+i*5u)==AGL_OK);
        assert(agl_surface_set_palette(&src,&pal,0)==AGL_OK);
    } else {
        /* Reserved bit ignored on reads, retained in source. */
        for(y=0;y<5;++y) for(x=0;x<6;++x) art[y*15+2*x+1]|=0x80;
    }
    memcpy(saved,art,sizeof art);key=raw_at(f,1,1);
    for(sw=1;sw<=4;++sw) for(sh=1;sh<=3;++sh) {
        assert(agl_object_init(&o,&src,1,1,sw,sh)==AGL_OK);
        assert(agl_object_set_transparency(&o,1,key)==AGL_OK);
        if(f==AGL_INDEX4) assert(agl_object_set_palette_bank(&o,2)==AGL_OK);
        for(turn=0;turn<4;++turn) for(flags=0;flags<4;++flags) {
            ow=turn%2?sh:sw;oh=turn%2?sw:sh;
            for(y=0;y<sh;++y) for(x=0;x<sw;++x) {
                switch(turn) {
                case 0:u=x;v=y;break;
                case 1:u=sh-1-y;v=x;break;
                case 2:u=sw-1-x;v=sh-1-y;break;
                default:u=y;v=sw-1-x;break;
                }
                if(flags&1) u=ow-1-u;
                if(flags&2) v=oh-1-v;
                grid[v*ow+u]=raw_at(f,x+1,y+1);
            }
            for(dw=1;dw<=6;++dw) for(dh=1;dh<=5;++dh) {
                assert(agl_scaled_object_init(&s,&o,dw,dh)==AGL_OK);
                assert(s.rotation==AGL_ROTATE_0 && s.flips==0);
                assert(agl_scaled_object_set_orientation(&s,(AGLQuarterTurn)turn,flags)==AGL_OK);
                assert(agl_scaled_object_oriented_size(&s,&w,&h)==AGL_OK && w==ow && h==oh);
                assert(s.width==dw && s.height==dh);
                for(ox=-2;ox<=2;ox+=4) for(oy=-1;oy<=1;oy+=2) {
                    assert(agl_scaled_object_set_position(&s,ox,oy)==AGL_OK);
                    for(y=0;y<5;++y) {
                        memset(line,0x99,sizeof line);
                        assert(agl_scaled_scanline_render(&s,6,5,y,0x1234,line,sizeof line)==AGL_OK);
                        for(x=0;x<6;++x) {
                            dx=(long)x-ox;dy=(long)y-oy;
                            visible=dx>=0 && dy>=0 &&
                                    (unsigned long)dx<dw && (unsigned long)dy<dh;
                            raw=0;
                            if(visible) {
                                raw=grid[((size_t)dy*oh/dh)*ow+(size_t)dx*ow/dw];
                                if(raw==key) visible=0;
                            }
                            want=visible?resolved(f,raw):0x1234;
                            assert(agl_scaled_object_sample(&s,(long)x,(long)y,&px)==AGL_OK);
                            assert(px.object==(visible?&o:NULL) && px.raw==(visible?raw:0));
                            if(visible)
                                assert(agl_object_resolve_rgb555(&px,&c)==AGL_OK && c==want);
                            assert(((unsigned int)line[2*x]|((unsigned int)line[2*x+1]<<8))==want);
                            ++points;
                        }
                        assert(line[12]==0x99 && line[13]==0x99);
                    }
                }
            }
        }
    }
    assert(!memcmp(art,saved,sizeof art));
}

static void boundaries(void)
{
    unsigned char art[6]={1,2,3,4,5,6},line[8];
    AGLSurface a;
    AGLObject o;
    AGLScaledObject s;
    AGLObjectPixel px;
    size_t w=99,h=99;
    AGLPalette p;
    assert(agl_surface_init(&a,3,2,AGL_INDEX8,0,art,sizeof art)==AGL_OK);
    assert(agl_object_init(&o,&a,0,0,3,2)==AGL_OK);
    assert(agl_scaled_object_init(&s,&o,2,3)==AGL_OK);
    assert(agl_scaled_object_set_orientation(&s,AGL_ROTATE_90,0)==AGL_OK);
    /* 1 2 3 / 4 5 6 becomes 4 1 / 5 2 / 6 3. */
    assert(agl_scaled_object_sample(&s,0,0,&px)==AGL_OK && px.raw==4);
    assert(agl_scaled_object_sample(&s,1,2,&px)==AGL_OK && px.raw==3);
    assert(agl_scaled_object_set_orientation(&s,(AGLQuarterTurn)4,0)==AGL_INVALID_ARGUMENT);
    assert(agl_scaled_object_set_orientation(&s,AGL_ROTATE_180,4)==AGL_INVALID_ARGUMENT);
    assert(s.rotation==AGL_ROTATE_90 && s.flips==0);
    assert(agl_scaled_object_oriented_size(&s,&w,&w)==AGL_INVALID_ARGUMENT && w==99);
    assert(agl_scaled_object_oriented_size(&s,&w,&h)==AGL_OK && w==2 && h==3);
    memset(line,0x77,sizeof line);
    assert(agl_scaled_scanline_render(&s,2,3,0,0,line,sizeof line)==AGL_NO_PALETTE);
    assert(!memcmp(line,"wwwwwwww",8));
    memset(&p,0,sizeof p);
    assert(agl_palette_set(&p,4,44)==AGL_OK);
    assert(agl_palette_set(&p,1,11)==AGL_OK);
    assert(agl_surface_set_palette(&a,&p,0)==AGL_OK);
    assert(agl_scaled_scanline_render(&s,2,3,0,0,line,sizeof line)==AGL_OK);
    assert(line[0]==44 && line[2]==11 && line[4]==0x77);
    if((unsigned long)(size_t)ULONG_MAX==ULONG_MAX) {
        assert(agl_scaled_object_set_position(&s,LONG_MIN,0)==AGL_OK);
        assert(agl_scaled_object_set_size(&s,(size_t)ULONG_MAX,3)==AGL_OK);
        assert(agl_scaled_object_sample(&s,0,0,&px)==AGL_OK && px.raw==1);
        assert(agl_scaled_object_set_orientation(&s,AGL_ROTATE_90,AGL_FLIP_X)==AGL_OK);
        assert(agl_scaled_object_sample(&s,0,0,&px)==AGL_OK && px.raw==4);
        assert(agl_scaled_scanline_render(&s,2,3,0,0,line,sizeof line)==AGL_OK);
        assert(line[0]==44 && line[2]==44);
    }
}

int main(void)
{
    matrix(AGL_INDEX4);matrix(AGL_INDEX8);matrix(AGL_RGB555);
    boundaries();
    printf("AGL-08B: %lu independent oriented point/scanline comparisons passed; boundaries passed.\n",points);
    return 0;
}
