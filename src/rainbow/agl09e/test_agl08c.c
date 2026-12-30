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

static void matrix(AGLFormat f)
{
    static const long coeff[]={-65536L,-46341L,-32768L,0L,32768L,46341L,65536L};
    AGLSurface src;
    AGLContext ctx;
    AGLPalette pal;
    AGLObject o;
    AGLAffineObject a;
    AGLAffineMap m;
    AGLObjectPixel px;
    unsigned char art[90],saved[90],line[14];
    unsigned int i,j,k,l,origin,raw,want,c,key;
    size_t x,y,w=5,h=4;
    long ox,oy,dx,dy,u,v;
    int visible;
    memset(art,0xa5,sizeof art);memset(&pal,0,sizeof pal);
    assert(agl_surface_init(&src,6,5,f,f==AGL_INDEX4?5:f==AGL_INDEX8?7:15,
                           art,sizeof art)==AGL_OK);
    assert(agl_context_init(&ctx)==AGL_OK && agl_set_target(&ctx,&src)==AGL_OK);
    for(y=0;y<5;++y) for(x=0;x<6;++x)
        assert(agl_put_pixel(&ctx,(long)x,(long)y,raw_at(f,x,y))==AGL_OK);
    if(f!=AGL_RGB555) {
        for(i=0;i<256;++i) assert(agl_palette_set(&pal,i,i*5u)==AGL_OK);
        if(f==AGL_INDEX4) for(i=0;i<16;++i)
            assert(agl_palette_set_banked(&pal,2,i,1000u+i*5u)==AGL_OK);
        assert(agl_surface_set_palette(&src,&pal,0)==AGL_OK);
    } else for(y=0;y<5;++y) for(x=0;x<6;++x) art[y*15+2*x+1]|=0x80;
    memcpy(saved,art,sizeof art);key=raw_at(f,1,1);
    assert(agl_object_init(&o,&src,1,1,4,3)==AGL_OK);
    assert(agl_object_set_transparency(&o,1,key)==AGL_OK);
    if(f==AGL_INDEX4) assert(agl_object_set_palette_bank(&o,2)==AGL_OK);
    for(i=0;i<7;++i) for(j=0;j<7;++j) for(k=0;k<7;++k) for(l=0;l<7;++l) {
        m.ux=coeff[i];m.vx=coeff[j];m.uy=coeff[k];m.vy=coeff[l];
        for(origin=0;origin<2;++origin) {
            m.u0=origin?98304L:-32768L;m.v0=origin?65536L:32768L;
            assert(agl_affine_object_init(&a,&o,0,0,w,h,&m)==AGL_OK);
            for(ox=-2;ox<=2;ox+=4) for(oy=-1;oy<=1;oy+=2) {
                assert(agl_affine_object_set_position(&a,ox,oy)==AGL_OK);
                for(y=0;y<5;++y) {
                    memset(line,0x99,sizeof line);
                    assert(agl_affine_scanline_render(&a,6,5,y,0x1234,line,sizeof line)==AGL_OK);
                    for(x=0;x<6;++x) {
                        dx=(long)x-ox;dy=(long)y-oy;
                        visible=dx>=0 && dy>=0 && (unsigned long)dx<w && (unsigned long)dy<h;
                        raw=0;
                        if(visible) {
                            /* Independent direct evaluator, small ranges safe. */
                            u=m.u0+dx*m.ux+dy*m.uy;
                            v=m.v0+dx*m.vx+dy*m.vy;
                            visible=u>=0 && v>=0 && u/65536L<4 && v/65536L<3;
                            if(visible) {
                                raw=raw_at(f,1+(size_t)(u/65536L),1+(size_t)(v/65536L));
                                if(raw==key) visible=0;
                            }
                        }
                        want=visible?resolved(f,raw):0x1234;
                        assert(agl_affine_object_sample(&a,(long)x,(long)y,&px)==AGL_OK);
                        assert(px.object==(visible?&o:NULL) && px.raw==(visible?raw:0));
                        if(visible) assert(agl_object_resolve_rgb555(&px,&c)==AGL_OK && c==want);
                        assert(((unsigned int)line[2*x]|((unsigned int)line[2*x+1]<<8))==want);
                        ++points;
                    }
                    assert(line[12]==0x99 && line[13]==0x99);
                }
            }
        }
    }
    assert(!memcmp(art,saved,sizeof art));
}

