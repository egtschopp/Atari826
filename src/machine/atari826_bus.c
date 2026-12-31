/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_bus.h"
#include <string.h>

enum { POWERUP, IDLE, PRE_1, PRE_2, ROW_HOLD, COLUMN_SETUP, CAS_ACTIVE,
       REF_HOLD_1, REF_HOLD_2, REF_POST_1, REF_POST_2, NOOP };
static a826_dram reset_dram(void)
{
    a826_dram d={0};
    d.ras_n=d.lcas_n=d.ucas_n=d.we_n=d.oe_n=d.last_cpu=true;
    return d;
}
void a826_bus_init(a826_bus *b,uint16_t ram[A826_RAM_WORDS])
{
    memset(b,0,sizeof *b);
    b->ram=ram;
    b->dram=reset_dram();
    b->cas_due=b->dq_due=A826_NO_DEADLINE;
}
bool a826_ram_select(uint32_t addr) { return addr<0x80000u; }
static bool toggle(a826_bridge p) { return p.fall_toggle!=p.read_toggle; }
a826_request a826_bridge_request(const a826_bridge *b,bool reset)
{
    return (a826_request){!reset && b->req_sync!=b->ack_toggle && !b->inflight,
        b->saved_write,b->byte_addr>>1,(uint8_t)(1u<<(b->byte_addr&1)),
        (uint16_t)(b->saved_data*257u)};
}
bool a826_bridge_oe(const a826_bridge *b,bool reset,bool phi2)
{
    return !reset && phi2 && b->busy && b->selected && !b->saved_write && !b->rdy_low;
}
a826_bus_signals a826_bus_eval(const a826_bus *b,bool reset,a826_request cpu,a826_request gfx)
{
    const a826_dram *d=&b->dram;
    a826_bus_signals s={0};
    s.cpu_page_hit=d->page_valid && d->open_page==(cpu.addr>>9);
    s.cpu_urgent=cpu.req && d->cpu_wait>=8;
    if (!reset) {
        if (d->refresh_pending) s.candidate=4;
        else if (cpu.req && (!gfx.req || s.cpu_urgent ||
                (d->last_cpu && s.cpu_page_hit && d->cpu_run<4))) s.candidate=1;
        else if (gfx.req) s.candidate=2;
    }
    gfx.lanes=3;
    s.selected=s.candidate==1?cpu:gfx;
    s.complete_now=d->init_done && (d->state==CAS_ACTIVE || d->state==REF_POST_2 || d->state==NOOP);
    s.chain_ok=d->init_done && d->state==CAS_ACTIVE && !d->is_write &&
        s.candidate && s.candidate!=4 && !s.selected.write && s.selected.lanes &&
        d->page_valid && d->open_page==(s.selected.addr>>9) && d->row_age<150;
    s.ready=(d->init_done && d->state==IDLE && !(d->page_valid && d->row_age>=150)) || s.chain_ok;
    if (!reset && s.ready && (!d->owner || s.complete_now)) s.grant=s.candidate;
    s.dq=d->dq_drive?d->dq_out:b->dq_read;
    return s;
}
/* Delayed CAS model: memory action at +1ns, read data valid at +21ns.
 * Only active data lanes are meaningful; floating lanes are represented
 * as zero, not as an electrical Z/X. No CPU access to unowned DQ. */
