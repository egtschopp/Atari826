#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long pixels;
static unsigned int art(AGLFormat fmt,size_t x,size_t y)
{
    unsigned int v=(unsigned int)(x*31+y*73+3);
    if(fmt==AGL_INDEX4) return v&15u;
    if(fmt==AGL_INDEX8) return v&255u;
    return (v*53u)&32767u;
}
static void matrix(void)
{
    AGLFormat formats[]={AGL_INDEX4,AGL_INDEX8,AGL_RGB555};
    unsigned char data[256],cells[64],old[256];
    AGLSurface atlas;
    AGLContext ctx;
    AGLPalette pal;
    AGLTileset set;
    AGLTileMap map;
    AGLBackgroundLayer layer;
    AGLTileSample sample;
    unsigned int t,b,c,expected,raw,idx,shift;
    size_t tw,th,x,y,row,col,sx,sy,stride;
    int f;
    assert(agl_context_init(&ctx)==AGL_OK);
    assert(agl_palette_init(&pal)==AGL_OK);
    for(idx=0;idx<256;++idx)
        assert(agl_palette_set(&pal,idx,idx*97u)==AGL_OK);
    for(f=0;f<3;++f) for(tw=1;tw<=4;++tw) for(th=1;th<=4;++th) {
        stride=f==0?(3*tw+1)/2:f==1?3*tw:6*tw;
        stride+=3;
        memset(data,0xa5,sizeof data);
        assert(agl_surface_init(&atlas,3*tw,2*th,formats[f],
                                stride,data,sizeof data)==AGL_OK);
        if(f<2) assert(agl_surface_set_palette(&atlas,&pal,f==0?7:0)==AGL_OK);
        assert(agl_set_target(&ctx,&atlas)==AGL_OK);
        for(y=0;y<2*th;++y) for(x=0;x<3*tw;++x) {
            assert(agl_put_pixel(&ctx,(long)x,(long)y,art(formats[f],x,y))==AGL_OK);
            if(f==2) data[y*stride+2*x+1]|=128u;
        }
        memcpy(old,data,sizeof old);
        assert(agl_tileset_init(&set,&atlas,tw,th)==AGL_OK);
        assert(set.columns==3 && set.rows==2 && set.count==6);
        memset(cells,0xa5,sizeof cells);
        assert(agl_tilemap_init(&map,&set,5,4,13,cells+1,62)==AGL_OK);
        assert(cells[1]==0xa5);
        assert(agl_layer_init(&layer,&map,7)==AGL_OK && layer.priority==7);
        for(shift=0;shift<(f==0?16u:1u);++shift) {
            for(row=0;row<4;++row) for(col=0;col<5;++col) {
                t=(unsigned int)((row*7+col*3+shift)%6);
                b=f==0?(unsigned int)((col+row*3+shift)%16):0;
                assert(agl_tilemap_set(&map,col,row,t,b)==AGL_OK);
                assert(cells[1+row*13+2*col]==t);
                assert(cells[2+row*13+2*col]==(b<<4));
            }
            for(y=0;y<4*th;++y) for(x=0;x<5*tw;++x) {
                row=y/th;col=x/tw;
                t=(unsigned int)((row*7+col*3+shift)%6);
                b=f==0?(unsigned int)((col+row*3+shift)%16):0;
                sx=(t%3)*tw+x%tw;sy=(t/3)*th+y%th;
                raw=art(formats[f],sx,sy);
                expected=f==0?(b*16+raw)*97u:f==1?raw*97u:raw;
                assert(agl_layer_sample(&layer,x,y,&sample)==AGL_OK);
                assert(sample.tile==t && sample.bank==b && sample.raw==raw);
                assert(agl_layer_get_rgb555(&layer,x,y,&c)==AGL_OK && c==expected);
                ++pixels;
            }
            assert(cells[0]==0xa5 && cells[53]==0xa5 && cells[63]==0xa5);
            for(row=0;row<4;++row) for(col=10;col<13;++col)
                assert(cells[1+row*13+col]==0xa5);
            assert(memcmp(data,old,sizeof data)==0);
        }
    }
}

