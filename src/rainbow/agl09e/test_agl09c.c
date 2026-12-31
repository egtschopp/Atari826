#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define LIST 128u
#define PAL 512u
#define POOL 4096u
#define LENGTH (8u+44u+32u+40u+60u)
static void put16(unsigned char *p,unsigned int v)
{
    p[0]=(unsigned char)(v%256u);p[1]=(unsigned char)(v/256u);
}
static void put32(unsigned char *p,unsigned long v)
{
    unsigned int i;
    for(i=0;i<4;++i) {p[i]=(unsigned char)(v%256UL);v/=256UL;}
}
static void write32(AGLRB *r,unsigned int off,unsigned long v)
{
    unsigned int i;
    for(i=0;i<4;++i) {
        assert(agl_rb_write8(r,off+i,(unsigned int)(v%256UL))==AGL_OK);v/=256UL;
    }
}
static void init_rb(AGLRB *r,AGLCapDevice *d,AGLCapMode *m)
{
    AGLCapDeviceInfo info;
    unsigned int i;
    memset(&info,0,sizeof info);memset(m,0,sizeof *m);
    info.major=1;info.evidence=AGL_CAP_DRIVER;info.memory=AGL_CAP_MEMORY_SHARED;
    info.graphics_pool_bytes.known=1;info.graphics_pool_bytes.value=POOL;
    m->id=1;m->width=8;m->height=6;m->scanout_format=AGL_RGB555;
    m->native_mode=AGL_CAP_AVAILABLE;
    for(i=0;i<3;++i) {
        m->sources[i].native.known=AGL_CAP_ALL;
        m->sources[i].native.supported=AGL_CAP_ALL;
        if(i!=0) m->sources[i].native.supported&=~AGL_CAP_BANKS;
        if(i==2) m->sources[i].native.supported&=~AGL_CAP_PALETTE;
    }
    assert(agl_caps_init(d,&info,m,1)==AGL_OK);
    assert(agl_rb_init(r,d,1)==AGL_OK);
}
static void submit(AGLRB *r,unsigned long len,unsigned long palette_bytes)
{
    write32(r,AGL_RB_MODE,1);write32(r,AGL_RB_LIST_ADDR,LIST);
    write32(r,AGL_RB_LIST_BYTES,len);
    write32(r,AGL_RB_PALETTE_ADDR,palette_bytes?PAL:0);
    write32(r,AGL_RB_PALETTE_BYTES,palette_bytes);
    assert(agl_rb_write8(r,AGL_RB_BACKGROUND,0x34)==AGL_OK);
    assert(agl_rb_write8(r,AGL_RB_BACKGROUND+1,0x12)==AGL_OK);
    assert(agl_rb_write8(r,AGL_RB_FLAGS,AGL_RB_ENABLE)==AGL_OK);
    assert(agl_rb_write8(r,AGL_RB_COMMAND,AGL_RB_CMD_SUBMIT)==AGL_OK);
    assert(agl_rb_vblank(r)==AGL_OK && agl_rb_active(r)==AGL_OK);
}
static void surface(unsigned char *p,unsigned int kind,unsigned int bytes,
             AGLFormat f,unsigned int flags,unsigned long addr,unsigned int stride)
{
    p[0]=(unsigned char)kind;p[1]=(unsigned char)bytes;p[2]=(unsigned char)f;p[3]=(unsigned char)flags;
    put32(p+4,addr);put16(p+8,stride);put16(p+10,4);put16(p+12,4);
}
static void sprite(unsigned char *p,unsigned int priority,unsigned int opacity,unsigned int bank)
{
    put16(p+14,1);put16(p+16,1);put16(p+18,2);put16(p+20,2);
    put16(p+22,65535u);put16(p+24,1);
    p[26]=(unsigned char)priority;p[27]=(unsigned char)opacity;p[30]=(unsigned char)bank;
}
static void fixture(unsigned char *pool)
{
    unsigned char *p=pool+LIST;
    unsigned int i;
    memset(pool,0,POOL);
    p[0]=0x52;p[1]=0x44;p[2]=0x4c;p[3]=1;put16(p+4,4);p+=8;
    surface(p,AGL_RB_DL_LAYER,44,AGL_INDEX4,0,1024,3);
    put16(p+14,1);put16(p+16,1);put16(p+18,2);put16(p+20,2);put16(p+22,4);
    put32(p+24,1200);put32(p+28,0xffffffffUL);put32(p+32,1);
    p[36]=0;p[37]=4;p[40]=AGL_EDGE_WRAP;p[41]=AGL_EDGE_WRAP;p+=44;
    surface(p,AGL_RB_DL_OBJECT,32,AGL_INDEX4,AGL_RB_DL_KEY,1024,3);
    sprite(p,1,4,2);p+=32;
    surface(p,AGL_RB_DL_SCALED,40,AGL_INDEX8,AGL_RB_DL_KEY,1400,5);
    sprite(p,2,2,0);put16(p+32,5);put16(p+34,4);p[36]=AGL_ROTATE_90;p[37]=AGL_FLIP_X;p+=40;
    surface(p,AGL_RB_DL_AFFINE,60,AGL_RGB555,AGL_RB_DL_KEY|AGL_RB_DL_BILINEAR,1300,9);
    sprite(p,3,3,0);put16(p+22,1);put16(p+24,0);put16(p+32,5);put16(p+34,5);
    put32(p+36,32768UL);put32(p+40,32768UL);put32(p+44,32768UL);
    put32(p+48,16384UL);put32(p+52,0xffffc000UL);put32(p+56,32768UL);
    for(i=0;i<256;++i) put16(pool+PAL+2*i,(i*91u)&0x7fffu);
    for(i=0;i<12;++i) pool[1024+i]=(unsigned char)(i*17u+0x12u);
    for(i=0;i<4;++i) put16(pool+1200+2*i,i|(i<<12));
    for(i=0;i<20;++i) pool[1400+i]=(unsigned char)(i*11u);
    for(i=0;i<4;++i) {
        unsigned int j;
        for(j=0;j<4;++j) put16(pool+1300+9*i+2*j,0x8000u|(i*4u+j)*1711u);
    }
    put16(pool+1300+9+2,0x8000u);
    pool[1024+3]=0x10;pool[1400+5+1]=0;
}
static unsigned long pipe_checks;
static void stream(const AGLSceneExEntry *entry,unsigned int y,unsigned int *colors,
                   unsigned int n,unsigned int stalls)
{
    AGLRBPipeline pipe;
    AGLRBPixelJob job;
    AGLRBPipeEvent ev;
    AGLSceneEx one;
    AGLSceneExWork w;
    unsigned int in=0,out=0,cycle=0,want,mr,orr;
    unsigned int expected[32];
    assert(n<=32 && agl_rb_pipeline_init(&pipe)==AGL_OK);
    assert(agl_scene_ex_init(&one,entry,1)==AGL_OK);
    for(in=0;in<n;++in) {
        assert(agl_scene_ex_get_rgb555(&one,in,y,colors[in],&want,&w,1)==AGL_OK);
        expected[in]=want;
    }
    in=0;
    while(out<n) {
        job.entry=entry;job.x=in;job.y=y;job.background=in<n?colors[in]:0;job.tag=in+100;
        mr=!stalls || cycle%9==8 || ((stalls>>(cycle%8))&1u);
        orr=!stalls || cycle%9==8 || ((stalls>>((cycle+3)%8))&1u);
        assert(agl_rb_pipeline_tick(&pipe,in<n?&job:NULL,(int)mr,(int)orr,&ev)==AGL_OK);
        if(ev.output_valid) {
            assert(ev.tag==out+100 && ev.result==AGL_OK && ev.color==expected[out]);
            if(ev.consumed) {colors[out]=ev.color;++out;++pipe_checks;}
        } else assert(!ev.consumed);
        if(ev.accepted) ++in;
        ++cycle;assert(cycle<1000);
    }
    assert(in==n);
    if(!stalls) assert(cycle==n+5);
    assert(agl_rb_pipeline_tick(&pipe,NULL,1,1,&ev)==AGL_OK && !ev.output_valid);
}
static void decode_and_pipe(void)
{
    unsigned char pool[POOL],saved[POOL],line[18];
    AGLRB rb;
    AGLCapDevice d;
    AGLCapMode mode;
    AGLPalette pal;
    AGLRBDecodeSlot slots[4];
    AGLSceneExEntry e[4];
    AGLSceneEx scene;
    AGLSceneExWork work[4];
    unsigned int x,y,i,c[8];
    unsigned char *p;
    fixture(pool);memcpy(saved,pool,sizeof pool);init_rb(&rb,&d,&mode);
    submit(&rb,LENGTH,512);
    assert(agl_rb_decode_current(&rb,pool,sizeof pool,&pal,slots,e,4,&scene)==AGL_OK);
    assert(scene.count==4 && e[0].layer && e[1].object && e[2].scaled && e[3].affine);
    assert(e[0].layer->scroll_x==-1 && e[0].layer->scroll_y==1);
    assert(e[0].layer->map->entries==pool+1200 && e[0].layer->map->tileset->atlas->pixels==pool+1024);
    assert(e[1].object->x==-1 && e[1].object->palette_bank==2 && e[1].object->source->pixels==pool+1024);
    assert(e[2].scaled->rotation==AGL_ROTATE_90 && e[2].scaled->flips==AGL_FLIP_X &&
           e[2].scaled->width==5 && e[2].scaled->source->source->pixels==pool+1400);
    assert(e[3].affine->map.uy==-16384L && e[3].affine->map.u0==32768L &&
           e[3].affine->width==5 && e[3].filter==AGL_FILTER_BILINEAR);
    /* Ordered layers, separate jobs for distinct locations; no RAW hazard. */
    for(y=0;y<6;++y) {
        for(x=0;x<8;++x)c[x]=0x1234;
        for(i=0;i<4;++i) stream(&e[i],y,c,8,(y+i)%2?0:0x5au);
        memset(line,0x77,sizeof line);
        assert(agl_scene_ex_scanline_render(&scene,8,6,y,0x1234,line,sizeof line,work,4)==AGL_OK);
        for(x=0;x<8;++x) assert(c[x]==((unsigned int)line[2*x]|((unsigned int)line[2*x+1]<<8)));
        assert(line[16]==0x77 && line[17]==0x77);
    }
    assert(!memcmp(pool,saved,sizeof pool));
    /* Deliberate decoder fault injection in isolated host tests. No
       concurrent renderer uses these scratch descriptors or data.
       Production callers must not mutate a committed pool in flight. */
    p=pool+LIST;
    assert(agl_rb_decode_current(&rb,pool,sizeof pool-1,&pal,slots,e,4,&scene)==AGL_INSUFFICIENT_STORAGE);
    assert(agl_rb_decode_current(&rb,pool,sizeof pool,&pal,slots,e,3,&scene)==AGL_INSUFFICIENT_STORAGE);
    assert(scene.count==4);
    p[3]=2;assert(agl_rb_decode_current(&rb,pool,sizeof pool,&pal,slots,e,4,&scene)==AGL_INVALID_ARGUMENT);p[3]=1;
    p[8+1]=40;assert(agl_rb_decode_current(&rb,pool,sizeof pool,&pal,slots,e,4,&scene)==AGL_INVALID_ARGUMENT);p[9]=44;
    p[8]=99;assert(agl_rb_decode_current(&rb,pool,sizeof pool,&pal,slots,e,4,&scene)==AGL_UNSUPPORTED_FORMAT);p[8]=4;
    pool[1201]=0xff;assert(agl_rb_decode_current(&rb,pool,sizeof pool,&pal,slots,e,4,&scene)==AGL_OUT_OF_BOUNDS);
    pool[1201]=0;
    put32(p+8+44+4,0xfffffffcUL);
    assert(agl_rb_decode_current(&rb,pool,sizeof pool,&pal,slots,e,4,&scene)==AGL_OUT_OF_BOUNDS);
    put32(p+8+44+4,1024);
    /* Synthetic driver withdrawing bilinear from native route. */
    mode.sources[2].native.supported&=~AGL_CAP_BILINEAR;
    assert(agl_caps_init(&d,&d.info,&mode,1)==AGL_OK);
    assert(agl_rb_decode_current(&rb,pool,sizeof pool,&pal,slots,e,4,&scene)==AGL_UNSUPPORTED_FORMAT);
    mode.sources[2].native.supported|=AGL_CAP_BILINEAR;
    /* Short palette/list and trailing bytes: envelope accepted, decoder rejects. */
    init_rb(&rb,&d,&mode);submit(&rb,LENGTH,2);
    assert(agl_rb_decode_current(&rb,pool,sizeof pool,&pal,slots,e,4,&scene)==AGL_INVALID_ARGUMENT);
    init_rb(&rb,&d,&mode);submit(&rb,LENGTH,0);
    assert(agl_rb_decode_current(&rb,pool,sizeof pool,&pal,slots,e,4,&scene)==AGL_NO_PALETTE);
    init_rb(&rb,&d,&mode);submit(&rb,LENGTH-4,512);
    assert(agl_rb_decode_current(&rb,pool,sizeof pool,&pal,slots,e,4,&scene)==AGL_OUT_OF_BOUNDS);
    init_rb(&rb,&d,&mode);submit(&rb,LENGTH+4,512);
    assert(agl_rb_decode_current(&rb,pool,sizeof pool,&pal,slots,e,4,&scene)==AGL_INVALID_ARGUMENT);
    assert(scene.count==4);
}
static void matrix(void)
{
    static const AGLFormat formats[3]={AGL_INDEX4,AGL_INDEX8,AGL_RGB555};
    unsigned char art[32];
    AGLPalette pal;
    AGLSurface surf;
    AGLContext ctx;
    AGLObject o;
    AGLAffineObject a;
    AGLAffineMap m={16384L,32768L,32768L,16384L,-16384L,32768L};
    AGLSceneExEntry e;
    unsigned int f,i,j,filter,opacity,key,pattern,y,colors[8];
    for(f=0;f<3;++f) {
        memset(art,0,sizeof art);assert(agl_palette_init(&pal)==AGL_OK);
        for(i=0;i<256;++i) assert(agl_palette_set(&pal,i,i*97u)==AGL_OK);
        assert(agl_surface_init(&surf,3,3,formats[f],0,art,sizeof art)==AGL_OK);
        assert(agl_context_init(&ctx)==AGL_OK && agl_set_target(&ctx,&surf)==AGL_OK);
        for(j=0;j<3;++j) for(i=0;i<3;++i)
            assert(agl_put_pixel(&ctx,i,j,(i+j*3)%8u)==AGL_OK);
        if(f!=2) assert(agl_surface_set_palette(&surf,&pal,0)==AGL_OK);
        assert(agl_object_init(&o,&surf,0,0,3,3)==AGL_OK);
        if(!f) assert(agl_object_set_palette_bank(&o,3)==AGL_OK);
        assert(agl_affine_object_init(&a,&o,-1,0,7,5,&m)==AGL_OK);
        memset(&e,0,sizeof e);e.affine=&a;
        for(filter=0;filter<2;++filter) for(key=0;key<2;++key) for(opacity=0;opacity<5;++opacity) {
            e.filter=(AGLFilter)filter;e.opacity=opacity;
            assert(agl_object_set_transparency(&o,(int)key,0)==AGL_OK);
            for(y=0;y<5;++y) for(pattern=0;pattern<16;++pattern) {
                for(i=0;i<8;++i) colors[i]=(i*3211u+y*1499u)&0x7fffu;
                stream(&e,y,colors,8,pattern*17);
            }
        }
    }
}
static void pipeline_errors(void)
{
    unsigned char raw[]={1};
    AGLSurface s;
    AGLObject o;
    AGLSceneExEntry e;
    AGLRBPipeline p;
    AGLRBPixelJob j;
    AGLRBPipeEvent ev;
    unsigned int i;
    assert(agl_surface_init(&s,1,1,AGL_INDEX8,0,raw,1)==AGL_OK);
    assert(agl_object_init(&o,&s,0,0,1,1)==AGL_OK);
    memset(&e,0,sizeof e);e.object=&o;e.opacity=4;
    j.entry=&e;j.x=j.y=0;j.background=7;j.tag=7;
    assert(agl_rb_pipeline_init(&p)==AGL_OK);
    assert(agl_rb_pipeline_tick(&p,&j,1,1,&ev)==AGL_OK && ev.accepted);
    ev.tag=99;
    assert(agl_rb_pipeline_tick(&p,NULL,2,1,&ev)==AGL_INVALID_ARGUMENT && ev.tag==99);
    for(i=0;i<4;++i) assert(agl_rb_pipeline_tick(&p,NULL,1,1,&ev)==AGL_OK && !ev.output_valid);
    assert(agl_rb_pipeline_tick(&p,NULL,1,0,&ev)==AGL_OK && ev.output_valid && !ev.consumed);
    assert(ev.result==AGL_NO_PALETTE && ev.tag==7);
    assert(agl_rb_pipeline_tick(&p,NULL,1,1,&ev)==AGL_OK && ev.consumed && ev.result==AGL_NO_PALETTE);
    assert(agl_object_set_transparency(&o,1,1)==AGL_OK);
    assert(agl_rb_pipeline_tick(&p,&j,1,1,&ev)==AGL_OK && ev.accepted);
    for(i=0;i<4;++i) assert(agl_rb_pipeline_tick(&p,NULL,1,1,&ev)==AGL_OK);
    assert(agl_rb_pipeline_tick(&p,NULL,1,1,&ev)==AGL_OK && ev.consumed && ev.result==AGL_OK && ev.color==7);
    /* Offscreen token bypasses a blocked texture fetch. */
    j.x=7;j.tag=8;
    assert(agl_rb_pipeline_tick(&p,&j,0,1,&ev)==AGL_OK && ev.accepted);
    for(i=0;i<4;++i) assert(agl_rb_pipeline_tick(&p,NULL,0,1,&ev)==AGL_OK);
    assert(agl_rb_pipeline_tick(&p,NULL,0,1,&ev)==AGL_OK && ev.consumed && ev.result==AGL_OK && ev.color==7);

}
int main(void)
{
    decode_and_pipe();matrix();pipeline_errors();
    printf("AGL-09C: %lu ordered pipeline outputs against scene reference; wire decode, stall and error tests passed\n",pipe_checks);
    return 0;
}
