#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Independent schedule oracle over 6^6 sequences: 0 submit, 1 blank,
   2 active, 3 prepare, 4 scanout, 5 status. Two lines, two pixels. */
static void schedules(void)
{
    unsigned char art[8]={0x01,0,0x02,0,0x03,0,0x04,0};
    unsigned char a[5],b[5];
    AGLSurface s;
    AGLFrame f;
    AGLPresentation p;
    AGLVBlankEvent e;
    AGLPresentedLine line;
    AGLFrameStatus status;
    unsigned long n,i,k,id,issued,queued,current,retired,blanks;
    size_t y,missed,unserviced;
    int phase,ready,action;
    AGLResult expect,r;
    assert(agl_surface_init(&s,2,2,AGL_RGB555,0,art,sizeof art)==AGL_OK);
    f.bitmap=&s;f.scene=NULL;f.background=0;
    for(n=0;n<46656UL;++n) {
        memset(a,0x55,sizeof a);memset(b,0x55,sizeof b);
        assert(agl_present_init(&p,2,2,a,b,sizeof a)==AGL_OK);
        issued=queued=current=blanks=0;phase=0;ready=0;y=missed=0;
        k=n;
        for(i=0;i<6;++i) {
            action=(int)(k%6);k/=6;
            expect=AGL_OK;
            switch(action) {
            case 0:
                id=999;
                if(queued) expect=AGL_BUSY;
                else queued=++issued;
                r=agl_present_submit(&p,&f,&id);
                assert(r==expect && id==(r==AGL_OK?queued:999));
                break;
            case 1:
                e.displayed_id=999;
                if(phase==1) expect=AGL_BUSY;
                else {
                    unserviced=phase==0?0:2-y;
                    retired=queued?current:0;
                    if(queued) {current=queued;queued=0;}
                    ++blanks;
                }
                r=agl_present_vblank(&p,&e);assert(r==expect);
                if(r==AGL_OK) {
                    assert(e.displayed_id==current && e.retired_id==retired &&
                           e.vblanks==blanks && e.previous_underruns==missed &&
                           e.previous_unserviced==unserviced);
                    phase=1;ready=0;y=missed=0;
                } else assert(e.displayed_id==999);
                break;
            case 2:
                if(phase!=1) expect=AGL_NOT_READY;
                else phase=2;
                assert(agl_present_active(&p)==expect);break;
            case 3:
                if(phase==0) expect=AGL_NOT_READY;
                else if(ready) expect=AGL_BUSY;
                else if(y==2) expect=AGL_END_OF_FRAME;
                else ready=1;
                assert(agl_present_prepare(&p,NULL,0)==expect);break;
            case 4:
                line.frame_id=999;
                if(phase!=2) expect=AGL_NOT_READY;
                else if(y==2) expect=AGL_END_OF_FRAME;
                r=agl_present_scanout(&p,&line);assert(r==expect);
                if(r==AGL_OK) {
                    assert(line.frame_id==current && line.y==y &&
                           line.underrun==!ready);
                    if(ready && current) assert(!memcmp(line.pixels,art+4*y,4));
                    else assert(!memcmp(line.pixels,"\0\0\0\0",4));
                    if(!ready) ++missed;
                    ++y;ready=0;
                } else assert(line.frame_id==999);
                break;
            default:
                if(!issued) assert(agl_present_status(&p,1,&status)==AGL_OUT_OF_BOUNDS);
                else {
                    assert(agl_present_status(&p,issued,&status)==AGL_OK);
                    assert(status==(queued?AGL_FRAME_PENDING:AGL_FRAME_DISPLAYED));
                }
                break;
            }
            assert(p.current_id==current && p.pending_id==queued &&
                   p.issued==issued && p.vblanks==blanks &&
                   p.lines.next_y==y && p.lines.ready==ready && p.underruns==missed);
            assert(a[4]==0x55 && b[4]==0x55);
        }
    }
    puts("46,656 event schedules / 279,936 state transitions matched oracle");
}