static void boundaries(void)
{
    unsigned char art[6]={1,2,3,4,5,6},line[8];
    AGLSurface s;
    AGLObject o;
    AGLAffineObject a;
    AGLAffineMap m={0,65536L,0,-65536L,65536L,0};
    AGLObjectPixel px;
    AGLPalette p;
    assert(agl_surface_init(&s,3,2,AGL_INDEX8,0,art,sizeof art)==AGL_OK);
    assert(agl_object_init(&o,&s,0,0,3,2)==AGL_OK);
    /* Exact clockwise quarter turn: D A / E B / F C. */
    assert(agl_affine_object_init(&a,&o,0,0,2,3,&m)==AGL_OK);
    assert(agl_affine_object_sample(&a,0,0,&px)==AGL_OK && px.raw==4);
    assert(agl_affine_object_sample(&a,1,2,&px)==AGL_OK && px.raw==3);
    px.raw=999;
    assert(agl_affine_object_sample(&a,-1,0,&px)==AGL_OUT_OF_BOUNDS && px.raw==999);
    memset(line,0x77,sizeof line);
    assert(agl_affine_scanline_render(&a,2,3,0,0,line,8)==AGL_NO_PALETTE);
    assert(!memcmp(line,"wwwwwwww",8));
    assert(agl_affine_scanline_render(&a,2,3,0,0,art,6)==AGL_INVALID_ARGUMENT);
    assert(agl_affine_scanline_render(&a,2,3,0,0,line,3)==AGL_INSUFFICIENT_STORAGE);
    memset(&p,0,sizeof p);
    assert(agl_palette_set(&p,4,44)==AGL_OK);
    assert(agl_palette_set(&p,1,11)==AGL_OK);
    assert(agl_surface_set_palette(&s,&p,0)==AGL_OK);
    assert(agl_affine_scanline_render(&a,2,3,0,0,line,8)==AGL_OK);
    assert(line[0]==44 && line[2]==11 && line[4]==0x77);
    m.u0=AGL_FIXED_MAX;m.ux=1;
    assert(agl_affine_object_set_mapping(&a,2,3,&m)==AGL_OVERFLOW);
    assert(a.map.u0==0 && a.map.ux==0 && a.width==2);
    m.u0=AGL_FIXED_MIN;m.ux=-1;
    assert(agl_affine_object_set_mapping(&a,2,3,&m)==AGL_OVERFLOW);
    assert(agl_affine_object_set_position(&a,LONG_MAX,0)==AGL_OVERFLOW);
    assert(a.x==0);
    m.u0=0;m.v0=0;m.ux=AGL_FIXED_MIN;m.vx=0;m.uy=0;m.vy=0;
    assert(agl_affine_object_set_mapping(&a,2,1,&m)==AGL_OK);
    assert(agl_affine_object_sample(&a,0,0,&px)==AGL_OK && px.raw==1);
    assert(agl_affine_object_sample(&a,1,0,&px)==AGL_OK && !px.object);
    assert(agl_affine_object_set_mapping(&a,3,1,&m)==AGL_OVERFLOW);
    /* Negative fractional coordinate: outside, not truncation to zero. */
    m.u0=-1;m.ux=1;m.v0=0;
    assert(agl_affine_object_set_mapping(&a,2,1,&m)==AGL_OK);
    assert(agl_affine_object_sample(&a,0,0,&px)==AGL_OK && !px.object);
    assert(agl_affine_object_sample(&a,1,0,&px)==AGL_OK && px.raw==1);
    /* Singular constant map and very large clipped offset. */
    m.u0=0;m.ux=0;
    assert(agl_affine_object_set_position(&a,LONG_MIN,0)==AGL_OK);
    if((unsigned long)(size_t)ULONG_MAX==ULONG_MAX) {
        assert(agl_affine_object_set_mapping(&a,(size_t)ULONG_MAX,1,&m)==AGL_OK);
        assert(agl_affine_object_sample(&a,0,0,&px)==AGL_OK && px.raw==1);
        assert(agl_affine_scanline_render(&a,2,1,0,0,line,8)==AGL_OK);
        assert(line[0]==11 && line[2]==11);
    }
#if LONG_MAX > 2147483647L
    m.u0=2147483648L;
    assert(agl_affine_object_set_mapping(&a,1,1,&m)==AGL_OVERFLOW);
#endif
    /* Noncontributing keyed pixel does not need a palette. */
    assert(agl_object_set_transparency(&o,1,1)==AGL_OK);
    assert(agl_surface_set_palette(&s,NULL,0)==AGL_OK);
    m.u0=0;
    assert(agl_affine_object_init(&a,&o,0,0,2,1,&m)==AGL_OK);
    assert(agl_affine_scanline_render(&a,2,1,0,0x1234,line,8)==AGL_OK);
    assert(line[0]==0x34 && line[1]==0x12 && line[2]==0x34 && line[3]==0x12);
}

int main(void)
{
    matrix(AGL_INDEX4);matrix(AGL_INDEX8);matrix(AGL_RGB555);boundaries();
    printf("AGL-08C: %lu independent affine point/scanline comparisons passed; boundaries passed.\n",points);
    return 0;
}