void a826_bus_advance(a826_bus *b,uint64_t t)
{
    if (b->cas_due!=A826_NO_DEADLINE && b->cas_due<=t) {
        uint16_t mask=(b->cas_mask&1?0x00ff:0)|(b->cas_mask&2?0xff00:0);
        if (b->cas_write)
            b->ram[b->cas_addr]=(b->ram[b->cas_addr]&~mask)|(b->cas_data&mask);
        else {
            b->read_latch=b->ram[b->cas_addr]&mask;
            b->dq_due=b->cas_due+20*A826_TIME_PER_NS;
        }
        b->cas_due=A826_NO_DEADLINE;
    }
    if (b->dq_due!=A826_NO_DEADLINE && b->dq_due<=t) {
        b->dq_read=b->read_latch;
        b->dq_due=A826_NO_DEADLINE;
    }
    b->now=t;
}
void a826_bus_memory_edge(a826_bus *b,bool reset,a826_request cpu,a826_bus_signals s)
{
    a826_dram p=b->dram,n=p;
    a826_request r=s.selected;
    bool ref=s.candidate==4;
    if (reset) {
        b->dram=reset_dram();
        b->cas_due=b->dq_due=A826_NO_DEADLINE;
        b->dq_read=0;
        return;
    }
    n.completed_owner=s.complete_now?p.owner:0;
    if (!p.init_done) {
        n.refresh_ticks=0; n.refresh_pending=n.refresh_overrun=false;
    } else if (p.refresh_ticks==159) {
        n.refresh_ticks=0; n.refresh_pending=true;
        if (p.refresh_pending && s.grant!=4) n.refresh_overrun=true;
    } else {
        n.refresh_ticks=p.refresh_ticks+1;
        if (s.grant==4) n.refresh_pending=false;
    }
    if (!cpu.req || s.grant==1) n.cpu_wait=0;
    else if (p.cpu_wait<8) n.cpu_wait=p.cpu_wait+1;
    if (s.grant) {
        n.owner=s.grant;
        if (s.grant==1) {
            n.last_cpu=true;
            if (p.cpu_run<4) n.cpu_run=p.cpu_run+1;
        } else {
            n.cpu_run=0;
            if (s.grant==2) n.last_cpu=false;
        }
    } else if (p.owner && s.complete_now) n.owner=0;
    n.done=false;
    if (p.page_valid && p.row_age!=255) n.row_age=p.row_age+1;
    else if (!p.page_valid) n.row_age=0;
    switch (p.state) {
    case POWERUP:
        if (p.power_ticks==1999) {n.is_refresh=true;n.dram_addr=p.refresh_row;n.state=PRE_1;}
        else n.power_ticks=p.power_ticks+1;
        break;
    case IDLE:
        if (p.page_valid && p.row_age>=150) {n.ras_n=true;n.page_valid=false;}
        else if (s.grant && s.ready) {
            if (!ref && !r.lanes) {n.rdata=0;n.state=NOOP;}
            else {
                n.is_refresh=ref;n.is_write=r.write&&!ref;n.column=r.addr&511;
                n.mask=r.lanes;n.saved_data=r.data;
                if (!ref && p.page_valid && p.open_page==(r.addr>>9)) {
                    n.dram_addr=r.addr&511;n.we_n=!r.write;n.oe_n=r.write;
                    n.dq_drive=r.write;n.dq_out=r.data;n.state=COLUMN_SETUP;
                } else {
                    n.ras_n=true;n.page_valid=false;
                    n.dram_addr=ref?p.refresh_row:r.addr>>9;n.state=PRE_1;
                }
            }
        }
        break;
    case PRE_1: n.state=PRE_2;break;
    case PRE_2:
        n.ras_n=false;
        if (p.is_refresh) n.state=REF_HOLD_1;
        else {n.page_valid=true;n.open_page=p.dram_addr;n.row_age=0;n.state=ROW_HOLD;}
        break;
    case ROW_HOLD:
        n.dram_addr=p.column;n.we_n=!p.is_write;n.oe_n=p.is_write;
        n.dq_drive=p.is_write;n.dq_out=p.saved_data;n.state=COLUMN_SETUP;break;
    case COLUMN_SETUP:
        n.lcas_n=!(p.mask&1);n.ucas_n=!(p.mask&2);n.state=CAS_ACTIVE;
        b->cas_due=b->now+A826_TIME_PER_NS;b->cas_addr=(p.open_page<<9)|p.dram_addr;
        b->cas_mask=p.mask;b->cas_write=p.is_write;b->cas_data=p.dq_out;break;
    case CAS_ACTIVE:
        if (!p.is_write) n.rdata=s.dq & ((p.mask&1?0xff:0)|(p.mask&2?0xff00:0));
        n.lcas_n=n.ucas_n=n.we_n=n.oe_n=true;n.dq_drive=false;n.done=true;n.state=IDLE;
        if (s.grant && s.chain_ok) {
            n.is_refresh=n.is_write=false;n.column=r.addr&511;n.mask=r.lanes;
            n.dram_addr=r.addr&511;n.oe_n=false;n.state=COLUMN_SETUP;
        }
        break;
    case NOOP: n.done=true;n.state=IDLE;break;
    case REF_HOLD_1: n.state=REF_HOLD_2;break;
    case REF_HOLD_2:
        n.ras_n=true;n.refresh_row=(p.refresh_row+1)&511;n.state=REF_POST_1;break;
    case REF_POST_1: n.state=REF_POST_2;break;
    case REF_POST_2:
        if (!p.init_done) {
            if (p.init_cycles==7) {n.init_done=true;n.state=IDLE;}
            else {n.init_cycles=p.init_cycles+1;n.dram_addr=p.refresh_row;n.state=PRE_1;}
        } else {n.done=true;n.state=IDLE;}
        break;
    }
    b->dram=n;
}
a826_bridge a826_bridge_next(a826_bridge p,unsigned edges,bool reset,a826_cpu_pins pins,
                              bool grant,bool retire,uint16_t data)
{
    a826_bridge n=p;
    if (reset) return (a826_bridge){0};
    if (edges&A826_CPU_FALL) {
        n.ack_meta=p.ack_toggle;
        if (p.busy) {if (!p.rdy_low) n.busy=false;}
        else if (p.selected) {
            if (p.saved_write) {n.saved_data=pins.d;n.fall_toggle=!p.fall_toggle;}
            n.busy=true;
        }
    }
    if (edges&A826_CPU_RISE) {
        if (p.busy) {
            n.rdy_low=p.ack_meta!=toggle(p);
            if (p.ack_meta==toggle(p)) n.cpu_d_out=p.response;
        } else {
            n.selected=pins.select_ram&&(pins.vda||pins.vpa);
            n.saved_write=!pins.rwb;n.byte_addr=((uint32_t)(pins.d&7)<<16)|pins.a;
            n.rdy_low=n.selected;
            if (n.selected&&pins.rwb) n.read_toggle=!p.read_toggle;
        }
    }
    if (edges&A826_MEM_RISE) {
        n.req_meta=toggle(p);n.req_sync=p.req_meta;
        if (a826_bridge_request(&p,false).req&&grant) n.inflight=true;
        if (p.inflight&&retire) {
            n.response=(uint8_t)(data>>(p.byte_addr&1?8:0));
            n.ack_toggle=p.req_sync;n.inflight=false;
        }
    }
    return n;
}
void a826_bus_step(a826_bus *b,a826_event event,bool reset,a826_cpu_pins pins,a826_request gfx)
{
    a826_bus_advance(b,event.time);
    a826_request cpu=a826_bridge_request(&b->bridge,reset);
    a826_bus_signals s=a826_bus_eval(b,reset,cpu,gfx);
    a826_bridge next=a826_bridge_next(b->bridge,event.edges,reset,pins,s.grant==1,
                                     s.complete_now&&b->dram.owner==1,s.dq);
    if (event.edges&A826_MEM_RISE) a826_bus_memory_edge(b,reset,cpu,s);
    b->bridge=next;
}
