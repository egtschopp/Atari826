#ifndef ATARIGL_H
#define ATARIGL_H

#include <stddef.h>
#include <limits.h>

#if CHAR_BIT != 8
#error AtariGL flat-memory reference requires eight-bit bytes
#endif

typedef enum {
    AGL_INDEX4 = 4,
    AGL_INDEX8 = 8,
    AGL_RGB555 = 16
} AGLFormat;

typedef enum {
    AGL_OK = 0,
    AGL_INVALID_ARGUMENT,
    AGL_UNSUPPORTED_FORMAT,
    AGL_OVERFLOW,
    AGL_INSUFFICIENT_STORAGE,
    AGL_NO_TARGET,
    AGL_OUT_OF_BOUNDS,
    AGL_INVALID_COLOR,
    AGL_NO_PALETTE,
    AGL_NO_PIXEL,
    AGL_NOT_READY,
    AGL_BUSY,
    AGL_END_OF_FRAME
} AGLResult;

/* 256 RGB555 entries, little-endian bytes independent of host endian
   and unsigned int width. Payload is exactly 512 eight-bit bytes. */
#define AGL_PALETTE_ENTRIES 256u
#define AGL_PALETTE_BANKS 16u
#define AGL_BANK_ENTRIES 16u
/* Software-only sentinel: use the live source surface bank. */
#define AGL_PALETTE_INHERIT AGL_PALETTE_BANKS

typedef struct {
    unsigned char entries[AGL_PALETTE_ENTRIES][2];
} AGLPalette;

typedef struct {
    size_t width;
    size_t height;
    size_t stride;
    AGLFormat format;
    unsigned char *pixels;
    size_t capacity;
    const AGLPalette *palette;
    unsigned int palette_bank;
} AGLSurface;

/* A display instance references a rectangular part of a live surface.
   Source coordinates and screen coordinates are independent. */
typedef struct {
    const AGLSurface *source;
    long sx, sy;
    size_t width, height;
    long x, y;
    unsigned int priority;
    int key_enabled;
    unsigned int key;
    unsigned int palette_bank;
} AGLObject;

#define AGL_MAX_PRIORITY 255u

/* A raw, opaque contributing pixel. NULL object means no contribution,
   not a color; raw is then zero. Raw sample, not a resolved color. */
typedef struct {
    const AGLObject *object;
    unsigned int raw;
} AGLObjectPixel;

/* Borrowed array of references, ordered back to front on equal
   priority. Array and every referenced object must remain live. */
typedef struct {
    const AGLObject *const *objects;
    size_t count;
} AGLObjectList;

/* Scratch descriptor for the visible horizontal portion of one
   object on one scanline; caller owns scratch storage. */
typedef struct {
    const AGLObject *object;
    const unsigned char *row;
    size_t sx, left, width;
} AGLScanSpan;

/* Sequential ping-pong model, not an asynchronous hardware driver.
   next_y is the number of lines published in the current frame. */
typedef struct {
    unsigned char *buffers[2];
    size_t width, height, capacity;
    size_t next_y;
    unsigned int front;
    int ready;
} AGLLineBuffers;

/* Temporary visible region, in source and display pixel coordinates.
   An invisible object yields all zero fields. */
typedef struct {
    long sx, sy;
    long x, y;
    size_t width, height;
} AGLObjectRegion;

typedef struct {
    AGLSurface *target;
    int clip_enabled;
    long clip_left, clip_top, clip_right, clip_bottom;
} AGLContext;

/* stride == 0 requests tightly packed rows.
   The caller owns pixels; no allocation or pixel writes occur.
   Palette initially unbound, bank zero. Failed initialization
   leaves *surface unchanged. */
AGLResult agl_surface_init(AGLSurface *surface,
                           size_t width, size_t height,
                           AGLFormat format, size_t stride,
                           unsigned char *pixels, size_t capacity);

/* Initialize before binding; caller owns the context. */
AGLResult agl_context_init(AGLContext *context);

/* target must be an initialized, live surface, or NULL to unbind.
   Caller keeps the surface and its storage alive while bound.
   Binding or unbinding disables clipping. */
AGLResult agl_set_target(AGLContext *context, AGLSurface *target);

/* Pixel access uses the bound target and signed coordinates.
   INDEX4/INDEX8 colors are indices; RGB555 colors are 0..0x7fff.
   Clip-enabled writes outside the region are successful no-ops.
   Reads ignore clipping; errors preserve storage and output color. */
AGLResult agl_put_pixel(AGLContext *context, long x, long y,
                        unsigned int color);
AGLResult agl_get_pixel(const AGLContext *context, long x, long y,
                        unsigned int *color);

/* Draw a positive-length span starting at (x,y), right or down.
   Strict mode requires the entire span to fit. Clip-enabled mode
   draws only its visible portion. Errors leave storage unchanged. */
AGLResult agl_hline(AGLContext *context, long x, long y,
                    size_t length, unsigned int color);
AGLResult agl_vline(AGLContext *context, long x, long y,
                    size_t length, unsigned int color);

/* Draw an inclusive, one-pixel-wide Bresenham line.
   Strict mode requires in-bounds endpoints. Clip-enabled mode
   preserves original raster phase, discarding outside pixels.
   Reversal produces identical pixels; errors are non-mutating. */
AGLResult agl_line(AGLContext *context, long x0, long y0,
                   long x1, long y1, unsigned int color);

/* Draw an outlined or filled axis-aligned rectangle with positive
   dimensions in pixels. Strict mode requires the entire rectangle
   to fit. Clip-enabled mode preserves the original edges.
   Endpoints must be representable in long; errors are non-mutating. */
AGLResult agl_rect(AGLContext *context, long x, long y,
                   size_t width, size_t height, unsigned int color);
AGLResult agl_fill_rect(AGLContext *context, long x, long y,
                        size_t width, size_t height, unsigned int color);

/* Set a positive rectangular clipping region fully inside the target.
   Failure preserves previous clipping state. Reset restores strict mode.
   Clipped-away valid draws succeed; invalid dimensions/colors still fail. */
AGLResult agl_set_clip(AGLContext *context, long x, long y,
                       size_t width, size_t height);
AGLResult agl_reset_clip(AGLContext *context);

/* Pack five-bit components; invalid inputs preserve output. */
AGLResult agl_rgb555_pack(unsigned int red, unsigned int green,
                           unsigned int blue, unsigned int *color);

/* Palette initialization sets all entries to black. Caller owns
   palette storage. Valid writes clear bit 15; invalid input is atomic. */
AGLResult agl_palette_init(AGLPalette *palette);
AGLResult agl_palette_set(AGLPalette *palette, unsigned int index,
                           unsigned int color);
AGLResult agl_palette_get(const AGLPalette *palette, unsigned int index,
                           unsigned int *color);

/* Two addresses into the same table: bank 0..15, index 0..15. */
AGLResult agl_palette_set_banked(AGLPalette *palette, unsigned int bank,
                                 unsigned int index, unsigned int color);
