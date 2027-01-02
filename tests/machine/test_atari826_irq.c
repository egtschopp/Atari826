/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_cpu816.h"
#include "atari826_video_regs.h"
#include <assert.h>
#include <stdio.h>
static void wr(a826_video_regs *r,unsigned a,uint16_t v){
    a826_video_regs_write(r,a,(uint8_t)v);a826_video_regs_write(r,a+1,(uint8_t)(v>>8));
}
static void device(void){
    a826_video_regs r;a826_video_regs_init(&r);a826_video v;a826_video_init(&v);
    a826_rainbow g;assert(a826_rainbow_init(&g,2,3));v.running=true;v.blank=true;
    assert(!a826_video_irq_asserted(&r)&&!r.irq_pending);
    v.scan_y=200;v.line_tick=0;a826_video_regs_boundary(&r,&v,&g);
    assert(r.irq_pending&&!a826_video_irq_asserted(&r)&&r.irq_events==1);
    v.line_tick=1;a826_video_regs_boundary(&r,&v,&g);assert(r.irq_events==1);
    wr(&r,A826_VREG_IRQ_MASK,1);assert(a826_video_irq_asserted(&r));
    wr(&r,A826_VREG_IRQ_MASK,0);assert(r.irq_pending&&!a826_video_irq_asserted(&r));
    v.line_tick=0;a826_video_regs_boundary(&r,&v,&g);assert(r.irq_events==2&&r.irq_pending);
    wr(&r,A826_VREG_IRQ_MASK,1);wr(&r,A826_VREG_IRQ_PENDING,0);
    assert(a826_video_irq_asserted(&r));
    wr(&r,A826_VREG_IRQ_PENDING,1);assert(!a826_video_irq_asserted(&r)&&r.irq_acks==1);
    /* IRQ event independent of display enable, scene pending and busy fetch. */
    v.fetch_active=true;r.pending=true;a826_video_regs_boundary(&r,&v,&g);
    assert(r.irq_events==3&&a826_video_irq_asserted(&r)&&r.pending);
    /* Retiring W1C on the same edge cannot erase a fresh event. */
    r.bridge.inflight=true;r.bridge.saved_write=true;r.bridge.saved_data=1;r.bridge.byte_addr=A826_VREG_IRQ_PENDING;
    a826_video_regs_step(&r,&v,(a826_event){0,A826_MEM_RISE},false,(a826_cpu_pins){0});
    assert(a826_video_irq_asserted(&r)&&r.irq_acks==2);
    v.line_tick=1;wr(&r,A826_VREG_IRQ_PENDING,1);assert(!a826_video_irq_asserted(&r)&&r.irq_acks==3);
    wr(&r,A826_VREG_IRQ_MASK,2);assert(r.error&&r.irq_mask);
    a826_video_regs_step(&r,&v,(a826_event){0,A826_MEM_RISE},true,(a826_cpu_pins){0});
    assert(!r.irq_pending&&!r.irq_mask&&!r.irq_events&&!r.irq_acks&&!a826_video_irq_asserted(&r));
}
static void cycle(a826_cpu816 *c,a826_cpu_kind kind,uint32_t addr,uint8_t val,bool irq,bool stall){
    assert(c->active&&c->kind==kind);
    if(kind!=A826_CPU_INTERNAL)assert(c->address==addr);
    a826_cpu_pins pins=a826_cpu816_pins(c);
    if(kind==A826_CPU_DUMMY)assert(pins.vda&&pins.vpa&&pins.rwb&&pins.select_ram);
    if(kind==A826_CPU_WRITE)assert(!pins.rwb&&pins.select_ram);
    a826_cpu816_rise(c);
    if(kind==A826_CPU_WRITE)assert(a826_cpu816_pins(c).d==val);
    a826_cpu816_irq_sample(c,irq);
    a826_cpu816_fall(c,stall,!stall&&kind!=A826_CPU_WRITE&&kind!=A826_CPU_INTERNAL,val);
    assert(!c->error);a826_cpu816_commit(c);assert(!c->error);
}
static void op(a826_cpu816 *c,uint8_t v,bool irq){cycle(c,A826_CPU_OPCODE,((uint32_t)c->pbr<<16)|c->pc,v,irq,false);}
static void operand(a826_cpu816 *c,uint8_t v,bool irq){cycle(c,A826_CPU_OPERAND,((uint32_t)c->pbr<<16)|c->pc,v,irq,false);}
static void idle(a826_cpu816 *c,bool irq){cycle(c,A826_CPU_INTERNAL,0,0,irq,false);}
static void write(a826_cpu816 *c,unsigned a,unsigned v,bool irq){cycle(c,A826_CPU_WRITE,a,(uint8_t)v,irq,false);}
static void read(a826_cpu816 *c,unsigned a,unsigned v,bool irq){cycle(c,A826_CPU_READ,a,(uint8_t)v,irq,false);}
static void entry(a826_cpu816 *c,unsigned pc,bool irq){
    uint64_t phi=c->lifetime.phi2;
    cycle(c,A826_CPU_DUMMY,pc,0xff,irq,false);idle(c,irq);
    write(c,0x1fff,0,irq);write(c,0x1ffe,pc>>8,irq);
    write(c,0x1ffd,pc&255,irq);write(c,0x1ffc,0x81,irq);
    assert(c->i&&!c->d&&c->s==0x1ffb);
    read(c,0xffee,0,irq);read(c,0xffef,0xf0,irq);
    assert(c->pc==0xf000&&c->lifetime.phi2-phi==8);
}
static void rti(a826_cpu816 *c,unsigned pc,bool irq){
    uint64_t phi=c->lifetime.phi2;
    op(c,0x40,irq);idle(c,irq);idle(c,irq);
    read(c,0x1ffc,0x81,irq);read(c,0x1ffd,pc&255,irq);
    read(c,0x1ffe,pc>>8,irq);read(c,0x1fff,0,irq);
    assert(c->pc==pc&&c->acc==0x8000&&c->s==0x1fff&&c->n&&c->c&&!c->i&&c->lifetime.phi2-phi==7);
}
static void cpu(void){
    a826_cpu816 c;a826_cpu816_init(&c);a826_cpu816_guest_mode(&c);a826_cpu816_run(&c,true);
    a826_cpu816_fall(&c,false,false,0);a826_cpu816_commit(&c);
    /* Held IRQ is masked through native-mode and stack initialization. */
    op(&c,0x18,true);idle(&c,true);op(&c,0xfb,true);idle(&c,true);
    op(&c,0xc2,true);operand(&c,0x30,true);idle(&c,true);
    op(&c,0xa9,true);operand(&c,0xff,true);operand(&c,0x1f,true);
    op(&c,0x1b,true);idle(&c,true);assert(c.s==0x1fff&&!c.irq_entries&&c.i);
    op(&c,0x58,false);idle(&c,false);assert(!c.i);
    op(&c,0xa9,false);operand(&c,0,true);unsigned pc=c.pc;
    cycle(&c,A826_CPU_OPERAND,pc,0x80,true,true);
    assert(c.pc==pc&&!c.irq_entries&&c.acc==0x1fff);
    operand(&c,0x80,true);pc=c.pc;
    assert(c.acc==0x8000&&c.irq_entries==1&&c.in_irq);
    entry(&c,pc,true);
    /* PHA and PLA use actual stack byte cycles, not a host save. */
    uint64_t phi=c.lifetime.phi2;
    op(&c,0x48,true);idle(&c,true);write(&c,0x1ffb,0x80,true);write(&c,0x1ffa,0,true);
    assert(c.lifetime.phi2-phi==4);
    op(&c,0xa9,true);operand(&c,0x0d,true);operand(&c,0xd0,true);
    phi=c.lifetime.phi2;
    op(&c,0x68,true);idle(&c,true);idle(&c,true);read(&c,0x1ffa,0,true);read(&c,0x1ffb,0x80,true);
    assert(c.lifetime.phi2-phi==5&&c.acc==0x8000&&c.irq_entries==1);
    /* An uncleared level requests another interrupt after RTI. */
    rti(&c,pc,true);assert(c.irq_returns==1&&c.irq_entries==2&&c.in_irq);
    entry(&c,pc,false);rti(&c,pc,false);
    assert(c.irq_returns==2&&c.irq_entries==2&&!c.in_irq&&c.kind==A826_CPU_OPCODE);
}
int main(void){device();cpu();puts("PASS IRQ mask/pending/W1C/set-dominant race; native 8-cycle entry, 7-cycle RTI, PHA/PLA, RDY stall, masked and held-level reentry");}
