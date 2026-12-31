#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void check_errors(AGLFormat format, unsigned int invalid)
{
    unsigned char buf[32];
    unsigned char before[32];
    AGLSurface surface;
    AGLContext ctx;
    unsigned int out = 1234u;

    memset(buf, 0xa5, sizeof buf);
    memcpy(before, buf, sizeof buf);
    assert(agl_surface_init(&surface, 3, 2, format, 7,
                            buf + 1, 14) == AGL_OK);
    assert(agl_context_init(&ctx) == AGL_OK);
    assert(agl_put_pixel(NULL, 0, 0, 0) == AGL_INVALID_ARGUMENT);
    assert(agl_get_pixel(NULL, 0, 0, &out) == AGL_INVALID_ARGUMENT);
    assert(agl_put_pixel(&ctx, 0, 0, 0) == AGL_NO_TARGET);
    assert(agl_get_pixel(&ctx, 0, 0, &out) == AGL_NO_TARGET);
    assert(agl_set_target(&ctx, &surface) == AGL_OK);
    assert(agl_get_pixel(&ctx, 0, 0, NULL) == AGL_INVALID_ARGUMENT);
    assert(agl_put_pixel(&ctx, -1, 0, 0) == AGL_OUT_OF_BOUNDS);
    assert(agl_put_pixel(&ctx, 0, -1, 0) == AGL_OUT_OF_BOUNDS);
    assert(agl_put_pixel(&ctx, 3, 0, 0) == AGL_OUT_OF_BOUNDS);
    assert(agl_put_pixel(&ctx, 0, 2, 0) == AGL_OUT_OF_BOUNDS);
    assert(agl_put_pixel(&ctx, LONG_MAX, LONG_MAX, 0) == AGL_OUT_OF_BOUNDS);
    assert(agl_get_pixel(&ctx, LONG_MIN, 0, &out) == AGL_OUT_OF_BOUNDS);
    assert(agl_get_pixel(&ctx, 0, -1, &out) == AGL_OUT_OF_BOUNDS);
    assert(agl_get_pixel(&ctx, 3, 0, &out) == AGL_OUT_OF_BOUNDS);
    assert(agl_get_pixel(&ctx, 0, 2, &out) == AGL_OUT_OF_BOUNDS);
    assert(agl_put_pixel(&ctx, 2, 1, invalid) == AGL_INVALID_COLOR);
    assert(out == 1234u);
    assert(memcmp(buf, before, sizeof buf) == 0);
}

static void test_index4(void)
{
    unsigned char buf[10];
    AGLContext ctx;
    AGLSurface surface;
    unsigned int a, b, out;
    memset(buf, 0xa5, sizeof buf);
    assert(agl_surface_init(&surface, 3, 2, AGL_INDEX4, 4,
                            buf + 1, 8) == AGL_OK);
    assert(agl_context_init(&ctx) == AGL_OK);
    assert(agl_set_target(&ctx, &surface) == AGL_OK);

    for (a = 0; a < 16; ++a) {
        for (b = 0; b < 16; ++b) {
            assert(agl_put_pixel(&ctx, 0, 0, a) == AGL_OK);
            assert(agl_put_pixel(&ctx, 1, 0, b) == AGL_OK);
            assert(buf[1] == (unsigned char)((a << 4) | b));
            assert(agl_get_pixel(&ctx, 0, 0, &out) == AGL_OK && out == a);
            assert(agl_get_pixel(&ctx, 1, 0, &out) == AGL_OK && out == b);
        }
    }
    assert(agl_put_pixel(&ctx, 0, 0, 10) == AGL_OK);
    assert(buf[1] == 0xaf);
    assert(agl_put_pixel(&ctx, 2, 1, 3) == AGL_OK);
    assert(buf[6] == 0x35); /* odd-width unused nibble untouched */
    assert(agl_get_pixel(&ctx, 2, 1, &out) == AGL_OK && out == 3);
    assert(buf[0] == 0xa5 && buf[2] == 0xa5 && buf[3] == 0xa5 &&
           buf[4] == 0xa5 && buf[5] == 0xa5 && buf[7] == 0xa5 &&
           buf[8] == 0xa5 && buf[9] == 0xa5);
    check_errors(AGL_INDEX4, 16);
    puts("PASS: INDEX4 all 256 pairs, neighbor, odd-width and padding");
}

static void test_index8(void)
{
    unsigned char buf[12];
    AGLSurface surface;
    AGLContext ctx;
    unsigned int i, out;
    memset(buf, 0xa5, sizeof buf);
    assert(agl_surface_init(&surface, 3, 2, AGL_INDEX8, 5,
                            buf + 1, 10) == AGL_OK);
    assert(agl_context_init(&ctx) == AGL_OK);
    assert(agl_set_target(&ctx, &surface) == AGL_OK);
    for (i = 0; i < 256; ++i) {
        assert(agl_put_pixel(&ctx, 2, 1, i) == AGL_OK);
        assert(buf[8] == (unsigned char)i);
        assert(agl_get_pixel(&ctx, 2, 1, &out) == AGL_OK && out == i);
    }
    for (i = 0; i < sizeof buf; ++i)
        if (i != 8)
            assert(buf[i] == 0xa5);
    check_errors(AGL_INDEX8, 256);
    puts("PASS: INDEX8 all 256 values, row addressing, padding and guards");
}

static void test_rgb555(void)
{
    unsigned char buf[16];
    AGLSurface surface;
    AGLContext ctx;
    unsigned int i, out;
    memset(buf, 0xa5, sizeof buf);
    assert(agl_surface_init(&surface, 3, 2, AGL_RGB555, 7,
                            buf + 1, 14) == AGL_OK);
    assert(agl_context_init(&ctx) == AGL_OK);
    assert(agl_set_target(&ctx, &surface) == AGL_OK);
    for (i = 0; i < 32768u; ++i) {
        assert(agl_put_pixel(&ctx, 2, 1, i) == AGL_OK);
        assert(buf[12] == (unsigned char)(i & 0xffu));
        assert(buf[13] == (unsigned char)(i >> 8));
        assert(agl_get_pixel(&ctx, 2, 1, &out) == AGL_OK && out == i);
    }
    buf[13] |= 0x80;
    assert(agl_get_pixel(&ctx, 2, 1, &out) == AGL_OK && out == 0x7fff);
    assert(agl_put_pixel(&ctx, 2, 1, 0x7e00) == AGL_OK);
    assert(buf[12] == 0 && buf[13] == 0x7e);
    for (i = 0; i < sizeof buf; ++i)
        if (i != 12 && i != 13)
            assert(buf[i] == 0xa5);
    check_errors(AGL_RGB555, 0x8000u);
    puts("PASS: RGB555 all 32,768 values, little-endian, reserved bit, guards");
}

int main(void)
{
    test_index4();
    test_index8();
    test_rgb555();
    puts("PASS: all formats reject bounds, bad colors, null arguments; no writes on errors");
    puts("AGL-02A: all tests passed");
    return 0;
}
