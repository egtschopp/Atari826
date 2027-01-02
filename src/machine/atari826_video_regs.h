/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef ATARI826_VIDEO_REGS_H
#define ATARI826_VIDEO_REGS_H
#include "atari826_video.h"
#define A826_VIDEO_IO_BASE UINT32_C(0x080000)
#define A826_VIDEO_IO_FIRST UINT32_C(0x080100)
#define A826_VIDEO_IO_END UINT32_C(0x080400)
/* Trial boot aperture: not the AGL-09B 64-byte command ABI. */
enum { A826_VREG_ID=0x100,A826_VREG_VERSION=0x102,A826_VREG_STATUS=0x104,
       A826_VREG_COMMAND=0x106,A826_VREG_BG0=0x108,A826_VREG_BG1=0x10a,
       A826_VREG_ATLAS=0x10c,A826_VREG_SPR_PAGE=0x10e,
       A826_VREG_SPRITES=0x110,A826_VREG_POSITION_CAP=0x128,A826_VREG_IRQ_MASK=0x12a,
       A826_VREG_IRQ_PENDING=0x12c,A826_VREG_IRQ_CAP=0x12e,A826_VREG_JOYSTICK=0x130,A826_VREG_JOYSTICK_CAP=0x132,A826_VREG_PALETTE=0x200 };
enum { A826_VSTAT_PENDING=1,A826_VSTAT_ENABLED=2,A826_VSTAT_VBLANK=4,A826_VSTAT_ERROR=16 };
enum { A826_VCMD_ENABLE=1,A826_VCMD_BLANK=2,A826_VCMD_CLEAR_ERROR=3,A826_VCMD_POSITION=4 };
/* Host pressed-state bits; guest presents active-low contacts. */
enum { A826_JOY_UP=1,A826_JOY_DOWN=2,A826_JOY_LEFT=4,A826_JOY_RIGHT=8,A826_JOY_FIRE=16,A826_JOY_MASK=31 };
typedef struct {
    a826_video_scene scene; /* active scene, only positions latch at VBLANK */
    uint16_t bases[2],atlas,sprite_page,sprite[4][3]; /* page numbers, x/y/attr */
    uint16_t position_dirty; /* four byte-completion bits per sprite */
    bool pending,position_pending,enable_request,enabled,error;
    uint8_t joystick_sample; /* pressed-state latch at leading VBLANK */
    bool irq_mask,irq_pending; /* one sticky VBLANK source */
    uint64_t writes,reads,enables,blanks,rejected,position_commits,irq_events,irq_acks;
    a826_bridge bridge; /* one byte, same CDC handshake as qualified DRAM path */
} a826_video_regs;
static inline bool a826_video_io_select(uint32_t addr)
{return addr>=A826_VIDEO_IO_FIRST&&addr<A826_VIDEO_IO_END;}
/* Logical assertion of active-low IRQB. */
static inline bool a826_video_irq_asserted(const a826_video_regs *r)
{return r->irq_mask&&r->irq_pending;}
void a826_video_regs_init(a826_video_regs *r);
uint8_t a826_video_regs_read(const a826_video_regs *r,const a826_video *v,unsigned addr);
void a826_video_regs_write(a826_video_regs *r,unsigned addr,uint8_t byte);
/* Before raster begin at a controller rise; only activates at leading blank. */
void a826_video_regs_boundary(a826_video_regs *r,a826_video *v,const a826_rainbow *g);
/* At an event batch, after sampling old IO OE/RDY/data. No DRAM request. */
void a826_video_regs_step(a826_video_regs *r,const a826_video *v,a826_event ev,bool reset,a826_cpu_pins pins);
#endif
