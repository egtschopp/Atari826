/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_video_regs.h"
#include <string.h>

static uint16_t getbyte(uint16_t old,unsigned addr,uint8_t byte)
{return addr&1?(uint16_t)((old&255u)|((uint16_t)byte<<8)):(uint16_t)((old&0xff00u)|byte);}
static int signed16(uint16_t x){return x<0x8000u?(int)x:(int)x-65536;}
static void reject(a826_video_regs *r){r->error=true;r->rejected++;}
void a826_video_regs_init(a826_video_regs *r){memset(r,0,sizeof *r);}
static uint16_t status(const a826_video_regs *r,const a826_video *v)
{
    return (uint16_t)((r->pending?A826_VSTAT_PENDING:0)|(r->enabled?A826_VSTAT_ENABLED:0)|
        (v->scan_y>=A826_HEIGHT?A826_VSTAT_VBLANK:0)|(r->error?A826_VSTAT_ERROR:0));
}
uint8_t a826_video_regs_read(const a826_video_regs *r,const a826_video *v,unsigned addr)
{
    uint16_t val=0;unsigned a=addr&~1u;
    switch(a){
    case A826_VREG_ID:val=0x4252;break; /* "RB", boot-only interface */
    case A826_VREG_VERSION:val=1;break;
    case A826_VREG_IRQ_MASK:val=r->irq_mask;break;
    case A826_VREG_IRQ_PENDING:val=r->irq_pending;break;
    case A826_VREG_IRQ_CAP:val=1;break;
    case A826_VREG_JOYSTICK:val=(uint16_t)(A826_JOY_MASK^r->joystick_sample);break;
    case A826_VREG_JOYSTICK_CAP:val=1;break;
    case A826_VREG_POSITION_CAP:val=1;break; /* additive CSI-07 position extension */
    case A826_VREG_STATUS:val=status(r,v);break;
    case A826_VREG_BG0:case A826_VREG_BG1:val=r->bases[(a-A826_VREG_BG0)/2];break;
    case A826_VREG_ATLAS:val=r->atlas;break;
    case A826_VREG_SPR_PAGE:val=r->sprite_page;break;
    default:
        if(a>=A826_VREG_SPRITES&&a<A826_VREG_SPRITES+24){
            unsigned i=(a-A826_VREG_SPRITES)/2;val=r->sprite[i/3][i%3];
        }else if(a>=A826_VREG_PALETTE&&a<0x400)val=r->scene.palette[(a-A826_VREG_PALETTE)/2];
        break;
    }
    return (uint8_t)(val>>(addr&1?8:0));
}
static bool build(a826_video_regs *r)
{
    /* Fixed contiguous two-page allocation per tile row, in 512-word units.
       Validate full reserved spans before multiplying or exposing descriptors. */
    if(r->atlas<1||r->atlas>14||r->bases[0]>486||r->bases[1]>486||r->sprite_page>511)return false;
    unsigned lo=r->bases[0],hi=r->bases[1],sp=r->sprite_page;
    if((lo<hi+26&&hi<lo+26)||(sp>=lo&&sp<lo+26)||(sp>=hi&&sp<hi+26))return false;
    r->scene.atlas_tiles=r->atlas;r->scene.sprite_page=sp*512u;
    for(unsigned l=0;l<2;l++)for(unsigned y=0;y<A826_TILE_ROWS;y++)
        r->scene.layer_page[l][y]=(r->bases[l]+2*y)*512u;
    for(unsigned i=0;i<4;i++){
        uint16_t attr=r->sprite[i][2];
        if(attr&0xfe00u)return false;
        r->scene.sprite[i]=(a826_video_sprite){
          signed16(r->sprite[i][0]),signed16(r->sprite[i][1]),(attr>>6)&3u,attr&15u,
          (attr&16u)!=0,(attr&32u)!=0,(attr&256u)!=0};
    }
    return a826_video_scene_valid(&r->scene);
}
static bool positions_valid(const a826_video_regs *r)
{
    if(!r->position_dirty)return false;
    for(unsigned i=0;i<4;i++){
        unsigned mask=(r->position_dirty>>(i*4))&15u;
        int x=signed16(r->sprite[i][0]),y=signed16(r->sprite[i][1]);
        if(mask&&(mask!=15u||x<-16||x>320||y<-16||y>200))return false;
    }
    return true;
}
void a826_video_regs_write(a826_video_regs *r,unsigned addr,uint8_t byte)
{
    if(addr>=A826_VREG_JOYSTICK&&addr<A826_VREG_JOYSTICK_CAP+2){reject(r);return;}
    if(addr==A826_VREG_IRQ_MASK||addr==A826_VREG_IRQ_PENDING){
        if(byte>1){reject(r);return;}
        if(addr==A826_VREG_IRQ_MASK)r->irq_mask=byte!=0;
        else if(byte&&r->irq_pending){r->irq_pending=false;r->irq_acks++;}
        return;
    }
    if((addr==A826_VREG_IRQ_MASK+1||addr==A826_VREG_IRQ_PENDING+1)&&byte==0)return;
    if(addr==A826_VREG_COMMAND+1&&byte==0)return; /* native 16-bit STA padding */
    if(addr==A826_VREG_COMMAND){
        if(byte==A826_VCMD_CLEAR_ERROR){r->error=false;return;}
        if(r->pending){reject(r);return;}
        if(byte==A826_VCMD_POSITION&&r->enabled){
            if(!positions_valid(r)){reject(r);return;}
            r->pending=true;r->position_pending=true;return;
        }
        if(byte==A826_VCMD_ENABLE&&!r->enabled){
            if(!build(r)){reject(r);return;}
            r->pending=true;r->enable_request=true;return;
        }
        if(byte==A826_VCMD_BLANK&&r->enabled){r->pending=true;r->enable_request=false;return;}
        reject(r);return;
    }
    if(r->pending){reject(r);return;}
    if(r->enabled){
        /* Position-only staging during active or blank scan. Neither the
           live scene nor sprite attributes can change until a valid commit. */
        if(addr>=A826_VREG_SPRITES&&addr<A826_VREG_SPRITES+24){
            unsigned i=(addr-A826_VREG_SPRITES)/6,b=(addr-A826_VREG_SPRITES)%6;
            if(b<4){
                r->sprite[i][b/2]=getbyte(r->sprite[i][b/2],addr,byte);
                r->position_dirty|=(uint16_t)(1u<<(i*4+b));
                return;
            }
        }
        reject(r);return;
    }
    unsigned a=addr&~1u;uint16_t *p=NULL;
    switch(a){
    case A826_VREG_BG0:case A826_VREG_BG1:p=&r->bases[(a-A826_VREG_BG0)/2];break;
    case A826_VREG_ATLAS:p=&r->atlas;break;
    case A826_VREG_SPR_PAGE:p=&r->sprite_page;break;
    default:
        if(a>=A826_VREG_SPRITES&&a<A826_VREG_SPRITES+24){unsigned i=(a-A826_VREG_SPRITES)/2;p=&r->sprite[i/3][i%3];}
        else if(a>=A826_VREG_PALETTE&&a<0x400)p=&r->scene.palette[(a-A826_VREG_PALETTE)/2];
        break;
    }
    if(!p){reject(r);return;}
    *p=getbyte(*p,addr,byte);
}
void a826_video_regs_boundary(a826_video_regs *r,a826_video *v,const a826_rainbow *g)
{
    if(!v->running||v->line_tick||v->scan_y!=A826_HEIGHT)return;
    r->irq_pending=true;r->irq_events++;
    if(!r->pending)return;
    /* Never replace a live producer. Defer to the next leading blank on a
       pathological late drain; normal qualified scene is already quiet. */
    if(v->fetch_active||g->bg.state||g->cache.count||g->admission.valid)return;
    r->pending=false;
    if(r->position_pending){
        for(unsigned i=0;i<4;i++)if((r->position_dirty>>(i*4))&15u){
            r->scene.sprite[i].x=signed16(r->sprite[i][0]);
            r->scene.sprite[i].y=signed16(r->sprite[i][1]);
        }
        r->position_pending=false;r->position_dirty=0;r->position_commits++;
        v->ready=false;
        return;
    }
    r->enabled=r->enable_request;
    /* A blank command cancels any unsent partial position staging. */
    if(!r->enabled&&r->position_dirty){
        for(unsigned i=0;i<4;i++){
            r->sprite[i][0]=(uint16_t)r->scene.sprite[i].x;
            r->sprite[i][1]=(uint16_t)r->scene.sprite[i].y;
        }
        r->position_dirty=0;
    }
    v->blank=!r->enabled;v->ready=false;
    if(r->enabled)r->enables++;else r->blanks++;
}
void a826_video_regs_step(a826_video_regs *r,const a826_video *v,a826_event ev,bool reset,a826_cpu_pins pins)
{
    if(reset){a826_video_regs_init(r);return;}
    /* Full 24-bit address decode on the rising PHI2 bank phase only.
       Reuse qualified bridge handshake, with its local address as IO offset.
       The DRAM bridge still sees unmodified select_ram and never IO. */
    uint32_t full=((uint32_t)pins.d<<16)|pins.a;
    pins.select_ram=a826_video_io_select(full);
    a826_bridge old=r->bridge;
    a826_request req=a826_bridge_request(&old,false);
    bool grant=(ev.edges&A826_MEM_RISE)&&req.req;
    bool retire=(ev.edges&A826_MEM_RISE)&&old.inflight;
    uint16_t data=0;
    if(retire){
        unsigned a=old.byte_addr; /* bank 08 masks to 0 in bridge */
        if(old.saved_write){a826_video_regs_write(r,a,old.saved_data);r->writes++;}
        else {data=(uint16_t)a826_video_regs_read(r,v,a)<<(a&1?8:0);r->reads++;}
    }
    /* Boundary is evaluated before retirement. A new VBLANK wins over
       a coincident W1C, preserving the new event. */
    if((ev.edges&A826_MEM_RISE)&&v->running&&!v->line_tick&&v->scan_y==A826_HEIGHT)
        r->irq_pending=true;
    r->bridge=a826_bridge_next(old,ev.edges,false,pins,grant,retire,data);
}
