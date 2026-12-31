/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_rainbow.h"
#include <string.h>
enum { IDLE, PRE, MAP, ART };
#define WORD_MASK 0x3ffffu
static bool valid_slot(const a826_gfx_cache *c,unsigned i){return ((c->valid>>i)&1)!=0;}
static unsigned map_index(uint32_t a,uint32_t base,bool layer)
{
    if(a>=base&&!layer&&a-base<16)return a&15;
    if(a>=base&&layer&&a-base<8)return 16+(a&7);
    return 24+(a&7);
}
static unsigned idx(a826_gfx_word w,a826_gfx_input in)
{
    return w.art?32+(w.addr&31):map_index(w.addr,in.map_base,in.layer);
}
bool a826_rainbow_init(a826_rainbow *g,unsigned opt,unsigned policy)
{
    memset(g,0,sizeof *g);g->opt=opt;g->policy=policy;
    return (opt==0&&policy==0)||(opt==2&&policy==3);
}
bool a826_rainbow_layer(unsigned page,unsigned atlas,bool wide,unsigned first_rows,
                        unsigned row,uint32_t *map,uint32_t *art)
{
    unsigned stride=atlas*(wide?4u:2u),height=wide?16:8;
    if(!map||!art||page>WORD_MASK||(page&511)||!atlas||atlas>4096||
        !first_rows||first_rows>height||row>=height||
        stride*first_rows>448||stride*(height-first_rows)>512||
        page+(first_rows==height?511:1023)>WORD_MASK)return false;
    *map=page;*art=page+(row<first_rows?64+stride*row:512+stride*(row-first_rows));
    return true;
}
bool a826_rainbow_sprite(unsigned page,unsigned slots,unsigned id,unsigned row,
                         unsigned word,uint32_t *addr)
{
    if(!addr||page>WORD_MASK||(page&511)||(slots!=4&&slots!=20)||id>=slots||
       row>=16||word>=4||page+(slots==4?511:1535)>WORD_MASK)return false;
    *addr=page+(id>>2)*256+row*16+(id&3)*4+word;return true;
}
static unsigned batch_len(unsigned n){return n<8?n:8;}
static unsigned stride(const a826_bg_fetch *b){return b->wide?4:2;}
static bool desc_valid(a826_gfx_input i)
{
    return i.tile_count&&i.tile_count<=127&&i.atlas_tiles&&i.atlas_tiles<=4096&&
        i.first_word<=3&&i.last_word<=3&&(i.wide||(i.first_word<=1&&i.last_word<=1))&&
        (i.tile_count!=1||i.first_word<=i.last_word)&&
        i.map_base<=WORD_MASK&&i.row_base<=WORD_MASK&&i.map_base+i.tile_count-1<=WORD_MASK;
}
a826_gfx_signals a826_rainbow_eval(const a826_rainbow *g,const a826_bus *bus,
                                  bool reset,a826_request cpu,a826_gfx_input in)
{
    const a826_bg_fetch *b=&g->bg;const a826_gfx_cache *c=&g->cache;
    a826_admission a=g->admission;
    a826_gfx_signals s={0};
    bool next=b->pos+1<b->count&&b->pos+1<b->base_pos+b->batch;
    s.peek_en=(b->state==PRE&&b->sent==b->batch)||(b->state==ART&&next);
    s.peek_addr=(b->mbase+(b->state==PRE?b->base_pos:b->pos+1))&WORD_MASK;
    /* For OPT 0/2, the borrowed map port is available whenever the peek
       is enabled: PRE has finished issuing maps, ART requests art only. */
    unsigned mi=map_index(s.peek_addr,in.map_base,in.layer);
    unsigned i0=idx(c->q[0],in),i1=idx(c->q[1],in);
    bool peek_pending=(c->count&&!c->q[0].art&&i0==mi)||
                      (c->count==2&&!c->q[1].art&&i1==mi);
    s.peek_valid=!reset&&!in.invalidate&&!in.invalidate_art&&in.select_bg&&s.peek_en&&
        !peek_pending&&valid_slot(c,mi)&&c->map_tag[mi]==s.peek_addr>>3;
    s.peek_data=c->map_data[mi];
    uint32_t peek_base=b->abase+stride(b)*(s.peek_data&4095);
    bool peek_safe=s.peek_valid&&(s.peek_data&4095)<b->limit&&peek_base+stride(b)-1<=WORD_MASK;
    s.prefetch_offer=(g->opt&2)&&b->state==PRE&&b->sent==b->batch&&!b->early_sent&&peek_safe;
    s.early_offer=s.prefetch_offer||(b->state==ART&&b->sent>b->hi&&!b->early_sent&&next&&peek_safe);
    uint32_t art_base=b->abase+stride(b)*b->tile;
    switch(b->state){
    case PRE:
        s.bg_req=(a826_gfx_word){b->sent<b->batch||s.prefetch_offer,
            (g->opt&2)&&b->sent==b->batch,
            s.prefetch_offer?peek_base+(b->pos==0?b->first:0):b->mbase+b->base_pos+b->sent,0};break;
    case MAP:s.bg_req=(a826_gfx_word){!b->map_sent,false,b->mbase+b->pos,0};break;
    case ART:s.bg_req=(a826_gfx_word){b->sent<=b->hi||s.early_offer,true,
            s.early_offer?peek_base:art_base+b->sent,0};break;
    default:break;
    }
    s.bg_req.addr&=WORD_MASK;
    s.req=in.select_bg?s.bg_req:(a826_gfx_word){in.spr_valid,true,in.sprite_addr,0};

    s.prepared=!reset&&a.valid;s.speculative=s.prepared&&a.transition;
    bool eligible=g->policy==0||(!cpu.req&&!bus->dram.refresh_pending&&
        bus->dram.owner==A826_OWNER_GFX&&bus->dram.page_valid&&bus->dram.open_page==(a.addr>>9));
    s.blocked=s.speculative&&!eligible;
    s.gfx=(a826_request){s.prepared&&!s.blocked,false,a.addr,3,0};
    s.bus=a826_bus_eval(bus,reset,cpu,s.gfx);
    bool grant=s.bus.grant==A826_OWNER_GFX;
    s.src_ready=!reset&&(!a.valid||grant);
    bool mem_rsp=!reset&&bus->dram.done&&bus->dram.completed_owner==A826_OWNER_GFX;
    s.pop=mem_rsp&&c->count!=0;s.fill_index=i0;
    unsigned remain=c->count-s.pop;
    unsigned index=idx(s.req,in);
    bool conflict=(remain&&index==(s.pop?i1:i0))||(remain==2&&index==i1);
    unsigned ri=index&31;
    bool tag=s.req.art?c->art_tag[ri]==s.req.addr>>5:c->map_tag[ri]==s.req.addr>>3;
    bool hit=(s.pop&&index==i0)?s.req.addr==c->q[0].addr:valid_slot(c,index)&&tag;
    bool enable=!reset&&!in.invalidate&&!in.invalidate_art;
    s.hit_take=enable&&s.req.valid&&!c->count&&hit;
    s.src_valid=enable&&s.req.valid&&!hit&&!conflict&&remain<2;
    s.push=s.src_valid&&s.src_ready;
    s.req_ready=s.hit_take||s.push;
    s.rsp=s.pop?c->q[0]:s.req;
    s.rsp.valid=!reset&&(s.pop||s.hit_take);
    s.rsp.data=s.pop?bus->dram.rdata:(s.req.art?c->art_data[ri]:c->map_data[ri]);
    s.dependency=s.req.valid&&(conflict||(hit&&c->count));
    /* Background receives only its own response. */
    bool bg_rsp=s.rsp.valid&&in.select_bg;
    s.peek_take=s.peek_en&&s.peek_valid&&bg_rsp&&
        ((b->state==PRE&&!s.rsp.art&&b->got+1==b->batch)||
         (b->state==ART&&s.rsp.art&&b->got==b->hi));
    s.boundary=(g->opt&2)&&b->state==PRE&&bg_rsp&&!s.rsp.art&&b->got+1==b->batch;
    s.art_valid=b->state==ART&&bg_rsp&&s.rsp.art;
    s.art_tile=b->tile;s.art_bank=b->bank;s.art_pos=b->pos;s.art_word=b->got&3;
    return s;
}
static void load_peek(a826_bg_fetch *n,const a826_bg_fetch *p,a826_gfx_signals s,unsigned pos,bool take)
{
    unsigned tile=s.peek_data&4095;
    if(tile>=p->limit||p->abase+stride(p)*tile+stride(p)-1>WORD_MASK){
        n->error=n->done=true;n->state=IDLE;return;
    }
    n->tile=tile;n->bank=s.peek_data>>12;n->hi=pos==p->count-1?p->last:stride(p)-1;
    n->sent=(pos==0?p->first:0)+(p->early_sent||(s.early_offer&&take));
    n->got=pos==0?p->first:0;n->early_sent=false;n->state=ART;
}
void a826_rainbow_edge(a826_rainbow *g,bool reset,a826_gfx_input in,a826_gfx_signals s)
{
    if(reset){unsigned opt=g->opt,policy=g->policy;(void)a826_rainbow_init(g,opt,policy);return;}
    a826_bg_fetch p=g->bg,n=p; a826_gfx_cache *c=&g->cache;
    a826_admission a=g->admission;
    bool take=s.bg_req.valid&&s.req_ready&&in.select_bg;
    bool rsp=s.rsp.valid&&in.select_bg;
    n.done=false;
    switch(p.state){
    case IDLE:
        if(in.start){
            n.error=false;
            if(!desc_valid(in))n.error=n.done=true;
            else{
                n.mbase=in.map_base;n.abase=in.row_base;n.limit=in.atlas_tiles;n.count=in.tile_count;
                n.wide=in.wide;n.first=in.first_word;n.last=in.last_word;
                n.pos=n.base_pos=0;n.batch=batch_len(in.tile_count);n.sent=n.got=0;
                n.early_sent=false;n.state=PRE;
            }
        }break;
    case PRE:
        if(take){if(s.prefetch_offer)n.early_sent=true;else n.sent=p.sent+1;}
        if(rsp){
            if(s.rsp.art||s.rsp.addr!=p.mbase+p.base_pos+p.got)n.error=true;
            n.got=p.got+1;
            if(p.got+1==p.batch){
                if(s.peek_take)load_peek(&n,&p,s,p.pos,take);
                else {n.state=MAP;n.map_sent=false;}
            }
        }break;
    case MAP:
        if(take)n.map_sent=true;
        if(rsp){
            unsigned tile=s.rsp.data&4095;
            if(s.rsp.art||s.rsp.addr!=p.mbase+p.pos||tile>=p.limit||
               p.abase+stride(&p)*tile+stride(&p)-1>WORD_MASK){
                n.error=n.done=true;n.state=IDLE;
            }else {
                n.tile=tile;n.bank=s.rsp.data>>12;n.hi=p.pos==p.count-1?p.last:stride(&p)-1;
                n.sent=n.got=p.pos==0?p.first:0;n.early_sent=false;n.state=ART;
            }
        }break;
    case ART:
        if(take){if(s.early_offer)n.early_sent=true;else n.sent=p.sent+1;}
        if(rsp){
            if(!s.rsp.art||s.rsp.addr!=p.abase+stride(&p)*p.tile+p.got)n.error=true;
            if(p.got==p.hi){
                if(p.pos==p.count-1){n.state=IDLE;n.done=true;}
                else {
                    n.pos=p.pos+1;
                    if(p.pos+1==p.base_pos+p.batch){
                        n.base_pos=p.pos+1;n.batch=batch_len(p.count-p.pos-1);
                        n.sent=n.got=0;n.early_sent=false;n.state=PRE;
                    }else if(s.peek_take)load_peek(&n,&p,s,p.pos+1,take);
                    else{n.state=MAP;n.map_sent=false;}
                }
            }else n.got=p.got+1;
        }break;
    }
    if((in.invalidate||in.invalidate_art)&&c->count==0){
        if(in.invalidate)c->valid=0;else c->valid&=UINT64_C(0xffffffff);
    }
    if(s.pop){
        unsigned i=s.fill_index&31;
        if(c->q[0].art){c->art_data[i]=s.rsp.data;c->art_tag[i]=(uint16_t)(c->q[0].addr>>5);}
        else{c->map_data[i]=s.rsp.data;c->map_tag[i]=(uint16_t)(c->q[0].addr>>3);}
        c->valid|=UINT64_C(1)<<s.fill_index;
    }
    if(s.push&&s.pop){
        if(c->count==1)c->q[0]=s.req;
        else{c->q[0]=c->q[1];c->q[1]=s.req;}
    }else if(s.push){
        if(c->count>=2)g->error=true;
        else c->q[c->count++]=s.req;
    }else if(s.pop){c->q[0]=c->q[1];c->count--;}
    a.release_d=s.boundary;
    if(s.push){a.addr=s.req.addr;a.valid=true;a.transition=in.select_bg&&s.prefetch_offer;}
    else if(s.gfx.req&&s.bus.grant==A826_OWNER_GFX){a.valid=false;a.transition=false;}
    else if(g->admission.release_d)a.transition=false;
    g->bg=n;g->admission=a;
}
