#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long cases = 0;

static void compare_spans(AGLFormat format, unsigned int color)
{
    unsigned char actual[160], expected[160];
    AGLSurface a, b;
    AGLContext ctx, ref;
    size_t w, h, pad, stride, x, y, n, i;
    int vertical;

    assert(agl_context_init(&ctx) == AGL_OK);
    assert(agl_context_init(&ref) == AGL_OK);
    for (w = 1; w <= 9; ++w) {
        for (h = 1; h <= 5; ++h) {
            for (pad = 0; pad <= 2; ++pad) {
                stride = format == AGL_INDEX4 ? (w + 1) / 2 :
                         format == AGL_INDEX8 ? w : w * 2;
                stride += pad;
                assert(agl_surface_init(&a, w, h, format, stride,
                                        actual + 1, stride * h) == AGL_OK);
                assert(agl_surface_init(&b, w, h, format, stride,
                                        expected + 1, stride * h) == AGL_OK);
                assert(agl_set_target(&ctx, &a) == AGL_OK);
                assert(agl_set_target(&ref, &b) == AGL_OK);
                for (vertical = 0; vertical <= 1; ++vertical) {
                    for (y = 0; y < h; ++y) {
                        for (x = 0; x < w; ++x) {
                            for (n = 1; n <= (vertical ? h-y : w-x); ++n) {
                                memset(actual, 0xa5, sizeof actual);
                                memset(expected, 0xa5, sizeof expected);
                                if (vertical)
                                    assert(agl_vline(&ctx, (long)x, (long)y,
                                                     n, color) == AGL_OK);
                                else
                                    assert(agl_hline(&ctx, (long)x, (long)y,
                                                     n, color) == AGL_OK);
                                for (i = 0; i < n; ++i)
                                    assert(agl_put_pixel(&ref,
                                        (long)(x + (vertical ? 0 : i)),
                                        (long)(y + (vertical ? i : 0)),
                                        color) == AGL_OK);
                                assert(memcmp(actual, expected,
                                              sizeof actual) == 0);
                                ++cases;
                            }
                        }
                    }
                }
            }
        }
    }
}

static void errors(AGLFormat format, unsigned int invalid)
{
    unsigned char buf[64], before[64];
    AGLContext ctx;
    AGLSurface s;
    memset(buf, 0x5a, sizeof buf);
    memcpy(before, buf, sizeof buf);
    assert(agl_context_init(&ctx) == AGL_OK);
    assert(agl_hline(NULL, 0, 0, 1, 0) == AGL_INVALID_ARGUMENT);
    assert(agl_vline(NULL, 0, 0, 1, 0) == AGL_INVALID_ARGUMENT);
    assert(agl_hline(&ctx, 0, 0, 1, 0) == AGL_NO_TARGET);
    assert(agl_vline(&ctx, 0, 0, 1, 0) == AGL_NO_TARGET);
    assert(agl_surface_init(&s, 5, 3, format, 12, buf + 1, 36) == AGL_OK);
    assert(agl_set_target(&ctx, &s) == AGL_OK);
    assert(agl_hline(&ctx, 0, 0, 0, 0) == AGL_INVALID_ARGUMENT);
    assert(agl_vline(&ctx, 0, 0, 0, 0) == AGL_INVALID_ARGUMENT);
    assert(agl_hline(&ctx, -1, 0, 1, 0) == AGL_OUT_OF_BOUNDS);
    assert(agl_vline(&ctx, 0, -1, 1, 0) == AGL_OUT_OF_BOUNDS);
    assert(agl_hline(&ctx, 5, 0, 1, 0) == AGL_OUT_OF_BOUNDS);
    assert(agl_vline(&ctx, 0, 3, 1, 0) == AGL_OUT_OF_BOUNDS);
    assert(agl_hline(&ctx, 4, 0, 2, 0) == AGL_OUT_OF_BOUNDS);
    assert(agl_vline(&ctx, 0, 2, 2, 0) == AGL_OUT_OF_BOUNDS);
    assert(agl_hline(&ctx, 0, 0, (size_t)-1, 0) == AGL_OUT_OF_BOUNDS);
    assert(agl_vline(&ctx, 0, 0, (size_t)-1, 0) == AGL_OUT_OF_BOUNDS);
    assert(agl_hline(&ctx, 0, 0, 5, invalid) == AGL_INVALID_COLOR);
    assert(agl_vline(&ctx, 0, 0, 3, invalid) == AGL_INVALID_COLOR);
    assert(memcmp(buf, before, sizeof buf) == 0);
}

static void exact_index4(void)
{
    unsigned char buf[4] = {0xa5, 0xa5, 0xa5, 0xa5};
    AGLSurface s;
    AGLContext ctx;
    assert(agl_surface_init(&s, 7, 1, AGL_INDEX4, 0, buf, sizeof buf) == AGL_OK);
    assert(agl_context_init(&ctx) == AGL_OK);
    assert(agl_set_target(&ctx, &s) == AGL_OK);
    assert(agl_hline(&ctx, 1, 0, 6, 3) == AGL_OK);
    assert(buf[0] == 0xa3 && buf[1] == 0x33 &&
           buf[2] == 0x33 && buf[3] == 0x35);
}

int main(void)
{
    exact_index4();
    compare_spans(AGL_INDEX4, 0);
    compare_spans(AGL_INDEX4, 3);
    compare_spans(AGL_INDEX4, 15);
    compare_spans(AGL_INDEX8, 0);
    compare_spans(AGL_INDEX8, 123);
    compare_spans(AGL_INDEX8, 255);
    compare_spans(AGL_RGB555, 0);
    compare_spans(AGL_RGB555, 0x1234);
    compare_spans(AGL_RGB555, 0x7fff);
    errors(AGL_INDEX4, 16);
    errors(AGL_INDEX8, 256);
    errors(AGL_RGB555, 0x8000);
    printf("PASS: %lu valid spans byte-for-byte against AGL-02A pixel writes\n", cases);
    puts("PASS: exact INDEX4 edges; odd widths, strides, padding and guard bytes");
    puts("PASS: zero lengths, bounds, huge lengths, colors, missing targets; no partial writes");
    puts("AGL-02B: all tests passed");
    return 0;
}
