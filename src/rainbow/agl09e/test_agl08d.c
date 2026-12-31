#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long checks;
static unsigned int read_color(const unsigned char *p)
{
    return (unsigned int)p[0]|((unsigned int)p[1]<<8);
}
static void oracle(unsigned long fx,unsigned long fy,int keyed,
                   const unsigned int *colors,AGLFilteredSample *s)
{
    unsigned long weights[4],w;
    unsigned int i,c;
    weights[0]=65536UL-256UL*fx-256UL*fy+fx*fy;
    weights[1]=256UL*fx-fx*fy;
    weights[2]=256UL*fy-fx*fy;
    weights[3]=fx*fy;
    s->r=s->g=s->b=s->coverage=0;
    for(i=0;i<4;++i) {
        if(keyed && i==0) continue;
        w=weights[i];c=colors[i];
        s->coverage+=w;s->r+=w*(c/1024u);
        s->g+=w*((c/32u)%32u);s->b+=w*(c%32u);
    }
}
static unsigned int composite(const AGLFilteredSample *s,unsigned int bg)
{
    unsigned long n=65536UL-s->coverage;
    return (unsigned int)(1024UL*((s->r+n*(bg/1024u)+32768UL)/65536UL)
         +32UL*((s->g+n*((bg/32u)%32u)+32768UL)/65536UL)
         +((s->b+n*(bg%32u)+32768UL)/65536UL));
}
static void eq(const AGLFilteredSample *a,const AGLFilteredSample *b)
{
    assert(a->r==b->r && a->g==b->g && a->b==b->b && a->coverage==b->coverage);
}
static void grid(AGLFormat f)
{
    const unsigned int colors[4]={0x7c00,0x001f,0x03e0,0x7fff};
    unsigned char art[40],saved[40],line[10],point[10],mip[4];
    AGLSurface src,dst;
    AGLContext ctx;
    AGLPalette pal;
    AGLObject o;
    AGLAffineObject a;
    AGLAffineMap m={0,0,0,0,0,0};
    AGLFilteredSample s,want,unchanged;
    unsigned int i,j,c,raw,key,x,y,mode,bg=0x152b;
    long u,v;
    memset(art,0x99,sizeof art);memset(&pal,0,sizeof pal);
    assert(agl_surface_init(&src,4,4,f,f==AGL_INDEX4?3:f==AGL_INDEX8?5:9,art,sizeof art)==AGL_OK);
    assert(agl_context_init(&ctx)==AGL_OK && agl_set_target(&ctx,&src)==AGL_OK);
    for(i=0;i<4;++i) {
        raw=f==AGL_RGB555?colors[i]:i+1;
        assert(agl_put_pixel(&ctx,1+(long)(i%2),1+(long)(i/2),raw)==AGL_OK);
        if(f==AGL_INDEX4) assert(agl_palette_set_banked(&pal,3,i+1,colors[i])==AGL_OK);
        if(f==AGL_INDEX8) assert(agl_palette_set(&pal,i+1,colors[i])==AGL_OK);
    }
    if(f==AGL_RGB555) art[9+3]|=0x80;
    else assert(agl_surface_set_palette(&src,&pal,0)==AGL_OK);
    memcpy(saved,art,sizeof art);
    assert(agl_object_init(&o,&src,1,1,2,2)==AGL_OK);
    if(f==AGL_INDEX4) assert(agl_object_set_palette_bank(&o,3)==AGL_OK);
    key=f==AGL_RGB555?colors[0]:1;
    assert(agl_affine_object_init(&a,&o,0,0,1,1,&m)==AGL_OK);
    for(mode=0;mode<2;++mode) {
        assert(agl_object_set_transparency(&o,(int)mode,key)==AGL_OK);
        for(j=0;j<256;++j) for(i=0;i<256;++i) {
            /* Include discarded low bits, including the 255/256 edge. */
            m.u0=(long)i*256+255;m.v0=(long)j*256+127;
            assert(agl_affine_object_set_mapping(&a,1,1,&m)==AGL_OK);
            assert(agl_affine_filter_sample(&a,0,0,AGL_FILTER_BILINEAR,&s)==AGL_OK);
            oracle(i,j,(int)mode,colors,&want);eq(&s,&want);
            assert(agl_filter_over_rgb555(&s,bg,&c)==AGL_OK);
            assert(c==composite(&want,bg));++checks;
        }
        /* Clamped bottom-right neighbour, with no atlas bleed. */
        m.u0=131071L;m.v0=131071L;
        assert(agl_affine_object_set_mapping(&a,1,1,&m)==AGL_OK);
        assert(agl_affine_filter_sample(&a,0,0,AGL_FILTER_BILINEAR,&s)==AGL_OK);
        assert(s.coverage==65536UL && s.r==31UL*65536UL && s.g==s.r && s.b==s.r);
        m.u0=-1;
        assert(agl_affine_object_set_mapping(&a,1,1,&m)==AGL_OK);
        assert(agl_affine_filter_sample(&a,0,0,AGL_FILTER_BILINEAR,&s)==AGL_OK && s.coverage==0);
        m.u0=65536L;m.v0=32768L;m.ux=-32768L;m.vx=16384L;
        m.uy=16384L;m.vy=-32768L;
        assert(agl_affine_object_set_mapping(&a,4,3,&m)==AGL_OK);
        assert(agl_affine_object_set_position(&a,-1,0)==AGL_OK);
        for(y=0;y<4;++y) {
            memset(line,0x77,sizeof line);memset(point,0x77,sizeof point);
            assert(agl_affine_filtered_scanline_render(&a,4,4,y,AGL_FILTER_BILINEAR,bg,line,sizeof line)==AGL_OK);
            assert(agl_affine_filtered_scanline_render(&a,4,4,y,AGL_FILTER_POINT,bg,point,sizeof point)==AGL_OK);
            for(x=0;x<4;++x) {
                assert(agl_affine_filter_sample(&a,x,y,AGL_FILTER_BILINEAR,&s)==AGL_OK);
                assert(read_color(line+x*2)==composite(&s,bg));
                assert(agl_affine_filter_sample(&a,x,y,AGL_FILTER_POINT,&s)==AGL_OK);
                assert(read_color(point+x*2)==composite(&s,bg));
                u=m.u0+((long)x+1)*m.ux+(long)y*m.uy;
                v=m.v0+((long)x+1)*m.vx+(long)y*m.vy;
                if(x<3 && y<3 && u>=0 && v>=0 && u<65536L && v<65536L) {
                    oracle((unsigned long)u/256,(unsigned long)v/256,(int)mode,colors,&want);
                    assert(read_color(line+x*2)==composite(&want,bg));
                }
            }
            assert(line[8]==0x77 && line[9]==0x77 && point[8]==0x77 && point[9]==0x77);
        }
        assert(agl_affine_object_set_position(&a,0,0)==AGL_OK);
        m.ux=m.vx=m.uy=m.vy=0;
    }
    unchanged=s;
    assert(agl_affine_filter_sample(&a,0,0,(AGLFilter)9,&s)==AGL_INVALID_ARGUMENT);eq(&s,&unchanged);
    assert(agl_surface_init(&dst,1,1,AGL_RGB555,4,mip,sizeof mip)==AGL_OK);
    memset(mip,0x77,sizeof mip);
    assert(agl_mip_level_rgb555(&o,&dst)==AGL_INVALID_ARGUMENT);
    assert(agl_object_set_transparency(&o,0,key)==AGL_OK);
    assert(agl_mip_level_rgb555(&o,&dst)==AGL_OK);
    assert(read_color(mip)==0x4210 && mip[2]==0x77 && mip[3]==0x77);
    assert(!memcmp(saved,art,sizeof art));
}
static void errors_and_odd(void)
{
    AGLSurface src,dst;
    AGLObject o;
    AGLAffineObject a;
    AGLAffineMap m={32768L,0,0,0,0,0};
    AGLPalette p;
    AGLFilteredSample s={1,2,3,4},saved=s;
    unsigned char art[9]={0,1,0,1,0,1,0,1,0},out[12];
    unsigned int c=99;
    memset(out,0x77,sizeof out);memset(&p,0,sizeof p);
    assert(agl_surface_init(&src,3,3,AGL_INDEX8,0,art,sizeof art)==AGL_OK);
    assert(agl_object_init(&o,&src,0,0,3,3)==AGL_OK);
    assert(agl_object_set_transparency(&o,1,0)==AGL_OK);
    assert(agl_affine_object_init(&a,&o,0,0,1,1,&m)==AGL_OK);
    assert(agl_affine_filter_sample(&a,0,0,AGL_FILTER_BILINEAR,&s)==AGL_NO_PALETTE);eq(&s,&saved);
    assert(agl_affine_filtered_scanline_render(&a,2,1,0,AGL_FILTER_BILINEAR,0,out,sizeof out)==AGL_NO_PALETTE);
    assert(!memcmp(out,"wwwwwwwwwwww",12));
    m.u0=0;
    assert(agl_affine_object_set_mapping(&a,1,1,&m)==AGL_OK);
    assert(agl_affine_filter_sample(&a,0,0,AGL_FILTER_BILINEAR,&s)==AGL_OK && s.coverage==0);
    assert(agl_filter_over_rgb555(&s,0x1234,&c)==AGL_OK && c==0x1234);
    s.coverage=65537UL;
    assert(agl_filter_over_rgb555(&s,0,&c)==AGL_INVALID_ARGUMENT && c==0x1234);
    assert(agl_object_set_transparency(&o,0,0)==AGL_OK);
    assert(agl_surface_init(&dst,2,2,AGL_RGB555,6,out,sizeof out)==AGL_OK);
    assert(agl_mip_level_rgb555(&o,&dst)==AGL_NO_PALETTE);
    assert(!memcmp(out,"wwwwwwwwwwww",12));
    assert(agl_palette_set(&p,0,0)==AGL_OK && agl_palette_set(&p,1,0x7fff)==AGL_OK);
    assert(agl_surface_set_palette(&src,&p,0)==AGL_OK);
    assert(agl_mip_level_rgb555(&o,&dst)==AGL_OK);
    assert(read_color(out)==0x4210 && read_color(out+2)==0x4210);
    assert(read_color(out+6)==0x4210 && read_color(out+8)==0);
    assert(out[4]==0x77 && out[5]==0x77 && out[10]==0x77 && out[11]==0x77);
}
int main(void)
{
    grid(AGL_INDEX4);grid(AGL_INDEX8);grid(AGL_RGB555);
    errors_and_odd();
    printf("AGL-08D: %lu fractional oracle comparisons plus edge, scanline and mip tests passed\n",checks);
    return 0;
}
