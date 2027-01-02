/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_cpu816.h"
#include "atari826_video_regs.h"
#include <string.h>

enum { FETCH, IMPLIED, IMM_LO, IMM_HI, REP_OPERAND, REP_INTERNAL,
       LONG_LO, LONG_HI, LONG_BANK, DATA_LO, DATA_HI, BRANCH_OPERAND,
       BRANCH_INTERNAL, IRQ_DUMMY, IRQ_INTERNAL, IRQ_PBR, IRQ_PCH, IRQ_PCL,
       IRQ_P, IRQ_VEC_LO, IRQ_VEC_HI, PUSH_A_INTERNAL, PUSH_A_HI, PUSH_A_LO,
       PULL_A_INTERNAL1, PULL_A_INTERNAL2, PULL_A_LO, PULL_A_HI,
       RTI_INTERNAL1, RTI_INTERNAL2, RTI_P, RTI_PCL, RTI_PCH, RTI_PBR,
       MVN_DEST, MVN_SRC, MVN_READ, MVN_WRITE, MVN_IDLE1, MVN_IDLE2 };
enum { START=1, WAIT, RETIRE };

static void launch(a826_cpu816 *p,unsigned state,a826_cpu_kind kind,uint32_t addr,uint8_t value)
{
    p->state=state;p->kind=kind;p->address=addr;p->value=value;p->wait_cycles=0;
    p->pins=(a826_cpu_pins){(uint16_t)addr,(uint8_t)(addr>>16),
        kind==A826_CPU_OPCODE||kind==A826_CPU_READ||kind==A826_CPU_WRITE||kind==A826_CPU_DUMMY,
        kind==A826_CPU_OPCODE||kind==A826_CPU_OPERAND||kind==A826_CPU_DUMMY,kind!=A826_CPU_WRITE,
        kind!=A826_CPU_INTERNAL&&a826_ram_select(addr)};
    if(kind!=A826_CPU_INTERNAL&&!p->pins.select_ram&&
        !(p->guest_mode&&(kind==A826_CPU_READ||kind==A826_CPU_WRITE)&&a826_video_io_select(addr)))p->error=true;
}
static void fetch(a826_cpu816 *p,unsigned state)
{
    launch(p,state,state==FETCH?A826_CPU_OPCODE:A826_CPU_OPERAND,((uint32_t)p->pbr<<16)|p->pc,0);
}
static void internal(a826_cpu816 *p,unsigned state)
{
    launch(p,state,A826_CPU_INTERNAL,((uint32_t)p->pbr<<16)|p->pc,0);
}
static void nz(a826_cpu816 *p)
{
    p->z=p->acc==0;p->n=(p->acc&0x8000)!=0;
}
static uint8_t status_byte(const a826_cpu816 *p)
{
    return (uint8_t)((p->n?128:0)|(p->v?64:0)|(p->m?32:0)|(p->x?16:0)|
                     (p->d?8:0)|(p->i?4:0)|(p->z?2:0)|(p->c?1:0));
}
static void restore_status(a826_cpu816 *p,uint8_t v)
{
    p->n=(v&128)!=0;p->v=(v&64)!=0;p->m=(v&32)!=0;p->x=(v&16)!=0;
    p->d=(v&8)!=0;p->i=(v&4)!=0;p->z=(v&2)!=0;p->c=(v&1)!=0;
}
static void push(a826_cpu816 *p,unsigned state,uint8_t data)
{launch(p,state,A826_CPU_WRITE,p->s,data);}
static void pull(a826_cpu816 *p,unsigned state)
{p->s++;launch(p,state,A826_CPU_READ,p->s,0);}
static void next_instruction(a826_cpu816 *p)
{
    if(!p->run_enable){p->active=false;return;}
    if(p->guest_mode&&p->irq_sampled&&!p->i){
        if(p->e||p->in_irq){p->error=true;return;} /* native IRQ only */
        p->irq_entries++;p->in_irq=true;
        launch(p,IRQ_DUMMY,A826_CPU_DUMMY,((uint32_t)p->pbr<<16)|p->pc,0);
    }else fetch(p,FETCH);
}
static void finish(a826_cpu816 *p)
{
    p->count.instructions++;p->lifetime.instructions++;
    next_instruction(p);
}
static void start(a826_cpu816 *p)
{
    p->pc=0xe000;p->pbr=p->dbr=0;p->xreg=p->yreg=0;p->s=0x01ff;p->i=true;p->d=p->v=p->in_irq=false;p->acc=0;p->e=p->m=p->x=true;p->c=p->z=p->n=false;
    p->count=(a826_cpu_counts){0};p->active=true;fetch(p,FETCH);
}
void a826_cpu816_init(a826_cpu816 *p)
{
    memset(p,0,sizeof *p);p->pins.rwb=true;
}
void a826_cpu816_guest_mode(a826_cpu816 *p){if(p->active||p->run_enable)p->error=true;else p->guest_mode=true;}
void a826_cpu816_run(a826_cpu816 *p,bool enable) {p->run_enable=enable;}
a826_cpu_pins a826_cpu816_pins(const a826_cpu816 *p) {return p->pins;}
void a826_cpu816_rise(a826_cpu816 *p)
{
    if(p->active)p->pins.d=p->kind==A826_CPU_WRITE?p->value:0xff;
}
void a826_cpu816_irq_sample(a826_cpu816 *p,bool asserted){p->irq_sampled=asserted;}
void a826_cpu816_fall(a826_cpu816 *p,bool stall,bool oe,uint8_t data)
{
    if(p->pending){p->error=true;return;}
    if(!p->active){if(p->run_enable)p->pending=START;return;}
    p->wait_cycles++;p->count.phi2++;p->lifetime.phi2++;
    if((p->kind==A826_CPU_INTERNAL&&(stall||oe))||
       ((stall||p->kind==A826_CPU_WRITE)&&oe)){p->error=true;return;}
    if(stall) {
        if(p->wait_cycles>=12){p->error=true;return;}
        p->pending=WAIT;return;
    }
    if(p->kind!=A826_CPU_INTERNAL&&p->kind!=A826_CPU_WRITE&&!oe){p->error=true;return;}
    p->result=data;p->pending=RETIRE;
}
static void count_cycle(a826_cpu_counts *s,a826_cpu_kind kind,unsigned cycles)
{
    if(kind==A826_CPU_INTERNAL){s->idles++;return;}
    if(cycles>s->max_cycles)s->max_cycles=cycles;
    if(kind==A826_CPU_WRITE)s->writes++;
    else {s->reads++;if(kind==A826_CPU_READ)s->data_reads++;else if(kind!=A826_CPU_DUMMY)s->fetches++;}
}
void a826_cpu816_commit(a826_cpu816 *p)
{
    unsigned action=p->pending;p->pending=0;
    uint8_t v=p->result;
    if(action==START){start(p);return;}
    if(action==WAIT){p->pins.d=(uint8_t)(p->address>>16);return;}
    if(action!=RETIRE)return;
    count_cycle(&p->count,p->kind,p->wait_cycles);
    count_cycle(&p->lifetime,p->kind,p->wait_cycles);
    p->pins.vda=p->pins.vpa=p->pins.select_ram=false;
    if(p->kind==A826_CPU_OPCODE||p->kind==A826_CPU_OPERAND)p->pc++;
    switch(p->state) {
    case FETCH:
        p->opcode=v;
        switch(v) {
        case 0x18:p->c=false;internal(p,IMPLIED);break;
        case 0xfb:{bool e=p->e;p->e=p->c;p->c=e;if(p->e)p->m=p->x=true;internal(p,IMPLIED);break;}
        case 0xc2:fetch(p,REP_OPERAND);break;
        case 0x58:case 0x78:case 0x1b:
            if(!p->guest_mode||p->e)p->error=true;
            else internal(p,IMPLIED);
            break;
        case 0x48:case 0x68:case 0x40:
            if(!p->guest_mode||p->e||p->m||p->x)p->error=true;
            else if(v==0x48)internal(p,PUSH_A_INTERNAL);
            else if(v==0x68)internal(p,PULL_A_INTERNAL1);
            else if(!p->in_irq)p->error=true;
            else internal(p,RTI_INTERNAL1);
            break;
        case 0x69:
            if(!p->guest_mode||p->d||p->e||p->m||p->x)p->error=true;
            else fetch(p,IMM_LO);
            break;
        case 0x29:
            if(!p->guest_mode||p->e||p->m||p->x)p->error=true;
            else fetch(p,IMM_LO);
            break;
        case 0x54: /* MVN: native 16-bit, RAM only */
            if(!p->guest_mode||p->e||p->m||p->x)p->error=true;
            else fetch(p,MVN_DEST);
            break;
        case 0xa2:case 0xa0:
            if(!p->guest_mode||p->e||p->m||p->x)p->error=true;
            else fetch(p,IMM_LO);
            break;
        case 0xa9:case 0x49:case 0xc9:
            if(p->e||p->m||p->x)p->error=true;
            else fetch(p,IMM_LO);
            break;
        case 0xcf: /* CMP long, guest native 16-bit subset */
            if(!p->guest_mode||p->e||p->m||p->x)p->error=true;
            else fetch(p,LONG_LO);
            break;
        case 0xaf:case 0x8f:
            if(p->e||p->m||p->x)p->error=true;
            else fetch(p,LONG_LO);
            break;
        case 0x90:case 0xb0:case 0xf0:
            if(!p->guest_mode)p->error=true;
            else fetch(p,BRANCH_OPERAND);
            break;
        case 0xd0:case 0x80:fetch(p,BRANCH_OPERAND);break;
        /* STP is the diagnostic failure sentinel, not implemented STP. */
        default:p->error=true;break;
        }
        break;
    case IMPLIED:
        if(p->opcode==0x58)p->i=false;
        else if(p->opcode==0x78)p->i=true;
        else if(p->opcode==0x1b)p->s=p->acc;
        finish(p);break;
    case REP_INTERNAL:finish(p);break;
    case REP_OPERAND:
        if(!p->e){if(v&0x20)p->m=false;if(v&0x10)p->x=false;}
        internal(p,REP_INTERNAL);break;
    case IMM_LO:p->lo=v;fetch(p,IMM_HI);break;
    case IMM_HI:{
        uint16_t val=(uint16_t)((uint16_t)v<<8)|p->lo;
        if(p->opcode==0xa9){p->acc=val;nz(p);}
        else if(p->opcode==0xa2||p->opcode==0xa0){
            if(p->opcode==0xa2)p->xreg=val;else p->yreg=val;
            p->z=val==0;p->n=(val&0x8000)!=0;
        }
        else if(p->opcode==0x49){p->acc^=val;nz(p);}
        else if(p->opcode==0x29){p->acc&=val;nz(p);}
        else if(p->opcode==0x69){
            uint32_t sum=(uint32_t)p->acc+val+(p->c?1u:0u);
            uint16_t result=(uint16_t)sum;
            p->v=(~(p->acc^val)&(p->acc^result)&0x8000u)!=0;
            p->c=sum>65535u;p->acc=result;nz(p);
        }
        else {p->z=p->acc==val;p->c=p->acc>=val;p->n=((uint16_t)(p->acc-val)&0x8000)!=0;}
        finish(p);break;
    }
    case MVN_DEST:p->dbr=v;fetch(p,MVN_SRC);break;
    case MVN_SRC:{
        uint32_t src=((uint32_t)v<<16)|p->xreg;
        p->ea=((uint32_t)p->dbr<<16)|p->yreg;
        if(!a826_ram_select(src)||!a826_ram_select(p->ea)){p->error=true;break;}
        launch(p,MVN_READ,A826_CPU_READ,src,0);break;
    }
    case MVN_READ:launch(p,MVN_WRITE,A826_CPU_WRITE,p->ea,v);break;
    case MVN_WRITE:launch(p,MVN_IDLE1,A826_CPU_INTERNAL,p->ea,0);break;
    case MVN_IDLE1:launch(p,MVN_IDLE2,A826_CPU_INTERNAL,p->ea,0);break;
    case MVN_IDLE2:
        p->xreg++;p->yreg++;p->acc--;
        if(p->acc==0xffff)finish(p);
        else {p->pc=(uint16_t)(p->pc-3);next_instruction(p);}
        break;
    case LONG_LO:p->lo=v;fetch(p,LONG_HI);break;
    case LONG_HI:p->hi=v;fetch(p,LONG_BANK);break;
    case LONG_BANK:
        p->bank=v;p->ea=((uint32_t)v<<16)|((uint32_t)p->hi<<8)|p->lo;
        if(!p->guest_mode&&p->ea!=0x020000&&p->ea!=0x020002){p->error=true;break;}
        if(p->guest_mode&&!((a826_ram_select(p->ea)&&a826_ram_select(p->ea+1))||
            (a826_video_io_select(p->ea)&&a826_video_io_select(p->ea+1)))){p->error=true;break;}
        launch(p,DATA_LO,p->opcode==0x8f?A826_CPU_WRITE:A826_CPU_READ,p->ea,(uint8_t)p->acc);break;
    case DATA_LO:
        if(p->opcode==0xaf||p->opcode==0xcf)p->lo=v;
        launch(p,DATA_HI,p->opcode==0x8f?A826_CPU_WRITE:A826_CPU_READ,p->ea+1,(uint8_t)(p->acc>>8));break;
    case DATA_HI:
        if(p->opcode==0xaf){
            p->acc=(uint16_t)((uint16_t)v<<8)|p->lo;nz(p);
            if(!p->guest_mode&&p->acc!=(p->ea==0x020000?0x1234:0xb76e))p->error=true;
        }else if(p->opcode==0xcf){
            uint16_t val=(uint16_t)((uint16_t)v<<8)|p->lo;
            p->z=p->acc==val;p->c=p->acc>=val;p->n=((uint16_t)(p->acc-val)&0x8000)!=0;
        }
        finish(p);break;
    case BRANCH_OPERAND:
        p->lo=v;
        if(p->opcode==0x80||(p->opcode==0xd0&&!p->z)||(p->opcode==0xf0&&p->z)||
            (p->opcode==0x90&&!p->c)||(p->opcode==0xb0&&p->c))internal(p,BRANCH_INTERNAL);
        else finish(p);
        break;
    case BRANCH_INTERNAL:
        p->pc=(uint16_t)(p->pc+(p->lo>=128?(int)p->lo-256:p->lo));
        if(p->opcode==0x80){
            if(!p->guest_mode&&(p->pc!=0xe004||p->acc!=0xb76e||!p->z))p->error=true;
            p->count.loops++;p->lifetime.loops++;
        }
        finish(p);break;
    case IRQ_DUMMY:internal(p,IRQ_INTERNAL);break;
    case IRQ_INTERNAL:push(p,IRQ_PBR,p->pbr);break;
    case IRQ_PBR:p->s--;push(p,IRQ_PCH,(uint8_t)(p->pc>>8));break;
    case IRQ_PCH:p->s--;push(p,IRQ_PCL,(uint8_t)p->pc);break;
    case IRQ_PCL:p->s--;push(p,IRQ_P,status_byte(p));break;
    case IRQ_P:p->s--;p->i=true;p->d=false;p->pbr=0;launch(p,IRQ_VEC_LO,A826_CPU_READ,0xffee,0);break;
    case IRQ_VEC_LO:p->lo=v;launch(p,IRQ_VEC_HI,A826_CPU_READ,0xffef,0);break;
    case IRQ_VEC_HI:p->pc=(uint16_t)((uint16_t)v<<8)|p->lo;fetch(p,FETCH);break;
    case PUSH_A_INTERNAL:push(p,PUSH_A_HI,(uint8_t)(p->acc>>8));break;
    case PUSH_A_HI:p->s--;push(p,PUSH_A_LO,(uint8_t)p->acc);break;
    case PUSH_A_LO:p->s--;finish(p);break;
    case PULL_A_INTERNAL1:internal(p,PULL_A_INTERNAL2);break;
    case PULL_A_INTERNAL2:pull(p,PULL_A_LO);break;
    case PULL_A_LO:p->lo=v;pull(p,PULL_A_HI);break;
    case PULL_A_HI:p->acc=(uint16_t)((uint16_t)v<<8)|p->lo;nz(p);finish(p);break;
    case RTI_INTERNAL1:internal(p,RTI_INTERNAL2);break;
    case RTI_INTERNAL2:pull(p,RTI_P);break;
    case RTI_P:restore_status(p,v);pull(p,RTI_PCL);break;
    case RTI_PCL:p->lo=v;pull(p,RTI_PCH);break;
    case RTI_PCH:p->pc=(uint16_t)((uint16_t)v<<8)|p->lo;pull(p,RTI_PBR);break;
    case RTI_PBR:p->pbr=v;p->in_irq=false;p->irq_returns++;finish(p);break;
    default:p->error=true;break;
    }
}