AGLResult agl_palette_get_banked(const AGLPalette *palette, unsigned int bank,
                                 unsigned int index, unsigned int *color);

/* Attach a live caller-owned palette without changing pixel bytes.
   INDEX4 bank 0..15; INDEX8 bank must be zero (flat table).
   NULL with bank 0 detaches. RGB555 needs no palette.
   Safe to call while bound to a context, between drawing operations. */
AGLResult agl_surface_set_palette(AGLSurface *surface,
                                  const AGLPalette *palette,
                                  unsigned int bank);

/* Interpret the stored pixel as RGB555. Raw agl_get_pixel is unchanged.
   Ignores clipping, requires a palette for indexed formats.
   No display I/O; errors preserve output. */
AGLResult agl_get_rgb555(const AGLContext *context, long x, long y,
                         unsigned int *color);

/* Query tightly packed row and total byte counts before allocation.
   Positive dimensions, distinct non-null outputs. Errors preserve both. */
AGLResult agl_bitmap_layout(size_t width, size_t height, AGLFormat format,
                            size_t *row_bytes, size_t *total_bytes);

/* Clear the current drawing region to a raw index or RGB555 word.
   Respects an enabled clip; otherwise clears the full surface.
   Preserves palette bindings, padding and unused INDEX4 nibble. */
AGLResult agl_clear(AGLContext *context, unsigned int color);

/* Whole-surface packed pixel import/export in the surface's format.
   External buffer is tightly packed, capacity >= packed payload.
   Caller must provide non-overlapping, live, truthful storage.
   Transfers ignore context clipping; no palette/metadata transfer.
   Import preserves destination padding/unused INDEX4 nibble;
   export omits padding and zeros unused nibble. RGB555 bit 15
   is ignored on import and zero on export. Extra buffer bytes
   unchanged. Errors are non-mutating. Block transfers in AGL-04. */
AGLResult agl_bitmap_import(AGLSurface *surface, const unsigned char *data,
                             size_t capacity);
AGLResult agl_bitmap_export(const AGLSurface *surface, unsigned char *data,
                             size_t capacity);

/* Same-format rectangular pixel copy. Source must be wholly in bounds,
   positive dimensions, representable endpoints. Strict destination must
   fit; enabled destination clip adjusts source coordinates correspondingly.
   Copies raw indices or RGB555 words, not palettes. Overlap safe for one
   backing bitmap (same base pointer and stride); otherwise caller must
   provide disjoint storage. Same base with different stride rejected.
   No allocation; errors before writing. */
AGLResult agl_blit(AGLContext *context, const AGLSurface *source,
                   long sx, long sy, long dx, long dy,
                   size_t width, size_t height);

/* Same rules, except source pixels equal to the raw key are skipped.
   Key is validated even if completely clipped. No alpha blending. */
AGLResult agl_blit_key(AGLContext *context, const AGLSurface *source,
                       long sx, long sy, long dx, long dy,
                       size_t width, size_t height, unsigned int key);

/* Initialize or rebind an object to a positive, wholly in-bounds source
   rectangle. Source coordinates are signed pixels, endpoints must fit
   in long. Caller owns object, surface and storage; keep the source
   descriptor structurally unchanged and alive while referenced.
   Pixel data remains live and shared. No allocation, copying, palette
   requirement, target binding or display operation. Position resets to
   (0,0), priority to zero and transparency off (key zero) on each
   successful init/rebind; bank inherits source by default. Errors
   preserve the object. This is a software descriptor, not a hardware ABI. */
AGLResult agl_object_init(AGLObject *object, const AGLSurface *source,
                          long sx, long sy, size_t width, size_t height);

/* Move an initialized object in display coordinates. Negative/offscreen
   coordinates allowed. Inclusive endpoints must fit in long.
   Failure preserves all object fields. */
AGLResult agl_object_set_position(AGLObject *object, long x, long y);

/* Intersect an initialized object's unscaled rectangle with a display
   of positive dimensions, origin (0,0). The visible source origin is
   advanced by the left/top pixels discarded. Wholly invisible is OK
   with all-zero region. Invalid arguments/overflow preserve region.
   No object, surface or context changes and no pixel access. */
AGLResult agl_object_clip(const AGLObject *object,
                          size_t screen_width, size_t screen_height,
                          AGLObjectRegion *region);

/* Higher priority is in front. Range 0..255 is a logical API limit,
   not a claim about hardware register width or number of objects. */
AGLResult agl_object_set_priority(AGLObject *object, unsigned int priority);

/* enabled is 0 or 1; key is a raw pixel value in the source format.
   Validate the key even when disabled. State changes only on success. */
AGLResult agl_object_set_transparency(AGLObject *object, int enabled,
                                    unsigned int key);

/* Query one nonnegative display coordinate, already within the display
   by caller contract. Outside object or keyed-out pixel returns OK,
   object=NULL/raw=0. Negative coordinate is out of bounds. RGB555 bit
   15 ignored; indexed keys compare raw indices before palette lookup.
   Live initialized descriptors required. Errors preserve output. */
AGLResult agl_object_sample(const AGLObject *object, long x, long y,
                           AGLObjectPixel *pixel);

/* Resolve two objects at a display pixel: higher priority wins among
   opaque contributions; second wins equal priority. Query front first
   and only sample back if front contributes nothing. No framebuffer
   or palette writes. Both objects must be live and initialized. */
AGLResult agl_object_pick(const AGLObject *first, const AGLObject *second,
                         long x, long y, AGLObjectPixel *pixel);

/* INDEX4 only: override the live source surface bank (0..15), or
   AGL_PALETTE_INHERIT to resume following the source bank. Palette
   attachment is not required yet. No palette/pixel writes. */
AGLResult agl_object_set_palette_bank(AGLObject *object,
                                     unsigned int bank);

/* Resolve an opaque sample from sample/pick using the winning object's
   CURRENT source palette and bank. INDEX4 uses override or inherited
   bank; INDEX8 uses flat table; RGB555 uses the raw word directly.
   A no-contribution sample yields AGL_NO_PIXEL, a missing indexed
   palette AGL_NO_PALETTE. Neither implies black or falls through.
   Invalid inputs/errors preserve color. Resolve before changing
   object/source metadata if a consistent sampled frame is required. */
AGLResult agl_object_resolve_rgb555(const AGLObjectPixel *pixel,
                                   unsigned int *color);

/* Initialize or rebind a borrowed array of count live object pointers.
   Empty lists valid, including NULL/0; no NULL entries. No copies or
   allocation. Caller owns array and objects. Failure preserves list. */
AGLResult agl_object_list_init(AGLObjectList *list,
                               const AGLObject *const *objects,
                               size_t count);

/* Query raw winner at a nonnegative display point. Higher priority
   wins, later list entry breaks ties. No hit is NULL/0. Caller supplies
   coordinate within display, if used for a display. Errors preserve
   sample. No palette resolution or surface writes. */
AGLResult agl_object_list_sample(const AGLObjectList *list, long x, long y,
                                 AGLObjectPixel *pixel);

