/* Workload model, not a benchmark of native hardware or CPU time. */
#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void run(const AGLSceneEx *s,const char *label,unsigned long bus,
                size_t cachewords,unsigned long descriptors)
{
    AGLMapCacheTag maps[82];
    AGLTileCacheTag tiles[82];
    AGLTexelWordTag words[128];
    AGLTrafficCache legacy;
    AGLTexelCache cache;
    AGLBusProfile p={2,512,150,50,31750,16,16};
    AGLSceneExDemand d,peak;
    unsigned long sum=0,tm=0,taps=0,budgetmiss=0,slotmiss=0;
    size_t y,peak_y=0;
    p.bus_bytes=bus;p.descriptor_bytes=descriptors;
    if(bus==4) {p.budget_ns=47625;p.max_active=32;}
    memset(&peak,0,sizeof peak);
    assert(cachewords<=128);
    assert(agl_traffic_cache_init(&legacy,maps,82,tiles,82)==AGL_OK);
    assert(agl_texel_cache_init(&cache,words,cachewords,bus)==AGL_OK);
    for(y=0;y<240;++y) {
        assert(agl_estimate_scene_ex_scanline(s,320,240,y,&p,&legacy,&cache,&d)==AGL_OK);
        assert(d.scene.bus.source_bytes==d.scene.tile_bytes+d.scene.sprite_bytes+d.word_bytes);
        assert(d.scene.bus.fetch_ns==p.random_ns*d.scene.bus.random_cycles+p.page_ns*d.scene.bus.page_cycles);
        if(d.scene.bus.fetch_ns>peak.scene.bus.fetch_ns) {peak=d;peak_y=y;}
        sum+=d.scene.bus.fetch_ns;tm+=d.word_misses;taps+=d.taps;
        if(!d.scene.bus.bandwidth_ok) ++budgetmiss;
        if(!d.scene.bus.objects_ok) ++slotmiss;
    }
    printf("%s,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu\n",
           label,bus*8,(unsigned long)cachewords,descriptors,peak.scene.bus.fetch_ns,
           (unsigned long)peak_y,sum/240,budgetmiss,slotmiss,peak.taps,peak.word_misses,taps,tm);
}
int main(void)
{
    static unsigned char art[64*48],spr[32*16],unique[32*16*4],big[256*256UL],maps[2][84*30];
    AGLSurface atlas,ss,texture,unique_surface;
    AGLTileset ts;
    AGLTileMap map[2];
    AGLBackgroundLayer l[2];
    AGLObject o[13];
    AGLScaledObject scaled[4];
    AGLAffineObject affine[5];
    AGLAffineMap m={32768L,32768L,32768L,16384L,-16384L,32768L};
    AGLSceneExEntry e[15];
    AGLSceneEx s;
    unsigned int i,j,k,mode;
    unsigned long bus;
    size_t cache;
    puts("scenario,bus_bits,cache_words,descriptor_bytes,peak_ns,peak_y,mean_ns,over_budget_lines,over_slot_lines,peak_taps,peak_word_misses,frame_taps,frame_word_misses");
    memset(e,0,sizeof e);
    assert(agl_surface_init(&atlas,128,48,AGL_INDEX4,0,art,sizeof art)==AGL_OK);
    assert(agl_surface_init(&ss,32,32,AGL_INDEX4,0,spr,sizeof spr)==AGL_OK);
    assert(agl_surface_init(&unique_surface,32,128,AGL_INDEX4,0,unique,sizeof unique)==AGL_OK);
    assert(agl_surface_init(&texture,256,256,AGL_INDEX8,0,big,sizeof big)==AGL_OK);
    assert(agl_tileset_init(&ts,&atlas,8,8)==AGL_OK);
    for(i=0;i<2;++i) {
        assert(agl_tilemap_init(&map[i],&ts,42,30,0,maps[i],sizeof maps[i])==AGL_OK);
        for(j=0;j<30;++j) for(k=0;k<42;++k)
            assert(agl_tilemap_set(&map[i],k,j,i*42+k,k%16)==AGL_OK);
        assert(agl_layer_init(&l[i],&map[i],i)==AGL_OK);
        assert(agl_layer_set_scroll(&l[i],1,0)==AGL_OK);
        e[i].layer=&l[i];e[i].opacity=4;
    }
    for(i=0;i<8;++i) {
        assert(agl_object_init(&o[i],&ss,0,0,16,16)==AGL_OK);
        assert(agl_object_set_position(&o[i],(long)i*32,48)==AGL_OK);
        e[i+2].object=&o[i];e[i+2].opacity=4;
    }
    for(i=0;i<4;++i) {
        assert(agl_object_init(&o[i+8],&ss,0,0,32,32)==AGL_OK);
        assert(agl_scaled_object_init(&scaled[i],&o[i+8],48,48)==AGL_OK);
        assert(agl_scaled_object_set_position(&scaled[i],(long)i*64,40)==AGL_OK);
        if(i%2) assert(agl_scaled_object_set_orientation(&scaled[i],AGL_ROTATE_90,0)==AGL_OK);
        assert(agl_affine_object_init(&affine[i],&o[i+8],(long)i*64,40,48,48,&m)==AGL_OK);
        e[i+10].opacity=4;
    }
    assert(agl_object_init(&o[12],&texture,0,0,256,256)==AGL_OK);
    m.u0=m.v0=32768L;m.ux=49152L;m.vx=8192L;m.uy=0;m.vy=49152L;
    assert(agl_affine_object_init(&affine[4],&o[12],0,0,320,240,&m)==AGL_OK);
    e[14].affine=&affine[4];e[14].opacity=4;e[14].filter=AGL_FILTER_BILINEAR;
    for(mode=0;mode<7;++mode) {
        static const char *labels[]={"legacy","scaled","affine-point","affine-bilinear","plus-screen-bilinear","distinct-scaled","distinct-bilinear"};
        for(i=0;i<4;++i) {
            if(mode>=5) assert(agl_object_init(&o[i+8],&unique_surface,0,(long)i*32,32,32)==AGL_OK);
            e[10+i].scaled=(mode==1 || mode==5)?&scaled[i]:NULL;
            e[10+i].affine=(mode>=2 && mode!=5)?&affine[i]:NULL;
            e[10+i].filter=(mode>=3 && mode!=5)?AGL_FILTER_BILINEAR:AGL_FILTER_POINT;
        }
        assert(agl_scene_ex_init(&s,e,mode==0?10:mode==4?15:14)==AGL_OK);
        for(bus=2;bus<=4;bus*=2) {
            for(cache=0;cache<=128;cache=cache?cache*4:32)
                run(&s,labels[mode],bus,cache,16);
            run(&s,labels[mode],bus,128,0);
            run(&s,labels[mode],bus,128,40);
        }
    }
    return 0;
}
