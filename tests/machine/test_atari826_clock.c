/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_clock.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>

static void check_nominal(void)
{
    a826_clock c;
    a826_event e;
    unsigned mr=0,mf=0,cr=0,cf=0,ties=0;
    uint64_t last=0,deadline=A826_TIME_PER_SEC/1000;
    assert(a826_clock_init(&c,A826_CLOCK_NOMINAL,0)==0);
    do {
        assert(a826_clock_next(&c,deadline,&e)==0);
        assert(e.time>last);last=e.time;
        if(e.edges&A826_MEM_RISE) {++mr;assert(e.time==A826_MEM_HALF+(mr-1)*A826_MEM_PERIOD);}
        if(e.edges&A826_MEM_FALL) {++mf;assert(e.time==mf*A826_MEM_PERIOD);}
        if(e.edges&A826_CPU_RISE) {++cr;assert(e.time==A826_CPU_HALF+(cr-1)*A826_CPU_PERIOD);}
        if(e.edges&A826_CPU_FALL) {++cf;assert(e.time==cf*A826_CPU_PERIOD);}
        if((e.edges&(A826_MEM_RISE|A826_MEM_FALL))&&(e.edges&(A826_CPU_RISE|A826_CPU_FALL)))++ties;
    } while(!(e.edges&A826_DEADLINE));
    assert(mr==20000&&mf==20000&&cr==7000&&cf==7000&&ties==2000);
    assert(e.time==deadline&&(e.edges&A826_MEM_FALL)&&(e.edges&A826_CPU_FALL));
    printf("PASS nominal 1ms: %u controller cycles, %u CPU cycles, %u coincident edge batches\n",mr,cr,ties);
}

static void check_phase_and_fixture(void)
{
    a826_clock c;
    a826_event e;
    unsigned rise=0,fall=0;
    uint64_t phase=19*A826_TIME_PER_NS,first=A826_RTL_PHASE_BIAS+phase+A826_RTL_CPU_HALF;
    assert(a826_clock_init(&c,A826_CLOCK_RTL_FIXTURE,phase)==0);
    while(fall<7000){
        assert(a826_clock_next(&c,A826_NO_DEADLINE,&e)==0);
        if(e.edges&A826_CPU_RISE){assert(e.time==first+2*rise*A826_RTL_CPU_HALF);++rise;}
        if(e.edges&A826_CPU_FALL){++fall;assert(e.time==first+(2*fall-1)*A826_RTL_CPU_HALF);}
    }
    assert(rise==7000&&fall==7000);
    assert(c.now==phase+A826_RTL_PHASE_BIAS+14000*A826_RTL_CPU_HALF);
    printf("PASS RTL fixture offset 19ns + 3ps: exact rounded half periods, %u CPU cycles\n",rise);
    assert(a826_clock_init(&c,A826_CLOCK_NOMINAL,A826_MEM_HALF)==0);
    do {assert(a826_clock_next(&c,A826_NO_DEADLINE,&e)==0);}
    while((e.edges&(A826_MEM_RISE|A826_CPU_RISE))!=(A826_MEM_RISE|A826_CPU_RISE));
    assert(e.time==A826_MEM_HALF+UINT64_C(3500000));
    printf("PASS coincident rising edges emitted in one batch\n");
}

static void check_deadlines(void)
{
    a826_clock c,before;
    a826_event e;
    unsigned rises=0;
    uint64_t start=A826_MEM_HALF,cutoff=start+A826_QUAL_WINDOW;
    assert(a826_clock_init(&c,A826_CLOCK_NOMINAL,0)==0);
    assert(a826_clock_next(&c,1,&e)==0&&e.edges==A826_DEADLINE&&e.time==1);
    do {
        assert(a826_clock_next(&c,cutoff,&e)==0);
        if(e.edges&A826_MEM_RISE)++rises;
    } while(!(e.edges&A826_DEADLINE));
    assert(rises==1144&&e.time==cutoff&&(e.edges&A826_MEM_RISE));
    before=c;
    assert(a826_clock_next(&c,cutoff,&e)==-1);
    assert(c.now==before.now&&c.next_cpu==before.next_cpu&&c.next_mem==before.next_mem);
    assert(a826_clock_init(&c,A826_CLOCK_NOMINAL,UINT64_MAX)==-1);
    assert(c.now==before.now);
    c.now=UINT64_MAX-1000;c.next_cpu=UINT64_MAX-999;c.next_mem=UINT64_MAX-998;
    before=c;
    assert(a826_clock_next(&c,A826_NO_DEADLINE,&e)==-1&&c.now==before.now&&c.next_cpu==before.next_cpu);
    printf("PASS 1143 intervals / 1144 sampled rising edges; cutoff and overflow checks\n");
}

int main(void)
{
    check_nominal();
    check_phase_and_fixture();
    check_deadlines();
    puts("PASS: Atari 826 clock reference (not CPU/DRAM/graphics implementation)");
    return 0;
}
