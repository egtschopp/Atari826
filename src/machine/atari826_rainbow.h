/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef ATARI826_RAINBOW_H
#define ATARI826_RAINBOW_H
#include "atari826_bus.h"
typedef struct {bool valid,art;uint32_t addr;uint16_t data;} a826_gfx_word;
typedef struct {
    bool start,invalidate,invalidate_art,layer,wide,select_bg,spr_valid;
    uint32_t map_base,row_base,sprite_addr;
    unsigned atlas_tiles,tile_count,first_word,last_word;
} a826_gfx_input;
typedef struct {
    unsigned state,limit,count,pos,base_pos,batch,sent,got,tile,bank,hi,first,last;
    uint32_t mbase,abase;
    bool wide,early_sent,map_sent,done,error;
} a826_bg_fetch;
typedef struct {
    uint16_t map_data[32],art_data[32],map_tag[32],art_tag[32];
    uint64_t valid;
    a826_gfx_word q[2];
    unsigned count;
} a826_gfx_cache;
typedef struct {bool valid,transition,release_d;uint32_t addr;} a826_admission;
typedef struct {
    a826_bg_fetch bg;
    a826_gfx_cache cache;
    a826_admission admission;
    unsigned opt,policy; /* frozen control 0/0 or selected 2/3 only */
    bool error;
} a826_rainbow;
typedef struct {
    a826_request gfx;
    a826_bus_signals bus;
    a826_gfx_word bg_req,req,rsp;
    bool prepared,speculative,blocked,src_ready,src_valid,req_ready;
    bool peek_en,peek_valid,peek_take,early_offer,prefetch_offer,boundary;
    bool dependency,pop,push,hit_take,art_valid;
    uint32_t peek_addr;
    uint16_t peek_data;
    unsigned art_tile,art_bank,art_pos,art_word;
    unsigned fill_index;
} a826_gfx_signals;
/* Native graphics engine, no pixel compositor. Word addresses. */
bool a826_rainbow_init(a826_rainbow *g,unsigned opt,unsigned policy);
bool a826_rainbow_layer(unsigned page,unsigned atlas,bool wide,unsigned first_rows,
                         unsigned row,uint32_t *map,uint32_t *art);
bool a826_rainbow_sprite(unsigned page,unsigned slots,unsigned id,unsigned row,
                         unsigned word,uint32_t *addr);
a826_gfx_signals a826_rainbow_eval(const a826_rainbow *g,const a826_bus *bus,
                                 bool reset,a826_request cpu,a826_gfx_input in);
void a826_rainbow_edge(a826_rainbow *g,bool reset,a826_gfx_input in,a826_gfx_signals s);
#endif
