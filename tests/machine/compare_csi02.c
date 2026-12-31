/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_bus.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { INPUTS=21, OUTPUTS=53, FIELDS=INPUTS+OUTPUTS };
typedef struct { uint64_t v[FIELDS]; } row;
static uint16_t ram[A826_RAM_WORDS];
static unsigned long rows,grants,retired,chains,refreshes,edges_cpu;
static const char *names[]={
    "state","power","init_cycles","row_age","refresh_row","open_page","dram_addr",
    "column","mask","init_done","page_valid","is_refresh","is_write","done",
    "ras_n","lcas_n","ucas_n","we_n","oe_n","dq_drive","saved_data","dq_out",
    "rdata","owner","completed_owner","cpu_wait","cpu_run","refresh_ticks",
    "last_cpu","refresh_pending","refresh_overrun","candidate","grant","complete",
    "chain_ok","ready","cpu_urgent","cpu_page_hit","selected","saved_write","busy",
    "fall_toggle","read_toggle","req_meta","req_sync","inflight","ack_toggle",
    "ack_meta","rdy_low","byte_addr","saved_data_cpu","response","cpu_d_out"};
static int getrow(FILE *f,row *r)
{
    char line[4096],*p,*q;
    if (!fgets(line,sizeof line,f)) return 0;
    p=strtok(line," \t\r\n");
    for (unsigned i=0;i<FIELDS;i++) {
        if (!p) {fprintf(stderr,"short trace row\n");exit(1);}
        r->v[i]=strtoull(p,&q,10);
        if (*q) {if (!strcmp(p,"x")||!strcmp(p,"z")||!strcmp(p,"X")||!strcmp(p,"Z")) r->v[i]=UINT64_MAX;
                 else {fprintf(stderr,"bad token %s\n",p);exit(1);}}
        p=strtok(NULL," \t\r\n");
    }
    if (p) {fprintf(stderr,"long trace row\n");exit(1);}
    return 1;
}
static void eq(uint64_t expected,uint64_t actual,const char *name,uint64_t ps)
{
    if (expected!=actual) {
        fprintf(stderr,"MISMATCH ps=%" PRIu64 " field=%s RTL=%" PRIu64 " C=%" PRIu64 "\n",
                ps,name,expected,actual);exit(1);
    }
}
static a826_request req(const row *r,unsigned i)
{
    return (a826_request){r->v[i]!=0,r->v[i+1]!=0,(uint32_t)r->v[i+2],
        (uint8_t)r->v[i+3],(uint16_t)r->v[i+4]};
}
static a826_request gfx_req(const row *r)
{
    return (a826_request){r->v[8]!=0,r->v[9]!=0,(uint32_t)r->v[10],3,(uint16_t)r->v[11]};
}
static a826_cpu_pins pins(const row *r)
{
    return (a826_cpu_pins){(uint16_t)r->v[12],(uint8_t)r->v[13],
        r->v[14]!=0,r->v[15]!=0,r->v[16]!=0,r->v[17]!=0};
}
static void check(const row *r,const a826_bus *b,bool bridge,bool boundary)
{
    const a826_dram *d=&b->dram;const a826_bridge *p=&b->bridge;
    a826_request cpu=bridge?a826_bridge_request(p,r->v[2]):req(r,3);
    a826_request gfx=gfx_req(r);
    if (bridge && !r->v[2]) {
        eq(r->v[3],cpu.req,"cpu_req",r->v[0]);
        eq(r->v[4],cpu.write,"cpu_write",r->v[0]);
        eq(r->v[5],cpu.addr,"cpu_addr",r->v[0]);
        eq(r->v[6],cpu.lanes,"cpu_lanes",r->v[0]);
        eq(r->v[7],cpu.data,"cpu_wdata",r->v[0]);
    }
    if (boundary) cpu.req=false;
    a826_bus_signals s=a826_bus_eval(b,r->v[2],cpu,gfx);
    uint64_t v[]={d->state,d->power_ticks,d->init_cycles,d->row_age,d->refresh_row,
        d->open_page,d->dram_addr,d->column,d->mask,d->init_done,d->page_valid,
        d->is_refresh,d->is_write,d->done,d->ras_n,d->lcas_n,d->ucas_n,d->we_n,d->oe_n,
        d->dq_drive,d->saved_data,d->dq_out,d->rdata,d->owner,d->completed_owner,
        d->cpu_wait,d->cpu_run,d->refresh_ticks,d->last_cpu,d->refresh_pending,
        d->refresh_overrun,s.candidate,s.grant,s.complete_now,s.chain_ok,s.ready,
        s.cpu_urgent,s.cpu_page_hit,p->selected,p->saved_write,p->busy,p->fall_toggle,
        p->read_toggle,p->req_meta,p->req_sync,p->inflight,p->ack_toggle,p->ack_meta,
        p->rdy_low,p->byte_addr,p->saved_data,p->response,p->cpu_d_out};
    assert(sizeof v/sizeof *v==OUTPUTS);
    /* First reset edge may have X from simulator before any assignment.
     * Never ignore unknowns after reset (incl. all qualified data). */
    if (!r->v[2]) {
        for (unsigned i=0;i<(bridge?OUTPUTS:38);i++)
            eq(r->v[INPUTS+i],v[i],names[i],r->v[0]);
        if (bridge&&!boundary) {
            eq(r->v[18],s.grant==1,"bridge_grant",r->v[0]);
            eq(r->v[19],s.complete_now&&d->owner==1,"bridge_done",r->v[0]);
        }
    }
    if (r->v[1]==A826_MEM_RISE&&!r->v[2]) {
        grants+=(s.grant!=0);retired+=s.complete_now;chains+=(s.grant&&s.complete_now);
        refreshes+=(s.complete_now&&d->owner==4);
    }
    if (r->v[1]& (A826_CPU_RISE|A826_CPU_FALL)) edges_cpu++;
    rows++;
}
int main(int argc,char **argv)
{
    assert(argc==4);
    bool bridge=!strcmp(argv[1],"bridge")||!strcmp(argv[1],"boundary");
    bool boundary=!strcmp(argv[1],"boundary");
    bool seed=bridge||!strcmp(argv[1],"witness");
    if(seed) for(unsigned i=0;i<A826_RAM_WORDS;i++)ram[i]=(uint16_t)(0xb37d^i);
    FILE *f=fopen(argv[2],"r");assert(f);
    a826_bus b;a826_bus_init(&b,ram);
    a826_clock clk;assert(a826_clock_init(&clk,A826_CLOCK_RTL_FIXTURE,
                    strtoull(argv[3],NULL,10)*A826_TIME_PER_NS)==0);
    row r,next;
    int have=getrow(f,&r);
    uint64_t prior_mem=0;
    while(have) {
        uint64_t t=r.v[0]*A826_TIME_PER_PS;
        unsigned e=(unsigned)r.v[1];
        row stimulus=r;
        a826_bus_advance(&b,t);
        check(&r,&b,bridge,boundary);
        /* Coincident rising edges: compare both pre-state observations,
         * commit one combined event. Inputs are common bench pins. */
        have=getrow(f,&next);
        while(have&&next.v[0]==r.v[0]) {
            assert(!(e&next.v[1]));
            e|=(unsigned)next.v[1];check(&next,&b,bridge,boundary);
            if(next.v[1]==A826_MEM_RISE)stimulus=next;
            have=getrow(f,&next);
        }
        if (bridge) {
            a826_event event;
            do {assert(a826_clock_next(&clk,A826_NO_DEADLINE,&event)==0);}
            while(event.edges==A826_MEM_FALL);
            eq(t,event.time,"event timestamp",r.v[0]);
            eq(e,event.edges&~A826_MEM_FALL,"event batch",r.v[0]);
        } else {
            eq(t,prior_mem?prior_mem+A826_MEM_PERIOD:A826_MEM_HALF,"mem timestamp",r.v[0]);
            prior_mem=t;
        }
        row *x=&stimulus;
        a826_event event={t,e};
        if (bridge&&!boundary)
            a826_bus_step(&b,event,x->v[2],pins(x),gfx_req(x));
        else {
            a826_request cpu=req(x,3);
            if (boundary) {
                cpu=a826_bridge_request(&b.bridge,x->v[2]);cpu.req=false;
                b.bridge=a826_bridge_next(b.bridge,e,x->v[2],pins(x),
                         x->v[18]==1,x->v[19]==1,(uint16_t)x->v[20]);
            }
            if(e&A826_MEM_RISE) {
                a826_bus_signals s=a826_bus_eval(&b,x->v[2],cpu,gfx_req(x));
                a826_bus_memory_edge(&b,x->v[2],cpu,s);
            }
        }
        if(have) r=next;
    }
    fclose(f);
    printf("PASS: CSI-02 %s offset=%s: %lu edge samples, %lu CPU edges, %lu grants, %lu retirements, %lu chains, %lu refresh retirements\n",
           argv[1],argv[3],rows,edges_cpu,grants,retired,chains,refreshes);
    return 0;
}
