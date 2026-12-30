#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned int unpack(const unsigned char *p)
{
    return p[0]|((unsigned int)p[1]<<8);
}
static unsigned int over(const unsigned int *colors,const unsigned long *weights,
                         unsigned int n,unsigned int opacity,unsigned int bg)
{
    unsigned long r=0,g=0,b=0,coverage=0,w,inv;
    unsigned int i;
    for(i=0;i<n;++i) {
        w=weights[i]*opacity;coverage+=w;
        r+=w*(colors[i]/1024u);g+=w*((colors[i]/32u)%32u);b+=w*(colors[i]%32u);
    }
    inv=262144UL-coverage;
    return (unsigned int)(1024UL*((r+inv*(bg/1024u)+131072UL)/262144UL)
          +32UL*((g+inv*((bg/32u)%32u)+131072UL)/262144UL)
          +(b+inv*(bg%32u)+131072UL)/262144UL);
}
static unsigned int oracle(size_t x,size_t y,const unsigned int *order,
        const unsigned int *pr,const unsigned int *opacity)
{
    static const unsigned int art[4]={0,0x7c00,0x03e0,0x001f};
    unsigned int c=0x1234,i,p,a,one[1],colors[4];
    unsigned long w[4],sx,sy,nx,ny;
    long u,v;
    for(p=0;p<2;++p) for(i=0;i<4;++i) {
        a=order[i];if(pr[a]!=p || !opacity[a]) continue;
        w[0]=65536UL;
        if(a==0) one[0]=0x4210;
        else if(a==1) {
            if(x<1 || x>2 || y>1) continue;
            one[0]=art[y*2+x-1];
            if(!one[0]) continue;
        } else if(a==2) {
            if(x>2 || y>1) continue;
            /* clockwise 90, 3x2 destination, source position ignored */
            one[0]=art[(1-x*2/3)*2+y];
            if(!one[0]) continue;
        } else {
            if(x>2 || y>2) continue;
            u=32768L+(long)x*32768L-(long)y*16384L;
            v=32768L+(long)y*32768L;
            if(u<0 || v<0 || u>=131072L || v>=131072L) continue;
            sx=(unsigned long)u/65536UL;sy=(unsigned long)v/65536UL;
            nx=sx?1:sx+1;ny=sy?1:sy+1;
            colors[0]=art[sy*2+sx];colors[1]=art[sy*2+nx];
            colors[2]=art[ny*2+sx];colors[3]=art[ny*2+nx];
            u=(u%65536L)/256;v=(v%65536L)/256;
            w[0]=(256UL-u)*(256UL-v);w[1]=(unsigned long)u*(256UL-v);
            w[2]=(256UL-u)*v;w[3]=(unsigned long)u*v;
            {unsigned int j;for(j=0;j<4;++j) if(!colors[j]) w[j]=0;}
            c=over(colors,w,4,opacity[a],c);continue;
        }
        c=over(one,w,1,opacity[a],c);
    }
    return c;
}
static void composition(void)
{
    unsigned char tile[]={0x10,0x42},mapbytes[2]={0,0};
    unsigned char art[]={0,0,0,124,224,3,31,0},line[10],a[8],b[8],bad[]={1};
    AGLSurface ts,ss,missing;
    AGLTileset set;
    AGLTileMap map;
    AGLBackgroundLayer layer;
    AGLObject o[3],hidden;
    AGLScaledObject scaled;
    AGLAffineObject affine;
    AGLAffineMap m={32768L,32768L,32768L,0,-16384L,32768L};
    AGLSceneExEntry orig[4],e[4],err[2];
    AGLSceneEx scene,es;
    AGLSceneExWork work[4];
    AGLPresentation present;
    AGLVBlankEvent event;
    AGLPresentedLine pl;
    AGLFrame frame;
    AGLFrameStatus status;
    unsigned long id,next,points=0;
    unsigned int order[4],pr[4],op[4],i,j,k,mask,code,c;
    size_t x,y;
    memset(orig,0,sizeof orig);
    assert(agl_surface_init(&ts,1,1,AGL_RGB555,0,tile,sizeof tile)==AGL_OK);
    assert(agl_tileset_init(&set,&ts,1,1)==AGL_OK);
    assert(agl_tilemap_init(&map,&set,1,1,0,mapbytes,sizeof mapbytes)==AGL_OK);
    assert(agl_layer_init(&layer,&map,0)==AGL_OK);
    assert(agl_layer_set_edges(&layer,AGL_EDGE_WRAP,AGL_EDGE_WRAP)==AGL_OK);
    assert(agl_surface_init(&ss,2,2,AGL_RGB555,0,art,sizeof art)==AGL_OK);
    for(i=0;i<3;++i) {
        assert(agl_object_init(&o[i],&ss,0,0,2,2)==AGL_OK);
        assert(agl_object_set_transparency(&o[i],1,0)==AGL_OK);
        assert(agl_object_set_position(&o[i],1,0)==AGL_OK);
    }
    assert(agl_scaled_object_init(&scaled,&o[1],3,2)==AGL_OK);
    assert(agl_scaled_object_set_position(&scaled,0,0)==AGL_OK);
    assert(agl_scaled_object_set_orientation(&scaled,AGL_ROTATE_90,0)==AGL_OK);
    assert(agl_affine_object_init(&affine,&o[2],0,0,3,3,&m)==AGL_OK);
    orig[0].layer=&layer;orig[1].object=&o[0];orig[2].scaled=&scaled;
    orig[3].affine=&affine;orig[3].filter=AGL_FILTER_BILINEAR;
    for(i=0;i<8;++i) for(mask=0;mask<16;++mask) for(code=0;code<81;++code) {
        k=code;
        for(j=0;j<4;++j) {
            pr[j]=(mask>>j)&1u;op[j]=(k%3)*2;k/=3;
            orig[j].opacity=op[j];
            order[j]=i<4?(i+j)%4:(i-j)%4;
        }
        layer.priority=pr[0];
        for(j=0;j<3;++j) o[j].priority=pr[j+1];
        for(j=0;j<4;++j) e[j]=orig[order[j]];
        assert(agl_scene_ex_init(&scene,e,4)==AGL_OK);
        for(y=0;y<3;++y) {
            memset(line,0x77,sizeof line);
            assert(agl_scene_ex_scanline_render(&scene,4,3,y,0x1234,line,sizeof line,work,4)==AGL_OK);
            for(x=0;x<4;++x) {
                c=oracle(x,y,order,pr,op);
                assert(unpack(line+2*x)==c);
                assert(agl_scene_ex_get_rgb555(&scene,x,y,0x1234,&k,work,4)==AGL_OK && k==c);
                ++points;
            }
            assert(line[8]==0x77 && line[9]==0x77);
        }
    }
    /* Palette-missing lower source is hidden only by fully opaque coverage. */
    assert(agl_surface_init(&missing,1,1,AGL_INDEX8,0,bad,1)==AGL_OK);
    assert(agl_object_init(&hidden,&missing,0,0,1,1)==AGL_OK);
    memset(err,0,sizeof err);err[0].object=&hidden;err[0].opacity=4;
    err[1]=orig[3];err[1].opacity=4;o[2].priority=1;
    assert(agl_scene_ex_init(&es,err,2)==AGL_OK);
    memset(line,0x77,sizeof line);
    assert(agl_scene_ex_scanline_render(&es,4,3,0,0,line,10,work,4)==AGL_NO_PALETTE);
    assert(!memcmp(line,"wwwwwwwwww",10));
    assert(agl_object_set_transparency(&o[2],0,0)==AGL_OK);
    assert(agl_scene_ex_get_rgb555(&es,0,0,0,&c,work,4)==AGL_OK);
    err[1].opacity=2;
    assert(agl_scene_ex_get_rgb555(&es,0,0,0,&c,work,4)==AGL_NO_PALETTE);
    assert(agl_object_set_transparency(&o[2],1,0)==AGL_OK);
    assert(agl_scene_ex_scanline_render(&scene,4,3,0,0,art,8,work,4)==AGL_INVALID_ARGUMENT);
    assert(agl_scene_ex_scanline_render(&scene,4,3,0,0,line,10,work,3)==AGL_INSUFFICIENT_STORAGE);
    err[1].object=&hidden;
    assert(agl_scene_ex_init(&es,err,2)==AGL_INVALID_ARGUMENT);
    /* AGL-07 lifecycle with extended scene then ordinary bitmap. */
    assert(agl_present_init(&present,4,1,a,b,sizeof a)==AGL_OK);
    assert(agl_present_submit_ex(&present,&scene,0x1234,&id)==AGL_OK);
    assert(agl_present_submit_ex(&present,&scene,0,&next)==AGL_BUSY);
    assert(agl_present_vblank(&present,&event)==AGL_OK && event.displayed_id==id);
    assert(agl_present_prepare(&present,NULL,0)==AGL_UNSUPPORTED_FORMAT);
    assert(agl_present_prepare_ex(&present,work,4)==AGL_OK);
    assert(agl_present_active(&present)==AGL_OK);
    assert(agl_present_scanout(&present,&pl)==AGL_OK && !pl.underrun && pl.frame_id==id);
    assert(agl_scene_ex_scanline_render(&scene,4,1,0,0x1234,line,10,work,4)==AGL_OK);
    assert(!memcmp(pl.pixels,line,8));
    assert(agl_surface_init(&ts,4,1,AGL_RGB555,0,art,sizeof art)==AGL_OK);
    frame.bitmap=&ts;frame.scene=NULL;frame.background=0;
    assert(agl_present_submit(&present,&frame,&next)==AGL_OK);
    assert(agl_present_vblank(&present,&event)==AGL_OK && event.retired_id==id && event.displayed_id==next);
    assert(agl_present_status(&present,id,&status)==AGL_OK && status==AGL_FRAME_RETIRED);
    assert(agl_present_prepare_ex(&present,NULL,0)==AGL_OK);
    assert(agl_present_active(&present)==AGL_OK);
    assert(agl_present_scanout(&present,&pl)==AGL_OK && !memcmp(pl.pixels,art,8));
    printf("AGL-08E: %lu mixed four-type scene oracle comparisons\n",points);
}