static void formats_and_lifetime(void)
{
    unsigned char a[8]={0},b[8]={0},art[2]={0x12,0x34},other[4]={0x01,0x02,0x03,0x04};
    AGLPalette palette;
    AGLSurface s,t;
    AGLScene scene;
    AGLFrame f;
    AGLPresentation p;
    AGLVBlankEvent e;
    AGLPresentedLine line;
    AGLFrameStatus status;
    unsigned long one,two,three,id;
    const unsigned char *front;
    unsigned int i;
    memset(&palette,0,sizeof palette);
    for(i=1;i<=4;++i) assert(agl_palette_set_banked(&palette,3,i,i*10)==AGL_OK);
    assert(agl_surface_init(&s,2,2,AGL_INDEX4,0,art,sizeof art)==AGL_OK);
    assert(agl_surface_set_palette(&s,&palette,3)==AGL_OK);
    assert(agl_surface_init(&t,2,2,AGL_INDEX8,0,other,sizeof other)==AGL_OK);
    for(i=1;i<=4;++i) assert(agl_palette_set(&palette,i,i*20)==AGL_OK);
    assert(agl_surface_set_palette(&t,&palette,0)==AGL_OK);
    assert(agl_scene_init(&scene,NULL,0)==AGL_OK);
    assert(agl_present_init(&p,2,2,a,b,sizeof a)==AGL_OK);
    f.bitmap=&s;f.scene=NULL;f.background=0;
    assert(agl_present_submit(&p,&f,&one)==AGL_OK && one==1);
    assert(agl_present_vblank(&p,&e)==AGL_OK && e.displayed_id==one);
    /* Submit after latch: next refresh only, not this blank. */
    f.bitmap=&t;
    assert(agl_present_submit(&p,&f,&two)==AGL_OK && two==2);
    f.bitmap=NULL;f.scene=&scene;f.background=0x1234;
    id=999;assert(agl_present_submit(&p,&f,&id)==AGL_BUSY && id==999);
    assert(agl_present_prepare(&p,NULL,0)==AGL_OK);
    assert(agl_present_active(&p)==AGL_OK);
    assert(agl_present_scanout(&p,&line)==AGL_OK && line.frame_id==one);
    assert(line.pixels[0]==10 && line.pixels[2]==20);
    front=line.pixels;
    assert(agl_present_prepare(&p,NULL,0)==AGL_OK);
    assert(front[0]==10 && front[2]==20);
    assert(agl_present_scanout(&p,&line)==AGL_OK && line.pixels!=front);
    assert(line.pixels[0]==30 && line.pixels[2]==40);
    assert(agl_present_vblank(&p,&e)==AGL_OK && e.retired_id==one &&
           e.displayed_id==two && e.previous_unserviced==0);
    assert(agl_present_status(&p,one,&status)==AGL_OK && status==AGL_FRAME_RETIRED);
    assert(agl_present_submit(&p,&f,&three)==AGL_OK && three==3);
    assert(agl_present_prepare(&p,NULL,0)==AGL_OK && agl_present_active(&p)==AGL_OK);
    assert(agl_present_scanout(&p,&line)==AGL_OK && line.frame_id==two &&
           line.pixels[0]==20 && line.pixels[2]==40);
    assert(agl_present_scanout(&p,&line)==AGL_OK && line.underrun &&
           line.y==1 && !memcmp(line.pixels,"\0\0\0\0",4));
    assert(agl_present_vblank(&p,&e)==AGL_OK && e.previous_underruns==1 &&
           e.retired_id==two && e.displayed_id==three);
    assert(agl_present_active(&p)==AGL_OK && agl_present_prepare(&p,NULL,0)==AGL_OK);
    assert(agl_present_scanout(&p,&line)==AGL_OK && line.frame_id==three &&
           line.pixels[0]==0x34 && line.pixels[1]==0x12);
    assert(agl_present_vblank(&p,&e)==AGL_OK && e.retired_id==0 &&
           e.displayed_id==three && e.previous_unserviced==1);
    assert(agl_present_status(&p,three,&status)==AGL_OK && status==AGL_FRAME_DISPLAYED);
    assert(agl_present_prepare(&p,NULL,0)==AGL_OK && agl_present_active(&p)==AGL_OK);
    assert(agl_present_scanout(&p,&line)==AGL_OK && line.y==0 && line.frame_id==three);
    assert(agl_present_status(&p,0,&status)==AGL_OUT_OF_BOUNDS);
    assert(agl_present_status(&p,4,&status)==AGL_OUT_OF_BOUNDS);
    /* Submit-time error and sequence exhaustion. */
    f.scene=NULL;id=999;
    assert(agl_present_submit(&p,&f,&id)==AGL_INVALID_ARGUMENT && id==999);
    p.issued=ULONG_MAX;
    f.scene=&scene;
    assert(agl_present_submit(&p,&f,&id)==AGL_OVERFLOW && id==999);
    p.vblanks=ULONG_MAX;
    assert(agl_present_vblank(&p,&e)==AGL_OK && e.vblanks==0);
}