/* Compose entire RGB555 target (no AGLContext clip) using an explicit
   RGB555 background when no object contributes. No allocation.
   All scene inputs stable during both validation and render passes;
   target backing storage must be disjoint from all scene inputs
   (including list, objects, source descriptors, pixels and palettes).
   Same source/target pixel base explicitly rejected; arbitrary alias
   detection not portable. Missing palette for a winning pixel fails,
   even if lower objects have palettes. Errors preserve target bytes.
   No display I/O or scanline buffer yet. */
AGLResult agl_compose(const AGLObjectList *list, AGLSurface *target,
                      unsigned int background);

/* Render display line y as packed little-endian RGB555, independent of
   source formats. Work capacity is in spans, output capacity in bytes.
   NULL work allowed with capacity zero (if no active objects).
   Scratch may change even on error; output unchanged on errors.
   Only intersecting objects need spans; output/work disjoint from all
   scene inputs and each other; scene stable throughout call. */
AGLResult agl_scanline_render(const AGLObjectList *list,
                              size_t width, size_t height, size_t y,
                              unsigned int background,
                              unsigned char *output, size_t capacity,
                              AGLScanSpan *work, size_t work_capacity);

/* Start a fresh frame with two distinct caller-owned line buffers,
   each at least capacity bytes. No pixel writes. The two buffers and
   work/scene storage must be disjoint. Errors preserve state. */
AGLResult agl_line_buffers_init(AGLLineBuffers *lines,
                                size_t width, size_t height,
                                unsigned char *a, unsigned char *b,
                                size_t capacity);

/* Prepare the next line in the back buffer. Ready line cannot be
   overwritten (AGL_BUSY); after last published line AGL_END_OF_FRAME.
   Failure preserves buffer state and payload; scratch may change.
   The caller keeps scene stable for the whole frame if desired. */
AGLResult agl_line_buffers_prepare(AGLLineBuffers *lines,
                                   const AGLObjectList *list,
                                   unsigned int background,
                                   AGLScanSpan *work, size_t work_capacity);

/* Publish a prepared line by swapping roles, not copying bytes.
   If none ready, AGL_NOT_READY and retain current line, if any. */
AGLResult agl_line_buffers_swap(AGLLineBuffers *lines);

/* Borrow current display line and its y coordinate. Before first
   swap AGL_NOT_READY. Outputs unchanged on error. Borrow expires
   at next successful swap or reinitialization. */
AGLResult agl_line_buffers_current(const AGLLineBuffers *lines,
                                   const unsigned char **pixels, size_t *y);

/* A hypothetical external memory path. Each run opens its first
   page; subsequent words in that page use page_ns. No cross-run reuse.
   max_active == 0 disables the illustrative object-count limit. */
typedef struct {
    unsigned long bus_bytes, page_words, random_ns, page_ns;
    unsigned long budget_ns, descriptor_bytes, max_active;
} AGLBusProfile;

typedef struct {
    unsigned long active_objects, source_bytes, descriptor_bytes;
    unsigned long transfer_bytes, random_cycles, page_cycles, fetch_ns;
    unsigned long candidate_pixels;
    int bandwidth_ok, objects_ok;
} AGLLineDemand;

/* Count clipped source runs on one display line. Assumes page-aligned
   source bases and independent descriptor runs; no pixel reads, cache,
   occlusion credit, or actual hardware timing. Budget misses are valid
   results, not API errors. Errors preserve output. */
AGLResult agl_estimate_scanline(const AGLObjectList *list,
                                size_t width, size_t height, size_t y,
                                const AGLBusProfile *profile,
                                AGLLineDemand *demand);

/* Logical packed map entries: 12-bit tile number, 4-bit INDEX4 bank.
   Explicit little-endian byte layout; not a physical RAINBOW ABI. */
#define AGL_TILE_LIMIT 4096u
typedef struct {
    const AGLSurface *atlas;
    size_t tile_width, tile_height, columns, rows, count;
} AGLTileset;

typedef struct {
    const AGLTileset *tileset;
    size_t columns, rows, stride, capacity;
    unsigned char *entries;
} AGLTileMap;

typedef enum {
    AGL_EDGE_EMPTY = 0,
    AGL_EDGE_WRAP,
    AGL_EDGE_CLAMP
} AGLEdgeMode;

typedef struct {
    const AGLTileMap *map;
    unsigned int priority;
    long scroll_x, scroll_y;
    AGLEdgeMode edge_x, edge_y;
    int key_enabled;
    unsigned int key;
} AGLBackgroundLayer;

typedef struct {
    unsigned int tile, bank, raw;
} AGLTileSample;

/* The live atlas is an integral rectangular grid of equal-size tiles,
   numbered row-major, at most 4096. No allocations or artwork copies.
   All bound descriptors/layouts must remain valid and stable. */
AGLResult agl_tileset_init(AGLTileset *set,const AGLSurface *atlas,
                          size_t tile_width,size_t tile_height);

/* Bind caller-owned two-byte entries. Zero stride selects packed.
   Init does not clear or validate the entry payload; write valid cells
   before sampling. Only INDEX4 permits banks 1..15; bank zero mandatory
   for other formats. All errors preserve destination. */
AGLResult agl_tilemap_init(AGLTileMap *map,const AGLTileset *set,
                           size_t columns,size_t rows,size_t stride,
                           unsigned char *entries,size_t capacity);
AGLResult agl_tilemap_set(AGLTileMap *map,size_t col,size_t row,
                          unsigned int tile,unsigned int bank);
AGLResult agl_tilemap_get(const AGLTileMap *map,size_t col,size_t row,
                          unsigned int *tile,unsigned int *bank);

/* Initialize scroll zero and EMPTY edges. Priority is metadata for
   later composition. Direct sample takes map pixels, not viewport
   coordinates, ignoring scroll/edge settings; out-of-map is
   AGL_OUT_OF_BOUNDS. No transparency or clipping at this stage.
   Indexed raw samples require no palette; resolved samples do.
   Output is unchanged on failure. */
AGLResult agl_layer_init(AGLBackgroundLayer *layer,const AGLTileMap *map,
                         unsigned int priority);
AGLResult agl_layer_sample(const AGLBackgroundLayer *layer,size_t x,size_t y,
                           AGLTileSample *sample);
AGLResult agl_layer_get_rgb555(const AGLBackgroundLayer *layer,
                               size_t x,size_t y,unsigned int *color);

/* Move the map-space origin of a caller-defined viewport. Signed
   offsets may be negative or outside the map. Both axes independent.
   Clamp extends edge pixels (NOT camera position). Empty yields
   AGL_NO_PIXEL without writing output. Wrap repeats the whole map.
   All setters preserve state on invalid arguments. */
AGLResult agl_layer_set_scroll(AGLBackgroundLayer *layer,long x,long y);
AGLResult agl_layer_set_edges(AGLBackgroundLayer *layer,
                              AGLEdgeMode x,AGLEdgeMode y);

