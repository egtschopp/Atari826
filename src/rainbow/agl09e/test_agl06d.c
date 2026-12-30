#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>

static void estimate(AGLScene *s,AGLBusProfile *p,AGLTrafficCache *c,
                     size_t y,AGLSceneDemand *d)
{
    assert(agl_estimate_scene_scanline(s,320,240,y,p,c,d)==AGL_OK);
    assert(d->bus.source_bytes==d->tile_bytes+d->sprite_bytes);
    assert(d->bus.fetch_ns==d->bus.random_cycles*p->random_ns+
                            d->bus.page_cycles*p->page_ns);
}

static void scenario(int diverse)
{
    unsigned char art[64*48]={0},spr[8*8]={0},maps[2][84*30]={{0}};
    AGLSurface atlas,ss;
    AGLTileset ts;
    AGLTileMap m[2];
    AGLBackgroundLayer l[2];
    AGLObject o[8];
    AGLSceneEntry en[10];
    AGLScene s;
    AGLMapCacheTag mc[82];
    AGLTileCacheTag tc[82];
    AGLTrafficCache c;
    AGLSceneDemand d;
    AGLBusProfile p={1,512,150,50,31750,0,16};
    unsigned int i,j,k;
    unsigned long cold,warm, fine;
    assert(agl_surface_init(&atlas,128,48,AGL_INDEX4,0,art,sizeof art)==AGL_OK);
    assert(agl_surface_init(&ss,16,8,AGL_INDEX4,0,spr,sizeof spr)==AGL_OK);
    assert(agl_tileset_init(&ts,&atlas,8,8)==AGL_OK);
    for(i=0;i<2;++i) {
        assert(agl_tilemap_init(&m[i],&ts,42,30,0,maps[i],sizeof maps[i])==AGL_OK);
        for(j=0;j<30;++j) for(k=0;k<42;++k)
            assert(agl_tilemap_set(&m[i],k,j,diverse?i*42+k:i*4+k%4,k%16)==AGL_OK);
        assert(agl_layer_init(&l[i],&m[i],i)==AGL_OK);
        en[i].layer=&l[i];en[i].object=NULL;en[i].opacity=4;
    }
    for(i=0;i<8;++i) {
        assert(agl_object_init(&o[i],&ss,0,0,16,8)==AGL_OK);
        assert(agl_object_set_position(&o[i],(long)i*16,0)==AGL_OK);
        en[i+2].object=&o[i];en[i+2].layer=NULL;en[i+2].opacity=4;
    }
    assert(agl_scene_init(&s,en,10)==AGL_OK);
    assert(agl_traffic_cache_init(&c,NULL,0,NULL,0)==AGL_OK);
    estimate(&s,&p,&c,0,&d);
    assert(d.map_bytes==160 && d.tile_bytes==320 && d.sprite_bytes==64);
    assert(d.bus.fetch_ns==36200 && !d.bus.bandwidth_ok);
    assert(d.bus.candidate_pixels==768 && d.active_layers==2 && d.bus.active_objects==8);
    assert(agl_traffic_cache_init(&c,mc,82,tc,8)==AGL_OK);
    estimate(&s,&p,&c,0,&d);cold=d.bus.fetch_ns;
    assert(d.map_requests==80 && d.map_misses==80 &&
           d.tile_misses==(diverse?80UL:8UL));
    assert(cold==(diverse?36200UL:14600UL));
    estimate(&s,&p,&c,1,&d);warm=d.bus.fetch_ns;
    assert(d.map_misses==0 && d.tile_misses==(diverse?80UL:8UL));
    assert(warm==(diverse?28000UL:6400UL));
    assert(d.bus.bandwidth_ok);
    for(i=2;i<8;++i) {
        estimate(&s,&p,&c,i,&d);
        assert(d.map_misses==0 && d.tile_misses==(diverse?80UL:8UL));
        assert(d.bus.fetch_ns==warm);
    }
    estimate(&s,&p,&c,8,&d);
    assert(d.map_misses==80 && d.bus.active_objects==0);
    /* Same scanline, sufficient capacity retains every row. */
    assert(agl_traffic_cache_init(&c,mc,82,tc,82)==AGL_OK);
    estimate(&s,&p,&c,0,&d);estimate(&s,&p,&c,0,&d);
    assert(d.map_misses==0 && d.tile_misses==0 && d.bus.fetch_ns==4000);
    /* Each layer uses an extra cell on fine scroll. */
    for(i=0;i<2;++i) assert(agl_layer_set_scroll(&l[i],1,0)==AGL_OK);
    assert(agl_traffic_cache_init(&c,mc,82,tc,8)==AGL_OK);
    estimate(&s,&p,&c,0,&d);fine=d.bus.fetch_ns;
    assert(d.map_requests==82 && d.map_bytes==164 &&
           d.tile_requests==82 && d.bus.candidate_pixels==768);
    assert(fine==(diverse?37000UL:14800UL));
    estimate(&s,&p,&c,1,&d);assert(d.map_misses==0);
    printf("%s: cold %lu ns, warm %lu ns, fine cold %lu ns\n",
           diverse?"diverse":"repeated",cold,warm,fine);
    /* Empty and alpha-zero ignore demand. Descriptor budget stress. */
    p.descriptor_bytes=16;agl_traffic_cache_reset(&c);
    estimate(&s,&p,&c,0,&d);assert(d.bus.descriptor_bytes==160);
    assert(d.bus.fetch_ns==fine+9000);
    for(i=0;i<10;++i) en[i].opacity=0;
    estimate(&s,&p,&c,0,&d);assert(d.bus.fetch_ns==0 && d.active_layers==0);
    /* Wider bus comparisons for aligned cold and warm lines. */
    for(i=0;i<10;++i) en[i].opacity=4;
    for(i=0;i<2;++i) assert(agl_layer_set_scroll(&l[i],0,0)==AGL_OK);
    p.descriptor_bytes=0;
    for(i=2;i<=4;i*=2) {
        p.bus_bytes=i;agl_traffic_cache_reset(&c);
        estimate(&s,&p,&c,0,&d);cold=d.bus.fetch_ns;
        estimate(&s,&p,&c,1,&d);warm=d.bus.fetch_ns;
        assert(cold==(diverse?(i==2?22600UL:15800UL):
                               (i==2?8200UL:5000UL)));
        assert(warm==(diverse?(i==2?18400UL:13600UL):
                               (i==2?4000UL:2800UL)));
        printf("  %u-bit bus: cold %lu ns, warm %lu ns\n",i*8,cold,warm);
    }
}

