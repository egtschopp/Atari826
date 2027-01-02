/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_machine.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <inttypes.h>
static uint8_t image[A826_RAM_WORDS*2u];
static void equal(const a826_machine *a,const a826_machine *b)
{
    assert(a->clock.now==b->clock.now&&a->clock.next_mem==b->clock.next_mem&&a->clock.next_cpu==b->clock.next_cpu);
    assert(a->post==b->post&&a->ticks==b->ticks&&a->started==b->started);
    assert(a->cpu.pc==b->cpu.pc&&a->cpu.acc==b->cpu.acc&&a->cpu.s==b->cpu.s&&a->cpu.kind==b->cpu.kind&&a->cpu.pending==b->cpu.pending);
    assert(a->cpu.lifetime.instructions==b->cpu.lifetime.instructions&&a->cpu.lifetime.phi2==b->cpu.lifetime.phi2);
    assert(a->cpu.irq_entries==b->cpu.irq_entries&&a->cpu.irq_returns==b->cpu.irq_returns);
    assert(a->bus.dram.state==b->bus.dram.state&&a->bus.dram.owner==b->bus.dram.owner&&a->bus.dram.refresh_row==b->bus.dram.refresh_row);
    assert(a->video.frames==b->video.frames&&a->video.scan_y==b->video.scan_y&&a->video.line_tick==b->video.line_tick);
    assert(a->video.pixels==b->video.pixels&&a->video.underruns==b->video.underruns&&a->regs.irq_events==b->regs.irq_events);
    assert(a->regs.reads==b->regs.reads&&a->regs.writes==b->regs.writes&&a->regs.position_commits==b->regs.position_commits);
    assert(!memcmp(a->ram,b->ram,sizeof a->ram)&&!memcmp(a->video.lines,b->video.lines,sizeof a->video.lines));
}
int main(int argc,char **argv)
{
    assert(argc==2);
    FILE *f=fopen(argv[1],"rb");assert(f);
    assert(fread(image,1,sizeof image,f)==sizeof image&&fgetc(f)==EOF);assert(!fclose(f));
    assert(!a826_machine_create(UINT64_MAX)&&a826_machine_step(NULL,NULL)==-1);
    a826_machine *a=a826_machine_create(0),*b=a826_machine_create(0);
    assert(a&&b&&a->bus.ram==a->ram&&b->bus.ram==b->ram&&a->ram!=b->ram);
    assert(!a826_machine_load(a,NULL,sizeof image)&&!a826_machine_load(a,image,sizeof image-1));
    assert(a826_machine_load(a,image,sizeof image)&&a826_machine_load(b,image,sizeof image));
    assert(a->ram[0x7000]==(uint16_t)(image[0xe000]|((uint16_t)image[0xe001]<<8)));
    assert(!a826_machine_fixture_stop(a)&&!a826_machine_fixture_drained(a));
    /* Run one instance in chunks; the other is paused, then catches up
     * without observations. This exercises arbitrary batch boundaries. */
    uint64_t batches=0,observed=0,coincident=0;
    while(a->video.frames<4){
        uint64_t old=b->clock.now;
        unsigned k=0;
        for(;k<4093&&a->video.frames<4;k++){
            a826_observation o;uint64_t t=a->clock.now;
            assert(!a826_machine_step(a,&o)&&o.event.time>t&&o.event.time==a->clock.now);
            if(o.pixel.valid)observed++;
            if((o.event.edges&(A826_MEM_RISE|A826_MEM_FALL))&&(o.event.edges&(A826_CPU_RISE|A826_CPU_FALL)))coincident++;
        }
        assert(b->clock.now==old);
        for(unsigned i=0;i<k;i++)assert(!a826_machine_step(b,NULL));
        batches+=k;
        equal(a,b);
        assert(!a826_machine_load(a,image,sizeof image));
    }
    assert(coincident&&observed==3u*A826_HEIGHT*A826_WIDTH&&a->cpu.irq_entries>=2&&a->cpu.lifetime.max_cycles<=12);
    printf("PASS paused/observed vs unobserved: %"PRIu64" batches, %"PRIu64" pixels, independent RAM, %"PRIu64" coincident edges\n",batches,observed,coincident);
    a826_machine_destroy(a);a826_machine_destroy(b);
    /* Phase zero has actual coincident edges. The blank image fails with
       unsupported opcode rather than advancing forever or producing frames. */
    a=a826_machine_create(0);assert(a);
    bool failed=false;
    coincident=0;
    for(unsigned i=0;i<20000;i++){
        a826_observation o;
        if(a826_machine_step(a,&o)){failed=true;break;}
        if((o.event.edges&(A826_MEM_RISE|A826_MEM_FALL))&&(o.event.edges&(A826_CPU_RISE|A826_CPU_FALL)))coincident++;
    }
    assert(failed&&coincident&&a->error&&a->cpu.error&&a826_machine_step(a,NULL)==-1);
    a826_machine_destroy(a);
    printf("PASS phase-zero coincident edges, invalid image/API, unsupported opcode fail-closed\n");
    return 0;
}
