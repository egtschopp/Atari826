/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_video_regs.h"
#include <assert.h>
#include <stdio.h>
static void wr(a826_video_regs *r,unsigned a,uint16_t v){
    a826_video_regs_write(r,a,(uint8_t)v);a826_video_regs_write(r,a+1,(uint8_t)(v>>8));
}
static void cmd(a826_video_regs *r,unsigned c){wr(r,A826_VREG_COMMAND,(uint16_t)c);}
static void edge(a826_video_regs *r,a826_video *v,a826_rainbow *g,unsigned y,unsigned tick){
    v->scan_y=y;v->line_tick=tick;a826_video_regs_boundary(r,v,g);
}
static void pose(a826_video_regs *r,unsigned id,int x,int y){
    wr(r,A826_VREG_SPRITES+6*id,(uint16_t)x);
    wr(r,A826_VREG_SPRITES+6*id+2,(uint16_t)y);
}
static void active(const a826_video_regs *r,unsigned id,int x,int y){
    assert(r->scene.sprite[id].x==x&&r->scene.sprite[id].y==y);
}
int main(void){
    a826_video_regs r;a826_video_regs_init(&r);
    a826_video v;a826_video_init(&v);v.running=v.blank=true;
    a826_rainbow g;assert(a826_rainbow_init(&g,2,3));
    assert(a826_video_regs_read(&r,&v,A826_VREG_POSITION_CAP)==1);
    cmd(&r,A826_VCMD_POSITION);assert(r.error&&!r.pending);cmd(&r,A826_VCMD_CLEAR_ERROR);
    wr(&r,A826_VREG_BG0,16);wr(&r,A826_VREG_BG1,72);
    wr(&r,A826_VREG_ATLAS,12);wr(&r,A826_VREG_SPR_PAGE,104);
    pose(&r,0,136,112);wr(&r,A826_VREG_SPRITES+4,0x10a);
    pose(&r,1,148,116);wr(&r,A826_VREG_SPRITES+10,0x15b);
    cmd(&r,A826_VCMD_ENABLE);edge(&r,&v,&g,A826_HEIGHT,0);
    assert(r.enabled&&!r.pending&&!r.error&&!v.blank);
    edge(&r,&v,&g,50,123);
    /* Incomplete first word, then complete X but not Y: neither can submit. */
    a826_video_regs_write(&r,A826_VREG_SPRITES,0x34);
    assert(r.position_dirty==1);active(&r,0,136,112);
    cmd(&r,A826_VCMD_POSITION);assert(r.error&&!r.pending);cmd(&r,A826_VCMD_CLEAR_ERROR);
    a826_video_regs_write(&r,A826_VREG_SPRITES+1,0);
    cmd(&r,A826_VCMD_POSITION);assert(r.error&&!r.pending);cmd(&r,A826_VCMD_CLEAR_ERROR);
    wr(&r,A826_VREG_SPRITES+2,201);
    cmd(&r,A826_VCMD_POSITION);assert(r.error&&!r.pending);cmd(&r,A826_VCMD_CLEAR_ERROR);
    wr(&r,A826_VREG_SPRITES+2,64);pose(&r,1,-16,200);
    assert(r.position_dirty==0xff&&a826_video_regs_read(&r,&v,A826_VREG_SPRITES)==0x34);
    cmd(&r,A826_VCMD_POSITION);assert(r.pending&&r.position_pending);
    active(&r,0,136,112);active(&r,1,148,116);
    pose(&r,0,90,90);assert(r.error&&r.sprite[0][0]==52&&r.sprite[0][1]==64);
    cmd(&r,A826_VCMD_BLANK);assert(r.pending&&r.position_pending&&r.error);cmd(&r,A826_VCMD_CLEAR_ERROR);
    /* Can't publish during active scan, late VBLANK, or with live fetch. */
    edge(&r,&v,&g,199,0);edge(&r,&v,&g,200,1);
    assert(r.position_commits==0&&r.pending);
    v.fetch_active=true;edge(&r,&v,&g,200,0);assert(r.pending);v.fetch_active=false;
    g.cache.count=1;edge(&r,&v,&g,200,0);assert(r.pending);g.cache.count=0;
    edge(&r,&v,&g,200,0);
    assert(r.enabled&&!v.blank&&!r.pending&&!r.position_pending&&!r.position_dirty&&r.position_commits==1);
    active(&r,0,52,64);active(&r,1,-16,200);
    assert(r.scene.sprite[0].id==0&&r.scene.sprite[0].bank==10&&r.scene.sprite[1].id==1&&r.scene.sprite[1].hflip);
    wr(&r,A826_VREG_SPRITES+4,0);assert(r.error&&r.sprite[0][2]==0x10a);cmd(&r,A826_VCMD_CLEAR_ERROR);
    wr(&r,A826_VREG_PALETTE+2,0x1234);assert(r.error&&!r.scene.palette[1]);cmd(&r,A826_VCMD_CLEAR_ERROR);
    cmd(&r,A826_VCMD_POSITION);assert(r.error&&!r.pending);cmd(&r,A826_VCMD_CLEAR_ERROR);
    /* Submit retires on the exact leading-blank edge, AFTER boundary sampling.
       Construct the retiring local byte request (backend already granted). */
    pose(&r,0,320,-16);edge(&r,&v,&g,200,0);
    r.bridge.inflight=true;r.bridge.saved_write=true;r.bridge.saved_data=A826_VCMD_POSITION;
    r.bridge.byte_addr=A826_VREG_COMMAND;
    a826_video_regs_step(&r,&v,(a826_event){0,A826_MEM_RISE},false,(a826_cpu_pins){0});
    assert(r.pending&&r.position_commits==1);active(&r,0,52,64);
    edge(&r,&v,&g,200,1);assert(r.pending);edge(&r,&v,&g,0,0);assert(r.pending);
    edge(&r,&v,&g,200,0);active(&r,0,320,-16);assert(r.position_commits==2&&!r.pending);
    /* Blank cancels unsent partial positions, restores staging to live pose. */
    a826_video_regs_write(&r,A826_VREG_SPRITES,0);
    cmd(&r,A826_VCMD_BLANK);assert(r.pending);edge(&r,&v,&g,200,1);
    edge(&r,&v,&g,200,0);assert(v.blank&&!r.enabled&&!r.pending&&!r.position_dirty&&r.sprite[0][0]==320);
    cmd(&r,A826_VCMD_ENABLE);edge(&r,&v,&g,200,0);active(&r,0,320,-16);
    a826_video_regs_step(&r,&v,(a826_event){0,A826_MEM_RISE},true,(a826_cpu_pins){0});
    assert(!r.pending&&!r.position_pending&&!r.position_dirty&&!r.position_commits);
    puts("PASS position extension: byte completeness, atomic multi-sprite commit, range and lock checks, busy/late/same-edge defer, blank cancellation, reset");
}
