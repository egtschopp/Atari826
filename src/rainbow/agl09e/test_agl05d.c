#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long pairs;
static unsigned int expected(unsigned int index)
{
    return index * 127u;
}

static void bank_pairs(void)
{
    unsigned char art[10], snapshot[10], metadata[sizeof(AGLSurface)];
    AGLPalette palette, before_palette;
    AGLSurface s;
    AGLObject a,b;
    AGLObjectPixel pixel;
    unsigned int ba,bb,i,c;
    memset(art,0xa5,sizeof art);
    for(i=0;i<8;++i)
        art[i+1]=(unsigned char)((2u*i<<4)|(2u*i+1u));
    memcpy(snapshot,art,sizeof art);
    assert(agl_surface_init(&s,16,1,AGL_INDEX4,8,art+1,8)==AGL_OK);
    assert(agl_palette_init(&palette)==AGL_OK);
    for(i=0;i<256;++i)
        assert(agl_palette_set(&palette,i,expected(i))==AGL_OK);
    before_palette=palette;
    assert(agl_surface_set_palette(&s,&palette,3)==AGL_OK);
    memcpy(metadata,&s,sizeof s);
    assert(agl_object_init(&a,&s,0,0,16,1)==AGL_OK);
    assert(agl_object_init(&b,&s,0,0,16,1)==AGL_OK);
    assert(a.palette_bank==AGL_PALETTE_INHERIT);
    for(ba=0;ba<16;++ba) for(bb=0;bb<16;++bb) {
        assert(agl_object_set_palette_bank(&a,ba)==AGL_OK);
        assert(agl_object_set_palette_bank(&b,bb)==AGL_OK);
        for(i=0;i<16;++i) {
            assert(agl_object_sample(&a,(long)i,0,&pixel)==AGL_OK);
            assert(pixel.object==&a && pixel.raw==i);
            assert(agl_object_resolve_rgb555(&pixel,&c)==AGL_OK);
            assert(c==expected(16u*ba+i));
            assert(agl_object_sample(&b,(long)i,0,&pixel)==AGL_OK);
            assert(pixel.object==&b && pixel.raw==i);
            assert(agl_object_resolve_rgb555(&pixel,&c)==AGL_OK);
            assert(c==expected(16u*bb+i));

            /* Identical source indices, different winner and bank. */
            assert(agl_object_set_priority(&a,1)==AGL_OK);
            assert(agl_object_pick(&a,&b,(long)i,0,&pixel)==AGL_OK);
            assert(pixel.object==&a);
            assert(agl_object_resolve_rgb555(&pixel,&c)==AGL_OK);
            assert(c==expected(16u*ba+i));
            assert(agl_object_set_transparency(&a,1,i)==AGL_OK);
            assert(agl_object_pick(&a,&b,(long)i,0,&pixel)==AGL_OK);
            assert(pixel.object==&b);
            assert(agl_object_resolve_rgb555(&pixel,&c)==AGL_OK);
            assert(c==expected(16u*bb+i));
            assert(agl_object_set_transparency(&a,0,0)==AGL_OK);
            assert(agl_object_set_priority(&a,0)==AGL_OK);
            assert(agl_object_pick(&a,&b,(long)i,0,&pixel)==AGL_OK);
            assert(pixel.object==&b);
            assert(agl_object_resolve_rgb555(&pixel,&c)==AGL_OK);
            assert(c==expected(16u*bb+i));
            assert(a.palette_bank==ba && b.palette_bank==bb);
            ++pairs;
        }
    }
    assert(memcmp(art,snapshot,sizeof art)==0);
    assert(memcmp(&s,metadata,sizeof s)==0);
    assert(memcmp(&palette,&before_palette,sizeof palette)==0);
}

