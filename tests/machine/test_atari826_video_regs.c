/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_video_regs.h"
#include <assert.h>
#include <stdio.h>

static void wr(a826_video_regs *r,unsigned addr,uint16_t v){
    a826_video_regs_write(r,addr,(uint8_t)v);a826_video_regs_write(r,addr+1,(uint8_t)(v>>8));
}
static void setup(a826_video_regs *r){
    wr(r,A826_VREG_BG0,16);wr(r,A826_VREG_BG1,72);wr(r,A826_VREG_ATLAS,12);wr(r,A826_VREG_SPR_PAGE,104);
}
static void command(a826_video_regs *r,unsigned v){wr(r,A826_VREG_COMMAND,(uint16_t)v);}
int main(void){
    a826_video v;a826_video_init(&v);v.running=v.blank=true;
    a826_rainbow g;assert(a826_rainbow_init(&g,2,3));
    a826_video_regs r;a826_video_regs_init(&r);
    assert(!r.enabled&&!r.pending&&!r.error);
    assert(!a826_video_io_select(0x000100)&&!a826_video_io_select(0x0800ff)&&a826_video_io_select(0x080100)&&a826_video_io_select(0x0803ff)&&!a826_video_io_select(0x080400)&&!a826_video_io_select(0x880100));
    assert(a826_video_regs_read(&r,&v,A826_VREG_ID)==0x52&&a826_video_regs_read(&r,&v,A826_VREG_ID+1)==0x42);
    /* Read-only and reserved writes do not alter state. */
    wr(&r,A826_VREG_ID,0xffff);assert(r.error&&r.rejected==2);
    command(&r,A826_VCMD_CLEAR_ERROR);assert(!r.error);
    command(&r,A826_VCMD_ENABLE);assert(r.error&&!r.pending); /* no config */
    command(&r,A826_VCMD_CLEAR_ERROR);setup(&r);
    wr(&r,A826_VREG_BG1,17);command(&r,A826_VCMD_ENABLE);assert(r.error&&!r.pending); /* overlap */
    command(&r,A826_VCMD_CLEAR_ERROR);wr(&r,A826_VREG_BG1,487);command(&r,A826_VCMD_ENABLE);assert(r.error&&!r.pending); /* end beyond 512 KiB */
    command(&r,A826_VCMD_CLEAR_ERROR);setup(&r);wr(&r,A826_VREG_SPR_PAGE,511);wr(&r,A826_VREG_PALETTE,1);
    command(&r,A826_VCMD_ENABLE);assert(r.error&&!r.pending); /* blank entry */
    command(&r,A826_VCMD_CLEAR_ERROR);wr(&r,A826_VREG_PALETTE,0);
    wr(&r,A826_VREG_PALETTE+2,0x8000);command(&r,A826_VCMD_ENABLE);assert(r.error&&!r.pending);
    command(&r,A826_VCMD_CLEAR_ERROR);wr(&r,A826_VREG_PALETTE+2,0x7fff);
    wr(&r,A826_VREG_SPRITES,0xfffb);wr(&r,A826_VREG_SPRITES+2,142);wr(&r,A826_VREG_SPRITES+4,0x8000);
    command(&r,A826_VCMD_ENABLE);assert(r.error&&!r.pending); /* reserved attr */
    command(&r,A826_VCMD_CLEAR_ERROR);wr(&r,A826_VREG_SPRITES+4,0x1da);
    assert(a826_video_regs_read(&r,&v,A826_VREG_PALETTE+2)==0xff&&a826_video_regs_read(&r,&v,A826_VREG_PALETTE+3)==0x7f);
    command(&r,A826_VCMD_ENABLE);assert(r.pending&&!r.enabled&&!r.error&&r.scene.sprite[0].x==-5&&r.scene.sprite[0].id==3&&r.scene.sprite[0].enable);
    /* Pending configuration locked; late submission waits to next leading blank. */
    wr(&r,A826_VREG_PALETTE+2,0x1234);assert(r.error&&r.scene.palette[1]==0x7fff);
    command(&r,A826_VCMD_CLEAR_ERROR);
    command(&r,A826_VCMD_ENABLE);assert(r.error&&r.pending);
    command(&r,A826_VCMD_CLEAR_ERROR);
    a826_video_regs_boundary(&r,&v,&g);assert(!r.enabled&&r.pending);
    v.scan_y=A826_HEIGHT;v.line_tick=1;a826_video_regs_boundary(&r,&v,&g);assert(!r.enabled&&r.pending);
    v.line_tick=0;v.fetch_active=true;a826_video_regs_boundary(&r,&v,&g);assert(!r.enabled&&r.pending);
    v.fetch_active=false;a826_video_regs_boundary(&r,&v,&g);assert(r.enabled&&!r.pending&&!v.blank&&r.enables==1);
    wr(&r,A826_VREG_BG0,20);assert(r.error&&r.bases[0]==16);
    command(&r,A826_VCMD_CLEAR_ERROR);
    command(&r,A826_VCMD_BLANK);assert(r.pending&&r.enabled);
    v.scan_y=100;a826_video_regs_boundary(&r,&v,&g);assert(r.enabled);
    v.scan_y=A826_HEIGHT;a826_video_regs_boundary(&r,&v,&g);assert(v.blank&&!r.enabled&&!r.pending&&r.blanks==1);
    wr(&r,A826_VREG_PALETTE+2,0x1234);assert(!r.error&&r.scene.palette[1]==0x1234);
    command(&r,A826_VCMD_ENABLE);assert(r.pending);v.scan_y=0;a826_video_regs_boundary(&r,&v,&g);assert(!r.enabled);v.scan_y=A826_HEIGHT;
    a826_video_regs_boundary(&r,&v,&g);assert(r.enabled&&r.enables==2);
    /* Reset clears bridge, palette and mode; no running raster reset implied. */
    a826_video_regs_step(&r,&v,(a826_event){0,A826_MEM_RISE},true,(a826_cpu_pins){0});
    assert(!r.enabled&&!r.pending&&!r.error&&!r.bridge.busy&&!r.scene.palette[1]);
    puts("PASS boot aperture: full address decode, little endian, invalid ranges/flags, palette validation, pending/live lock, blank/re-enable, reset");
}
