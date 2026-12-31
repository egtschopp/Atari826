/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef ATARI826_CLOCK_H
#define ATARI826_CLOCK_H
#include <stdint.h>

/* Representation only, not an emulated oscillator. 1/7 picosecond.
 * Integer edge scheduling, no per-quantum loops. */
#define A826_TIME_PER_PS UINT64_C(7)
#define A826_TIME_PER_NS UINT64_C(7000)
#define A826_TIME_PER_US UINT64_C(7000000)
#define A826_TIME_PER_SEC UINT64_C(7000000000000)
#define A826_MEM_HALF UINT64_C(175000)
#define A826_MEM_PERIOD UINT64_C(350000)
#define A826_CPU_HALF UINT64_C(500000)
#define A826_CPU_PERIOD UINT64_C(1000000)
#define A826_RTL_CPU_HALF UINT64_C(500003)
#define A826_RTL_PHASE_BIAS UINT64_C(21)
#define A826_QUAL_WINDOW (UINT64_C(1143) * A826_MEM_PERIOD)
#define A826_NO_DEADLINE UINT64_MAX

typedef enum {
    A826_MEM_RISE = 1u, A826_MEM_FALL = 2u,
    A826_CPU_RISE = 4u, A826_CPU_FALL = 8u,
    A826_DEADLINE = 16u
} a826_event_bits;

typedef enum {
    A826_CLOCK_NOMINAL = 0, A826_CLOCK_RTL_FIXTURE = 1
} a826_clock_mode;

typedef struct {
    uint64_t now, next_mem, next_cpu, cpu_half;
    uint8_t mem_high, cpu_high;
} a826_clock;

typedef struct {
    uint64_t time;
    unsigned edges;
} a826_event;

/* Both clocks start low. cpu_phase is the extra delay before first
 * PHI2 half period, in time units. Fixture mode reproduces the prior
 * 71.429 ns half period and 3 ps initial bias. Nominal has neither.
 * Return 0 on success, -1 invalid/overflow; leave state unchanged on
 * failure. Absolute deadline must be strictly later than now, or
 * A826_NO_DEADLINE. A timestamp returns ALL simultaneous edges. */
int a826_clock_init(a826_clock *clock, a826_clock_mode mode,
                    uint64_t cpu_phase);
int a826_clock_next(a826_clock *clock, uint64_t deadline, a826_event *event);
#endif
