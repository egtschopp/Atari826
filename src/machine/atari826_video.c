/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_video.h"
#include <string.h>
enum { V_IDLE,V_INVALIDATE,V_LAUNCH0,V_BG0,V_LAUNCH1,V_BG1,V_SPRITES };
#define WORD_MASK 0x3ffffu
#define ROW_WORDS 80u /* 20 16x16 tile instances x four words */
unsigned a826_video_nibble(uint16_t word,unsigned p)
{
    static const unsigned shifts[4]={4,0,12,8};
    return (word>>shifts[p&3])&15;
}
void a826_video_init(a826_video *v)
{
    memset(v,0,sizeof *v);v->scan_y=A826_VTOTAL-1;
}
bool a826_video_scene_valid(const a826_video_scene *s)
{
    if(!s||!s->atlas_tiles||s->atlas_tiles>14)return false;
    unsigned first=448/(s->atlas_tiles*4);
    if(first>16)first=16;
    for(unsigned l=0;l<2;l++)for(unsigned y=0;y<A826_TILE_ROWS;y++){
        uint32_t m,a;
        if(!a826_rainbow_layer(s->layer_page[l][y],s->atlas_tiles,true,first,15,&m,&a))return false;
    }
    for(unsigned i=0;i<A826_VIDEO_SPRITES;i++){
        const a826_video_sprite *p=&s->sprite[i];uint32_t a;
        if(p->enable&&(p->bank>=16||p->x<-16||p->x>320||p->y<-16||p->y>200||
            !a826_rainbow_sprite(s->sprite_page,A826_VIDEO_SPRITES,p->id,15,3,&a)))return false;
    }
    for(unsigned i=0;i<256;i++)if(s->palette[i]>0x7fff)return false;
    return s->palette[0]==0;
}
static bool active_sprite(const a826_video_sprite *s,unsigned y)
{
    int row=(int)y-s->y;
    return s->enable&&row>=0&&row<16&&s->x<320&&s->x+16>0;
}
static unsigned sprite_count(const a826_video_scene *s,unsigned y)
{
    unsigned count=0;
    for(unsigned i=0;i<A826_VIDEO_SPRITES;i++)if(active_sprite(&s->sprite[i],y))count+=4;
    return count;
}
static const a826_video_sprite *sprite_at(const a826_video_scene *s,unsigned y,unsigned ordinal)
{
    for(unsigned i=0;i<A826_VIDEO_SPRITES;i++)if(active_sprite(&s->sprite[i],y)){
        if(ordinal<4)return &s->sprite[i];
        ordinal-=4;
    }
    return NULL;
}
static bool quiet(const a826_rainbow *g)
{
    return g->bg.state==0&&!g->cache.count&&!g->admission.valid;
}
static void start_fetch(a826_video *v,unsigned y)
{
    v->fetch_active=true;v->fetch_y=y;v->fetch_frame=v->frames+(y==0);v->phase=V_INVALIDATE;
    v->sprite_sent=v->sprite_done=v->art_words=v->fetch_ticks=0;
}
static void launch_layer(a826_video *v,const a826_video_scene *s,unsigned l)
{
    unsigned first=448/(s->atlas_tiles*4);
    if(first>16)first=16;
    uint32_t m,a;
    if(!a826_rainbow_layer(s->layer_page[l][v->fetch_y/16],s->atlas_tiles,true,first,
                          v->fetch_y%16,&m,&a)){v->error=true;return;}
    v->layer=l;v->art_words=0;
    v->input=(a826_gfx_input){.start=true,.layer=l!=0,.wide=true,.select_bg=true,
        .map_base=m,.row_base=a,.atlas_tiles=s->atlas_tiles,.tile_count=20,.last_word=3};
}
static void finish_fetch(a826_video *v)
{
    v->fetch_active=false;v->phase=V_IDLE;v->completed++;
    if(v->fetch_ticks>v->max_fetch_ticks)v->max_fetch_ticks=v->fetch_ticks;
    if(v->fetch_ticks>1143)v->late_budget++;
    /* A target whose scanout started already must NEVER be published. */
    unsigned next=(v->scan_y+1)%A826_VTOTAL;
    if(v->fetch_y==next&&v->fetch_frame==v->frames+(next==0)){v->ready=true;v->ready_y=v->fetch_y;v->ready_frame=v->fetch_frame;}
    else v->discarded++;
}
a826_pixel a826_video_begin_edge(a826_video *v,const a826_video_scene *s,const a826_rainbow *g)
{
    a826_pixel pixel={0};
    if(!v->running)return pixel;
    if(v->line_tick==0){
        /* Handoff uses state committed before this controller edge.
           Scanout never waits for the producer. */
        v->line_visible=v->scan_y<A826_HEIGHT;
        v->display_valid=!v->blank&&v->line_visible&&v->ready&&v->ready_y==v->scan_y&&v->ready_frame==v->frames;
        if(v->line_visible){
            v->active_lines++;
            if(v->display_valid){v->front^=1;v->ready=false;}
            else if(!v->blank)v->underruns++;
        }
        if(v->ready){v->discarded++;v->ready=false;}
        unsigned next=(v->scan_y+1)%A826_VTOTAL;
        if(!v->blank&&next<A826_HEIGHT){
            if(!v->fetch_active&&quiet(g))start_fetch(v,next);
            else v->skipped++;
        }
    }
    /* Retain context while the ledger drains. Only one line producer. */
    v->input.start=v->input.invalidate=v->input.invalidate_art=v->input.spr_valid=false;
    if(v->fetch_active){
        v->fetch_ticks++;
        if(v->phase==V_INVALIDATE){
            if(!quiet(g))v->error=true;
            v->input.select_bg=true;
            v->input.invalidate=v->fetch_y%16==0;
            v->input.invalidate_art=!v->input.invalidate;
            v->phase=V_LAUNCH0;
        }else if(v->phase==V_LAUNCH0){
            launch_layer(v,s,0);v->phase=V_BG0;
        }else if(v->phase==V_BG0&&g->bg.done){
            if(v->art_words!=ROW_WORDS||!quiet(g))v->error=true;
            launch_layer(v,s,1);v->phase=V_BG1;
        }else if(v->phase==V_BG1&&g->bg.done){
            if(v->art_words!=ROW_WORDS||!quiet(g))v->error=true;
            v->phase=V_SPRITES;v->input.select_bg=false;
        }
        if(v->phase==V_SPRITES){
            unsigned count=sprite_count(s,v->fetch_y);
            if(v->sprite_done==count&&v->sprite_sent==count&&quiet(g))finish_fetch(v);
            else if(v->sprite_sent<count){
                const a826_video_sprite *sp=sprite_at(s,v->fetch_y,v->sprite_sent);
                unsigned row=(unsigned)((int)v->fetch_y-sp->y);
                if(sp->vflip)row=15-row;
                if(!a826_rainbow_sprite(s->sprite_page,A826_VIDEO_SPRITES,sp->id,row,
                                       v->sprite_sent%4,&v->input.sprite_addr))v->error=true;
                v->input.spr_valid=true;
            }
        }
    }
    if(v->line_visible&&v->line_tick%A826_PIXEL_TICKS==0){
        unsigned x=v->line_tick/A826_PIXEL_TICKS;
        if(x<A826_WIDTH){
            uint8_t index=v->display_valid?v->lines[v->front][x]:0;
            pixel=(a826_pixel){true,x,v->scan_y,v->frames,index,v->blank?0:s->palette[index]};
            v->pixels++;
        }
    }
    return pixel;
}
void a826_video_end_edge(a826_video *v,const a826_video_scene *scene,a826_gfx_signals s)
{
    if(!v->running)return;
    unsigned back=v->front^1;
    if(v->fetch_active){
        if(s.art_valid){
            if(v->phase!=V_BG0&&v->phase!=V_BG1)v->error=true;
            unsigned x=s.art_pos*16+s.art_word*4;
            if(x!=v->art_words*4)v->error=true;
            v->art_words++;v->background_words++;
            if(x+3>=A826_WIDTH||s.art_bank>=16)v->error=true;
            else for(unsigned k=0;k<4;k++){
                unsigned raw=a826_video_nibble(s.rsp.data,k);
                if(v->layer==0||raw)v->lines[back][x+k]=(uint8_t)(s.art_bank*16+raw);
                else v->transparent_pixels++;
            }
        }
        if(v->phase==V_SPRITES){
            if(v->input.spr_valid&&s.req_ready)v->sprite_sent++;
            if(s.rsp.valid){
                const a826_video_sprite *sp=sprite_at(scene,v->fetch_y,v->sprite_done);
                if(!sp||!s.rsp.art||v->sprite_done>=v->sprite_sent)v->error=true;
                else {
                    unsigned word=v->sprite_done%4;
                    for(unsigned k=0;k<4;k++){
                        unsigned col=word*4+k,raw=a826_video_nibble(s.rsp.data,k);
                        int x=sp->x+(int)(sp->hflip?15-col:col);
                        if(x<0||x>=320)v->clipped_pixels++;
                        else if(raw)v->lines[back][x]=(uint8_t)(sp->bank*16+raw);
                        else v->transparent_pixels++;
                    }
                    v->sprite_done++;v->sprite_words++;
                }
            }
        }
    }
    if(++v->line_tick==A826_LINE_TICKS){
        v->line_tick=0;
        if(++v->scan_y==A826_VTOTAL){v->scan_y=0;v->frames++;}
    }
}
