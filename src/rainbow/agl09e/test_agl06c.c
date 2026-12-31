#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long points,blends;
static unsigned int reference_blend(unsigned int src,unsigned int dst,unsigned int a)
{
    unsigned int r,g,b;
    r=(a*(src/1024)+(4-a)*(dst/1024)+2)/4;
    g=(a*((src/32)%32)+(4-a)*((dst/32)%32)+2)/4;
    b=(a*(src%32)+(4-a)*(dst%32)+2)/4;
    return r*1024+g*32+b;
}

static void blend_matrix(void)
{
    unsigned int s,d,a,c,src,dst;
    for(s=0;s<32;++s) for(d=0;d<32;++d) for(a=0;a<5;++a) {
        src=s*1024+(31-s)*32+((s+7)%32);
        dst=(31-d)*1024+d*32+((d+13)%32);
        assert(agl_rgb555_blend(src,dst,a,&c)==AGL_OK);
        assert(c==reference_blend(src,dst,a));++blends;
    }
    c=0x1234;
    assert(agl_rgb555_blend(0x8000,0,2,&c)==AGL_INVALID_COLOR && c==0x1234);
    assert(agl_rgb555_blend(0,0,5,&c)==AGL_INVALID_ARGUMENT && c==0x1234);
}

/* Independent expected image: direct geometry and known pixel arrays.
   Traverse priority buckets and list order from back to front. */
static unsigned int oracle(const int order[3],const unsigned int pr[3],
                           const unsigned int op[3],unsigned int keys,
                           size_t x,size_t y)
{
    unsigned int color=0x1234,raw,c,p,i;
    int which,mx,my;
    static const unsigned int l0[]={0,1,2,3};
    static const unsigned int l1[]={0x0000,0x001f,0x03e0,0x7c00};
    static const unsigned int sp[]={0,6,10,15};
    for(p=0;p<2;++p) for(i=0;i<3;++i) {
        which=order[i];
        if(pr[which]!=p || op[which]==0) continue;
        if(which==0) {
            mx=((int)x+1)%2;my=(int)y%2;
            raw=l0[my*2+mx];c=(unsigned int)((raw+16*(my*2+mx))*91u);
        } else if(which==1) {
            if(x>=2 || y==0 || y>2) {
                /* Finite layer; viewport y-1 must be within 0..1. */
                continue;
            }
            mx=(int)x;my=(int)y-1;raw=l1[my*2+mx];c=raw;
        } else {
            if(x<1 || x>=3 || y>=2) continue;
            raw=sp[y*2+x-1];c=raw*91u;
        }
        if((keys&(1u<<which)) && raw==0) continue;
        color=reference_blend(c,color,op[which]);
    }
    return color;
}

