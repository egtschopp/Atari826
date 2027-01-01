/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_video.h"
#include "atari826_cpu816.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

static uint16_t ram[A826_RAM_WORDS];
static a826_video_scene scene;
static uint8_t capture[A826_WIDTH*A826_HEIGHT*3];
static unsigned rgb(unsigned r,unsigned g,unsigned b){return ((r>>3)<<10)|((g>>3)<<5)|(b>>3);}
static void pal(unsigned b,unsigned i,unsigned r,unsigned g,unsigned bl){scene.palette[b*16+i]=(uint16_t)rgb(r,g,bl);}
static const struct {char c;unsigned row[7];} font[]={
 {'A',{14,17,17,31,17,17,17}},{'B',{30,17,17,30,17,17,30}},
 {'R',{30,17,17,30,20,18,17}},{'I',{31,4,4,4,4,4,31}},
 {'N',{17,25,21,19,17,17,17}},{'O',{14,17,17,17,17,17,14}},
 {'W',{17,17,17,21,21,27,17}},{'T',{31,4,4,4,4,4,4}},
 {'F',{31,16,16,30,16,16,16}},{'S',{15,16,16,14,1,1,30}},
 {'L',{16,16,16,16,16,16,31}},{'G',{14,17,16,23,17,17,15}},
 {'H',{17,17,17,31,17,17,17}},{'8',{14,17,17,14,17,17,14}},
 {'2',{14,17,1,2,4,8,31}},{'6',{14,16,16,30,17,17,14}}
};
static bool lettering(const char *s,int x,int y,int scale){
    if(x<0||y<0||y>=7*scale)return false;
    unsigned k=(unsigned)(x/(6*scale)),col=(unsigned)(x/scale)%6;
    if(k>=strlen(s)||col==5)return false;
    for(unsigned i=0;i<sizeof font/sizeof *font;i++)
        if(font[i].c==s[k])return (font[i].row[y/scale]>>(4-col))&1;
    return false;
}
static unsigned bank(unsigned l,unsigned y){
    if(!l)return y<144?1+y/48:4;
    if(y<48)return 6;
    if(y<112)return 5;
    if(y<160)return 7;
    return 8;
}
static unsigned tile_pixel(unsigned l,int x,int y){
    if(!l){
        if(y>=144)return y%12==0?3:x%16==0?2:1;
        if((x%16)==(3+(x/16%4)*3)&&y%16==((x/16%4)*5+3)%16)return 3;
        return 1+(unsigned)(y%48/16==2);
    }
    if(y<32){
        if(lettering("RAINBOW",x-24,y-16,2))return 1+(unsigned)((x-24)/12)%6;
        return 0;
    }
    if(y<48)return lettering("ATARI 826",x-24,y-36,1)?7:0;
    if(y<112){
        int dx=x-244,dy=y-79;
        int rr=dx*dx+dy*dy;
        int ring=dx*dx+9*(dy+dx/5)*(dy+dx/5);
        if(ring>=1800&&ring<=2300&&(dy+dx/5>=0||rr>841))return 5;
        if(rr<=841){
            if(rr>=729)return 4;
            return 1+(unsigned)((dy+30)/7+((dx+30)/13))%3;
        }
        return 0;
    }
    if(y<160){
        int a=x%64,top=116+(a<32?a:64-a)/2;
        if(y>=top)return y<top+3?2:y<top+10?3:1;
        return 0;
    }
    return lettering("FIRST LIGHT",x-24,y-180,1)?1:0;
}
static unsigned sprite_pixel(unsigned id,unsigned x,unsigned y){
    if(y==0||y==15)return 0;
    int d=abs((int)x-7);
    if(y<8&&d<=(int)y/2)return d==0?3:1;
    if(y>=8&&y<12&&d<=6)return d<3?2:1;
    if(y>=12&&d<=2&&((x+y+id)&1))return 4;
    return 0;
}
static uint16_t packed(const uint8_t *p){return (uint16_t)((p[0]<<4)|p[1]|(p[2]<<12)|(p[3]<<8));}
static void make_scene(void){
    scene.atlas_tiles=12;scene.sprite_page=0xd000;
    scene.sprite[0]=(a826_video_sprite){136,112,0,10,false,false,true};
    scene.sprite[1]=(a826_video_sprite){148,116,1,11,true,false,true};
    scene.sprite[2]=(a826_video_sprite){292,78,2,12,false,true,true};
    scene.sprite[3]=(a826_video_sprite){-5,142,3,13,false,false,true};
    for(unsigned b=1;b<=3;b++){
        pal(b,1,8+8*b,8+8*b,32+16*b);pal(b,2,16+8*b,16+8*b,48+16*b);
        pal(b,3,184,216,248);
    }
    pal(4,1,16,16,40);pal(4,2,48,40,104);pal(4,3,64,48,128);
    pal(5,1,152,64,104);pal(5,2,216,112,112);pal(5,3,248,184,120);
    pal(5,4,112,48,104);pal(5,5,248,216,144);
    pal(6,1,248,80,112);pal(6,2,248,144,72);pal(6,3,248,224,96);
    pal(6,4,96,224,160);pal(6,5,80,192,248);pal(6,6,160,128,248);pal(6,7,208,224,248);
    pal(7,1,40,24,80);pal(7,2,160,88,176);pal(7,3,88,48,128);
    pal(8,1,176,224,232);
    for(unsigned b=10;b<14;b++){pal(b,1,128+24*(b-10),216-32*(b-10),232);pal(b,2,64,104,152);pal(b,3,248,248,232);pal(b,4,248,144,56);}
    for(unsigned l=0;l<2;l++)for(unsigned ty=0;ty<13;ty++){
        unsigned page=(l?0x9000:0x2000)+ty*1024;
        scene.layer_page[l][ty]=page;
        uint8_t tiles[12][256]={{0}};unsigned n=0;
        for(unsigned tx=0;tx<20;tx++){
            uint8_t t[256];for(unsigned y=0;y<16;y++)for(unsigned x=0;x<16;x++)
                t[y*16+x]=(uint8_t)tile_pixel(l,(int)(tx*16+x),(int)(ty*16+y));
            unsigned id=0;while(id<n&&memcmp(t,tiles[id],256))id++;
            if(id==n){if(n==12){fprintf(stderr,"atlas overflow layer=%u row=%u\n",l,ty);exit(1);}memcpy(tiles[n++],t,256);}
            ram[page+tx]=(uint16_t)((bank(l,ty*16)<<12)|id);
        }
        for(unsigned y=0;y<16;y++){
            uint32_t m,a;
            assert(a826_rainbow_layer(page,12,true,9,y,&m,&a));
            for(unsigned id=0;id<n;id++)for(unsigned w=0;w<4;w++)
                ram[a+id*4+w]=packed(&tiles[id][y*16+w*4]);
        }
    }
    for(unsigned id=0;id<4;id++)for(unsigned y=0;y<16;y++)for(unsigned w=0;w<4;w++){
        uint8_t p[4];uint32_t a;for(unsigned k=0;k<4;k++)p[k]=(uint8_t)sprite_pixel(id,w*4+k,y);
        assert(a826_rainbow_sprite(scene.sprite_page,4,id,y,w,&a));ram[a]=packed(p);
    }
    assert(a826_video_scene_valid(&scene));
}
static unsigned oracle(unsigned x,unsigned y){
    unsigned i=bank(0,y)*16+tile_pixel(0,(int)x,(int)y);
    unsigned raw=tile_pixel(1,(int)x,(int)y);
    if(raw)i=bank(1,y)*16+raw;
    for(unsigned k=0;k<4;k++){
        const a826_video_sprite *s=&scene.sprite[k];int sx=(int)x-s->x,sy=(int)y-s->y;
        if(sx>=0&&sx<16&&sy>=0&&sy<16){
            raw=sprite_pixel(s->id,(unsigned)(s->hflip?15-sx:sx),(unsigned)(s->vflip?15-sy:sy));
            if(raw)i=s->bank*16+raw;
        }
    }
    return i;
}
static void load_program(const char *path){
    FILE *f=fopen(path,"r");assert(f);unsigned b,n=0;
    while(fscanf(f,"%x",&b)==1){assert(b<256&&n<34);ram[0x7000+n/2]|=(uint16_t)(b<<((n%2)*8));n++;}
    assert(n==34);fclose(f);ram[0x10000]=0xdead;ram[0x10001]=0xbeef;
}
static unsigned expand(unsigned n){return (n<<3)|(n>>2);}
static void negative(void){
    a826_video v;a826_rainbow g;assert(a826_rainbow_init(&g,2,3));
    a826_video_init(&v);v.running=true;v.scan_y=0;v.frames=2;v.lines[0][0]=33;
    v.ready=true;v.ready_y=0;v.ready_frame=1; /* stale frame */
    a826_pixel p=a826_video_begin_edge(&v,&scene,&g);
    assert(p.valid&&p.index==0&&p.rgb555==0&&v.underruns==1&&v.discarded==1&&v.front==0&&v.lines[0][0]==33);
    v.scan_y=1;v.line_tick=0;g.bg.state=1;p=a826_video_begin_edge(&v,&scene,&g);
    assert(p.valid&&p.index==0&&v.skipped==1&&v.fetch_active&&v.front==0);
    assert(a826_video_nibble(0xcdab,0)==10&&a826_video_nibble(0xcdab,1)==11&&a826_video_nibble(0xcdab,2)==12&&a826_video_nibble(0xcdab,3)==13);
}
int main(int argc,char **argv){
    assert(argc==4);make_scene();negative();load_program(argv[1]);
    unsigned offset=(unsigned)strtoul(argv[2],NULL,10);
    a826_clock clk;assert(!a826_clock_init(&clk,A826_CLOCK_NOMINAL,offset*A826_TIME_PER_NS));
    a826_bus bus;a826_bus_init(&bus,ram);a826_cpu816 cpu;a826_cpu816_init(&cpu);
    a826_rainbow g;assert(a826_rainbow_init(&g,2,3));a826_video v;a826_video_init(&v);
    uint64_t post=A826_NO_DEADLINE,ticks=0,first=0,grants=0,retires=0,gfx_grants=0,refreshes=0,max_refresh=0,last[512]={0};
    unsigned max_grant=0,max_retire=0;bool seen=false,granted=false,started=false,stopping=false;
    for(;;){
        a826_event e;assert(!a826_clock_next(&clk,post,&e));a826_bus_advance(&bus,e.time);
        bool reset=e.time<200*A826_TIME_PER_NS;
        if(!started&&bus.dram.init_done){started=true;a826_cpu816_run(&cpu,true);v.running=true;}
        if(v.frames==3&&!stopping){stopping=true;v.running=false;a826_cpu816_run(&cpu,false);}
        if(stopping&&!cpu.active&&!cpu.pending&&!seen&&!bus.bridge.busy)break;
        assert(e.time<40*1000*A826_TIME_PER_US);
        a826_request req=a826_bridge_request(&bus.bridge,reset),gfx={0};
        a826_gfx_signals s={0};unsigned old_row=bus.dram.refresh_row;
        if(e.edges&A826_MEM_RISE){
            ticks++;
            a826_pixel p=a826_video_begin_edge(&v,&scene,&g);
            if(p.valid){
                unsigned expected=oracle(p.x,p.y);
                if(p.index!=expected||p.rgb555!=scene.palette[expected]){fprintf(stderr,"pixel mismatch f%u (%u,%u) got %u expected %u underruns=%"PRIu64" fetch=%u\n",p.frame,p.x,p.y,p.index,expected,v.underruns,v.fetch_ticks);return 1;}
                unsigned o=(p.y*320+p.x)*3;uint8_t colors[3]={(uint8_t)expand(p.rgb555>>10),(uint8_t)expand((p.rgb555>>5)&31),(uint8_t)expand(p.rgb555&31)};
                if(p.frame==1)memcpy(capture+o,colors,3);else assert(!memcmp(capture+o,colors,3));
            }
            s=a826_rainbow_eval(&g,&bus,reset,req,v.input);gfx=s.gfx;
            if(!reset){
                if(req.req&&!seen){seen=true;first=ticks;}
                if(s.bus.grant==1){assert(seen&&!granted);granted=true;grants++;unsigned d=(unsigned)(ticks-first);assert(d<=20);if(d>max_grant)max_grant=d;}
                if(s.bus.complete_now&&bus.dram.owner==1){assert(seen&&granted);seen=granted=false;retires++;unsigned d=(unsigned)(ticks-first);assert(d<=25);if(d>max_retire)max_retire=d;}
                if(seen)assert(ticks-first<=25);
                if(s.bus.grant==2)gfx_grants++;
                if(s.rsp.valid)assert(s.rsp.data==ram[s.rsp.addr]);
                if(s.peek_take)assert(s.peek_data==ram[s.peek_addr]);
            }
            a826_video_end_edge(&v,&scene,s);
        }
        bool stall=bus.bridge.rdy_low,oe=a826_bridge_oe(&bus.bridge,reset,true);uint8_t data=bus.bridge.cpu_d_out;
        a826_bus_step(&bus,e,reset,a826_cpu816_pins(&cpu),gfx);
        if(e.edges&A826_MEM_RISE){
            a826_rainbow_edge(&g,reset,v.input,s);
            if(bus.dram.refresh_row!=old_row&&bus.dram.init_done){
                if(last[old_row]&&e.time-last[old_row]>max_refresh)max_refresh=e.time-last[old_row];
                last[old_row]=e.time;refreshes++;
            }
        }
        if(e.edges&A826_CPU_RISE)a826_cpu816_rise(&cpu);
        if(e.edges&A826_CPU_FALL){a826_cpu816_fall(&cpu,stall,oe,data);if(cpu.pending)post=e.time+A826_TIME_PER_PS;}
        if(e.edges&A826_DEADLINE){a826_cpu816_commit(&cpu);post=A826_NO_DEADLINE;}
        assert(!g.error&&!g.bg.error&&!v.error&&!cpu.error&&!bus.dram.refresh_overrun);
    }
    assert(v.pixels==128000&&v.active_lines==400&&!v.underruns&&!v.skipped&&!v.discarded&&v.completed==401);
    assert(cpu.lifetime.loops&&cpu.lifetime.max_cycles<=12&&grants==retires&&retires==cpu.lifetime.reads+cpu.lifetime.writes);
    assert(ram[0x10000]==0x1234&&ram[0x10001]==0xb76e&&refreshes>=1024&&max_refresh<=8000*A826_TIME_PER_US);
    printf("PASS phase=%u ns frames=2 pixels=%"PRIu64" lines=%"PRIu64" underruns=%"PRIu64" max fetch=%u ticks historical-budget misses=%"PRIu64"\n",offset,v.pixels,v.active_lines,v.underruns,v.max_fetch_ticks,v.late_budget);
    printf("PASS background words=%"PRIu64" sprite words=%"PRIu64" transparent=%"PRIu64" clipped=%"PRIu64" graphics grants=%"PRIu64" (includes next-frame prefetch)\n",v.background_words,v.sprite_words,v.transparent_pixels,v.clipped_pixels,gfx_grants);
    printf("PASS CPU grants/retires=%"PRIu64"/%"PRIu64" max grant/retire/PHI2=%u/%u/%u loops=%"PRIu64" signatures=%04x/%04x refreshes=%"PRIu64" max row gap=%"PRIu64" ns\n",grants,retires,max_grant,max_retire,cpu.lifetime.max_cycles,cpu.lifetime.loops,ram[0x10000],ram[0x10001],refreshes,max_refresh/A826_TIME_PER_NS);
    FILE *f=fopen(argv[3],"wb");assert(f);fprintf(f,"P6\n320 200\n255\n");assert(fwrite(capture,1,sizeof capture,f)==sizeof capture);assert(!fclose(f));
}
