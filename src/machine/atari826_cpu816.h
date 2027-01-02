/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef ATARI826_CPU816_H
#define ATARI826_CPU816_H
#include "atari826_bus.h"

/* Diagnostic subset, not a general CPU or hardware reset sequence.
 * A microcycle owns one set of pins until its falling release edge.
 * The caller advances the bus before committing CPU architectural state. */
typedef enum {
    A826_CPU_INTERNAL, A826_CPU_OPCODE, A826_CPU_OPERAND,
    A826_CPU_READ, A826_CPU_WRITE, A826_CPU_DUMMY
} a826_cpu_kind;
typedef struct {
    uint64_t instructions,loops,reads,writes,idles,phi2,fetches,data_reads;
    unsigned max_cycles;
} a826_cpu_counts;
typedef struct {
    uint16_t pc,acc,s,xreg,yreg;
    bool e,m,x,c,z,n,i,d,v,irq_sampled,in_irq;
    uint8_t pbr,dbr;
    uint64_t irq_entries,irq_returns;
    uint8_t opcode,lo,hi,bank,value;
    uint32_t address,ea;
    unsigned state,wait_cycles;
    a826_cpu_kind kind;
    a826_cpu_pins pins;
    bool active,run_enable,error,guest_mode;
    /* Fixture post-fall settling event (1 ps in reference test).
     * Pending 1=start, 2=wait, 3=retire. */
    unsigned pending;
    uint8_t result;
    a826_cpu_counts count,lifetime;
} a826_cpu816;
void a826_cpu816_init(a826_cpu816 *cpu);
/* Opt into the CSI-06 guest subset; original diagnostic checks stay default. */
void a826_cpu816_guest_mode(a826_cpu816 *cpu);
void a826_cpu816_run(a826_cpu816 *cpu,bool enable);
a826_cpu_pins a826_cpu816_pins(const a826_cpu816 *cpu);
/* Call after a rising PHI2: multiplex write data (or FF) for high phase. */
void a826_cpu816_rise(a826_cpu816 *cpu);
/* Sample RDY, OE and read data from pre-fall state, no architectural commit. */
/* Sample logical IRQB assertion at the PHI2 falling edge, before
 * committing an instruction. A held source is never serviced midcycle. */
void a826_cpu816_irq_sample(a826_cpu816 *cpu,bool asserted);
void a826_cpu816_fall(a826_cpu816 *cpu,bool rdy_low,bool data_oe,uint8_t data);
/* Commit a pending fall (fixture delay handled by caller). */
void a826_cpu816_commit(a826_cpu816 *cpu);
#endif