static void scene_failure(void)
{
    unsigned char a[4]={9,9,9,9},b[4]={8,8,8,8},art[1]={0x11};
    AGLSurface s;
    AGLObject o;
    AGLSceneEntry entry;
    AGLScene scene;
    AGLSceneWork work[1];
    AGLFrame f;
    AGLPresentation p;
    AGLVBlankEvent e;
    AGLPresentedLine line;
    unsigned long id;
    assert(agl_surface_init(&s,2,1,AGL_INDEX4,0,art,sizeof art)==AGL_OK);
    assert(agl_object_init(&o,&s,0,0,2,1)==AGL_OK);
    entry.object=&o;entry.layer=NULL;entry.opacity=4;
    assert(agl_scene_init(&scene,&entry,1)==AGL_OK);
    f.bitmap=NULL;f.scene=&scene;f.background=0;
    assert(agl_present_init(&p,2,1,a,b,4)==AGL_OK);
    assert(agl_present_submit(&p,&f,&id)==AGL_OK);
    assert(agl_present_vblank(&p,&e)==AGL_OK);
    assert(agl_present_prepare(&p,work,1)==AGL_NO_PALETTE);
    assert(!p.lines.ready && !memcmp(b,"\10\10\10\10",4));
    assert(agl_present_active(&p)==AGL_OK);
    assert(agl_present_scanout(&p,&line)==AGL_OK && line.underrun);
    assert(agl_present_vblank(&p,&e)==AGL_OK && e.previous_underruns==1);
}
static void mixed_scene(void)
{
    unsigned char a[6],b[6],out[6],art[8]={1,0,2,0,3,0,4,0},map[2]={0,0};
    AGLSurface s;
    AGLTileset ts;
    AGLTileMap tm;
    AGLBackgroundLayer layer[2];
    AGLObject o;
    AGLSceneEntry en[2][2];
    AGLScene scenes[2];
    AGLSceneWork w[2];
    AGLFrame f;
    AGLPresentation p;
    AGLVBlankEvent e;
    AGLPresentedLine line;
    unsigned long id;
    size_t i,y;
    assert(agl_surface_init(&s,2,2,AGL_RGB555,0,art,sizeof art)==AGL_OK);
    assert(agl_tileset_init(&ts,&s,2,2)==AGL_OK);
    assert(agl_tilemap_init(&tm,&ts,1,1,0,map,sizeof map)==AGL_OK);
    assert(agl_object_init(&o,&s,0,0,1,2)==AGL_OK);
    assert(agl_object_set_position(&o,2,0)==AGL_OK);
    assert(agl_object_set_priority(&o,2)==AGL_OK);
    for(i=0;i<2;++i) {
        assert(agl_layer_init(&layer[i],&tm,0)==AGL_OK);
        assert(agl_layer_set_scroll(&layer[i],(long)i,0)==AGL_OK);
        assert(agl_layer_set_edges(&layer[i],AGL_EDGE_WRAP,AGL_EDGE_WRAP)==AGL_OK);
        en[i][0].layer=&layer[i];en[i][0].object=NULL;en[i][0].opacity=4;
        en[i][1].layer=NULL;en[i][1].object=&o;en[i][1].opacity=2;
        assert(agl_scene_init(&scenes[i],en[i],2)==AGL_OK);
    }
    assert(agl_present_init(&p,3,2,a,b,6)==AGL_OK);
    f.bitmap=NULL;f.background=0;f.scene=&scenes[0];
    assert(agl_present_submit(&p,&f,&id)==AGL_OK);
    for(i=0;i<2;++i) {
        assert(agl_present_vblank(&p,&e)==AGL_OK && e.displayed_id==i+1);
        assert(agl_present_active(&p)==AGL_OK);
        if(!i) {
            f.scene=&scenes[1];
            assert(agl_present_submit(&p,&f,&id)==AGL_OK && id==2);
        }
        for(y=0;y<2;++y) {
            assert(agl_scene_scanline_render(&scenes[i],3,2,y,0,out,6,w,2)==AGL_OK);
            assert(agl_present_prepare(&p,w,2)==AGL_OK);
            assert(agl_present_scanout(&p,&line)==AGL_OK &&
                   line.frame_id==i+1 && !memcmp(line.pixels,out,6));
        }
    }
}
int main(void)
{
    schedules();formats_and_lifetime();scene_failure();mixed_scene();
    puts("AGL-07 presentation tests passed");return 0;
}