/* Translate viewport-local nonnegative pixel coordinates. Caller
   bounds the viewport; these do not impose a display size. All
   coordinate sums handled without signed overflow, even LONG_MIN/MAX.
   On no contribution or failure, output remains unchanged. */
AGLResult agl_layer_view_sample(const AGLBackgroundLayer *layer,
                                size_t x,size_t y,AGLTileSample *sample);
AGLResult agl_layer_view_get_rgb555(const AGLBackgroundLayer *layer,
                                    size_t x,size_t y,unsigned int *color);

/* Layer key is used by mixed scene composition only; direct and
   viewport samples still inspect raw map data. Compare before palette. */
AGLResult agl_layer_set_transparency(AGLBackgroundLayer *layer,
                                      int enabled,unsigned int key);

/* Optional fixed opacity, source-over an opaque RGB555 destination.
   Quarter units 0..4. Round each 5-bit component to nearest, ties up.
   No alpha channel storage, no general Porter-Duff operator suite. */
#define AGL_OPAQUE 4u
AGLResult agl_rgb555_blend(unsigned int src,unsigned int dst,
                           unsigned int opacity,unsigned int *color);

/* Exactly one borrowed pointer per entry. Opacity is an instance
   property of this scene entry. Larger priority is nearer; later
   list entry wins ties across types. Scratch is caller-owned, one
   element per entry (not a physical hardware object slot). */
typedef struct {
    const AGLBackgroundLayer *layer;
    const AGLObject *object;
    unsigned int opacity;
} AGLSceneEntry;
typedef struct {
    const AGLSceneEntry *entries;
    size_t count;
} AGLScene;
typedef struct {
    const AGLSceneEntry *entry;
    unsigned int color;
    int contributes;
} AGLSceneWork;

AGLResult agl_scene_init(AGLScene *scene,const AGLSceneEntry *entries,
                         size_t count);

/* Caller supplies view bounds for point queries; nonnegative coordinates.
   Opaque background below all entries; opacity zero/empty/keyed pixels
   ignored. Front opaque pixels hide lower sources (even missing palettes).
   Scene/art/map/palettes stable, output and scratch disjoint from inputs.
   Failure preserves output, scratch may change. */
AGLResult agl_scene_get_rgb555(const AGLScene *scene,size_t x,size_t y,
                               unsigned int background,unsigned int *color,
                               AGLSceneWork *work,size_t work_capacity);

/* Mixed layer/object scanline, packed little-endian RGB555.
   Preflight entire line before output; no allocation or frame copy.
   Uses reference point sampling, not a tile-cache or timing model. */
AGLResult agl_scene_scanline_render(const AGLScene *scene,
                                    size_t width,size_t height,size_t y,
                                    unsigned int background,
                                    unsigned char *output,size_t capacity,
                                    AGLSceneWork *work,size_t work_capacity);

/* Reuse the AGL-05F ping-pong buffer state and swap/current operations. */
AGLResult agl_scene_line_buffers_prepare(AGLLineBuffers *lines,
                                         const AGLScene *scene,
                                         unsigned int background,
                                         AGLSceneWork *work,size_t work_capacity);

/* AGL-06D: caller-owned tag-only FIFO caches. Capacity zero disables
   the corresponding cache. No physical cache ABI or pixel storage. */
typedef struct {
    const AGLTileMap *map;
    size_t row,col;
} AGLMapCacheTag;
typedef struct {
    const AGLSurface *atlas;
    size_t x,y,width;
} AGLTileCacheTag;
typedef struct {
    AGLMapCacheTag *maps;
    AGLTileCacheTag *tiles;
    size_t map_capacity,tile_capacity,map_next,tile_next;
} AGLTrafficCache;
typedef struct {
    AGLLineDemand bus;
    unsigned long active_layers,map_requests,map_misses,map_bytes;
    unsigned long tile_requests,tile_misses,tile_bytes,sprite_bytes;
} AGLSceneDemand;

AGLResult agl_traffic_cache_init(AGLTrafficCache *cache,
                                 AGLMapCacheTag *maps,size_t map_capacity,
                                 AGLTileCacheTag *tiles,size_t tile_capacity);
void agl_traffic_cache_reset(AGLTrafficCache *cache);

/* Estimate all geometrically visible nonzero-opacity layers and objects.
   Full tile rows per miss, coalesced adjacent map misses, independent
   art/descriptor runs, cached palette assumed. Cache tags persist across
   lines; reset on art/map/layout mutation or failed estimate. Caller
   buffers/descriptors initialized, stable and disjoint. Errors preserve
   demand, but cache may change. No occlusion or actual hardware timing. */
AGLResult agl_estimate_scene_scanline(const AGLScene *scene,
                                  size_t width,size_t height,size_t y,
                                  const AGLBusProfile *profile,
                                  AGLTrafficCache *cache,AGLSceneDemand *out);

/* AGL-07: sequential display event model, not hardware interrupt ABI.
   Frame descriptor copied by value; all referenced state borrowed and
   immutable from accepted submission through retirement. */
typedef struct {
    const AGLSurface *bitmap;
    const AGLScene *scene;
    unsigned int background;
} AGLFrame;
typedef enum {
    AGL_DISPLAY_IDLE=0, AGL_DISPLAY_VBLANK, AGL_DISPLAY_ACTIVE
} AGLDisplayPhase;
typedef enum {
    AGL_FRAME_PENDING=0, AGL_FRAME_DISPLAYED, AGL_FRAME_RETIRED
} AGLFrameStatus;
typedef struct AGLSceneEx AGLSceneEx;
typedef struct {
    AGLLineBuffers lines;
    AGLFrame current,pending;
    const AGLSceneEx *current_ex,*pending_ex;
    unsigned long current_id,pending_id,issued,vblanks;
    size_t underruns;
    AGLDisplayPhase phase;
} AGLPresentation;
typedef struct {
    unsigned long vblanks,displayed_id,retired_id;
    size_t previous_underruns,previous_unserviced;
} AGLVBlankEvent;
typedef struct {
    const unsigned char *pixels;
    size_t y;
    unsigned long frame_id;
    int underrun;
} AGLPresentedLine;

/* Initial black source (ID 0), idle until first VBLANK event. */
AGLResult agl_present_init(AGLPresentation *p,size_t width,size_t height,
                            unsigned char *a,unsigned char *b,size_t capacity);
/* Exactly one source, bitmap must match display dimensions. Queue depth
   one: BUSY preserves queue and output ID. IDs 1..ULONG_MAX, never wrap.
   Only descriptor copied, not art/map/palette/surface/scene data. */
AGLResult agl_present_submit(AGLPresentation *p,const AGLFrame *frame,
                              unsigned long *id);
AGLResult agl_present_status(const AGLPresentation *p,unsigned long id,
                              AGLFrameStatus *status);
/* Single latch at leading VBLANK edge. Prior frame retired only if a
   pending frame replaces it. Repeated VBLANK while blank is BUSY.
   Vblank counter wraps modulo unsigned long; event counts are model
   observations, not real interrupt/scanout measurements. */