static void traffic_checks(void)
{
    unsigned char art[2]={0x12,0x34},rgb[10]={0};
    AGLSurface surf;
    AGLObject o;
    AGLAffineObject a;
    AGLAffineMap m={32768L,32768L,0,0,0,0};
    AGLSceneExEntry e;
    AGLSceneEx s;
    AGLSceneExDemand d;
    AGLTrafficCache lc;
    AGLTexelCache tc;
    AGLTexelWordTag tags[8];
    AGLBusProfile p={2,512,150,50,31750,0,16};
    memset(&e,0,sizeof e);
    assert(agl_surface_init(&surf,2,2,AGL_INDEX4,0,art,2)==AGL_OK);
    assert(agl_object_init(&o,&surf,0,0,2,2)==AGL_OK);
    assert(agl_affine_object_init(&a,&o,0,0,4,1,&m)==AGL_OK);
    e.affine=&a;e.opacity=4;e.filter=AGL_FILTER_BILINEAR;
    assert(agl_scene_ex_init(&s,&e,1)==AGL_OK);
    assert(agl_traffic_cache_init(&lc,NULL,0,NULL,0)==AGL_OK);
    assert(agl_texel_cache_init(&tc,tags,1,2)==AGL_OK);
    assert(agl_estimate_scene_ex_scanline(&s,4,1,0,&p,&lc,&tc,&d)==AGL_OK);
    assert(d.taps==16 && d.word_requests==16 && d.word_misses==1 && d.word_bytes==2);
    assert(d.scene.bus.fetch_ns==150 && d.bilinear_pixels==4);
    assert(agl_estimate_scene_ex_scanline(&s,4,1,0,&p,&lc,&tc,&d)==AGL_OK && d.word_misses==0);
    p.bus_bytes=1;
    assert(agl_texel_cache_init(&tc,tags,1,1)==AGL_OK);
    assert(agl_estimate_scene_ex_scanline(&s,4,1,0,&p,&lc,&tc,&d)==AGL_OK && d.word_misses==8);
    assert(agl_texel_cache_init(&tc,NULL,0,1)==AGL_OK);
    assert(agl_estimate_scene_ex_scanline(&s,4,1,0,&p,&lc,&tc,&d)==AGL_OK && d.word_misses==16);
    m.u0=m.v0=0;
    assert(agl_affine_object_set_mapping(&a,4,1,&m)==AGL_OK);
    assert(agl_estimate_scene_ex_scanline(&s,4,1,0,&p,&lc,&tc,&d)==AGL_OK && d.taps==4);
    /* RGB555 at odd row stride: one texel crosses aligned 16-bit words. */
    assert(agl_surface_init(&surf,2,2,AGL_RGB555,5,rgb,sizeof rgb)==AGL_OK);
    m.u0=0;m.v0=65536L;
    assert(agl_affine_object_set_mapping(&a,4,1,&m)==AGL_OK);
    p.bus_bytes=2;e.filter=AGL_FILTER_POINT;
    assert(agl_texel_cache_init(&tc,tags,8,2)==AGL_OK);
    assert(agl_estimate_scene_ex_scanline(&s,4,1,0,&p,&lc,&tc,&d)==AGL_OK);
    assert(d.taps==4 && d.word_requests==8 && d.word_misses==2 && d.word_bytes==4);
    p.budget_ns=100;p.descriptor_bytes=16;agl_texel_cache_reset(&tc);
    assert(agl_estimate_scene_ex_scanline(&s,4,1,0,&p,&lc,&tc,&d)==AGL_OK);
    assert(!d.scene.bus.bandwidth_ok && d.scene.bus.fetch_ns==800);
    p.bus_bytes=4;d.taps=999;
    assert(agl_estimate_scene_ex_scanline(&s,4,1,0,&p,&lc,&tc,&d)==AGL_INVALID_ARGUMENT && d.taps==999);
}
int main(void)
{
    composition();traffic_checks();
    puts("AGL-08E: scene, presentation and traffic tests passed");
    return 0;
}
