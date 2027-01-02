/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef ATARI826_MACHINE_H
#define ATARI826_MACHINE_H
#include <stddef.h>
#include "atari826_cpu816.h"
#include "atari826_video_regs.h"

/* Single owner, nominal 1992 trial console only. State is public for
 * read-only debugging/qualification; callers must not mutate live devices.
 * Allocate with create, never copy/move (bus.ram points into this object). */
typedef struct {
    a826_clock clock;
    a826_bus bus;
    a826_cpu816 cpu;
    a826_rainbow rainbow;
    a826_video video;
    a826_video_regs regs;
    uint16_t ram[A826_RAM_WORDS];
    uint64_t post, ticks;
    uint8_t joystick_pins; /* external logical contacts, active-high host mask */
    bool started, error;
} a826_machine;

/* Old-state observations plus the pixel emitted during this batch.
 * These fields are host instrumentation, not extra hardware registers. */
typedef struct {
    a826_event event;
    a826_pixel pixel;
    a826_request cpu_req,io_req;
    a826_gfx_signals gfx;
    unsigned old_owner,old_refresh_row,old_cpu_wait,old_cpu_kind;
    uint32_t old_byte_addr,old_io_addr;
    bool reset,leading_blank,old_write,old_io_inflight,old_io_busy,old_io_write;
    bool old_cpu_active,old_stall,old_irq,refresh_retired;
} a826_observation;

a826_machine *a826_machine_create(uint64_t phase);
void a826_machine_destroy(a826_machine *m);
/* Pre-start physical RAM preload only. Exact 512 KiB little-endian bytes
 * for the full image; no guest MMIO or cartridge/ROM mapping. */
bool a826_machine_load(a826_machine *m,const uint8_t *bytes,size_t size);
/* Change external contact levels between timestamp batches. No time
 * advance or direct guest register write. Next leading VBLANK samples. */
bool a826_machine_joystick(a826_machine *m,unsigned pressed);
/* One entire timestamp batch; zero on success, -1 on invalid/device error.
 * No host pacing and no implicit instruction, scanline or frame reset.
 * obs may be NULL. Stopping calls to step freezes all virtual time. */
int a826_machine_step(a826_machine *m,a826_observation *obs);
/* Host qualification-only end-of-run drain, not a guest-visible command.
 * Stop video/CPU issuing new work exactly as CSI-08 reference fixture.
 * Only permitted at a complete frame boundary; do not resume after drain. */
bool a826_machine_fixture_stop(a826_machine *m);
bool a826_machine_fixture_drained(const a826_machine *m);
#endif