AGLResult agl_present_vblank(AGLPresentation *p,AGLVBlankEvent *event);
AGLResult agl_present_active(AGLPresentation *p);
/* Prepare during blank (prime line zero) or active. No publish until
   active scanout. On prepare failure output line and state unchanged. */
AGLResult agl_present_prepare(AGLPresentation *p,AGLSceneWork *work,
                               size_t work_capacity);
/* Simulated physical scanline tick: if not ready, publish a black line
   and count an underrun (reference policy only). Does not stall raster.
   Borrow expires on next successful tick, VBLANK or reinit. */
AGLResult agl_present_scanout(AGLPresentation *p,AGLPresentedLine *line);

/* AGL-08B: quarter-turn clockwise rotation in screen coordinates
   (Y grows down), then reflection in the oriented image axes, then
   point scaling to the explicit destination rectangle. */
typedef enum {
    AGL_ROTATE_0=0, AGL_ROTATE_90, AGL_ROTATE_180, AGL_ROTATE_270
} AGLQuarterTurn;
#define AGL_FLIP_X 1u
#define AGL_FLIP_Y 2u

/* AGL-08A/B: scaled instance borrows an initialized object for its
   source rectangle, key and palette bank. Own display position/extent.
   Later source object position changes have no effect on this instance. */
typedef struct {
    const AGLObject *source;
    long x,y;
    size_t width,height;
    AGLQuarterTurn rotation;
    unsigned int flips;
} AGLScaledObject;

/* Initialize at source object's initial display position, with positive
   destination dimensions. Initial rotation/flip identity. Source rectangle
   and art are not copied. */
AGLResult agl_scaled_object_init(AGLScaledObject *scaled,
                     const AGLObject *source,size_t width,size_t height);
AGLResult agl_scaled_object_set_position(AGLScaledObject *scaled,long x,long y);
AGLResult agl_scaled_object_set_size(AGLScaledObject *scaled,
                                     size_t width,size_t height);

/* Set orientation without changing the destination rectangle or source.
   Bits AGL_FLIP_X/Y may be combined; others rejected. For natural-size
   90/270-degree turns, set destination width=source height and vice versa.
   Query returns oriented native dimensions (before scaling). */
AGLResult agl_scaled_object_set_orientation(AGLScaledObject *scaled,
                              AGLQuarterTurn rotation,unsigned int flips);
AGLResult agl_scaled_object_oriented_size(const AGLScaledObject *scaled,
                                         size_t *width,size_t *height);

/* Nonnegative display coordinates; floor mapping of local destination
   offset into oriented source extent, then inverse orientation.
   Key/no coverage returns NULL/0 as in AGL-05C. Resolve with existing
   agl_object_resolve_rgb555. Errors preserve output. */
AGLResult agl_scaled_object_sample(const AGLScaledObject *scaled,
                                    long x,long y,AGLObjectPixel *pixel);

/* Standalone scaled object over explicit opaque RGB555 background.
   Incremental exact rational coordinate stepping, no multiply/divide
   in the coordinate stepping loop.
   Clip before stepping, disjoint output/source, no data copies or
   allocations. Errors preserve output. Mixed scene integration and
   scaled bandwidth accounting deferred; legacy AGLObject unchanged. */
AGLResult agl_scaled_scanline_render(const AGLScaledObject *scaled,
                           size_t width,size_t height,size_t y,
                           unsigned int background,unsigned char *output,
                           size_t capacity);

/* AGL-08C: signed 16.16 logical numbers in C89 long storage.
   The logical range is exactly -32768..32767+65535/65536,
   independently of host long width. */
#define AGL_FIXED_ONE 65536L
#define AGL_FIXED_MIN (-2147483647L-1L)
#define AGL_FIXED_MAX 2147483647L
typedef struct {
    long u0,v0,ux,vx,uy,vy;
} AGLAffineMap;
typedef struct {
    const AGLObject *source;
    long x,y;
    size_t width,height;
    AGLAffineMap map;
} AGLAffineObject;

/* Caller supplies inverse mapping relative to an explicit destination
   rectangle. Source-local (u,v) = (u0,v0)+dx*(ux,vx)+dy*(uy,vy).
   Point sampling floors nonnegative coordinates; outside source is
   no contribution. Singular maps allowed as deliberate sampling.
   No automatic bounding box, inversion, trig or pivot calculation.
   Validate fixed range and all rectangle corners, including intermediate
   terms; reject overflow conservatively before any drawing. */
AGLResult agl_affine_object_init(AGLAffineObject *object,
                    const AGLObject *source,long x,long y,
                    size_t width,size_t height,const AGLAffineMap *map);
AGLResult agl_affine_object_set_position(AGLAffineObject *object,long x,long y);
AGLResult agl_affine_object_set_mapping(AGLAffineObject *object,
                    size_t width,size_t height,const AGLAffineMap *map);
AGLResult agl_affine_object_sample(const AGLAffineObject *object,
                    long x,long y,AGLObjectPixel *pixel);
/* Standalone object over opaque RGB555 background; clip to display
   rectangle without changing source phase. Two-pass error atomicity,
   stable inputs and mutually disjoint output/source storage required.
   Two coordinate additions per subsequent covered pixel. */
AGLResult agl_affine_scanline_render(const AGLAffineObject *object,
                    size_t width,size_t height,size_t y,
                    unsigned int background,unsigned char *output,
                    size_t capacity);

/* AGL-08D: explicit sampling policy, independent of source format.
   Bilinear uses eight fractional bits per axis; Q16 weights sum to
   65536. Integer coordinates hit exact texels. Clamp neighbours to
   source crop; coordinates outside crop still contribute nothing.
   Raw key precedes palette resolution. Accumulators are premultiplied
   RGB5 channel sums, NOT packed colors or palette indices. */
typedef enum { AGL_FILTER_POINT=0, AGL_FILTER_BILINEAR } AGLFilter;
#define AGL_FILTER_ONE 65536UL
typedef struct {
    unsigned long r,g,b,coverage;
} AGLFilteredSample;
AGLResult agl_affine_filter_sample(const AGLAffineObject *object,
                  long x,long y,AGLFilter filter,AGLFilteredSample *sample);
/* Composite over opaque RGB555, rounding once to nearest channel. */
AGLResult agl_filter_over_rgb555(const AGLFilteredSample *sample,
                  unsigned int background,unsigned int *color);
/* Standalone reference renderer; same clipping, atomicity and
   disjoint/stable storage contract as AGL-08C. */
AGLResult agl_affine_filtered_scanline_render(const AGLAffineObject *object,
                  size_t width,size_t height,size_t y,AGLFilter filter,
                  unsigned int background,unsigned char *output,size_t capacity);
/* Offline opaque 2x2 box reduction into an initialized RGB555 surface
   of ceil(source width/2) by ceil(source height/2). Average colors,
   not indices; odd edges average available taps. Keyed sources rejected.
   Disjoint storage; stable input; errors preserve destination. */
AGLResult agl_mip_level_rgb555(const AGLObject *source,AGLSurface *target);

