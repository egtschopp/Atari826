/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef FIRST_LIGHT_SCENE_H
#define FIRST_LIGHT_SCENE_H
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
#ifdef CSI13_HUD
/* Original 5x7 glyphs, doubled into existing 16x16 INDEX4 artwork slots. */
static const unsigned hud_font[12][7]={
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
 {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
 {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
 {14,17,17,15,1,1,14},{0,0,0,0,0,0,0},{16,16,16,16,16,16,31}
};
static unsigned hud_score=0,hud_lives=3;
#ifdef CSI15_HISCORE
static unsigned hud_high_score=0;
#endif
static unsigned hud_tile(unsigned tx){
    switch(tx){case 1:return hud_score/1000;case 2:return hud_score/100%10;
    case 3:return hud_score/10%10;case 4:return hud_score%10;
    case 7:return 11;case 8:return hud_lives;
#ifdef CSI15_HISCORE
    case 14:return hud_high_score/1000;case 15:return hud_high_score/100%10;
    case 16:return hud_high_score/10%10;case 17:return hud_high_score%10;
#endif
    default:return 10;}
}
static unsigned hud_pixel(unsigned id,unsigned x,unsigned y){
    if(x<3||x>=13||y<1||y>=15)return 0;
    return (hud_font[id][(y-1)/2]>>(4-(x-3)/2))&1 ? 7 : 0;
}
#endif
#ifdef CSI14_RESTART
static bool game_over=false;
#ifdef CSI16_TITLE
static bool title_screen=false;
static const unsigned title_tiles[20]={0,0,0,0,0,8,7,4,9,9,0,10,11,7,4,0,0,0,0,0};
#define MESSAGE_GLYPHS 12
#else
#define MESSAGE_GLYPHS 8
#endif
static const unsigned over_font[MESSAGE_GLYPHS][7]={
 {0,0,0,0,0,0,0},{14,17,16,23,17,17,15},{14,17,17,31,17,17,17},
 {17,27,21,21,17,17,17},{31,16,16,30,16,16,31},{14,17,17,17,17,17,14},
 {17,17,17,17,17,10,4},{30,17,17,30,20,18,17}
#ifdef CSI16_TITLE
 ,{30,17,17,30,16,16,16},{15,16,16,14,1,1,30},
 {31,16,16,30,16,16,16},{31,4,4,4,4,4,31}
#endif
};
static const unsigned over_tiles[20]={0,0,0,0,0,1,2,3,4,0,5,6,4,7,0,0,0,0,0,0};
static unsigned over_pixel(unsigned id,unsigned x,unsigned y){
    if(x<3||x>=13||y<1||y>=15)return 0;
    return (over_font[id][(y-1)/2]>>(4-(x-3)/2))&1 ? 1 : 0;
}
#endif
static unsigned tile_pixel(unsigned l,int x,int y){
    if(!l){
        if(y>=144)return y%12==0?3:x%16==0?2:1;
        if((x%16)==(3+(x/16%4)*3)&&y%16==((x/16%4)*5+3)%16)return 3;
        return 1+(unsigned)(y%48/16==2);
    }
#ifdef CSI13_HUD
    if(y<16)return hud_pixel(hud_tile((unsigned)x/16),(unsigned)x%16,(unsigned)y);
#endif
    if(y<32){
        if(lettering("RAINBOW",x-24,y-16,2))return 1+(unsigned)((x-24)/12)%6;
#ifdef CSI15_HISCORE
        if(lettering("HI",x-224,y-20,1))return 7;
#endif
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
#ifdef CSI14_RESTART
#ifdef CSI16_TITLE
    if(y<176&&title_screen)return over_pixel(title_tiles[(unsigned)x/16],(unsigned)x%16,(unsigned)y%16);
#endif
    if(y<176)return game_over?over_pixel(over_tiles[(unsigned)x/16],(unsigned)x%16,(unsigned)y%16):0;
#endif
    return lettering("FIRST LIGHT",x-24,y-180,1)?1:0;
}
static unsigned sprite_pixel(unsigned id,unsigned x,unsigned y){
#ifdef CSI11_PROJECTILE
    if(id==1)return (x==7||x==8)&&y>=2&&y<=13?(y<5?3:4):0;
#endif
#ifdef CSI12_ENEMIES
    if(id>=2){
        if(y>=3&&y<=12&&x>=2&&x<=13){
            if(y==3||y==12||x==2||x==13)return 3;
            if(y>=6&&y<=9&&(x==5||x==10))return 4;
            return 1+(id&1);
        }
        return 0;
    }
#endif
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
#ifdef CSI11_PROJECTILE
    scene.sprite[1]=(a826_video_sprite){136,-16,1,11,false,false,true};
#endif
    scene.sprite[2]=(a826_video_sprite){292,78,2,12,false,true,true};
    scene.sprite[3]=(a826_video_sprite){-5,142,3,13,false,false,true};
#ifdef CSI12_ENEMIES
    scene.sprite[2]=(a826_video_sprite){96,52,2,12,false,false,true};
    scene.sprite[3]=(a826_video_sprite){124,88,3,13,false,false,true};
#endif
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
#ifdef CSI13_HUD
        if(l==1&&ty==0){
            for(unsigned tx=0;tx<20;tx++)ram[page+tx]=(uint16_t)(0x6000|hud_tile(tx));
            for(unsigned y=0;y<16;y++){
                uint32_t m,a;assert(a826_rainbow_layer(page,12,true,9,y,&m,&a));
                for(unsigned id=0;id<12;id++)for(unsigned w=0;w<4;w++){
                    uint8_t p[4];for(unsigned k=0;k<4;k++)p[k]=(uint8_t)hud_pixel(id,w*4+k,y);
                    ram[a+id*4+w]=packed(p);
                }
            }
            continue;
        }
#endif
#ifdef CSI14_RESTART
        if(l==1&&ty==10){
            for(unsigned tx=0;tx<20;tx++)ram[page+tx]=0x8000;
            for(unsigned y=0;y<16;y++){
                uint32_t m,a;assert(a826_rainbow_layer(page,12,true,9,y,&m,&a));
                for(unsigned id=0;id<MESSAGE_GLYPHS;id++)for(unsigned w=0;w<4;w++){
                    uint8_t p[4];for(unsigned k=0;k<4;k++)p[k]=(uint8_t)over_pixel(id,w*4+k,y);
                    ram[a+id*4+w]=packed(p);
                }
            }
            continue;
        }
#endif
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
#endif
