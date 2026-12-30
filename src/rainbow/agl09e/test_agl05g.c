#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long cases;

/* Independent byte walk, including bus alignment and row changes. */
static void matrix(void)
{
    unsigned char data[128];
    AGLSurface s;
    AGLObject o;
    const AGLObject *refs[1];
    AGLObjectList list;
    AGLBusProfile p={1,1,150,50,10000,0,1};
    AGLLineDemand d;
    AGLFormat formats[]={AGL_INDEX4,AGL_INDEX8,AGL_RGB555};
    unsigned long bus,page,prev,word,opens,cycles,bytes,b,start,end;
    unsigned long sx,w,sy;
    int f,x,y;
    refs[0]=&o;
    assert(agl_object_list_init(&list,NULL,0)==AGL_OK);
    assert(agl_estimate_scanline(&list,8,3,0,&p,&d)==AGL_OK);
    assert(d.active_objects==0 && d.fetch_ns==0 && d.bandwidth_ok);
    for(f=0;f<3;++f) {
        assert(agl_surface_init(&s,8,3,formats[f],17,data,sizeof data)==AGL_OK);
        for(sy=0;sy<3;++sy) for(sx=0;sx<8;++sx)
        for(w=1;w<=8-sx;++w) for(x=-8;x<=8;++x)
        for(y=0;y<3;++y) for(bus=1;bus<=4;bus*=2)
        for(page=1;page<=8;page*=2) {
            assert(agl_object_init(&o,&s,(long)sx,(long)sy,w,1)==AGL_OK);
            assert(agl_object_set_position(&o,x,1)==AGL_OK);
            assert(agl_object_list_init(&list,refs,1)==AGL_OK);
            p.bus_bytes=bus; p.page_words=page;
            prev=ULONG_MAX; opens=cycles=bytes=0;
            /* enumerate visible pixels; deduplicate adjacent bytes */
            end=ULONG_MAX;
            for(b=0;b<w;++b) {
                if(y!=1 || x+(long)b<0 || x+(long)b>=8) continue;
                start=sy*17+(f==0?(sx+b)/2:f==1?sx+b:2*(sx+b));
                if(start!=end) {
                    ++bytes; end=start; word=start/bus;
                    if(word!=prev) {
                        ++cycles;
                        if(prev==ULONG_MAX || word/page!=prev/page) ++opens;
                        prev=word;
                    }
                }
                if(f==2) {
                    ++bytes; end=start+1; word=end/bus;
                    if(word!=prev) {
                        ++cycles;
                        if(word/page!=prev/page) ++opens;
                        prev=word;
                    }
                }
            }
            assert(agl_estimate_scanline(&list,8,3,(size_t)y,&p,&d)==AGL_OK);
            assert(d.source_bytes==bytes && d.transfer_bytes==cycles*bus);
            assert(d.random_cycles==opens && d.page_cycles==cycles-opens);
            assert(d.fetch_ns==150*opens+50*(cycles-opens));
            assert(d.active_objects==(bytes!=0?1UL:0UL));
            ++cases;
        }
    }
    assert(agl_object_init(&o,&s,0,0,8,1)==AGL_OK);
    assert(agl_object_set_position(&o,0,0)==AGL_OK);
    p.bus_bytes=4;p.page_words=512;p.descriptor_bytes=16;
    p.budget_ns=599;
    assert(agl_estimate_scanline(&list,8,3,0,&p,&d)==AGL_OK);
    assert(d.fetch_ns==600 && !d.bandwidth_ok && d.objects_ok);
    p.budget_ns=600;
    assert(agl_estimate_scanline(&list,8,3,0,&p,&d)==AGL_OK && d.bandwidth_ok);
    p.bus_bytes=3;
    assert(agl_estimate_scanline(&list,8,3,0,&p,&d)==AGL_INVALID_ARGUMENT);
    assert(d.fetch_ns==600);
    p.bus_bytes=4;p.descriptor_bytes=ULONG_MAX;
    assert(agl_estimate_scanline(&list,8,3,0,&p,&d)==AGL_OVERFLOW);
    assert(d.fetch_ns==600);
    assert(agl_estimate_scanline(&list,8,3,3,&p,&d)==AGL_OUT_OF_BOUNDS);
}

static void scenario(const char *name,size_t width,size_t height,
                     AGLFormat format,int backgrounds,int sprites,size_t sw)
{
    unsigned char bg[1280],art[64];
    AGLSurface b,s;
    AGLObject objects[34];
    const AGLObject *refs[34];
    AGLObjectList list;
    AGLBusProfile p={1,512,150,50,31750,0,16};
    AGLLineDemand d;
    int i,k,reload;
    assert(agl_surface_init(&b,width,1,format,0,bg,sizeof bg)==AGL_OK);
    assert(agl_surface_init(&s,sw,1,format,0,art,sizeof art)==AGL_OK);
    for(i=0;i<backgrounds+sprites;++i) {
        assert(agl_object_init(&objects[i],i<backgrounds?&b:&s,0,0,
                    i<backgrounds?width:sw,1)==AGL_OK);
        refs[i]=&objects[i];
    }
    assert(agl_object_list_init(&list,refs,(size_t)i)==AGL_OK);
    printf("%s\n",name);
    for(k=0;k<3;++k) {
        p.bus_bytes=1UL<<k;
        p.budget_ns=height==480?23812UL:(k==0?31750UL:47625UL);
        p.max_active=k==2?32:16;
        for(reload=0;reload<2;++reload) {
            p.descriptor_bytes=reload?16:0;
            assert(agl_estimate_scanline(&list,width,height,0,&p,&d)==AGL_OK);
            printf("  %lu-bit desc=%lu bytes: %lu source, %lu ns, %s/%s\n",
              p.bus_bytes*8,p.descriptor_bytes,d.source_bytes,d.fetch_ns,
              d.bandwidth_ok?"bandwidth OK":"over budget",
              d.objects_ok?"slots OK":"over slots");
            if(width==320 && format==AGL_INDEX4 && sprites==8) {
                static const unsigned long expected[3][2]={
                    {20200,29200},{10600,15600},{5800,8800}};
                assert(d.fetch_ns==expected[k][reload]);
            }
            if(sprites==16 && k<2) assert(!d.objects_ok);
        }
    }
}

int main(void)
{
    matrix();
    printf("AGL-05G: %lu independent byte-walk cases passed\n",cases);
    scenario("320 INDEX4, 2 BG + 8 x16 sprites",320,240,AGL_INDEX4,2,8,16);
    scenario("320 INDEX8, 2 BG + 16 x32 sprites",320,240,AGL_INDEX8,2,16,32);
    scenario("640 INDEX4, 1 BG",640,480,AGL_INDEX4,1,0,16);
    scenario("640 INDEX8, 2 BG + 16 x32 sprites",640,480,AGL_INDEX8,2,16,32);
    scenario("640 RGB555, 1 BG",640,480,AGL_RGB555,1,0,16);
    return 0;
}