static void matrix(void)
{
    unsigned char a[]={0x01,0x23},b[]={0,128,31,128,224,131,0,252},
         sprite[]={0,6,10,15},mapbytes[2][8],line[10],before[10];
    AGLSurface s[3];
    AGLPalette pal;
    AGLTileset sets[2];
    AGLTileMap maps[2];
    AGLBackgroundLayer layers[2];
    AGLObject object;
    AGLSceneEntry entries[3];
    AGLScene scene;
    AGLSceneWork work[3];
    unsigned int i,j,p,keys,op[3],pr[3],c,expected;
    size_t x,y;
    int which;
    static const int order[6][3]={{0,1,2},{0,2,1},{1,0,2},{1,2,0},{2,0,1},{2,1,0}};
    assert(agl_palette_init(&pal)==AGL_OK);
    for(i=0;i<256;++i) assert(agl_palette_set(&pal,i,i*91u)==AGL_OK);
    assert(agl_surface_init(&s[0],2,2,AGL_INDEX4,0,a,sizeof a)==AGL_OK);
    assert(agl_surface_init(&s[1],2,2,AGL_RGB555,0,b,sizeof b)==AGL_OK);
    assert(agl_surface_init(&s[2],2,2,AGL_INDEX8,0,sprite,sizeof sprite)==AGL_OK);
    assert(agl_surface_set_palette(&s[0],&pal,0)==AGL_OK);
    assert(agl_surface_set_palette(&s[2],&pal,0)==AGL_OK);
    for(i=0;i<2;++i) {
        assert(agl_tileset_init(&sets[i],&s[i],1,1)==AGL_OK);
        assert(agl_tilemap_init(&maps[i],&sets[i],2,2,0,mapbytes[i],8)==AGL_OK);
        for(j=0;j<4;++j) assert(agl_tilemap_set(&maps[i],j%2,j/2,j,i==0?j:0)==AGL_OK);
        assert(agl_layer_init(&layers[i],&maps[i],0)==AGL_OK);
    }
    assert(agl_layer_set_scroll(&layers[0],-1,0)==AGL_OK);
    assert(agl_layer_set_edges(&layers[0],AGL_EDGE_WRAP,AGL_EDGE_WRAP)==AGL_OK);
    assert(agl_layer_set_scroll(&layers[1],0,-1)==AGL_OK);
    assert(agl_object_init(&object,&s[2],0,0,2,2)==AGL_OK);
    assert(agl_object_set_position(&object,1,0)==AGL_OK);
    for(i=0;i<6;++i) for(p=0;p<8;++p) for(keys=0;keys<8;++keys)
    for(op[0]=0;op[0]<5;++op[0]) for(op[1]=0;op[1]<5;++op[1])
    for(op[2]=0;op[2]<5;++op[2]) {
        for(j=0;j<3;++j) pr[j]=(p>>j)&1u;
        layers[0].priority=pr[0];layers[1].priority=pr[1];
        assert(agl_object_set_priority(&object,pr[2])==AGL_OK);
        assert(agl_layer_set_transparency(&layers[0],(keys&1)!=0,0)==AGL_OK);
        assert(agl_layer_set_transparency(&layers[1],(keys&2)!=0,0)==AGL_OK);
        assert(agl_object_set_transparency(&object,(keys&4)!=0,0)==AGL_OK);
        for(j=0;j<3;++j) {
            which=order[i][j];
            entries[j].layer=which<2?&layers[which]:NULL;
            entries[j].object=which==2?&object:NULL;
            entries[j].opacity=op[which];
        }
        assert(agl_scene_init(&scene,entries,3)==AGL_OK);
        for(y=0;y<3;++y) {
            memset(line,0xa5,sizeof line);memcpy(before,line,sizeof line);
            assert(agl_scene_scanline_render(&scene,4,3,y,0x1234,line+1,8,work,3)==AGL_OK);
            for(x=0;x<4;++x) {
                expected=oracle(order[i],pr,op,keys,x,y);
                assert(agl_scene_get_rgb555(&scene,x,y,0x1234,&c,work,3)==AGL_OK && c==expected);
                assert(line[1+x*2]==(expected&255u) && line[2+x*2]==expected/256);
                ++points;
            }
            assert(line[0]==before[0] && line[9]==before[9]);
        }
    }
}