static void inheritance(void)
{
    unsigned char art[1]={0x70};
    AGLPalette p,q;
    AGLSurface s;
    AGLObject a,b;
    AGLObjectPixel sample;
    unsigned int c;
    assert(agl_surface_init(&s,2,1,AGL_INDEX4,0,art,1)==AGL_OK);
    assert(agl_object_init(&a,&s,0,0,2,1)==AGL_OK);
    assert(agl_object_init(&b,&s,0,0,2,1)==AGL_OK);
    /* Can configure independently of palette attachment. */
    assert(agl_object_set_palette_bank(&a,5)==AGL_OK);
    assert(agl_object_sample(&a,0,0,&sample)==AGL_OK && sample.raw==7);
    c=0x1234;
    assert(agl_object_resolve_rgb555(&sample,&c)==AGL_NO_PALETTE && c==0x1234);
    assert(agl_palette_init(&p)==AGL_OK && agl_palette_init(&q)==AGL_OK);
    assert(agl_palette_set_banked(&p,5,7,0x7c00)==AGL_OK);
    assert(agl_palette_set_banked(&p,2,7,0x03e0)==AGL_OK);
    assert(agl_palette_set_banked(&p,15,7,0x001f)==AGL_OK);
    assert(agl_surface_set_palette(&s,&p,2)==AGL_OK);
    assert(agl_object_resolve_rgb555(&sample,&c)==AGL_OK && c==0x7c00);
    assert(agl_object_sample(&b,0,0,&sample)==AGL_OK);
    assert(agl_object_resolve_rgb555(&sample,&c)==AGL_OK && c==0x03e0);
    assert(agl_surface_set_palette(&s,&p,15)==AGL_OK);
    assert(agl_object_resolve_rgb555(&sample,&c)==AGL_OK && c==0x001f);
    assert(agl_object_sample(&a,0,0,&sample)==AGL_OK);
    assert(agl_object_resolve_rgb555(&sample,&c)==AGL_OK && c==0x7c00);
    assert(agl_palette_set_banked(&p,5,7,0x7fff)==AGL_OK);
    assert(agl_object_resolve_rgb555(&sample,&c)==AGL_OK && c==0x7fff);
    assert(agl_palette_set_banked(&q,5,7,0x4210)==AGL_OK);
    assert(agl_palette_set_banked(&q,15,7,0x1234)==AGL_OK);
    assert(agl_surface_set_palette(&s,&q,15)==AGL_OK);
    assert(agl_object_resolve_rgb555(&sample,&c)==AGL_OK && c==0x4210);
    assert(agl_object_set_palette_bank(&a,AGL_PALETTE_INHERIT)==AGL_OK);
    assert(agl_object_resolve_rgb555(&sample,&c)==AGL_OK && c==0x1234);
    assert(agl_object_set_palette_bank(&a,17)==AGL_OUT_OF_BOUNDS);
    assert(a.palette_bank==AGL_PALETTE_INHERIT);
    assert(agl_object_set_palette_bank(NULL,0)==AGL_INVALID_ARGUMENT);
    assert(agl_object_set_palette_bank(&a,0)==AGL_OK);
    assert(agl_object_init(&a,&s,0,0,2,1)==AGL_OK);
    assert(a.palette_bank==AGL_PALETTE_INHERIT);
    assert(agl_surface_set_palette(&s,NULL,0)==AGL_OK);
    assert(agl_object_resolve_rgb555(&sample,&c)==AGL_NO_PALETTE && c==0x1234);
    assert(art[0]==0x70);
    assert(agl_object_set_transparency(&a,1,7)==AGL_OK);
    assert(agl_object_sample(&a,0,0,&sample)==AGL_OK && sample.object==NULL);
    assert(agl_object_resolve_rgb555(&sample,&c)==AGL_NO_PIXEL && c==0x1234);
    assert(agl_object_resolve_rgb555(NULL,&c)==AGL_INVALID_ARGUMENT);
    assert(agl_object_resolve_rgb555(&sample,NULL)==AGL_INVALID_ARGUMENT);
    sample.object=&a;sample.raw=16;
    assert(agl_object_resolve_rgb555(&sample,&c)==AGL_INVALID_COLOR && c==0x1234);
}

static void other_formats(void)
{
    unsigned char bytes[2]={0,0}, rgb[2]={0,0};
    AGLSurface indexed,direct;
    AGLPalette p;
    AGLObject a,b;
    AGLObjectPixel sample;
    unsigned int i,c;
    assert(agl_surface_init(&indexed,1,1,AGL_INDEX8,0,bytes,2)==AGL_OK);
    assert(agl_surface_init(&direct,1,1,AGL_RGB555,0,rgb,2)==AGL_OK);
    assert(agl_object_init(&a,&indexed,0,0,1,1)==AGL_OK);
    assert(agl_object_init(&b,&direct,0,0,1,1)==AGL_OK);
    assert(agl_object_set_palette_bank(&a,0)==AGL_UNSUPPORTED_FORMAT);
    assert(agl_object_set_palette_bank(&b,0)==AGL_UNSUPPORTED_FORMAT);
    assert(agl_palette_init(&p)==AGL_OK);
    for(i=0;i<256;++i)
        assert(agl_palette_set(&p,i,expected(i))==AGL_OK);
    assert(agl_surface_set_palette(&indexed,&p,0)==AGL_OK);
    for(i=0;i<256;++i) {
        bytes[0]=(unsigned char)i;
        assert(agl_object_sample(&a,0,0,&sample)==AGL_OK);
        assert(agl_object_resolve_rgb555(&sample,&c)==AGL_OK && c==expected(i));
    }
    for(i=0;i<32768u;++i) {
        rgb[0]=(unsigned char)(i&255u);
        rgb[1]=(unsigned char)((i>>8)|0x80u);
        assert(agl_object_sample(&b,0,0,&sample)==AGL_OK && sample.raw==i);
        assert(agl_object_resolve_rgb555(&sample,&c)==AGL_OK && c==i);
    }
    assert(agl_object_pick(&a,&b,0,0,&sample)==AGL_OK && sample.object==&b);
    assert(agl_object_resolve_rgb555(&sample,&c)==AGL_OK && c==0x7fff);
    assert(agl_object_set_priority(&a,1)==AGL_OK);
    assert(agl_surface_set_palette(&indexed,NULL,0)==AGL_OK);
    assert(agl_object_pick(&a,&b,0,0,&sample)==AGL_OK && sample.object==&a);
    assert(agl_object_resolve_rgb555(&sample,&c)==AGL_NO_PALETTE && c==0x7fff);
    assert(agl_object_set_transparency(&a,1,255)==AGL_OK);
    assert(agl_object_pick(&a,&b,0,0,&sample)==AGL_OK && sample.object==&b);
    assert(agl_object_resolve_rgb555(&sample,&c)==AGL_OK && c==0x7fff);
    sample.object=&a;sample.raw=256;
    assert(agl_object_resolve_rgb555(&sample,&c)==AGL_INVALID_COLOR && c==0x7fff);
    sample.object=&b;sample.raw=0x8000u;
    assert(agl_object_resolve_rgb555(&sample,&c)==AGL_INVALID_COLOR && c==0x7fff);
}

int main(void)
{
    bank_pairs(); inheritance(); other_formats();
    printf("AGL-05D: %lu bank-pair/index cases; 256 INDEX8 and 32768 RGB555 values passed; live binding and errors passed.\n",pairs);
    return 0;
}
