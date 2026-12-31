#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define MODE_ID 0x01020304UL
#define POOL 0x40000UL
static void mock_caps(AGLCapDevice *d,AGLCapMode *m)
{
    AGLCapDeviceInfo i;
    memset(&i,0,sizeof i);memset(m,0,2*sizeof *m);
    i.major=1;i.minor=0;i.evidence=AGL_CAP_DRIVER;i.memory=AGL_CAP_MEMORY_SHARED;
    i.graphics_pool_bytes.known=1;i.graphics_pool_bytes.value=POOL;
    m[0].id=MODE_ID;m[0].width=320;m[0].height=240;m[0].scanout_format=AGL_RGB555;
    m[0].native_mode=AGL_CAP_AVAILABLE;
    m[1]=m[0];m[1].id=2;m[1].native_mode=AGL_CAP_UNKNOWN;
    assert(agl_caps_init(d,&i,m,2)==AGL_OK);
}
static void wr(AGLRB *r,unsigned int off,unsigned int val)
{
    assert(agl_rb_write8(r,off,val)==AGL_OK);
}
static unsigned int rd(const AGLRB *r,unsigned int off)
{
    unsigned int val=999;
    assert(agl_rb_read8(r,off,&val)==AGL_OK && val<=255);
    return val;
}
static void write32(AGLRB *r,unsigned int off,unsigned long val)
{
    unsigned int i;
    for(i=0;i<4;++i) {wr(r,off+i,(unsigned int)(val%256UL));val/=256UL;}
}
static unsigned long read32(const AGLRB *r,unsigned int off)
{
    return (unsigned long)rd(r,off)+256UL*rd(r,off+1)+65536UL*rd(r,off+2)+16777216UL*rd(r,off+3);
}
static void stage(AGLRB *r,unsigned long addr)
{
    write32(r,AGL_RB_MODE,MODE_ID);write32(r,AGL_RB_LIST_ADDR,addr);
    write32(r,AGL_RB_LIST_BYTES,64);write32(r,AGL_RB_PALETTE_ADDR,0x20000UL);
    write32(r,AGL_RB_PALETTE_BYTES,512);
    wr(r,AGL_RB_BACKGROUND,0x34);wr(r,AGL_RB_BACKGROUND+1,0x12);
    wr(r,AGL_RB_FLAGS,AGL_RB_ENABLE);
}
static void clear_stage(AGLRB *r)
{
    unsigned int a;
    for(a=AGL_RB_MODE;a<=AGL_RB_FLAGS;++a) wr(r,a,0);
}
static void ack(AGLRB *r)
{
    wr(r,AGL_RB_IRQ_PENDING,AGL_RB_IRQ_ALL);
}
static void directed(void)
{
    AGLCapDevice d,ref;
    AGLCapMode m[2],vm;
    AGLRB r;
    AGLRBFrame f;
    unsigned long id;
    unsigned int c=333,i;
    mock_caps(&d,m);
    assert(agl_rb_init(&r,&d,0x1234)==AGL_OK);
    assert(agl_caps_reference_init(&ref,&vm)==AGL_OK);
    assert(agl_rb_init(&r,&ref,1)==AGL_INVALID_ARGUMENT && r.caps==&d);
    assert(rd(&r,0)==0x52 && rd(&r,1)==0x4e && rd(&r,2)==0x42 && rd(&r,3)==0x57);
    assert(rd(&r,4)==1 && rd(&r,5)==0 && rd(&r,6)==0x34 && rd(&r,7)==0x12);
    assert(rd(&r,0x0d)==0 && rd(&r,0x27)==0 && rd(&r,AGL_RB_COMMAND)==0);
    assert(agl_rb_read8(&r,64,&c)==AGL_INVALID_ARGUMENT && c==333);
    assert(agl_rb_get_current(&r,&f,&id)==AGL_NOT_READY);
    stage(&r,0x18000UL);
    assert(read32(&r,AGL_RB_MODE)==MODE_ID && rd(&r,AGL_RB_LIST_ADDR+1)==0x80);
    wr(&r,AGL_RB_COMMAND,AGL_RB_CMD_SUBMIT);
    assert(rd(&r,AGL_RB_STATUS)==AGL_RB_STAT_PENDING);
    assert(read32(&r,AGL_RB_SNAP_PENDING)==0); /* stale until explicit snapshot */
    wr(&r,AGL_RB_COMMAND,AGL_RB_CMD_SNAPSHOT);
    assert(read32(&r,AGL_RB_SNAP_PENDING)==1 && read32(&r,AGL_RB_SNAP_ISSUED)==1);
    /* Partial multi-byte staging updates are invisible to queued descriptor. */
    wr(&r,AGL_RB_LIST_ADDR+1,0x44);
    assert(r.pending.list_addr==0x18000UL);
    assert(agl_rb_write8(&r,AGL_RB_COMMAND,AGL_RB_CMD_SUBMIT)==AGL_BUSY);
    assert(agl_rb_write8(&r,AGL_RB_ID,0)==AGL_INVALID_ARGUMENT);
    assert(rd(&r,AGL_RB_ERROR)==AGL_RB_ERR_BUSY); /* first sticky */
    assert(!agl_rb_irq_asserted(&r));
    wr(&r,AGL_RB_IRQ_MASK,AGL_RB_IRQ_ERROR|AGL_RB_IRQ_LATCH);
    assert(agl_rb_irq_asserted(&r));
    wr(&r,AGL_RB_IRQ_PENDING,AGL_RB_IRQ_ERROR);
    assert(!agl_rb_irq_asserted(&r) && rd(&r,AGL_RB_ERROR)==0);
    assert(agl_rb_vblank(&r)==AGL_OK);
    assert(agl_rb_vblank(&r)==AGL_BUSY);
    assert(agl_rb_get_current(&r,&f,&id)==AGL_OK && id==1 && f.mode==MODE_ID);
    assert(f.list_addr==0x18000UL && f.list_bytes==64 && f.palette_addr==0x20000UL &&
           f.palette_bytes==512 && f.background==0x1234 && f.flags==AGL_RB_ENABLE);
    assert(read32(&r,AGL_RB_SNAP_PENDING)==1 && read32(&r,AGL_RB_SNAP_CURRENT)==0);
    assert(agl_rb_irq_asserted(&r));
    wr(&r,AGL_RB_IRQ_PENDING,AGL_RB_IRQ_LATCH);
    assert(!agl_rb_irq_asserted(&r) && rd(&r,AGL_RB_IRQ_PENDING)==AGL_RB_IRQ_VBLANK);
    assert(agl_rb_underrun(&r)==AGL_NOT_READY);
    assert(agl_rb_active(&r)==AGL_OK && agl_rb_active(&r)==AGL_NOT_READY);
    assert(agl_rb_underrun(&r)==AGL_OK && (rd(&r,AGL_RB_IRQ_PENDING)&AGL_RB_IRQ_UNDERRUN));
    stage(&r,0x19000UL);wr(&r,AGL_RB_COMMAND,AGL_RB_CMD_SUBMIT);
    assert(agl_rb_get_current(&r,&f,&id)==AGL_OK && id==1);
    /* Complete blanking envelope staged while second descriptor pending. */
    clear_stage(&r);assert(agl_rb_vblank(&r)==AGL_OK);
    assert(agl_rb_get_current(&r,&f,&id)==AGL_OK && id==2 && f.list_addr==0x19000UL);
    wr(&r,AGL_RB_COMMAND,AGL_RB_CMD_SNAPSHOT);
    assert(read32(&r,AGL_RB_SNAP_RETIRED)==1 && read32(&r,AGL_RB_SNAP_VBLANKS)==2);
    /* A submit during VBLANK is too late for this edge. */
    wr(&r,AGL_RB_COMMAND,AGL_RB_CMD_SUBMIT);
    assert(agl_rb_get_current(&r,&f,&id)==AGL_OK && id==2);
    assert(agl_rb_active(&r)==AGL_OK && agl_rb_vblank(&r)==AGL_OK);
    assert(agl_rb_get_current(&r,&f,&id)==AGL_OK && id==3 && !f.flags);
    assert(!(rd(&r,AGL_RB_STATUS)&AGL_RB_STAT_DISPLAY));
    assert(agl_rb_active(&r)==AGL_OK && agl_rb_underrun(&r)==AGL_NOT_READY);
    wr(&r,AGL_RB_COMMAND,AGL_RB_CMD_SNAPSHOT);
    assert(read32(&r,AGL_RB_SNAP_RETIRED)==2 && read32(&r,AGL_RB_SNAP_CURRENT)==3);
    /* Repeated frame, no pending command: last retirement unchanged. */
    assert(agl_rb_vblank(&r)==AGL_OK);
    wr(&r,AGL_RB_COMMAND,AGL_RB_CMD_SNAPSHOT);
    assert(read32(&r,AGL_RB_SNAP_RETIRED)==2 && read32(&r,AGL_RB_SNAP_CURRENT)==3);
    ack(&r);
    for(i=0;i<AGL_RB_APERTURE;++i) assert(rd(&r,i)<=255);
}
static void reject(AGLRB *r,AGLResult expected,AGLRBError e)
{
    unsigned long issued=r->issued,current=r->current_id,pending=r->pending_id;
    assert(agl_rb_write8(r,AGL_RB_COMMAND,AGL_RB_CMD_SUBMIT)==expected);
    assert(r->issued==issued && r->current_id==current && r->pending_id==pending);
    assert(rd(r,AGL_RB_ERROR)==(unsigned int)e);
    ack(r);
}
static void boundaries(void)
{
    AGLCapDevice d;
    AGLCapMode m[2];
    AGLRB r;
    AGLRBFrame f;
    unsigned long id;
    mock_caps(&d,m);assert(agl_rb_init(&r,&d,0)==AGL_OK);
    stage(&r,0x18000UL);
    write32(&r,AGL_RB_MODE,2);reject(&r,AGL_UNSUPPORTED_FORMAT,AGL_RB_ERR_MODE);
    write32(&r,AGL_RB_MODE,0xffffffffUL);reject(&r,AGL_UNSUPPORTED_FORMAT,AGL_RB_ERR_MODE);
    write32(&r,AGL_RB_MODE,MODE_ID);
    wr(&r,AGL_RB_FLAGS,2);reject(&r,AGL_INVALID_ARGUMENT,AGL_RB_ERR_FORMAT);
    wr(&r,AGL_RB_FLAGS,0);reject(&r,AGL_INVALID_ARGUMENT,AGL_RB_ERR_FORMAT);
    wr(&r,AGL_RB_FLAGS,1);wr(&r,AGL_RB_BACKGROUND+1,128);
    reject(&r,AGL_INVALID_ARGUMENT,AGL_RB_ERR_FORMAT);wr(&r,AGL_RB_BACKGROUND+1,127);
    write32(&r,AGL_RB_LIST_ADDR,3);reject(&r,AGL_INVALID_ARGUMENT,AGL_RB_ERR_FORMAT);
    write32(&r,AGL_RB_LIST_ADDR,0);write32(&r,AGL_RB_LIST_BYTES,0);
    reject(&r,AGL_INVALID_ARGUMENT,AGL_RB_ERR_FORMAT);
    write32(&r,AGL_RB_LIST_BYTES,5);reject(&r,AGL_INVALID_ARGUMENT,AGL_RB_ERR_FORMAT);
    write32(&r,AGL_RB_LIST_BYTES,8);
    write32(&r,AGL_RB_LIST_ADDR,0xfffffffcUL);reject(&r,AGL_OUT_OF_BOUNDS,AGL_RB_ERR_RANGE);
    write32(&r,AGL_RB_LIST_ADDR,POOL-4);reject(&r,AGL_OUT_OF_BOUNDS,AGL_RB_ERR_RANGE);
    write32(&r,AGL_RB_LIST_BYTES,4);write32(&r,AGL_RB_PALETTE_ADDR,1);
    reject(&r,AGL_INVALID_ARGUMENT,AGL_RB_ERR_FORMAT);
    write32(&r,AGL_RB_PALETTE_ADDR,2);write32(&r,AGL_RB_PALETTE_BYTES,0);
    reject(&r,AGL_INVALID_ARGUMENT,AGL_RB_ERR_FORMAT);
    write32(&r,AGL_RB_PALETTE_BYTES,514);reject(&r,AGL_INVALID_ARGUMENT,AGL_RB_ERR_FORMAT);
    write32(&r,AGL_RB_PALETTE_BYTES,3);reject(&r,AGL_INVALID_ARGUMENT,AGL_RB_ERR_FORMAT);
    write32(&r,AGL_RB_PALETTE_BYTES,4);write32(&r,AGL_RB_PALETTE_ADDR,POOL-2);
    reject(&r,AGL_OUT_OF_BOUNDS,AGL_RB_ERR_RANGE);
    write32(&r,AGL_RB_PALETTE_BYTES,2);
    /* Exact end of pool; sequence and counter seeded to boundary values. */
    r.issued=0xfffffffeUL;r.vblanks=0xffffffffUL;
    wr(&r,AGL_RB_COMMAND,AGL_RB_CMD_SUBMIT);
    assert(agl_rb_vblank(&r)==AGL_OK && r.vblanks==0);
    assert(agl_rb_get_current(&r,&f,&id)==AGL_OK && id==0xffffffffUL &&
           f.list_addr==POOL-4 && f.palette_addr==POOL-2);
    reject(&r,AGL_OVERFLOW,AGL_RB_ERR_SEQUENCE);
    assert(agl_rb_write8(&r,AGL_RB_COMMAND,0)==AGL_INVALID_ARGUMENT && rd(&r,AGL_RB_ERROR)==AGL_RB_ERR_COMMAND);
    ack(&r);
    assert(agl_rb_write8(&r,AGL_RB_IRQ_MASK,16)==AGL_INVALID_ARGUMENT && rd(&r,AGL_RB_ERROR)==AGL_RB_ERR_ACCESS);
    ack(&r);
    assert(agl_rb_write8(&r,64,0)==AGL_INVALID_ARGUMENT);
    ack(&r);assert(agl_rb_write8(&r,AGL_RB_FLAGS,256)==AGL_INVALID_ARGUMENT);
    ack(&r);
    assert(agl_rb_write8(&r,AGL_RB_SNAP_CURRENT,0)==AGL_INVALID_ARGUMENT);
    assert(rd(&r,AGL_RB_SNAP_CURRENT)==0);
}
typedef struct {
    unsigned long issued,current,pending,vblanks,retired,stage,curaddr,pendaddr;
    unsigned long si,sc,sp,sv,sr;
    unsigned int phase,irq,mask,error,ss,sirq,se,sm;
} Oracle;
static unsigned int status(const Oracle *o)
{
    unsigned int s=0;
    if(o->pending) s+=1;
    if(o->current) s+=2;
    if(o->phase==1) s+=4;
    if(o->irq&o->mask) s+=8;
    if(o->error) s+=16;
    if(o->phase==2) s+=32;
    return s;
}
static AGLResult event(Oracle *o,unsigned int op,unsigned int step)
{
    switch(op) {
    case 0:
        if(o->pending) {if(!o->error) o->error=3;o->irq|=4;return AGL_BUSY;}
        o->pending=++o->issued;o->pendaddr=o->stage;return AGL_OK;
    case 1:
        if(o->phase==1) return AGL_BUSY;
        ++o->vblanks;o->phase=1;o->irq|=1;
        if(o->pending) {o->retired=o->current;o->current=o->pending;
            o->curaddr=o->pendaddr;o->pending=0;o->irq|=2;}
        return AGL_OK;
    case 2:
        if(o->phase!=1) return AGL_NOT_READY;
        o->phase=2;return AGL_OK;
    case 3:o->stage=0x18000UL+4UL*(step+1);return AGL_OK;
    case 4:o->si=o->issued;o->sc=o->current;o->sp=o->pending;o->sv=o->vblanks;o->sr=o->retired;
        o->ss=status(o);o->sirq=o->irq;o->se=o->error;o->sm=o->mask;return AGL_OK;
    case 5:o->mask=step%2?0:15;return AGL_OK;
    case 6:
        if(step%2) {o->irq&=~4u;o->error=0;}
        else o->irq&=~3u;
        return AGL_OK;
    default:
        if(o->phase!=2 || !o->current) return AGL_NOT_READY;
        o->irq|=8;return AGL_OK;
    }
}
static AGLResult apply(AGLRB *r,unsigned int op,unsigned int step)
{
    switch(op) {
    case 0:return agl_rb_write8(r,AGL_RB_COMMAND,AGL_RB_CMD_SUBMIT);
    case 1:return agl_rb_vblank(r);
    case 2:return agl_rb_active(r);
    case 3:return agl_rb_write8(r,AGL_RB_LIST_ADDR,4*(step+1));
    case 4:return agl_rb_write8(r,AGL_RB_COMMAND,AGL_RB_CMD_SNAPSHOT);
    case 5:return agl_rb_write8(r,AGL_RB_IRQ_MASK,step%2?0:15);
    case 6:return agl_rb_write8(r,AGL_RB_IRQ_PENDING,step%2?4:3);
    default:return agl_rb_underrun(r);
    }
}
static void schedules(void)
{
    AGLCapDevice d;
    AGLCapMode m[2];
    AGLRB r;
    AGLRBFrame f;
    Oracle o;
    unsigned long code,n,id,count=0;
    unsigned int k,op;
    AGLResult expected;
    mock_caps(&d,m);
    for(code=0;code<32768UL;++code) {
        assert(agl_rb_init(&r,&d,0)==AGL_OK);stage(&r,0x18000UL);
        memset(&o,0,sizeof o);o.stage=0x18000UL;n=code;
        for(k=0;k<5;++k) {
            op=(unsigned int)(n%8);n/=8;
            expected=event(&o,op,k);assert(apply(&r,op,k)==expected);
            assert(rd(&r,AGL_RB_STATUS)==status(&o) && rd(&r,AGL_RB_IRQ_PENDING)==o.irq);
            assert(rd(&r,AGL_RB_IRQ_MASK)==o.mask && rd(&r,AGL_RB_ERROR)==o.error);
            assert((agl_rb_irq_asserted(&r)!=0)==((o.irq&o.mask)!=0));
            assert(read32(&r,AGL_RB_SNAP_ISSUED)==o.si && read32(&r,AGL_RB_SNAP_CURRENT)==o.sc);
            assert(read32(&r,AGL_RB_SNAP_PENDING)==o.sp && read32(&r,AGL_RB_SNAP_VBLANKS)==o.sv);
            assert(read32(&r,AGL_RB_SNAP_RETIRED)==o.sr && rd(&r,AGL_RB_SNAP_STATUS)==o.ss);
            assert(rd(&r,AGL_RB_SNAP_IRQ)==o.sirq && rd(&r,AGL_RB_SNAP_ERROR)==o.se);
            assert(rd(&r,AGL_RB_SNAP_MASK)==o.sm);
            if(o.current) assert(agl_rb_get_current(&r,&f,&id)==AGL_OK && id==o.current && f.list_addr==o.curaddr);
            else assert(agl_rb_get_current(&r,&f,&id)==AGL_NOT_READY);
            if(o.pending) assert(r.pending.list_addr==o.pendaddr);
            assert(r.issued==o.issued && r.pending_id==o.pending && r.vblanks==o.vblanks && r.retired_id==o.retired);
            ++count;
        }
    }
    printf("AGL-09B: %lu independent transitions in 32768 event schedules\n",count);
}
int main(void)
{
    directed();boundaries();schedules();
    puts("AGL-09B: register bytes, staged commits, snapshot, IRQ, bounds and wrap tests passed");
    return 0;
}