static void edges(void)
{
    unsigned char data[]={0x10},direct[]={31,0,0,124},mapbytes[]={0,0,1,0};
    unsigned char a[4],b[4],saved[4];
    AGLSurface indexed,rgb;
    AGLTileset set;
    AGLTileMap map;
    AGLBackgroundLayer layer;
    AGLObject obj;
    AGLSceneEntry e[2];
    AGLScene scene;
    AGLSceneWork work[2];
    AGLLineBuffers lines;
    AGLTileSample sample;
    const unsigned char *front;
    size_t y;
    unsigned int c;
    assert(agl_surface_init(&indexed,2,1,AGL_INDEX4,0,data,sizeof data)==AGL_OK);
    assert(agl_surface_init(&rgb,2,1,AGL_RGB555,0,direct,sizeof direct)==AGL_OK);
    assert(agl_tileset_init(&set,&indexed,1,1)==AGL_OK);
    assert(agl_tilemap_init(&map,&set,2,1,0,mapbytes,sizeof mapbytes)==AGL_OK);
    assert(agl_layer_init(&layer,&map,0)==AGL_OK);
    assert(agl_object_init(&obj,&rgb,0,0,2,1)==AGL_OK);
    e[0].layer=&layer;e[0].object=NULL;e[0].opacity=4;
    e[1].layer=NULL;e[1].object=&obj;e[1].opacity=4;
    assert(agl_scene_init(&scene,e,2)==AGL_OK);
    assert(agl_scene_get_rgb555(&scene,0,0,0,&c,work,2)==AGL_OK && c==31);
    e[1].opacity=2;c=123;
    assert(agl_scene_get_rgb555(&scene,0,0,0,&c,work,2)==AGL_NO_PALETTE && c==123);
    assert(agl_layer_set_transparency(&layer,1,1)==AGL_OK);
    assert(agl_layer_view_sample(&layer,0,0,&sample)==AGL_OK && sample.raw==1);
    assert(agl_scene_get_rgb555(&scene,0,0,0,&c,work,2)==AGL_OK && c==16);
    memset(a,0xa5,4);memcpy(saved,a,4);memset(b,0x5a,4);
    assert(agl_scene_scanline_render(&scene,2,1,0,0,a,4,work,2)==AGL_NO_PALETTE);
    assert(memcmp(a,saved,4)==0);
    assert(agl_line_buffers_init(&lines,2,1,b,a,4)==AGL_OK);
    assert(agl_scene_line_buffers_prepare(&lines,&scene,0,work,2)==AGL_NO_PALETTE);
    assert(!lines.ready && lines.next_y==0 && memcmp(a,saved,4)==0 && b[0]==0x5a);
    /* Hidden palette and malformed tile not consulted under opaque object. */
    mapbytes[2]=255;mapbytes[3]=15;e[1].opacity=4;
    assert(agl_scene_line_buffers_prepare(&lines,&scene,0,work,2)==AGL_OK);
    assert(agl_scene_line_buffers_prepare(&lines,&scene,0,work,2)==AGL_BUSY);
    assert(agl_line_buffers_swap(&lines)==AGL_OK);
    assert(agl_line_buffers_current(&lines,&front,&y)==AGL_OK && front==a && y==0);
    assert(a[0]==31 && a[1]==0 && a[2]==0 && a[3]==124);
    assert(agl_scene_line_buffers_prepare(&lines,&scene,0,work,2)==AGL_END_OF_FRAME);
    assert(agl_scene_scanline_render(&scene,2,1,0,0,direct,4,work,2)==AGL_INVALID_ARGUMENT);
    assert(agl_scene_scanline_render(&scene,2,1,0,0,mapbytes,4,work,2)==AGL_INVALID_ARGUMENT);
    assert(agl_scene_scanline_render(&scene,2,1,0,0,a,4,work,1)==AGL_INSUFFICIENT_STORAGE);
    e[0].opacity=0;e[1].opacity=0;
    assert(agl_scene_get_rgb555(&scene,1,0,0x7fff,&c,work,2)==AGL_OK && c==0x7fff);
    e[0].object=&obj;
    assert(agl_scene_init(&scene,e,2)==AGL_INVALID_ARGUMENT && scene.count==2);
    assert(agl_scene_init(&scene,NULL,0)==AGL_OK);
    assert(agl_scene_scanline_render(&scene,2,1,0,0x1234,a,4,NULL,0)==AGL_OK);
    assert(a[0]==0x34 && a[1]==0x12 && a[2]==0x34 && a[3]==0x12);
    assert(agl_layer_set_transparency(&layer,1,16)==AGL_INVALID_COLOR && layer.key==1);
    assert(agl_layer_init(&layer,&map,0)==AGL_OK && !layer.key_enabled);
}

int main(void)
{
    blend_matrix();matrix();edges();
    printf("AGL-06C: %lu mixed-scene point/scanline comparisons, %lu RGB555 blend cases passed; atomicity and line buffer checks passed.\n",points,blends);
    return 0;
}
