#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void pack_all(void)
{
    unsigned int r,g,b,value,expected;
    for(r=0;r<32;++r)
        for(g=0;g<32;++g)
            for(b=0;b<32;++b) {
                expected=r*1024u+g*32u+b;
                assert(agl_rgb555_pack(r,g,b,&value)==AGL_OK);
                assert(value==expected);
            }
    value=123;
    assert(agl_rgb555_pack(32,0,0,&value)==AGL_INVALID_COLOR);
    assert(agl_rgb555_pack(0,32,0,&value)==AGL_INVALID_COLOR);
    assert(agl_rgb555_pack(0,0,UINT_MAX,&value)==AGL_INVALID_COLOR);
    assert(agl_rgb555_pack(0,0,0,NULL)==AGL_INVALID_ARGUMENT);
    assert(value==123);
}
static void palette_all(void)
{
    struct {
        unsigned char before[3];
        AGLPalette p;
        unsigned char after[3];
    } guarded;
    AGLPalette snapshot;
    AGLPalette *p=&guarded.p;
    unsigned int i,bank,index,value,col;
    memset(&guarded,0xa5,sizeof guarded);
    assert(sizeof p->entries==512);
    assert(agl_palette_init(NULL)==AGL_INVALID_ARGUMENT);
    assert(agl_palette_init(p)==AGL_OK);
    for(i=0;i<256;++i) {
        assert(agl_palette_get(p,i,&value)==AGL_OK && value==0);
        assert(agl_palette_set(p,i,i*127u)==AGL_OK);
    }
    for(bank=0;bank<16;++bank)
        for(index=0;index<16;++index) {
            i=bank*16u+index;
            col=i*127u;
            assert(agl_palette_get_banked(p,bank,index,&value)==AGL_OK && value==col);
            assert(p->entries[i][0]==(col&255u) && p->entries[i][1]==(col>>8));
            assert(agl_palette_set_banked(p,bank,index,0x7fffu-col)==AGL_OK);
            assert(agl_palette_get(p,i,&value)==AGL_OK && value==0x7fffu-col);
        }
    /* Exercise every valid color through both bytes and reserved bit. */
    for(i=0;i<=0x7fffu;++i) {
        assert(agl_palette_set(p,87,i)==AGL_OK);
        assert(p->entries[87][0]==(i&255u) && p->entries[87][1]==(i>>8));
        assert(agl_palette_get_banked(p,5,7,&value)==AGL_OK && value==i);
    }
    p->entries[87][1]|=0x80u;
    assert(agl_palette_get(p,87,&value)==AGL_OK && value==0x7fffu);
    assert(agl_palette_set_banked(p,5,7,0)==AGL_OK && p->entries[87][1]==0);
    memcpy(&snapshot,p,sizeof snapshot);
    value=321;
    assert(agl_palette_set(NULL,0,0)==AGL_INVALID_ARGUMENT);
    assert(agl_palette_set(p,256,0)==AGL_OUT_OF_BOUNDS);
    assert(agl_palette_set(p,UINT_MAX,0)==AGL_OUT_OF_BOUNDS);
    assert(agl_palette_set(p,0,0x8000u)==AGL_INVALID_COLOR);
    assert(agl_palette_set_banked(p,16,0,0)==AGL_OUT_OF_BOUNDS);
    assert(agl_palette_set_banked(p,0,16,0)==AGL_OUT_OF_BOUNDS);
    assert(agl_palette_set_banked(p,15,15,0x8000u)==AGL_INVALID_COLOR);
    assert(agl_palette_get(p,256,&value)==AGL_OUT_OF_BOUNDS);
    assert(agl_palette_get(NULL,0,&value)==AGL_INVALID_ARGUMENT);
    assert(agl_palette_get(p,0,NULL)==AGL_INVALID_ARGUMENT);
    assert(agl_palette_get_banked(p,16,0,&value)==AGL_OUT_OF_BOUNDS);
    assert(agl_palette_get_banked(p,0,16,&value)==AGL_OUT_OF_BOUNDS);
    assert(agl_palette_get_banked(p,0,0,NULL)==AGL_INVALID_ARGUMENT);
    assert(value==321 && memcmp(&snapshot,p,sizeof snapshot)==0);
    for(i=0;i<3;++i) assert(guarded.before[i]==0xa5 && guarded.after[i]==0xa5);
}
static void resolve(void)
{
    unsigned char art[32],indices[256],direct[4];
    unsigned char before[32],before8[256];
    AGLPalette p,q;
    AGLSurface a,b,c,d;
    AGLContext ca,cb,cc,cd;
    unsigned int i,bank,color,raw,other;
    memset(art,0xa5,sizeof art);
    assert(agl_palette_init(&p)==AGL_OK);
    assert(agl_palette_init(&q)==AGL_OK);
    for(i=0;i<256;++i) {
        assert(agl_palette_set(&p,i,i*127u)==AGL_OK);
        assert(agl_palette_set(&q,i,0x7fffu-i*127u)==AGL_OK);
    }
    assert(agl_surface_init(&a,16,1,AGL_INDEX4,12,art,12)==AGL_OK);
    assert(agl_surface_init(&b,16,1,AGL_INDEX4,12,art,12)==AGL_OK);
    assert(agl_surface_init(&c,256,1,AGL_INDEX8,0,indices,sizeof indices)==AGL_OK);
    assert(agl_surface_init(&d,2,1,AGL_RGB555,0,direct,sizeof direct)==AGL_OK);
    assert(a.palette==NULL && a.palette_bank==0);
    assert(agl_context_init(&ca)==AGL_OK && agl_context_init(&cb)==AGL_OK);
    assert(agl_context_init(&cc)==AGL_OK && agl_context_init(&cd)==AGL_OK);
    assert(agl_set_target(&ca,&a)==AGL_OK && agl_set_target(&cb,&b)==AGL_OK);
    assert(agl_set_target(&cc,&c)==AGL_OK && agl_set_target(&cd,&d)==AGL_OK);
    for(i=0;i<16;++i) assert(agl_put_pixel(&ca,(long)i,0,i)==AGL_OK);
    for(i=0;i<256;++i) assert(agl_put_pixel(&cc,(long)i,0,i)==AGL_OK);
    memcpy(before,art,sizeof art);
    memcpy(before8,indices,sizeof indices);
    color=1234;
    assert(agl_get_rgb555(&ca,0,0,&color)==AGL_NO_PALETTE && color==1234);
    assert(agl_surface_set_palette(&b,&p,0)==AGL_OK);
    for(bank=0;bank<16;++bank) {
        assert(agl_surface_set_palette(&a,&p,bank)==AGL_OK);
        for(i=0;i<16;++i) {
            assert(agl_get_rgb555(&ca,(long)i,0,&color)==AGL_OK && color==(bank*16u+i)*127u);
            assert(agl_get_pixel(&ca,(long)i,0,&raw)==AGL_OK && raw==i);
            assert(agl_get_rgb555(&cb,(long)i,0,&other)==AGL_OK && other==i*127u);
        }
    }
    assert(agl_surface_set_palette(&c,&p,0)==AGL_OK);
    for(i=0;i<256;++i)
        assert(agl_get_rgb555(&cc,(long)i,0,&color)==AGL_OK && color==i*127u);
    /* Shared palette edits are live and no pixel bytes change. */
    assert(agl_surface_set_palette(&a,&p,5)==AGL_OK);
    assert(agl_surface_set_palette(&b,&p,5)==AGL_OK);
    assert(agl_palette_set_banked(&p,5,7,0x7c00)==AGL_OK);
    assert(agl_get_rgb555(&ca,7,0,&color)==AGL_OK && color==0x7c00);
    assert(agl_get_rgb555(&cb,7,0,&color)==AGL_OK && color==0x7c00);
    assert(agl_get_rgb555(&cc,87,0,&color)==AGL_OK && color==0x7c00);
    /* Separate palette with identical art is independent. */
    assert(agl_surface_set_palette(&b,&q,5)==AGL_OK);
    assert(agl_get_rgb555(&cb,7,0,&color)==AGL_OK && color==0x7fffu-87u*127u);
    assert(agl_surface_set_palette(&a,&p,16)==AGL_OUT_OF_BOUNDS);
    assert(agl_surface_set_palette(&a,NULL,1)==AGL_INVALID_ARGUMENT);
    assert(agl_surface_set_palette(&c,&p,1)==AGL_OUT_OF_BOUNDS);
    assert(agl_surface_set_palette(&d,&p,0)==AGL_UNSUPPORTED_FORMAT);
    assert(agl_surface_set_palette(NULL,&p,0)==AGL_INVALID_ARGUMENT);
    assert(a.palette==&p && a.palette_bank==5 && c.palette==&p && c.palette_bank==0);
    assert(d.palette==NULL && d.palette_bank==0);
    assert(agl_set_clip(&ca,0,0,1,1)==AGL_OK);
    assert(agl_get_rgb555(&ca,7,0,&color)==AGL_OK && color==0x7c00);
    color=1234;
    assert(agl_get_rgb555(&ca,-1,0,&color)==AGL_OUT_OF_BOUNDS && color==1234);
    assert(agl_get_rgb555(&ca,0,0,NULL)==AGL_INVALID_ARGUMENT);
    assert(agl_get_rgb555(NULL,0,0,&color)==AGL_INVALID_ARGUMENT && color==1234);
    assert(agl_surface_set_palette(&a,NULL,0)==AGL_OK);
    assert(a.palette==NULL && a.palette_bank==0);
    assert(agl_get_rgb555(&ca,7,0,&color)==AGL_NO_PALETTE && color==1234);
    assert(agl_get_pixel(&ca,7,0,&raw)==AGL_OK && raw==7);
    assert(agl_set_target(&ca,NULL)==AGL_OK);
    assert(agl_get_rgb555(&ca,0,0,&color)==AGL_NO_TARGET && color==1234);
    assert(agl_put_pixel(&cd,0,0,0x1234)==AGL_OK);
    assert(agl_get_rgb555(&cd,0,0,&color)==AGL_OK && color==0x1234);
    assert(memcmp(art,before,sizeof art)==0 && memcmp(indices,before8,sizeof indices)==0);
    assert(agl_surface_init(&b,16,1,AGL_INDEX4,12,art,12)==AGL_OK);
    assert(b.palette==NULL && b.palette_bank==0);
}
int main(void)
{
    pack_all();palette_all();resolve();
    puts("PASS: all 32,768 RGB555 component combinations and palette words");
    puts("PASS: all 256 flat/banked aliases, exact byte layout, reserved bit, guards, atomic errors");
    puts("PASS: all 256 bank/index combinations and all 256 INDEX8 indices; live shared and independent palettes");
    puts("PASS: palette binding, direct color, raw reads, clipping-independent lookup, unchanged pixel storage");
    puts("AGL-03A: all tests passed");
    return 0;
}
