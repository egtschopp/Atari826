#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long points;

/* Independent simple signed-coordinate oracle for bounded test inputs. */
static int oracle(long p,long n,AGLEdgeMode mode,size_t *v)
{
    if(p<0 || p>=n) {
        if(mode==AGL_EDGE_EMPTY) return 0;
        if(mode==AGL_EDGE_CLAMP) p=p<0?0:n-1;
        else {
            while(p<0) p+=n;
            while(p>=n) p-=n;
        }
    }
    *v=(size_t)p;
    return 1;
}

static unsigned int art(AGLFormat f,size_t x,size_t y)
{
    unsigned int v=(unsigned int)(x*37+y*113+17);
    return f==AGL_INDEX4?v&15u:f==AGL_INDEX8?v&255u:(v*71u)&32767u;
}

static void matrix(void)
{
    unsigned char pixels[96],entries[20],before[96],old[20];
    AGLFormat fmts[]={AGL_INDEX4,AGL_INDEX8,AGL_RGB555};
    AGLEdgeMode modes[]={AGL_EDGE_EMPTY,AGL_EDGE_WRAP,AGL_EDGE_CLAMP};
    AGLSurface surface;
    AGLContext ctx;
    AGLPalette palette;
    AGLTileset set;
    AGLTileMap map;
    AGLBackgroundLayer layer,other;
    AGLTileSample sample;
    AGLResult r;
    unsigned int tile,bank,raw,color,expected,i;
    size_t x,y,mx=0,my=0,ax,ay;
    int f,a,b,dx,dy,hit;
    assert(agl_context_init(&ctx)==AGL_OK);
    assert(agl_palette_init(&palette)==AGL_OK);
    for(i=0;i<256;++i)
        assert(agl_palette_set(&palette,i,i*103u)==AGL_OK);
    for(f=0;f<3;++f) {
        memset(pixels,0xa5,sizeof pixels);
        memset(entries,0xa5,sizeof entries);
        assert(agl_surface_init(&surface,6,4,fmts[f],15,pixels,sizeof pixels)==AGL_OK);
        if(f<2) assert(agl_surface_set_palette(&surface,&palette,f==0?9:0)==AGL_OK);
        assert(agl_set_target(&ctx,&surface)==AGL_OK);
        for(y=0;y<4;++y) for(x=0;x<6;++x)
            assert(agl_put_pixel(&ctx,(long)x,(long)y,art(fmts[f],x,y))==AGL_OK);
        assert(agl_tileset_init(&set,&surface,3,2)==AGL_OK);
        assert(agl_tilemap_init(&map,&set,3,2,9,entries+1,19)==AGL_OK);
        for(y=0;y<2;++y) for(x=0;x<3;++x)
            assert(agl_tilemap_set(&map,x,y,(unsigned int)((x+3*y)%4),
                   f==0?(unsigned int)(x+3*y+1):0)==AGL_OK);
        memcpy(before,pixels,sizeof pixels);memcpy(old,entries,sizeof entries);
        assert(agl_layer_init(&layer,&map,8)==AGL_OK);
        assert(agl_layer_init(&other,&map,5)==AGL_OK);
        assert(layer.scroll_x==0 && layer.scroll_y==0 &&
               layer.edge_x==AGL_EDGE_EMPTY && layer.edge_y==AGL_EDGE_EMPTY);
        for(a=0;a<3;++a) for(b=0;b<3;++b) {
            assert(agl_layer_set_edges(&layer,modes[a],modes[b])==AGL_OK);
            for(dx=-11;dx<=11;++dx) for(dy=-6;dy<=6;++dy) {
                assert(agl_layer_set_scroll(&layer,dx,dy)==AGL_OK);
                for(y=0;y<9;++y) for(x=0;x<16;++x) {
                    hit=oracle((long)x+dx,9,modes[a],&mx) &&
                        oracle((long)y+dy,4,modes[b],&my);
                    sample.tile=999;sample.bank=998;sample.raw=997;color=996;
                    r=agl_layer_view_sample(&layer,x,y,&sample);
                    if(!hit) {
                        assert(r==AGL_NO_PIXEL && sample.tile==999 &&
                               sample.bank==998 && sample.raw==997);
                        assert(agl_layer_view_get_rgb555(&layer,x,y,&color)==AGL_NO_PIXEL && color==996);
                    } else {
                        tile=(unsigned int)((mx/3+3*(my/2))%4);
                        bank=f==0?(unsigned int)(mx/3+3*(my/2)+1):0;
                        ax=3*(tile%2)+mx%3;ay=2*(tile/2)+my%2;
                        raw=art(fmts[f],ax,ay);
                        expected=f==0?(bank*16+raw)*103u:f==1?raw*103u:raw;
                        assert(r==AGL_OK && sample.tile==tile && sample.bank==bank && sample.raw==raw);
                        assert(agl_layer_view_get_rgb555(&layer,x,y,&color)==AGL_OK && color==expected);
                    }
                    ++points;
                }
            }
        }
        assert(other.scroll_x==0 && other.scroll_y==0 &&
               other.edge_x==AGL_EDGE_EMPTY && other.edge_y==AGL_EDGE_EMPTY &&
               other.priority==5 && layer.priority==8);
        assert(agl_layer_sample(&layer,0,0,&sample)==AGL_OK && sample.raw==art(fmts[f],0,0));
        assert(agl_layer_sample(&layer,9,0,&sample)==AGL_OUT_OF_BOUNDS);
        assert(agl_layer_view_sample(&other,0,0,&sample)==AGL_OK && sample.raw==art(fmts[f],0,0));
        assert(memcmp(before,pixels,sizeof pixels)==0 && memcmp(old,entries,sizeof entries)==0);
    }
}

