/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_machine.h"
#include <stdlib.h>

a826_machine *a826_machine_create(uint64_t phase)
{
    a826_machine *m=calloc(1,sizeof *m);
    if(!m)return NULL;
    if(a826_clock_init(&m->clock,A826_CLOCK_NOMINAL,phase)||
       !a826_rainbow_init(&m->rainbow,2,3)){free(m);return NULL;}
    a826_bus_init(&m->bus,m->ram);
    a826_cpu816_init(&m->cpu);
    a826_cpu816_guest_mode(&m->cpu);
    a826_video_init(&m->video);
    m->video.blank=true;
    a826_video_regs_init(&m->regs);
    m->post=A826_NO_DEADLINE;
    return m;
}
void a826_machine_destroy(a826_machine *m){free(m);}
bool a826_machine_load(a826_machine *m,const uint8_t *bytes,size_t size)
{
    if(!m||!bytes||size!=2u*A826_RAM_WORDS||m->clock.now||m->error)return false;
    for(size_t i=0;i<A826_RAM_WORDS;i++)
        m->ram[i]=(uint16_t)(bytes[2*i]|((uint16_t)bytes[2*i+1]<<8));
    return true;
}
bool a826_machine_joystick(a826_machine *m,unsigned pressed)
{
    if(!m||m->error||(pressed&~(unsigned)A826_JOY_MASK))return false;
    m->joystick_pins=(uint8_t)pressed;
    return true;
}
bool a826_machine_fixture_stop(a826_machine *m)
{
    if(!m||m->error||!m->started||!m->video.running||
       m->video.scan_y||m->video.line_tick||!m->video.frames)return false;
    m->video.running=false;
    a826_cpu816_run(&m->cpu,false);
    return true;
}
bool a826_machine_fixture_drained(const a826_machine *m)
{
    return m&&m->started&&!m->video.running&&!m->cpu.run_enable&&
       !m->cpu.active&&!m->cpu.pending&&!m->bus.bridge.busy&&!m->regs.bridge.busy;
}
int a826_machine_step(a826_machine *m,a826_observation *out)
{
    if(!m||m->error)return -1;
    a826_observation o={0};
    if(a826_clock_next(&m->clock,m->post,&o.event)){m->error=true;return -1;}
    a826_event e=o.event;
    a826_bus_advance(&m->bus,e.time);
    o.reset=e.time<200*A826_TIME_PER_NS;
    if(!m->started&&m->bus.dram.init_done){
        m->started=true;
        a826_cpu816_run(&m->cpu,true);
        m->video.running=true;
    }
    o.old_irq=a826_video_irq_asserted(&m->regs);
    o.cpu_req=a826_bridge_request(&m->bus.bridge,o.reset);
    o.old_refresh_row=m->bus.dram.refresh_row;
    o.old_owner=m->bus.dram.owner;
    o.old_byte_addr=m->bus.bridge.byte_addr;
    o.old_write=m->bus.bridge.saved_write;
    o.old_cpu_kind=m->cpu.kind;
    o.old_cpu_wait=m->cpu.wait_cycles;
    o.old_cpu_active=m->cpu.active;
    o.old_io_addr=m->regs.bridge.byte_addr;
    o.old_io_write=m->regs.bridge.saved_write;
    o.old_io_busy=m->regs.bridge.busy;
    o.old_io_inflight=m->regs.bridge.inflight;
    o.io_req=a826_bridge_request(&m->regs.bridge,o.reset);
    if(e.edges&A826_MEM_RISE){
        m->ticks++;
        o.leading_blank=m->video.running&&m->video.scan_y==A826_HEIGHT&&!m->video.line_tick;
        /* Sample external contacts once at leading blank, before IRQ capture. */
        if(o.leading_blank)m->regs.joystick_sample=m->joystick_pins;
        a826_video_regs_boundary(&m->regs,&m->video,&m->rainbow);
        o.pixel=a826_video_begin_edge(&m->video,&m->regs.scene,&m->rainbow);
        o.gfx=a826_rainbow_eval(&m->rainbow,&m->bus,o.reset,o.cpu_req,m->video.input);
    }
    bool moe=a826_bridge_oe(&m->regs.bridge,o.reset,true);
    bool roe=a826_bridge_oe(&m->bus.bridge,o.reset,true);
    if((moe&&roe)||(m->regs.bridge.busy&&m->bus.bridge.busy)){m->error=true;return -1;}
    o.old_stall=m->bus.bridge.rdy_low||m->regs.bridge.rdy_low;
    uint8_t data=moe?m->regs.bridge.cpu_d_out:m->bus.bridge.cpu_d_out;
    a826_cpu_pins pins=a826_cpu816_pins(&m->cpu);
    a826_bus_step(&m->bus,e,o.reset,pins,o.gfx.gfx);
    a826_video_regs_step(&m->regs,&m->video,e,o.reset,pins);
    if(e.edges&A826_MEM_RISE){
        a826_video_end_edge(&m->video,&m->regs.scene,o.gfx);
        a826_rainbow_edge(&m->rainbow,o.reset,m->video.input,o.gfx);
        o.refresh_retired=m->bus.dram.refresh_row!=o.old_refresh_row&&m->bus.dram.init_done;
    }
    if(e.edges&A826_CPU_RISE)a826_cpu816_rise(&m->cpu);
    if(e.edges&A826_CPU_FALL){
        a826_cpu816_irq_sample(&m->cpu,o.old_irq);
        a826_cpu816_fall(&m->cpu,o.old_stall,moe||roe,data);
        if(m->cpu.pending){
            if(e.time>=UINT64_MAX-A826_TIME_PER_PS){m->error=true;return -1;}
            m->post=e.time+A826_TIME_PER_PS;
        }
    }
    if(e.edges&A826_DEADLINE){a826_cpu816_commit(&m->cpu);m->post=A826_NO_DEADLINE;}
    if(out)*out=o;
    if(m->rainbow.error||m->rainbow.bg.error||m->video.error||
       m->cpu.error||m->bus.dram.refresh_overrun){m->error=true;return -1;}
    return 0;
}