static void edge_cases(void)
{
    unsigned char art[9]={0},mp[8]={0};
    AGLSurface a;
    AGLTileset t;
    AGLTileMap m;
    AGLBackgroundLayer l;
    AGLSceneEntry e;
    AGLScene s;
    AGLTrafficCache c;
    AGLSceneDemand d;
    AGLMapCacheTag mt[2];
    AGLTileCacheTag tt[2];
    AGLBusProfile p={1,2,150,50,10000,0,1};
    assert(agl_surface_init(&a,6,3,AGL_INDEX4,3,art,sizeof art)==AGL_OK);
    assert(agl_tileset_init(&t,&a,3,1)==AGL_OK);
    assert(agl_tilemap_init(&m,&t,2,2,4,mp,sizeof mp)==AGL_OK);
    assert(agl_tilemap_set(&m,0,0,0,0)==AGL_OK);
    assert(agl_tilemap_set(&m,1,0,1,7)==AGL_OK);
    assert(agl_layer_init(&l,&m,0)==AGL_OK);
    e.layer=&l;e.object=NULL;e.opacity=2;
    assert(agl_scene_init(&s,&e,1)==AGL_OK);
    assert(agl_traffic_cache_init(&c,mt,2,tt,2)==AGL_OK);
    assert(agl_estimate_scene_scanline(&s,12,1,0,&p,&c,&d)==AGL_OK);
    assert(d.map_bytes==4 && d.tile_bytes==4 && d.bus.candidate_pixels==6);
    /* map 2 pages, odd-start tile 1 crosses a page */
    assert(d.bus.random_cycles==5 && d.bus.page_cycles==3);
    assert(agl_layer_set_edges(&l,AGL_EDGE_WRAP,AGL_EDGE_CLAMP)==AGL_OK);
    assert(agl_estimate_scene_scanline(&s,12,1,0,&p,&c,&d)==AGL_OK);
    assert(d.map_requests==4 && d.tile_requests==4 && d.map_misses==0 &&
           d.tile_misses==0 && d.bus.candidate_pixels==12);
    assert(agl_layer_set_edges(&l,AGL_EDGE_CLAMP,AGL_EDGE_CLAMP)==AGL_OK);
    assert(agl_estimate_scene_scanline(&s,12,1,0,&p,&c,&d)==AGL_OK);
    assert(d.map_requests==2 && d.bus.candidate_pixels==12);
    assert(agl_layer_set_edges(&l,AGL_EDGE_EMPTY,AGL_EDGE_EMPTY)==AGL_OK);
    assert(agl_layer_set_scroll(&l,LONG_MIN,LONG_MAX)==AGL_OK);
    assert(agl_estimate_scene_scanline(&s,12,1,0,&p,&c,&d)==AGL_OK);
    assert(d.map_requests==0 && d.active_layers==0);
    assert(agl_layer_set_scroll(&l,0,0)==AGL_OK);
    mp[0]=255;
    d.map_requests=123;
    assert(agl_estimate_scene_scanline(&s,12,1,0,&p,&c,&d)==AGL_OUT_OF_BOUNDS);
    assert(d.map_requests==123);
    agl_traffic_cache_reset(&c);mp[0]=0;
    p.random_ns=ULONG_MAX;
    assert(agl_estimate_scene_scanline(&s,12,1,0,&p,&c,&d)==AGL_OVERFLOW);
    assert(d.map_requests==123);
}

int main(void)
{
    scenario(1);scenario(0);edge_cases();
    puts("AGL-06D traffic/cache tests passed");
    return 0;
}
