/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef ATARI826_BUS_H
#define ATARI826_BUS_H
#include "atari826_clock.h"
#include <stdbool.h>
#define A826_RAM_WORDS 262144u
enum { A826_OWNER_CPU=1, A826_OWNER_GFX=2, A826_OWNER_REFRESH=4 };
typedef struct {
    bool req, write;
    uint32_t addr; /* local word address */
    uint8_t lanes;
    uint16_t data;
} a826_request;
typedef struct {
    uint16_t a;
    uint8_t d; /* bank at rise, write byte at fall */
    bool vda,vpa,rwb,select_ram; /* select is externally decoded */
} a826_cpu_pins;
typedef struct {
    unsigned state,power_ticks,init_cycles,row_age,refresh_row,open_page;
    unsigned dram_addr,column,mask;
    bool init_done,page_valid,is_refresh,is_write,done;
    bool ras_n,lcas_n,ucas_n,we_n,oe_n,dq_drive;
    uint16_t saved_data,dq_out,rdata;
    unsigned owner,completed_owner,cpu_wait,cpu_run,refresh_ticks;
    bool last_cpu,refresh_pending,refresh_overrun;
} a826_dram;
typedef struct {
    bool selected,saved_write,busy,fall_toggle,read_toggle,req_meta,req_sync;
    bool inflight,ack_toggle,ack_meta,rdy_low;
    uint32_t byte_addr;
    uint8_t saved_data,response,cpu_d_out;
} a826_bridge;
typedef struct {
    a826_dram dram;
    a826_bridge bridge;
    uint16_t *ram; /* caller-owned 512 KiB; no direct guest bypass */
    uint64_t now,cas_due,dq_due;
    uint32_t cas_addr;
    uint8_t cas_mask;
    bool cas_write;
    uint16_t cas_data,read_latch,dq_read;
} a826_bus;
typedef struct {
    unsigned candidate,grant;
    bool complete_now,chain_ok,ready,cpu_urgent,cpu_page_hit;
    a826_request selected;
    uint16_t dq;
} a826_bus_signals;
void a826_bus_init(a826_bus *b,uint16_t ram[A826_RAM_WORDS]);
/* All bits of the bank are checked before truncation. */
bool a826_ram_select(uint32_t byte_address);
a826_request a826_bridge_request(const a826_bridge *b,bool reset);
bool a826_bridge_oe(const a826_bridge *b,bool reset,bool phi2);
a826_bus_signals a826_bus_eval(const a826_bus *b,bool reset,a826_request cpu,a826_request gfx);
void a826_bus_advance(a826_bus *b,uint64_t time);
void a826_bus_memory_edge(a826_bus *b,bool reset,a826_request cpu,a826_bus_signals s);
/* Compute bridge next state from OLD snapshot on all simultaneous edges. */
a826_bridge a826_bridge_next(a826_bridge p,unsigned edges,bool reset,a826_cpu_pins pins,
                              bool grant,bool retire,uint16_t data);
/* Native integrated path: memory and bridge observe the same old state. */
void a826_bus_step(a826_bus *b,a826_event event,bool reset,a826_cpu_pins pins,a826_request gfx);
#endif
