/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_cpu816.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint8_t mem[0x80000];
static unsigned flags(const a826_cpu816 *p)
{
    return (p->n<<7)|(p->v<<6)|(p->m<<5)|(p->x<<4)|(p->d<<3)|(p->i<<2)|(p->z<<1)|p->c;
}
static void step(a826_cpu816 *p,bool stall)
{
    bool internal=p->kind==A826_CPU_INTERNAL,write=p->kind==A826_CPU_WRITE;
    assert(p->address<sizeof mem);
    a826_cpu816_rise(p);
    if(write&&!stall)mem[p->address]=p->pins.d;
    a826_cpu816_fall(p,stall,!stall&&!internal&&!write,mem[p->address]);
    a826_cpu816_commit(p);assert(!p->error);
}
static void vector(uint16_t x,uint16_t y,unsigned count,bool waits,bool irq)
{
    memset(mem,0,sizeof mem);
    const uint8_t program[]={0x18,0xfb,0xc2,0x30,0xa2,(uint8_t)x,(uint8_t)(x>>8),
        0xa0,(uint8_t)y,(uint8_t)(y>>8),0xa9,(uint8_t)(count-1),(uint8_t)((count-1)>>8),
        0x58,0x54,0x01,0x02,0x80,0xfe};
    memcpy(mem+0xe000,program,sizeof program);mem[0xffee]=0;mem[0xffef]=0xf0;mem[0xf000]=0x40;
    for(unsigned i=0;i<count;i++){mem[0x20000+(uint16_t)(x+i)]=(uint8_t)(0xa5+i);mem[0x10000+(uint16_t)(y+i)]=0xee;}
    a826_cpu816 p;a826_cpu816_init(&p);a826_cpu816_guest_mode(&p);a826_cpu816_run(&p,true);
    a826_cpu816_fall(&p,false,false,0);a826_cpu816_commit(&p);
    while(p.count.instructions<4)step(&p,false);
    assert(p.xreg==x&&p.z==(x==0)&&p.n==((x&0x8000)!=0));
    while(p.count.instructions<5)step(&p,false);
    assert(p.yreg==y&&p.z==(y==0)&&p.n==((y&0x8000)!=0));
    while(p.count.instructions<7)step(&p,false);
    assert(p.pc==0xe00e&&p.acc==count-1&&!p.i);
    p.c=p.v=true;unsigned status=flags(&p);
    for(unsigned i=0;i<count;i++){
        uint32_t src=0x20000+(uint16_t)(x+i),dst=0x10000+(uint16_t)(y+i);
        const a826_cpu_kind kinds[]={A826_CPU_OPCODE,A826_CPU_OPERAND,A826_CPU_OPERAND,A826_CPU_READ,A826_CPU_WRITE,A826_CPU_INTERNAL,A826_CPU_INTERNAL};
        const uint32_t addr[]={0xe00e,0xe00f,0xe010,src,dst,dst,dst};
        uint64_t phi=p.count.phi2;
        for(unsigned c=0;c<7;c++){
            assert(p.kind==kinds[c]&&p.address==addr[c]);
            a826_cpu_pins pins=a826_cpu816_pins(&p);
            assert(pins.vpa==(c<=2)&&pins.vda==(c==0||c==3||c==4)&&pins.rwb==(c!=4)&&pins.select_ram==(c<5));
            if(waits&&(c==3||c==4)){
                step(&p,true);assert(p.address==addr[c]&&p.kind==kinds[c]&&p.xreg==(uint16_t)(x+i)&&p.yreg==(uint16_t)(y+i)&&p.acc==count-1-i);
                if(c==4)assert(mem[dst]==0xee);
            }
            if(irq&&i==0&&c==6)a826_cpu816_irq_sample(&p,true);
            step(&p,false);
        }
        assert(p.count.phi2-phi==(waits?9u:7u)&&mem[dst]==(uint8_t)(0xa5+i)&&mem[src]==(uint8_t)(0xa5+i));
        assert(p.xreg==(uint16_t)(x+i+1)&&p.yreg==(uint16_t)(y+i+1)&&p.acc==(uint16_t)(count-2-i)&&p.dbr==1&&flags(&p)==status);
        if(irq&&i==0){
            assert(p.in_irq&&p.irq_entries==1&&p.kind==A826_CPU_DUMMY&&p.address==0xe00e);
            a826_cpu816_irq_sample(&p,false);
            for(unsigned k=0;k<15&&p.irq_returns==0;k++)step(&p,false);
            assert(p.irq_returns==1&&!p.in_irq&&p.s==0x1ff&&p.pc==0xe00e&&flags(&p)==status);
        }
    }
    assert(p.acc==0xffff&&p.pc==0xe011&&p.kind==A826_CPU_OPCODE&&p.count.instructions==(irq?9u:8u));
}
static void reject(uint8_t source,uint8_t dest,bool native)
{
    a826_cpu816 p;a826_cpu816_init(&p);a826_cpu816_guest_mode(&p);a826_cpu816_run(&p,true);
    a826_cpu816_fall(&p,false,false,0);a826_cpu816_commit(&p);
    if(native)p.e=p.m=p.x=false;
    const uint8_t data[]={0x54,dest,source};
    for(unsigned i=0;i<3&&!p.error;i++){
        a826_cpu816_rise(&p);a826_cpu816_fall(&p,false,true,data[i]);a826_cpu816_commit(&p);
    }
    assert(p.error&&p.count.writes==0&&p.count.data_reads==0);
}
int main(void)
{
    for(unsigned waits=0;waits<2;waits++){
        vector(0,0,1,waits,false);
        vector(0xfffe,0xffff,3,waits,false);
        vector(0x8000,0x7fff,3,waits,true);
    }
    reject(8,1,true);reject(2,8,true);reject(2,1,false);
    puts("PASS MVN: six directed vectors, seven cycles/byte, native index flags, bank wrap, RDY, byte-boundary IRQ/RTI resume; three unsupported vectors rejected");
}