/* AGL-08E: opt-in extended scene; old scene descriptors unchanged.
   Exactly one pointer per entry. Transformed priority comes from source
   object. Filter applies only to affine instances. Stable borrowed
   descriptors/art/palettes and disjoint output/scratch as AGL-06C.
   Errors preserve color/output/buffer state, scratch may change.
   Combined coverage and quarter opacity are rounded once per layer.
   Extended presentation preparation uses extended scratch; existing
   AGL-06C frames still use agl_present_prepare with original scratch. */
typedef struct {
    const AGLBackgroundLayer *layer;
    const AGLObject *object;
    const AGLScaledObject *scaled;
    const AGLAffineObject *affine;
    unsigned int opacity;
    AGLFilter filter;
} AGLSceneExEntry;
struct AGLSceneEx {
    const AGLSceneExEntry *entries;
    size_t count;
};
typedef struct {
    const AGLSceneExEntry *entry;
    AGLFilteredSample sample;
} AGLSceneExWork;
AGLResult agl_scene_ex_init(AGLSceneEx *scene,const AGLSceneExEntry *entries,size_t count);
AGLResult agl_scene_ex_get_rgb555(const AGLSceneEx *scene,size_t x,size_t y,
        unsigned int background,unsigned int *color,AGLSceneExWork *work,size_t cap);
AGLResult agl_scene_ex_scanline_render(const AGLSceneEx *scene,size_t width,
        size_t height,size_t y,unsigned int background,unsigned char *out,
        size_t capacity,AGLSceneExWork *work,size_t cap);
AGLResult agl_scene_ex_line_buffers_prepare(AGLLineBuffers *lines,const AGLSceneEx *scene,
        unsigned int background,AGLSceneExWork *work,size_t cap);
/* Queue an extended scene with ordinary AGL-07 frame IDs/lifetimes.
   Use prepare_ex for extended frames; old prepare returns unsupported
   for these frames rather than silently displaying black. */
AGLResult agl_present_submit_ex(AGLPresentation *p,const AGLSceneEx *scene,
        unsigned int background,unsigned long *id);
AGLResult agl_present_prepare_ex(AGLPresentation *p,AGLSceneExWork *work,size_t cap);

/* Traffic model: independent aligned bus-word FIFO for transformed taps.
   No cache credit for keys or occlusion; palette resident. Each missed
   word costs random_ns; descriptor and legacy runs use AGL-06D model.
   Reset on mutation, profile/bus change or error. Tag-only, no pixel RAM. */
typedef struct {
    const AGLSurface *surface;
    unsigned long word;
} AGLTexelWordTag;
typedef struct {
    AGLTexelWordTag *tags;
    size_t capacity,next;
    unsigned long bus_bytes;
} AGLTexelCache;
typedef struct {
    AGLSceneDemand scene;
    unsigned long transformed_objects,point_pixels,bilinear_pixels;
    unsigned long taps,word_requests,word_misses,word_bytes;
} AGLSceneExDemand;
AGLResult agl_texel_cache_init(AGLTexelCache *cache,AGLTexelWordTag *tags,
        size_t capacity,unsigned long bus_bytes);
void agl_texel_cache_reset(AGLTexelCache *cache);
AGLResult agl_estimate_scene_ex_scanline(const AGLSceneEx *scene,size_t width,
        size_t height,size_t y,const AGLBusProfile *profile,AGLTrafficCache *legacy_cache,
        AGLTexelCache *texel_cache,AGLSceneExDemand *demand);

/* AGL-09A: portable capability snapshots, NOT register/wire ABI.
   Driver supplies borrowed immutable modes, caller owns device descriptor.
   Only listed modes can be queried; planning modes are not usable modes.
   All flags fit 32-bit unsigned long (including on 16-bit unsigned int).
   Known bit clear = unknown, known bit set + supported clear = unavailable. */
#define AGL_CAP_VERSION_MAJOR 1u
#define AGL_CAP_VERSION_MINOR 0u
#define AGL_CAP_BITMAP       0x0001UL
#define AGL_CAP_BLIT         0x0002UL
#define AGL_CAP_COLOR_KEY    0x0004UL
#define AGL_CAP_OBJECTS      0x0008UL
#define AGL_CAP_TILEMAP      0x0010UL
#define AGL_CAP_SCALE        0x0020UL
#define AGL_CAP_ORIENT       0x0040UL
#define AGL_CAP_AFFINE       0x0080UL
#define AGL_CAP_BILINEAR     0x0100UL
#define AGL_CAP_OPACITY      0x0200UL
#define AGL_CAP_PALETTE      0x0400UL
#define AGL_CAP_BANKS        0x0800UL
#define AGL_CAP_SCENE        0x1000UL
#define AGL_CAP_LINE_PRESENT 0x2000UL
#define AGL_CAP_PAGE_FLIP    0x4000UL
#define AGL_CAP_ALL          0x7fffUL

typedef enum {
    AGL_CAP_UNKNOWN=0, AGL_CAP_UNAVAILABLE, AGL_CAP_AVAILABLE
} AGLCapStatus;
typedef enum {
    AGL_CAP_REFERENCE=0, AGL_CAP_PLANNING, AGL_CAP_DRIVER
} AGLCapEvidence;
typedef enum {
    AGL_CAP_MEMORY_UNKNOWN=0, AGL_CAP_MEMORY_SHARED,
    AGL_CAP_MEMORY_DEDICATED, AGL_CAP_MEMORY_MIXED, AGL_CAP_MEMORY_VIRTUAL
} AGLCapMemory;
typedef enum { AGL_CAP_NATIVE_PATH=0, AGL_CAP_SOFTWARE_PATH } AGLCapPathKind;
typedef enum { AGL_CAP_NATIVE_ONLY=0, AGL_CAP_ALLOW_SOFTWARE } AGLCapPolicy;
typedef enum {
    AGL_CAP_NO_DECISION=0, AGL_CAP_REJECTED,
    AGL_CAP_USE_NATIVE, AGL_CAP_USE_SOFTWARE
} AGLCapDecision;
typedef enum {
    AGL_CAP_LIMIT_LAYERS=0, AGL_CAP_LIMIT_ACTIVE_OBJECTS,
    AGL_CAP_LIMIT_AFFINE_EXTENT, AGL_CAP_LIMIT_PALETTE_ENTRIES,
    AGL_CAP_LIMIT_PALETTE_BANKS, AGL_CAP_LIMIT_BANK_ENTRIES,
    AGL_CAP_LIMIT_PRIORITY, AGL_CAP_LIMIT_FETCH_NS,
    AGL_CAP_LIMIT_COUNT
} AGLCapLimitId;
typedef struct {
    int known;
    unsigned long value;
} AGLCapLimit;
typedef struct {
    unsigned long known,supported;
    AGLCapLimit limits[AGL_CAP_LIMIT_COUNT];
} AGLCapPath;
typedef struct {
    AGLCapPath native,software;
} AGLCapSource;
#define AGL_CAP_SOURCE_COUNT 3u
#define AGL_CAP_MODE_VIRTUAL 1u
#define AGL_CAP_MODE_PLANNED 2u
#define AGL_CAP_MODE_INTERLACED 4u
typedef struct {
    unsigned long id;
    unsigned int width,height;
    unsigned long refresh_millihz; /* zero unknown; frame rate, not field rate */
    AGLFormat scanout_format;
    unsigned int flags;
    AGLCapStatus native_mode,software_mode;
    /* Slots INDEX4, INDEX8, RGB555, in that order. */
    AGLCapSource sources[AGL_CAP_SOURCE_COUNT];
} AGLCapMode;
typedef struct {
    unsigned int major,minor;
    AGLCapEvidence evidence;
    AGLCapMemory memory;
    AGLCapLimit graphics_pool_bytes; /* nominal managed pool, NOT free RAM */
} AGLCapDeviceInfo;
typedef struct {
    AGLCapDeviceInfo info;
    const AGLCapMode *modes;
    size_t count;
} AGLCapDevice;
typedef struct {
    AGLCapStatus native,software;
    AGLCapDecision decision;
} AGLCapAnswer;