static void edges(void)
{
    unsigned char data[2049],entries[8],other[4],original[8];
    AGLSurface atlas;
    AGLPalette p;
    AGLTileset set;
    AGLTileMap map,map2;
    AGLBackgroundLayer a,b;
    AGLTileSample sample;
    unsigned int t,k,c,tile,bank;
    memset(data,0,sizeof data);memset(entries,0x5a,sizeof entries);
    assert(agl_surface_init(&atlas,4096,1,AGL_INDEX4,0,data,sizeof data)==AGL_OK);
    assert(agl_tileset_init(&set,&atlas,1,1)==AGL_OK && set.count==4096);
    assert(agl_tileset_init(&set,&atlas,3,1)==AGL_INVALID_ARGUMENT && set.count==4096);
    assert(agl_tilemap_init(&map,&set,2,1,0,entries,sizeof entries)==AGL_OK);
    assert(agl_tilemap_init(&map,&set,4,2,0,entries,sizeof entries)==AGL_INSUFFICIENT_STORAGE);
    assert(map.columns==2);
    assert(agl_tilemap_init(&map,&set,(size_t)-1,2,0,entries,sizeof entries)==AGL_OVERFLOW);
    assert(agl_tilemap_init(&map,&set,2,2,1,entries,sizeof entries)==AGL_INVALID_ARGUMENT);
    for(bank=0;bank<16;++bank) for(tile=0;tile<4096;++tile) {
        assert(agl_tilemap_set(&map,0,0,tile,bank)==AGL_OK);
        assert(entries[0]==tile%256 && entries[1]==bank*16+tile/256);
        assert(agl_tilemap_get(&map,0,0,&t,&k)==AGL_OK && t==tile && k==bank);
    }
    assert(agl_tilemap_set(&map,0,0,4095,15)==AGL_OK);
    assert(entries[0]==255 && entries[1]==255);
    assert(agl_tilemap_get(&map,0,0,&t,&k)==AGL_OK && t==4095 && k==15);
    assert(agl_tilemap_set(&map,1,0,4095,2)==AGL_OK);
    memcpy(original,entries,sizeof entries);
    assert(agl_tilemap_set(&map,0,0,4096,0)==AGL_OUT_OF_BOUNDS);
    assert(agl_tilemap_set(&map,0,0,0,16)==AGL_OUT_OF_BOUNDS);
    assert(agl_tilemap_set(&map,2,0,0,0)==AGL_OUT_OF_BOUNDS);
    assert(memcmp(original,entries,sizeof entries)==0);
    assert(agl_layer_init(&a,&map,1)==AGL_OK);
    assert(agl_tilemap_init(&map2,&set,1,2,0,other,sizeof other)==AGL_OK);
    assert(agl_tilemap_set(&map2,0,0,4095,3)==AGL_OK);
    assert(agl_layer_init(&b,&map2,2)==AGL_OK);
    assert(agl_layer_init(&b,&map2,256)==AGL_OUT_OF_BOUNDS && b.priority==2);
    data[2047]=0x0a;
    assert(agl_layer_sample(&a,0,0,&sample)==AGL_OK && sample.raw==10 && sample.bank==15);
    assert(agl_layer_sample(&b,0,0,&sample)==AGL_OK && sample.raw==10 && sample.bank==3);
    c=999; assert(agl_layer_get_rgb555(&a,0,0,&c)==AGL_NO_PALETTE && c==999);
    assert(agl_palette_init(&p)==AGL_OK);
    assert(agl_palette_set_banked(&p,15,10,0x1234)==AGL_OK);
    assert(agl_palette_set_banked(&p,3,10,0x4321)==AGL_OK);
    assert(agl_surface_set_palette(&atlas,&p,0)==AGL_OK);
    assert(agl_layer_get_rgb555(&a,0,0,&c)==AGL_OK && c==0x1234);
    assert(agl_layer_get_rgb555(&b,0,0,&c)==AGL_OK && c==0x4321);
    data[2047]=0x0b;
    assert(agl_layer_sample(&a,1,0,&sample)==AGL_OK && sample.raw==11 && sample.bank==2);
    assert(agl_layer_sample(&a,(size_t)-1,0,&sample)==AGL_OUT_OF_BOUNDS && sample.raw==11);
    assert(agl_tilemap_get(&map,0,0,&t,&t)==AGL_INVALID_ARGUMENT);
    /* Rebind to a smaller atlas: malformed entry rejected without writes. */
    assert(agl_surface_init(&atlas,8,1,AGL_INDEX8,0,data,sizeof data)==AGL_OK);
    assert(agl_tileset_init(&set,&atlas,2,1)==AGL_OK);
    assert(agl_tilemap_init(&map,&set,2,1,0,entries,sizeof entries)==AGL_OK);
    t=111;k=222;
    assert(agl_tilemap_get(&map,0,0,&t,&k)==AGL_OUT_OF_BOUNDS && t==111 && k==222);
    entries[0]=0;entries[1]=0x10;
    assert(agl_tilemap_get(&map,0,0,&t,&k)==AGL_UNSUPPORTED_FORMAT);
    assert(agl_tilemap_set(&map,0,0,1,1)==AGL_UNSUPPORTED_FORMAT);
    assert(agl_surface_init(&atlas,4098,1,AGL_INDEX4,0,data,sizeof data)==AGL_OK);
    assert(agl_tileset_init(&set,&atlas,1,1)==AGL_OUT_OF_BOUNDS);
}

int main(void)
{
    matrix();edges();
    printf("AGL-06A: %lu tile-map pixel and palette comparisons passed; 65,536 packed entries, boundaries and sharing passed.\n",pixels);
    return 0;
}
