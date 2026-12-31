/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_clock.h"
#include <stddef.h>

int a826_clock_init(a826_clock *clock, a826_clock_mode mode,
                    uint64_t cpu_phase)
{
    a826_clock c;
    uint64_t bias;
    if (!clock || (mode != A826_CLOCK_NOMINAL && mode != A826_CLOCK_RTL_FIXTURE))
        return -1;
    c.cpu_half = mode == A826_CLOCK_NOMINAL ? A826_CPU_HALF : A826_RTL_CPU_HALF;
    bias = mode == A826_CLOCK_NOMINAL ? 0 : A826_RTL_PHASE_BIAS;
    if (cpu_phase >= UINT64_MAX - c.cpu_half - bias)
        return -1;
    c.now = 0;
    c.next_mem = A826_MEM_HALF;
    c.next_cpu = cpu_phase + c.cpu_half + bias;
    c.mem_high = c.cpu_high = 0;
    *clock = c;
    return 0;
}

int a826_clock_next(a826_clock *clock, uint64_t deadline, a826_event *event)
{
    a826_clock c;
    a826_event e;
    uint64_t t;
    if (!clock || !event || (deadline != A826_NO_DEADLINE && deadline <= clock->now))
        return -1;
    c = *clock;
    if (c.next_mem <= c.now || c.next_cpu <= c.now ||
        (c.cpu_half != A826_CPU_HALF && c.cpu_half != A826_RTL_CPU_HALF) ||
        c.mem_high > 1 || c.cpu_high > 1)
        return -1;
    t = c.next_mem < c.next_cpu ? c.next_mem : c.next_cpu;
    if (deadline < t)
        t = deadline;
    e.time = t;
    e.edges = 0;
    if (t == c.next_mem) {
        if (t >= UINT64_MAX - A826_MEM_HALF)
            return -1;
        c.mem_high = !c.mem_high;
        e.edges |= c.mem_high ? A826_MEM_RISE : A826_MEM_FALL;
        c.next_mem += A826_MEM_HALF;
    }
    if (t == c.next_cpu) {
        if (t >= UINT64_MAX - c.cpu_half)
            return -1;
        c.cpu_high = !c.cpu_high;
        e.edges |= c.cpu_high ? A826_CPU_RISE : A826_CPU_FALL;
        c.next_cpu += c.cpu_half;
    }
    if (t == deadline && deadline != A826_NO_DEADLINE)
        e.edges |= A826_DEADLINE;
    if (!e.edges)
        return -1;
    c.now = t;
    *clock = c;
    *event = e;
    return 0;
}