/* Stable mode IDs unique within snapshot; zero reserved. Borrowed table
   remains immutable until all readers finish. Reinitialize for mode/device
   changes. No version compatibility promises for struct layout. */
AGLResult agl_caps_init(AGLCapDevice *device,const AGLCapDeviceInfo *info,
                        const AGLCapMode *modes,size_t count);
AGLResult agl_caps_mode_at(const AGLCapDevice *device,size_t index,AGLCapMode *out);
AGLResult agl_caps_mode_get(const AGLCapDevice *device,unsigned long id,AGLCapMode *out);
/* Query all required flags on ONE path for the same mode and source
   format. Native preferred, software explicit policy, unknown distinct
   from unavailable. No guarantee of aggregate resource/throughput fit.
   Planning descriptions never authorize execution. */
AGLResult agl_caps_query(const AGLCapDevice *device,unsigned long id,AGLFormat source,
                         unsigned long required,AGLCapPolicy policy,AGLCapAnswer *out);
AGLResult agl_caps_limit(const AGLCapDevice *device,unsigned long id,AGLFormat source,
                         AGLCapPathKind path,AGLCapLimitId limit,AGLCapLimit *out);
/* Host reference: one virtual 320x240 RGB555 presentation mode, no
   physical mode/timing/pool claim, native unavailable. All software
   claims conditional on existing initialized surfaces and resources. */
AGLResult agl_caps_reference_init(AGLCapDevice *device,AGLCapMode *mode);

/* AGL-09B: proposed 64-byte little-endian register aperture, byte
   transactions only. Offset, NOT CPU address; board bridge maps it.
   Host reference models serialized register transactions and raster events;
   not ASIC, native MMIO, DMA, or command-list execution. */
#define AGL_RB_APERTURE 64u
#define AGL_RB_ID       0x00u /* four bytes ASCII R,N,B,W */
#define AGL_RB_IF_MAJOR 0x04u
#define AGL_RB_IF_MINOR 0x05u
#define AGL_RB_REVISION 0x06u /* two bytes */
#define AGL_RB_STATUS   0x08u
#define AGL_RB_IRQ_MASK 0x09u
#define AGL_RB_IRQ_PENDING 0x0au /* write-one-to-clear */
#define AGL_RB_ERROR    0x0bu
#define AGL_RB_COMMAND  0x0cu /* byte doorbell, read zero */
#define AGL_RB_MODE     0x10u /* all following fields staged */
#define AGL_RB_LIST_ADDR 0x14u
#define AGL_RB_LIST_BYTES 0x18u
#define AGL_RB_PALETTE_ADDR 0x1cu
#define AGL_RB_PALETTE_BYTES 0x20u
#define AGL_RB_BACKGROUND 0x24u /* RGB555, two bytes */
#define AGL_RB_FLAGS    0x26u /* display enable */
#define AGL_RB_STAGE_BYTES 23u
#define AGL_RB_SNAP_ISSUED 0x28u
#define AGL_RB_SNAP_CURRENT 0x2cu
#define AGL_RB_SNAP_PENDING 0x30u
#define AGL_RB_SNAP_VBLANKS 0x34u
#define AGL_RB_SNAP_RETIRED 0x38u
#define AGL_RB_SNAP_STATUS 0x3cu
#define AGL_RB_SNAP_IRQ  0x3du
#define AGL_RB_SNAP_ERROR 0x3eu
#define AGL_RB_SNAP_MASK 0x3fu
#define AGL_RB_SNAP_BYTES 24u
#define AGL_RB_CMD_SUBMIT 1u
#define AGL_RB_CMD_SNAPSHOT 2u
#define AGL_RB_ENABLE 1u
#define AGL_RB_STAT_PENDING 1u
#define AGL_RB_STAT_DISPLAY 2u
#define AGL_RB_STAT_VBLANK 4u
#define AGL_RB_STAT_IRQ 8u
#define AGL_RB_STAT_ERROR 16u
#define AGL_RB_STAT_ACTIVE 32u
#define AGL_RB_IRQ_VBLANK 1u
#define AGL_RB_IRQ_LATCH 2u
#define AGL_RB_IRQ_ERROR 4u
#define AGL_RB_IRQ_UNDERRUN 8u
#define AGL_RB_IRQ_ALL 15u
typedef enum {
    AGL_RB_ERR_NONE=0, AGL_RB_ERR_ACCESS=1, AGL_RB_ERR_COMMAND=2,
    AGL_RB_ERR_BUSY=3, AGL_RB_ERR_MODE=4, AGL_RB_ERR_RANGE=5,
    AGL_RB_ERR_FORMAT=6, AGL_RB_ERR_SEQUENCE=7
} AGLRBError;
/* Decoded staged envelope, NOT physical/wire layout. 32-bit offsets
   relative to graphics pool, not host pointers. List aligned 4, length
   multiple of 4 and >=4; optional palette aligned 2, even <=512 bytes.
   Disabled frame all other fields zero. Pool range validated, list and
   palette CONTENTS not decoded; caller keeps them immutable through
   retirement. No DMA, actual mode changes, or data copies. */
typedef struct {
    unsigned long mode,list_addr,list_bytes,palette_addr,palette_bytes;
    unsigned int background,flags;
} AGLRBFrame;
typedef struct {
    const AGLCapDevice *caps;
    unsigned int revision;
    unsigned char staging[AGL_RB_STAGE_BYTES],snapshot[AGL_RB_SNAP_BYTES];
    AGLRBFrame current,pending;
    unsigned long issued,current_id,pending_id,vblanks,retired_id;
    unsigned int irq_mask,irq_pending;
    AGLRBError error;
    AGLDisplayPhase phase;
} AGLRB;
/* Borrow an initialized DRIVER capability snapshot with known nonzero
   pool bytes; reference/planning not hardware advertisements. Tests
   supply fictional driver reports. No absolute addresses assigned.
   Reinit only when device idle/exclusively owned. */
