#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    unsigned char pixels[64];
    unsigned char before[64];
    AGLSurface a;
    AGLSurface b;
    AGLSurface rgb;
    AGLContext context;
    AGLContext second;
    size_t max_size = (size_t)-1;

    memset(pixels, 0xA5, sizeof pixels);
    memcpy(before, pixels, sizeof pixels);

    assert(agl_surface_init(&a, 5, 3, AGL_INDEX4, 0,
                            pixels, 9) == AGL_OK);
    assert(a.width == 5 && a.height == 3 && a.stride == 3);
    assert(a.format == AGL_INDEX4 && a.pixels == pixels);
    assert(a.capacity == 9);
    assert(agl_surface_init(&b, 7, 3, AGL_INDEX8, 8,
                            pixels, 24) == AGL_OK);
    assert(b.stride == 8 && b.width == 7);
    assert(agl_surface_init(&b, 7, 3, AGL_INDEX8, 0,
                            pixels, 21) == AGL_OK);
    assert(b.stride == 7);
    puts("PASS: packed and padded indexed surfaces");

    assert(agl_surface_init(&rgb, 5, 3, AGL_RGB555, 0,
                            pixels, 30) == AGL_OK);
    assert(rgb.width == 5 && rgb.height == 3 && rgb.stride == 10);
    assert(rgb.format == AGL_RGB555 && rgb.capacity == 30);
    assert(rgb.pixels == pixels);
    assert(agl_surface_init(&rgb, 5, 3, AGL_RGB555, 11,
                            pixels, 33) == AGL_OK);
    assert(rgb.stride == 11 && rgb.capacity == 33);
    assert(agl_surface_init(&rgb, 5, 3, AGL_RGB555, 9,
                            pixels, 33) == AGL_INVALID_ARGUMENT);
    assert(agl_surface_init(&rgb, 5, 3, AGL_RGB555, 11,
                            pixels, 32) == AGL_INSUFFICIENT_STORAGE);
    assert(agl_surface_init(&rgb, max_size / 2 + 1, 1, AGL_RGB555, 0,
                            pixels, sizeof pixels) == AGL_OVERFLOW);
    assert(agl_surface_init(&rgb, 2, max_size, AGL_RGB555, 0,
                            pixels, sizeof pixels) == AGL_OVERFLOW);
    assert(rgb.width == 5 && rgb.height == 3 && rgb.stride == 11);
    assert(rgb.format == AGL_RGB555 && rgb.capacity == 33);
    assert(rgb.pixels == pixels);
    puts("PASS: RGB555 stride, capacity, both overflow checks and preservation");

    assert(agl_surface_init(&a, 5, 3, AGL_INDEX4, 2,
                            pixels, 9) == AGL_INVALID_ARGUMENT);
    assert(agl_surface_init(&a, 5, 3, AGL_INDEX4, 0,
                            pixels, 8) == AGL_INSUFFICIENT_STORAGE);
    assert(agl_surface_init(&a, 0, 3, AGL_INDEX4, 0,
                            pixels, 9) == AGL_INVALID_ARGUMENT);
    assert(agl_surface_init(&a, 5, 0, AGL_INDEX4, 0,
                            pixels, 9) == AGL_INVALID_ARGUMENT);
    assert(agl_surface_init(&a, 5, 3, (AGLFormat)99, 0,
                            pixels, 9) == AGL_UNSUPPORTED_FORMAT);
    assert(agl_surface_init(NULL, 5, 3, AGL_INDEX4, 0,
                            pixels, 9) == AGL_INVALID_ARGUMENT);
    assert(agl_surface_init(&a, 5, 3, AGL_INDEX4, 0,
                            NULL, 9) == AGL_INVALID_ARGUMENT);
    assert(agl_surface_init(&a, 2, max_size, AGL_INDEX8, 0,
                            pixels, sizeof pixels) == AGL_OVERFLOW);
    assert(a.width == 5 && a.height == 3 && a.stride == 3);
    assert(a.format == AGL_INDEX4 && a.capacity == 9);
    assert(a.pixels == pixels);
    puts("PASS: validation, overflow and unchanged descriptor");

    assert(agl_context_init(&context) == AGL_OK);
    assert(agl_context_init(&second) == AGL_OK);
    assert(context.target == NULL);
    assert(agl_set_target(&context, &a) == AGL_OK);
    assert(context.target == &a && second.target == NULL);
    assert(agl_set_target(&context, &b) == AGL_OK);
    assert(context.target == &b);
    assert(agl_set_target(&context, &rgb) == AGL_OK);
    assert(context.target == &rgb);
    assert(agl_set_target(&context, NULL) == AGL_OK);
    assert(context.target == NULL);
    assert(agl_context_init(NULL) == AGL_INVALID_ARGUMENT);
    assert(agl_set_target(NULL, &a) == AGL_INVALID_ARGUMENT);
    assert(memcmp(pixels, before, sizeof pixels) == 0);
    puts("PASS: independent contexts, binding, unbinding, no pixel writes");
    puts("AGL-01: all tests passed");
    return 0;
}