/* Modular reference for extremes: bit-at-a-time reduction without
   overflow, then small signed addition. Fixed small n. */
static unsigned long small_mod(unsigned long a,unsigned long n)
{
    unsigned long r=0,bit=ULONG_MAX-(ULONG_MAX>>1);
    while(bit) { r=(2*r+((a&bit)!=0?1UL:0UL))%n;bit>>=1; }
    return r;
}

static size_t mod_ref(size_t x,long offset,unsigned long n)
{
    unsigned long a=small_mod((unsigned long)x,n);
    unsigned long b=offset<0?small_mod((unsigned long)(-(offset+1)),n)+1:
        small_mod((unsigned long)offset,n);
    return (size_t)((a+n+(offset<0?n-b:b))%n);
}

static void extremes(void)
{
    unsigned char artbytes[]={0x01,0x23,0x40},entries[10];
    AGLSurface atlas;
    AGLTileset set;
    AGLTileMap map;
    AGLBackgroundLayer layer;
    AGLTileSample sample;
    unsigned int c;
    long offsets[]={LONG_MIN,LONG_MIN+1,-1,0,1,LONG_MAX-1,LONG_MAX};
    size_t coords[]={0,1,4,5,(size_t)-1,(size_t)-2,(size_t)LONG_MAX};
    size_t i,j,k;
    assert(agl_surface_init(&atlas,5,1,AGL_INDEX4,0,artbytes,sizeof artbytes)==AGL_OK);
    assert(agl_tileset_init(&set,&atlas,1,1)==AGL_OK);
    assert(agl_tilemap_init(&map,&set,5,1,0,entries,sizeof entries)==AGL_OK);
    for(k=0;k<5;++k) assert(agl_tilemap_set(&map,k,0,(unsigned int)k,0)==AGL_OK);
    assert(agl_layer_init(&layer,&map,0)==AGL_OK);
    assert(agl_layer_set_edges(&layer,AGL_EDGE_WRAP,AGL_EDGE_WRAP)==AGL_OK);
    for(i=0;i<sizeof offsets/sizeof offsets[0];++i)
        for(j=0;j<sizeof coords/sizeof coords[0];++j) {
            assert(agl_layer_set_scroll(&layer,offsets[i],offsets[i])==AGL_OK);
            assert(agl_layer_view_sample(&layer,coords[j],coords[j],&sample)==AGL_OK);
            assert(sample.tile==mod_ref(coords[j],offsets[i],5) && sample.raw==sample.tile);
        }
    assert(agl_layer_set_edges(&layer,AGL_EDGE_CLAMP,AGL_EDGE_CLAMP)==AGL_OK);
    assert(agl_layer_set_scroll(&layer,LONG_MIN,LONG_MIN)==AGL_OK);
    assert(agl_layer_view_sample(&layer,0,0,&sample)==AGL_OK && sample.tile==0);
    assert(agl_layer_set_scroll(&layer,LONG_MAX,LONG_MAX)==AGL_OK);
    assert(agl_layer_view_sample(&layer,(size_t)-1,(size_t)-1,&sample)==AGL_OK && sample.tile==4);
    assert(agl_layer_set_edges(&layer,(AGLEdgeMode)99,AGL_EDGE_EMPTY)==AGL_INVALID_ARGUMENT);
    assert(layer.edge_x==AGL_EDGE_CLAMP && layer.edge_y==AGL_EDGE_CLAMP);
    assert(agl_layer_set_edges(&layer,AGL_EDGE_EMPTY,AGL_EDGE_WRAP)==AGL_OK);
    assert(agl_layer_view_sample(&layer,(size_t)-1,0,&sample)==AGL_NO_PIXEL && sample.tile==4);
    assert(agl_layer_set_scroll(&layer,LONG_MIN,0)==AGL_OK);
    assert(agl_layer_view_sample(&layer,0,0,&sample)==AGL_NO_PIXEL);
    if((unsigned long)(size_t)-1>(unsigned long)LONG_MAX) {
        size_t mag=(size_t)((unsigned long)LONG_MAX+1UL);
        /* two's-complement LONG_MIN or symmetric signed range */
        if(LONG_MIN+LONG_MAX==-1L) {
            assert(agl_layer_view_sample(&layer,mag+2,0,&sample)==AGL_OK && sample.tile==2);
        }
    }
    assert(agl_layer_init(&layer,&map,0)==AGL_OK);
    assert(layer.scroll_x==0 && layer.edge_x==AGL_EDGE_EMPTY);
    c=0x1234;
    assert(agl_layer_view_get_rgb555(&layer,0,0,&c)==AGL_NO_PALETTE && c==0x1234);
    assert(agl_layer_view_get_rgb555(&layer,5,0,&c)==AGL_NO_PIXEL && c==0x1234);
    entries[0]=255;entries[1]=15;
    assert(agl_layer_view_sample(&layer,0,0,&sample)==AGL_OUT_OF_BOUNDS);
    assert(agl_layer_view_sample(&layer,5,0,&sample)==AGL_NO_PIXEL);
    assert(agl_layer_set_scroll(NULL,1,1)==AGL_INVALID_ARGUMENT);
    assert(agl_layer_set_edges(NULL,AGL_EDGE_WRAP,AGL_EDGE_WRAP)==AGL_INVALID_ARGUMENT);
    assert(agl_layer_view_sample(NULL,0,0,&sample)==AGL_INVALID_ARGUMENT);
    assert(agl_layer_view_sample(&layer,0,0,NULL)==AGL_INVALID_ARGUMENT);
    assert(agl_layer_view_get_rgb555(&layer,0,0,NULL)==AGL_INVALID_ARGUMENT);
}

int main(void)
{
    matrix();extremes();
    printf("AGL-06B: %lu viewport comparisons passed; extreme offsets, edge modes and shared layers passed.\n",points);
    return 0;
}