AGLResult agl_rb_init(AGLRB *rb,const AGLCapDevice *caps,unsigned int revision);
AGLResult agl_rb_read8(const AGLRB *rb,unsigned int offset,unsigned int *value);
AGLResult agl_rb_write8(AGLRB *rb,unsigned int offset,unsigned int value);
/* Candidate raster events. SUBMIT copies staging, allocates nonwrapping
   32-bit sequence ID; one pending envelope, BUSY on second submission.
   VBLANK latches pending (if any), retires previous current; repeated
   VBLANK rejected until active event. Vblank count wraps at 32 bits.
   Live status/IRQ byte readable; multi-byte IDs read from explicit
   immutable snapshot until next SNAPSHOT (including across VBLANK).
   Sticky first error until W1C error IRQ, mask controls signal only.
   Register write errors may change only error/IRQ; read/event errors
   preserve outputs/state. Single software owner; serialize IRQ writers. */
AGLResult agl_rb_vblank(AGLRB *rb);
AGLResult agl_rb_active(AGLRB *rb);
AGLResult agl_rb_underrun(AGLRB *rb);
int agl_rb_irq_asserted(const AGLRB *rb);
AGLResult agl_rb_get_current(const AGLRB *rb,AGLRBFrame *frame,unsigned long *id);

/* AGL-09C: candidate display-list byte records, no C struct overlay.
   Header 8B: ASCII RDL, version 1, LE u16 count, two reserved zero.
   Record first 4B: kind, byte length, AGLFormat, flags (key/bilinear).
   See README for exact field offsets/lengths. Caller-owned decode
   scratch; pool and palette/art/map lifetime through frame retirement. */
#define AGL_RB_DL_HEADER 8u
#define AGL_RB_DL_OBJECT 1u
#define AGL_RB_DL_SCALED 2u
#define AGL_RB_DL_AFFINE 3u
#define AGL_RB_DL_LAYER 4u
#define AGL_RB_DL_OBJECT_BYTES 32u
#define AGL_RB_DL_SCALED_BYTES 40u
#define AGL_RB_DL_AFFINE_BYTES 60u
#define AGL_RB_DL_LAYER_BYTES 44u
#define AGL_RB_DL_KEY 1u
#define AGL_RB_DL_BILINEAR 2u
typedef struct {
    AGLSurface surface;
    AGLObject object;
    AGLScaledObject scaled;
    AGLAffineObject affine;
    AGLTileset tileset;
    AGLTileMap map;
    AGLBackgroundLayer layer;
} AGLRBDecodeSlot;
/* Decode current committed frame into existing AGLSceneEx, pool-relative
   addresses checked against advertised pool and supplied bytes. Whole
   palette (512B) copied to scratch, no pixel/map copy. Blank => empty
   scene. Validate structural bytes and native feature mask per entry,
   not aggregate limits or throughput. Scene output unchanged on error;
   scratch may change, never decode into scratch still used by a frame.
   Initialized RB, stable pool/caps, disjoint scratch/output required. */
AGLResult agl_rb_decode_current(const AGLRB *rb,unsigned char *pool,size_t capacity,
             AGLPalette *palette,AGLRBDecodeSlot *slots,AGLSceneExEntry *entries,
             size_t count_capacity,AGLSceneEx *scene);

/* Functional 5-stage pipeline for one already ordered candidate pixel.
   Background supplied by scheduler (prior layer result); no read-after-
   write hazard resolution inside this model. Job borrows initialized
   stable source graph until consumed. Up to four taps processed as one
   abstract bundle, memory_ready gates nonempty fetch bundle, NOT actual bus cycles.
   Map lookup in coordinate stage, no physical map latency/cache model. */
#define AGL_RB_PIPE_STAGES 5u
typedef struct {
    const AGLSceneExEntry *entry;
    size_t x,y;
    unsigned int background;
    unsigned long tag;
} AGLRBPixelJob;
typedef struct {
    size_t x,y;
    unsigned long weight;
    unsigned int raw,color;
    int contributes;
} AGLRBTap;
typedef struct {
    AGLRBPixelJob job;
    const AGLSurface *surface;
    AGLRBTap taps[4];
    unsigned int count,bank,key,opacity,color;
    int key_enabled;
    AGLFilteredSample sum;
    AGLResult result;
    int valid;
} AGLRBPipeSlot;
typedef struct {
    AGLRBPipeSlot slots[AGL_RB_PIPE_STAGES];
} AGLRBPipeline;
typedef struct {
    int accepted,output_valid,consumed;
    unsigned long tag;
    AGLResult result;
    unsigned int color;
} AGLRBPipeEvent;
AGLResult agl_rb_pipeline_init(AGLRBPipeline *pipe);
/* Output event observes pre-tick tail, held stable until consumed.
   Input accepted only if stage 0 has room after downstream transfers.
   Every token advances at most one stage/tick; upstream backpressure.
   Per-job errors travel as tokens (result != OK; color not meaningful).
   No automatic write to scanline memory. Invalid API flags preserve
   pipe/event. One abstract tick, not measured silicon timing. */
AGLResult agl_rb_pipeline_tick(AGLRBPipeline *pipe,const AGLRBPixelJob *input,
                     int memory_ready,int output_ready,AGLRBPipeEvent *event);

/* AGL-09D: discrete-time memory service reference, not a hardware clock.
   Each trace element requests one byte (aligned bus word fetched on miss).
   RGB555 or map values crossing word boundaries require both word requests.
   Tags only, read-only stable graphics addresses; cold per invocation. */
#define AGL_RBM_MAP 0u
#define AGL_RBM_ART 1u
#define AGL_RBM_CACHE_MAX 256u
typedef struct {
    unsigned long address;
    unsigned int kind;
} AGLRBMemRequest;
typedef struct {
    unsigned int bus_bytes, cache_words, map_words;
    unsigned long page_bytes, random_ticks, page_ticks;
    unsigned long refresh_period, refresh_ticks, cpu_period, cpu_base;
    unsigned long deadline_ticks;
} AGLRBMemProfile;
typedef struct {
    unsigned long gfx_done,gfx_hits,gfx_misses,gfx_finish;
    unsigned long cpu_arrived,cpu_done,cpu_max_latency,cpu_pending_age;
    unsigned long refresh_arrived,refresh_done,refresh_max_latency;
    unsigned long gfx_bus_ticks,cpu_bus_ticks,refresh_bus_ticks,idle_ticks;
    int deadline_met;
} AGLRBMemReport;
/* CPU requests one aligned word per period, sequential over 256 words;
   period 0 models no CPU requests on this bus. Refresh at tick zero and
   each period, priority at transaction boundary. CPU and graphics
   alternate when both pending. One open page; refresh closes it.
   Cache hit serves one graphics request per tick independently of bus.
   Stop at deadline; counts reflect completions except arrived, bus ticks,
   pending age. No parallel graphics issue, queued misses or real DRAM.
   On invalid inputs report unchanged. */
AGLResult agl_rb_mem_simulate(const AGLRBMemProfile *profile,
      const AGLRBMemRequest *trace,size_t count,AGLRBMemReport *report);

#endif
