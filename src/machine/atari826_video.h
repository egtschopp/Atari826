/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef ATARI826_VIDEO_H
#define ATARI826_VIDEO_H
#include "atari826_rainbow.h"
#define A826_WIDTH 320u
#define A826_HEIGHT 200u
#define A826_HTOTAL 424u
#define A826_VTOTAL 262u
#define A826_PIXEL_TICKS 3u
#define A826_LINE_TICKS (A826_HTOTAL*A826_PIXEL_TICKS)
#define A826_TILE_ROWS 13u
#define A826_VIDEO_SPRITES 4u
typedef struct {
    int x,y;
    unsigned id,bank;
    bool hflip,vflip,enable;
} a826_video_sprite;
typedef struct {
    uint32_t layer_page[2][A826_TILE_ROWS];
    unsigned atlas_tiles;
    uint32_t sprite_page;
    a826_video_sprite sprite[A826_VIDEO_SPRITES];
    uint16_t palette[256]; /* resident RGB555, frozen for the trial */
} a826_video_scene;
typedef struct {
    uint8_t lines[2][A826_WIDTH]; /* 640 B indexed ping-pong payload */
    unsigned front,scan_y,line_tick,frames,fetch_y,ready_y,fetch_frame,ready_frame;
    unsigned phase,layer,sprite_sent,sprite_done,art_words,fetch_ticks;
    bool running,fetch_active,ready,line_visible,display_valid,error;
    a826_gfx_input input;
    uint64_t pixels,active_lines,underruns,skipped,late_budget,discarded,completed;
    uint64_t background_words,sprite_words,transparent_pixels,clipped_pixels;
    unsigned max_fetch_ticks;
} a826_video;
typedef struct {
    bool valid;
    unsigned x,y,frame;
    uint8_t index;
    uint16_t rgb555;
} a826_pixel;
void a826_video_init(a826_video *v);
/* Scene setup is immutable while running; no guest register ABI. */
bool a826_video_scene_valid(const a826_video_scene *scene);
/* Call BEFORE rising-edge evaluation. Performs boundary selection,
 * schedules next-line work; never changes bus/engine state. */
a826_pixel a826_video_begin_edge(a826_video *v,const a826_video_scene *scene,const a826_rainbow *g);
/* Sample old graphics outputs, before committing engine states. */
void a826_video_end_edge(a826_video *v,const a826_video_scene *scene,a826_gfx_signals s);
/* Packed little-endian bytes, high nibble first (AtariGL INDEX4). */
unsigned a826_video_nibble(uint16_t word,unsigned p);
#endif
