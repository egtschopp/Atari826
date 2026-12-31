#include "atarigl.h"
#include <string.h>

/* Single packed row calculation shared by layout and surface init. */
static AGLResult packed_row_bytes(size_t width, AGLFormat format,
                                  size_t *row_bytes)
{
    size_t minimum;
    if (width == 0)
        return AGL_INVALID_ARGUMENT;
    switch (format) {
    case AGL_INDEX4:
        minimum = width / 2 + width % 2;
        break;
    case AGL_INDEX8:
        minimum = width;
        break;
    case AGL_RGB555:
        if (width > (size_t)-1 / 2)
            return AGL_OVERFLOW;
        minimum = width * 2;
        break;
    default:
        return AGL_UNSUPPORTED_FORMAT;
    }

    *row_bytes = minimum;
    return AGL_OK;
}

AGLResult agl_bitmap_layout(size_t width, size_t height, AGLFormat format,
                            size_t *row_bytes, size_t *total_bytes)
{
    size_t row;
    AGLResult result;
    if (row_bytes == NULL || total_bytes == NULL ||
        row_bytes == total_bytes || height == 0)
        return AGL_INVALID_ARGUMENT;
    result = packed_row_bytes(width,format,&row);
    if (result != AGL_OK)
        return result;
    if (height > (size_t)-1 / row)
        return AGL_OVERFLOW;
    *row_bytes = row;
    *total_bytes = row * height;
    return AGL_OK;
}

AGLResult agl_surface_init(AGLSurface *surface,
                           size_t width, size_t height,
                           AGLFormat format, size_t stride,
                           unsigned char *pixels, size_t capacity)
{
    size_t minimum;
    size_t required;
    AGLResult result;

    if (surface == NULL || pixels == NULL || width == 0 || height == 0)
        return AGL_INVALID_ARGUMENT;

    result = packed_row_bytes(width,format,&minimum);
    if (result != AGL_OK)
        return result;

    if (stride == 0)
        stride = minimum;
    if (stride < minimum)
        return AGL_INVALID_ARGUMENT;
    if (height > (size_t)-1 / stride)
        return AGL_OVERFLOW;
    required = stride * height;
    if (capacity < required)
        return AGL_INSUFFICIENT_STORAGE;

    surface->width = width;
    surface->height = height;
    surface->stride = stride;
    surface->format = format;
    surface->pixels = pixels;
    surface->capacity = capacity;
    surface->palette = NULL;
    surface->palette_bank = 0;
    return AGL_OK;
}

AGLResult agl_context_init(AGLContext *context)
{
    if (context == NULL)
        return AGL_INVALID_ARGUMENT;
    context->target = NULL;
    context->clip_enabled = 0;
    context->clip_left = context->clip_top = 0;
    context->clip_right = context->clip_bottom = 0;
    return AGL_OK;
}

AGLResult agl_set_target(AGLContext *context, AGLSurface *target)
{
    if (context == NULL)
        return AGL_INVALID_ARGUMENT;
    context->target = target;
    context->clip_enabled = 0;
    return AGL_OK;
}

/* Surface initialization has already checked the full row allocation.
   The caller must keep the bound descriptor and storage valid. */
static AGLResult pixel_address(const AGLContext *context, long x, long y,
                               unsigned char **pixel)
{
    const AGLSurface *surface;
    size_t offset;

    if (context == NULL)
        return AGL_INVALID_ARGUMENT;
    surface = context->target;
    if (surface == NULL)
        return AGL_NO_TARGET;
    if (x < 0 || y < 0 ||
        (unsigned long)(size_t)x != (unsigned long)x ||
        (unsigned long)(size_t)y != (unsigned long)y ||
        (size_t)x >= surface->width || (size_t)y >= surface->height)
        return AGL_OUT_OF_BOUNDS;

    offset = (size_t)y * surface->stride;
    switch (surface->format) {
    case AGL_INDEX4:
        offset += (size_t)x / 2;
        break;
    case AGL_INDEX8:
        offset += (size_t)x;
        break;
    case AGL_RGB555:
        offset += (size_t)x * 2;
        break;
    default:
        return AGL_UNSUPPORTED_FORMAT;
    }
    *pixel = surface->pixels + offset;
    return AGL_OK;
}

static AGLResult raw_put_pixel(AGLContext *context, long x, long y,
                        unsigned int color)
{
    unsigned char *p;
    AGLResult result;

    result = pixel_address(context, x, y, &p);
    if (result != AGL_OK)
        return result;

    switch (context->target->format) {
    case AGL_INDEX4:
        if (color > 15u)
            return AGL_INVALID_COLOR;
        if (x % 2 == 0)
            *p = (unsigned char)((*p & 0x0fu) | (color << 4));
        else
            *p = (unsigned char)((*p & 0xf0u) | color);
        break;
    case AGL_INDEX8:
        if (color > 255u)
            return AGL_INVALID_COLOR;
        *p = (unsigned char)color;
        break;
    case AGL_RGB555:
        if (color > 0x7fffu)
            return AGL_INVALID_COLOR;
        p[0] = (unsigned char)(color & 0xffu);
        p[1] = (unsigned char)(color >> 8);
        break;
    default:
        return AGL_UNSUPPORTED_FORMAT;
    }
    return AGL_OK;
}

AGLResult agl_get_pixel(const AGLContext *context, long x, long y,
                        unsigned int *color)
{
    unsigned char *p;
    AGLResult result;
    unsigned int value;

    if (color == NULL)
        return AGL_INVALID_ARGUMENT;

    result = pixel_address(context, x, y, &p);
    if (result != AGL_OK)
        return result;

    switch (context->target->format) {
    case AGL_INDEX4:
        value = x % 2 == 0 ? (unsigned int)(*p >> 4) :
                            (unsigned int)(*p & 0x0fu);
        break;
    case AGL_INDEX8:
        value = *p;
        break;
    case AGL_RGB555:
        value = (unsigned int)p[0] |
                ((unsigned int)(p[1] & 0x7fu) << 8);
        break;
    default:
        return AGL_UNSUPPORTED_FORMAT;
    }
    *color = value;
    return AGL_OK;
}

/* Validate the entire span before writing a single byte.
   Use remaining width/height instead of x+length or y+length,
   avoiding overflow when the caller supplies an enormous length. */
static AGLResult line_start(const AGLContext *context, long x, long y,
                            size_t length, unsigned int color,
                            int vertical, unsigned char **p)
{
    AGLResult result;
    const AGLSurface *s;

    if (length == 0)
        return AGL_INVALID_ARGUMENT;
    result = pixel_address(context, x, y, p);
    if (result != AGL_OK)
        return result;
    s = context->target;
    if (length > (vertical ? s->height - (size_t)y :
                             s->width - (size_t)x))
        return AGL_OUT_OF_BOUNDS;
    switch (s->format) {
    case AGL_INDEX4:
        return color <= 15u ? AGL_OK : AGL_INVALID_COLOR;
    case AGL_INDEX8:
        return color <= 255u ? AGL_OK : AGL_INVALID_COLOR;
    case AGL_RGB555:
        return color <= 0x7fffu ? AGL_OK : AGL_INVALID_COLOR;
    default:
        return AGL_UNSUPPORTED_FORMAT;
    }
}

static AGLResult raw_hline(AGLContext *context, long x, long y,
                    size_t length, unsigned int color)
{
    unsigned char *p;
    size_t pairs;
    AGLResult result;

    result = line_start(context, x, y, length, color, 0, &p);
    if (result != AGL_OK)
        return result;

    switch (context->target->format) {
    case AGL_INDEX4:
        /* Odd start: finish the first byte without changing its neighbor. */
        if (x % 2 != 0) {
            *p = (unsigned char)((*p & 0xf0u) | color);
            ++p;
            --length;
        }
        /* Complete bytes carry two identical palette indices. */
        pairs = length / 2;
        if (pairs != 0) {
            memset(p, (int)((color << 4) | color), pairs);
            p += pairs;
        }
        /* Preserve the low nibble at an odd-length end. */
        if (length % 2 != 0)
            *p = (unsigned char)((*p & 0x0fu) | (color << 4));
        break;
    case AGL_INDEX8:
        memset(p, (int)color, length);
        break;
    case AGL_RGB555:
        while (length != 0) {
            p[0] = (unsigned char)(color & 0xffu);
            p[1] = (unsigned char)(color >> 8);
            p += 2;
            --length;
        }
        break;
    default:
        return AGL_UNSUPPORTED_FORMAT;
    }
    return AGL_OK;
}

static AGLResult raw_vline(AGLContext *context, long x, long y,
                    size_t length, unsigned int color)
{
    unsigned char *p;
    size_t stride;
    unsigned int mask, value;
    AGLResult result;

    result = line_start(context, x, y, length, color, 1, &p);
    if (result != AGL_OK)
        return result;
    stride = context->target->stride;

    switch (context->target->format) {
    case AGL_INDEX4:
        mask = x % 2 == 0 ? 0x0fu : 0xf0u;
        value = x % 2 == 0 ? color << 4 : color;
        for (;;) {
            *p = (unsigned char)((*p & mask) | value);
            if (--length == 0)
                break;
            p += stride;
        }
        break;
    case AGL_INDEX8:
        for (;;) {
            *p = (unsigned char)color;
            if (--length == 0)
                break;
            p += stride;
        }
        break;
    case AGL_RGB555:
        for (;;) {
            p[0] = (unsigned char)(color & 0xffu);
            p[1] = (unsigned char)(color >> 8);
            if (--length == 0)
                break;
            p += stride;
        }
        break;
    default:
        return AGL_UNSUPPORTED_FORMAT;
    }
    return AGL_OK;
}

static AGLResult raw_line(AGLContext *context, long x0, long y0,
                   long x1, long y1, unsigned int color)
{
    unsigned char *p;
    AGLResult result;
    long dx, dy, major, minor, error, threshold, temp;
    int steep, minor_step;

    /* Validate both endpoints and color before drawing. The line
       stays inside the rectangle bounded by those endpoints. */
    result = line_start(context, x0, y0, 1, color, 0, &p);
    if (result != AGL_OK)
        return result;
    result = pixel_address(context, x1, y1, &p);
    if (result != AGL_OK)
        return result;

    /* All coordinates are nonnegative and representable in long.
       Absolute differences therefore cannot overflow. */
    dx = x1 >= x0 ? x1 - x0 : x0 - x1;
    dy = y1 >= y0 ? y1 - y0 : y0 - y1;
    steep = dy > dx;

    /* Normalize to increasing major axis. This fixes tie behavior
       regardless of the caller's endpoint order. */
    if ((!steep && x0 > x1) || (steep && y0 > y1)) {
        temp = x0; x0 = x1; x1 = temp;
        temp = y0; y0 = y1; y1 = temp;
    }
    if (dy == 0)
        return raw_hline(context, x0, y0, (size_t)dx + 1, color);
    if (dx == 0)
        return raw_vline(context, x0, y0, (size_t)dy + 1, color);

    major = steep ? dy : dx;
    minor = steep ? dx : dy;
    minor_step = steep ? (x1 > x0 ? 1 : -1) : (y1 > y0 ? 1 : -1);
    error = major / 2;
    threshold = major - minor;

    for (;;) {
        result = raw_put_pixel(context, x0, y0, color);
        if (result != AGL_OK)
            return result;
        if (steep ? y0 == y1 : x0 == x1)
            break;

        /* Equivalent to error += minor; if error >= major,
           subtract major and step the minor axis. Compare before
           adding to avoid overflow even at LONG_MAX. */
        if (error >= threshold) {
            error -= threshold;
            if (steep)
                x0 += minor_step;
            else
                y0 += minor_step;
        } else {
            error += minor;
        }
        if (steep)
            ++y0;
        else
            ++x0;
    }
    return AGL_OK;
}

/* Preflight both dimensions and color before writing any pixels.
   Subtraction avoids overflow in x+width and y+height. Even on a
   host with a wider size_t, the endpoints must fit the long API. */
static AGLResult rect_bounds(const AGLContext *context, long x, long y,
                             size_t width, size_t height,
                             unsigned int color, long *right, long *bottom)
{
    unsigned char *p;
    AGLResult result;
    if (width == 0 || height == 0)
        return AGL_INVALID_ARGUMENT;
    result = line_start(context, x, y, width, color, 0, &p);
    if (result != AGL_OK)
        return result;
    if (height > context->target->height - (size_t)y)
        return AGL_OUT_OF_BOUNDS;
    if ((unsigned long)(width - 1) > (unsigned long)(LONG_MAX - x) ||
        (unsigned long)(height - 1) > (unsigned long)(LONG_MAX - y))
        return AGL_OVERFLOW;
    *right = x + (long)(width - 1);
    *bottom = y + (long)(height - 1);
    return AGL_OK;
}

static AGLResult raw_rect(AGLContext *context, long x, long y,
                   size_t width, size_t height, unsigned int color)
{
    long right, bottom;
    AGLResult result;
    result = rect_bounds(context, x, y, width, height, color,
                         &right, &bottom);
    if (result != AGL_OK)
        return result;
    if (height == 1)
        return raw_hline(context, x, y, width, color);
    if (width == 1)
        return raw_vline(context, x, y, height, color);

    result = raw_hline(context, x, y, width, color);
    if (result != AGL_OK)
        return result;
    result = raw_hline(context, x, bottom, width, color);
    if (result != AGL_OK)
        return result;

    /* Top and bottom spans already contain the corners. */
    if (height > 2) {
        result = raw_vline(context, x, y + 1, height - 2, color);
        if (result != AGL_OK)
            return result;
        return raw_vline(context, right, y + 1, height - 2, color);
    }
    return AGL_OK;
}

static AGLResult raw_fill_rect(AGLContext *context, long x, long y,
                        size_t width, size_t height, unsigned int color)
{
    long right, bottom;
    AGLResult result;
    result = rect_bounds(context, x, y, width, height, color,
                         &right, &bottom);
    if (result != AGL_OK)
        return result;

    /* Reuse the packed INDEX4 and INDEX8 fast paths. Do not increment
       y beyond LONG_MAX after the last row. */
    for (;;) {
        result = raw_hline(context, x, y, width, color);
        if (result != AGL_OK)
            return result;
        if (y == bottom)
            break;
        ++y;
    }
    return AGL_OK;
}

AGLResult agl_set_clip(AGLContext *context, long x, long y,
                       size_t width, size_t height)
{
    long right, bottom;
    AGLResult result;
    result = rect_bounds(context, x, y, width, height, 0, &right, &bottom);
    if (result != AGL_OK)
        return result;
    context->clip_left = x;
    context->clip_top = y;
    context->clip_right = right;
    context->clip_bottom = bottom;
    context->clip_enabled = 1;
    return AGL_OK;
}

AGLResult agl_reset_clip(AGLContext *context)
{
    if (context == NULL)
        return AGL_INVALID_ARGUMENT;
    context->clip_enabled = 0;
    return AGL_OK;
}

/* Validate even completely invisible drawing operations. */
static AGLResult draw_check(const AGLContext *context, unsigned int color)
{
    if (context == NULL)
        return AGL_INVALID_ARGUMENT;
    if (context->target == NULL)
        return AGL_NO_TARGET;
    switch (context->target->format) {
    case AGL_INDEX4:
        return color <= 15u ? AGL_OK : AGL_INVALID_COLOR;
    case AGL_INDEX8:
        return color <= 255u ? AGL_OK : AGL_INVALID_COLOR;
    case AGL_RGB555:
        return color <= 0x7fffu ? AGL_OK : AGL_INVALID_COLOR;
    default:
        return AGL_UNSUPPORTED_FORMAT;
    }
}

static int inside(const AGLContext *c, long x, long y)
{
    return x >= c->clip_left && x <= c->clip_right &&
           y >= c->clip_top && y <= c->clip_bottom;
}

/* dist(a,b) is exact even when a=LONG_MIN and b=LONG_MAX, a<=b.
   Unsigned subtraction is defined modulo ULONG_MAX+1. */
static unsigned long dist(long a, long b)
{
    return (unsigned long)b - (unsigned long)a;
}

/* Move a nonnegative distance from a, known to end within long.
   Split at zero so no out-of-range unsigned-to-signed conversion occurs. */
static long advance(long a, unsigned long n)
{
    unsigned long to_zero;
    if (a < 0) {
        to_zero = 0UL - (unsigned long)a;
        if (n >= to_zero)
            return (long)(n - to_zero);
    }
    return a + (long)n;
}

static AGLResult end_coord(long start, size_t length, long *end)
{
    if (length == 0)
        return AGL_INVALID_ARGUMENT;
    if ((unsigned long)(length - 1) > dist(start, LONG_MAX))
        return AGL_OVERFLOW;
    *end = advance(start, (unsigned long)(length - 1));
    return AGL_OK;
}

static long larger(long a, long b) { return a > b ? a : b; }
static long smaller(long a, long b) { return a < b ? a : b; }

/* Internal inclusive-endpoint spans, already validated. Intersect before
   converting to a pixel count or computing any framebuffer address. */
static AGLResult clip_h(AGLContext *c, long left, long right, long y,
                        unsigned int color)
{
    if (y < c->clip_top || y > c->clip_bottom)
        return AGL_OK;
    left = larger(left, c->clip_left);
    right = smaller(right, c->clip_right);
    if (left > right)
        return AGL_OK;
    return raw_hline(c,left,y,(size_t)dist(left,right)+1,color);
}

static AGLResult clip_v(AGLContext *c, long x, long top, long bottom,
                        unsigned int color)
{
    if (x < c->clip_left || x > c->clip_right)
        return AGL_OK;
    top = larger(top,c->clip_top);
    bottom = smaller(bottom,c->clip_bottom);
    if (top > bottom)
        return AGL_OK;
    return raw_vline(c,x,top,(size_t)dist(top,bottom)+1,color);
}

AGLResult agl_put_pixel(AGLContext *c, long x, long y, unsigned int color)
{
    AGLResult r;
    if (c == NULL || !c->clip_enabled)
        return raw_put_pixel(c,x,y,color);
    r = draw_check(c,color);
    if (r != AGL_OK || !inside(c,x,y))
        return r;
    return raw_put_pixel(c,x,y,color);
}

AGLResult agl_hline(AGLContext *c, long x, long y, size_t length,
                    unsigned int color)
{
    long right;
    AGLResult r;
    if (c == NULL || !c->clip_enabled)
        return raw_hline(c,x,y,length,color);
    r=end_coord(x,length,&right);
    if (r != AGL_OK) return r;
    r=draw_check(c,color);
    if (r != AGL_OK) return r;
    return clip_h(c,x,right,y,color);
}

AGLResult agl_vline(AGLContext *c, long x, long y, size_t length,
                    unsigned int color)
{
    long bottom;
    AGLResult r;
    if (c == NULL || !c->clip_enabled)
        return raw_vline(c,x,y,length,color);
    r=end_coord(y,length,&bottom);
    if (r != AGL_OK) return r;
    r=draw_check(c,color);
    if (r != AGL_OK) return r;
    return clip_v(c,x,y,bottom,color);
}

static AGLResult clip_rect_bounds(AGLContext *c,long x,long y,size_t w,
                                  size_t h,unsigned int color,
                                  long *right,long *bottom)
{
    AGLResult r;
    r=end_coord(x,w,right);
    if (r != AGL_OK) return r;
    r=end_coord(y,h,bottom);
    if (r != AGL_OK) return r;
    return draw_check(c,color);
}

AGLResult agl_rect(AGLContext *c,long x,long y,size_t w,size_t h,
                   unsigned int color)
{
    long right,bottom;
    AGLResult r;
    if (c == NULL || !c->clip_enabled)
        return raw_rect(c,x,y,w,h,color);
    r=clip_rect_bounds(c,x,y,w,h,color,&right,&bottom);
    if (r != AGL_OK) return r;
    if (h==1) return clip_h(c,x,right,y,color);
    if (w==1) return clip_v(c,x,y,bottom,color);
    r=clip_h(c,x,right,y,color);
    if (r != AGL_OK) return r;
    r=clip_h(c,x,right,bottom,color);
    if (r != AGL_OK) return r;
    if (h>2) {
        r=clip_v(c,x,y+1,bottom-1,color);
        if (r != AGL_OK) return r;
        return clip_v(c,right,y+1,bottom-1,color);
    }
    return AGL_OK;
}

AGLResult agl_fill_rect(AGLContext *c,long x,long y,size_t w,size_t h,
                        unsigned int color)
{
    long right,bottom;
    AGLResult r;
    if (c == NULL || !c->clip_enabled)
        return raw_fill_rect(c,x,y,w,h,color);
    r=clip_rect_bounds(c,x,y,w,h,color,&right,&bottom);
    if (r != AGL_OK) return r;
    x=larger(x,c->clip_left);
    y=larger(y,c->clip_top);
    right=smaller(right,c->clip_right);
    bottom=smaller(bottom,c->clip_bottom);
    if (x>right || y>bottom)
        return AGL_OK;
    return raw_fill_rect(c,x,y,(size_t)dist(x,right)+1,
                          (size_t)dist(y,bottom)+1,color);
}

/* Add a<=m to remainder r<m, returning carry and avoiding overflow.
   Used only for the one-time fast-forward of an arbitrary line. */
static unsigned long add_mod(unsigned long *r,unsigned long a,unsigned long m)
{
    if (*r >= m-a) {
        *r -= m-a;
        return 1;
    }
    *r += a;
    return 0;
}

/* Compute quotient and remainder of (k*minor + major/2)/major
   without forming a potentially overflowing product. Binary long
   arithmetic processes k one bit at a time. k<=major, minor<=major,
   quotient<=k, so quotient arithmetic also fits unsigned long. */
static unsigned long line_phase(unsigned long k,unsigned long minor,
                                unsigned long major,unsigned long *error)
{
    unsigned long q=0,r=0;
    unsigned long bit=ULONG_MAX ^ (ULONG_MAX >> 1);
    while (bit != 0) {
        q=q*2+add_mod(&r,r,major);
        if (k & bit)
            q+=add_mod(&r,minor,major);
        bit >>= 1;
    }
    q+=add_mod(&r,major/2,major);
    *error=r;
    return q;
}

AGLResult agl_line(AGLContext *c,long x0,long y0,long x1,long y1,
                   unsigned int color)
{
    unsigned long dx,dy,major,minor,k,n,error,threshold;
    long a,b,m0,m1,start,end,t,pos,v;
    int steep,ascending;
    AGLResult r;
    if (c == NULL || !c->clip_enabled)
        return raw_line(c,x0,y0,x1,y1,color);
    r=draw_check(c,color);
    if (r != AGL_OK) return r;
    if (inside(c,x0,y0) && inside(c,x1,y1))
        return raw_line(c,x0,y0,x1,y1,color);
    if (larger(x0,x1)<c->clip_left || smaller(x0,x1)>c->clip_right ||
        larger(y0,y1)<c->clip_top || smaller(y0,y1)>c->clip_bottom)
        return AGL_OK;
    if (y0==y1) return clip_h(c,smaller(x0,x1),larger(x0,x1),y0,color);
    if (x0==x1) return clip_v(c,x0,smaller(y0,y1),larger(y0,y1),color);
    dx=dist(smaller(x0,x1),larger(x0,x1));
    dy=dist(smaller(y0,y1),larger(y0,y1));
    steep=dy>dx;
    major=steep?dy:dx;
    minor=steep?dx:dy;
    a=steep?y0:x0; b=steep?y1:x1;
    m0=steep?x0:y0; m1=steep?x1:y1;
    if (a>b) { t=a; a=b; b=t; t=m0; m0=m1; m1=t; }
    ascending=m1>=m0;
    start=larger(a,steep?c->clip_top:c->clip_left);
    end=smaller(b,steep?c->clip_bottom:c->clip_right);
    if (start>end) return AGL_OK;
    k=dist(a,start);
    n=line_phase(k,minor,major,&error);
    v=ascending?advance(m0,n):advance(m1,minor-n);
    threshold=major-minor;
    for (pos=start;;++pos) {
        x0=steep?v:pos;
        y0=steep?pos:v;
        if (inside(c,x0,y0)) {
            r=raw_put_pixel(c,x0,y0,color);
            if (r != AGL_OK) return r;
        }
        if (pos==end) break;
        if (error>=threshold) {
            error-=threshold;
            if (ascending) ++v;
            else --v;
        } else {
            error+=minor;
        }
    }
    return AGL_OK;
}

AGLResult agl_rgb555_pack(unsigned int red, unsigned int green,
                           unsigned int blue, unsigned int *color)
{
    if (color == NULL)
        return AGL_INVALID_ARGUMENT;
    if (red > 31u || green > 31u || blue > 31u)
        return AGL_INVALID_COLOR;
    *color = (red << 10) | (green << 5) | blue;
    return AGL_OK;
}

AGLResult agl_palette_init(AGLPalette *palette)
{
    if (palette == NULL)
        return AGL_INVALID_ARGUMENT;
    memset(palette->entries,0,sizeof palette->entries);
    return AGL_OK;
}

AGLResult agl_palette_set(AGLPalette *palette, unsigned int index,
                           unsigned int color)
{
    if (palette == NULL)
        return AGL_INVALID_ARGUMENT;
    if (index >= AGL_PALETTE_ENTRIES)
        return AGL_OUT_OF_BOUNDS;
    if (color > 0x7fffu)
        return AGL_INVALID_COLOR;
    palette->entries[index][0] = (unsigned char)(color & 0xffu);
    palette->entries[index][1] = (unsigned char)(color >> 8);
    return AGL_OK;
}

AGLResult agl_palette_get(const AGLPalette *palette, unsigned int index,
                           unsigned int *color)
{
    if (palette == NULL || color == NULL)
        return AGL_INVALID_ARGUMENT;
    if (index >= AGL_PALETTE_ENTRIES)
        return AGL_OUT_OF_BOUNDS;
    *color = (unsigned int)palette->entries[index][0] |
             ((unsigned int)(palette->entries[index][1] & 0x7fu) << 8);
    return AGL_OK;
}

AGLResult agl_palette_set_banked(AGLPalette *palette,unsigned int bank,
                                 unsigned int index,unsigned int color)
{
    if (palette == NULL)
        return AGL_INVALID_ARGUMENT;
    if (bank >= AGL_PALETTE_BANKS || index >= AGL_BANK_ENTRIES)
        return AGL_OUT_OF_BOUNDS;
    return agl_palette_set(palette,(bank << 4) | index,color);
}

AGLResult agl_palette_get_banked(const AGLPalette *palette,unsigned int bank,
                                 unsigned int index,unsigned int *color)
{
    if (palette == NULL || color == NULL)
        return AGL_INVALID_ARGUMENT;
    if (bank >= AGL_PALETTE_BANKS || index >= AGL_BANK_ENTRIES)
        return AGL_OUT_OF_BOUNDS;
    return agl_palette_get(palette,(bank << 4) | index,color);
}

AGLResult agl_surface_set_palette(AGLSurface *surface,
                                  const AGLPalette *palette,
                                  unsigned int bank)
{
    if (surface == NULL)
        return AGL_INVALID_ARGUMENT;
    if (surface->format != AGL_INDEX4 && surface->format != AGL_INDEX8)
        return AGL_UNSUPPORTED_FORMAT;
    if (bank >= AGL_PALETTE_BANKS ||
        (surface->format == AGL_INDEX8 && bank != 0))
        return AGL_OUT_OF_BOUNDS;
    if (palette == NULL && bank != 0)
        return AGL_INVALID_ARGUMENT;
    surface->palette = palette;
    surface->palette_bank = bank;
    return AGL_OK;
}

AGLResult agl_get_rgb555(const AGLContext *context,long x,long y,
                         unsigned int *color)
{
    unsigned int pixel;
    AGLResult result;
    const AGLSurface *surface;
    if (color == NULL)
        return AGL_INVALID_ARGUMENT;
    result=agl_get_pixel(context,x,y,&pixel);
    if (result != AGL_OK)
        return result;
    surface=context->target;
    if (surface->format == AGL_RGB555) {
        *color=pixel;
        return AGL_OK;
    }
    if (surface->palette == NULL)
        return AGL_NO_PALETTE;
    if (surface->format == AGL_INDEX4)
        return agl_palette_get_banked(surface->palette,
                                      surface->palette_bank,pixel,color);
    return agl_palette_get(surface->palette,pixel,color);
}

AGLResult agl_clear(AGLContext *context, unsigned int color)
{
    AGLResult result;
    result = draw_check(context,color);
    if (result != AGL_OK)
        return result;
    if (context->clip_enabled)
        return raw_fill_rect(context,context->clip_left,context->clip_top,
                  (size_t)dist(context->clip_left,context->clip_right)+1,
                  (size_t)dist(context->clip_top,context->clip_bottom)+1,color);
    return raw_fill_rect(context,0,0,context->target->width,
                          context->target->height,color);
}

/* Validate full transfer before the first byte is written.
   General alias detection is not portable C89; caller guarantees
   disjoint storage. Identical base addresses are rejected explicitly. */
static AGLResult bitmap_check(const AGLSurface *surface,
                               const unsigned char *data,size_t capacity,
                               size_t *row)
{
    size_t total;
    AGLResult result;
    if (surface == NULL || data == NULL || surface->pixels == NULL ||
        data == surface->pixels)
        return AGL_INVALID_ARGUMENT;
    result = agl_bitmap_layout(surface->width,surface->height,surface->format,
                                row,&total);
    if (result != AGL_OK)
        return result;
    if (capacity < total)
        return AGL_INSUFFICIENT_STORAGE;
    return AGL_OK;
}

/* Transfer one packed row, canonicalizing ignored bits. In INDEX4 an
   odd final pixel uses only the high nibble; preserve the destination
   low nibble on import, write zero on export. No row padding copied. */
static void bitmap_row(unsigned char *dst,const unsigned char *src,
                       size_t row,AGLFormat format,int odd,int importing)
{
    size_t i;
    if (format == AGL_INDEX4 && odd) {
        if (row > 1)
            memcpy(dst,src,row-1);
        dst[row-1]=(unsigned char)((src[row-1]&0xf0u) |
                        (importing ? dst[row-1]&0x0fu : 0u));
    } else {
        memcpy(dst,src,row);
        if (format == AGL_RGB555)
            for(i=1;i<row;i+=2)
                dst[i]&=0x7fu;
    }
}

AGLResult agl_bitmap_import(AGLSurface *surface,const unsigned char *data,
                             size_t capacity)
{
    size_t row,y;
    AGLResult result;
    result=bitmap_check(surface,data,capacity,&row);
    if (result != AGL_OK)
        return result;
    for(y=0;y<surface->height;++y)
        bitmap_row(surface->pixels+y*surface->stride,data+y*row,row,
                    surface->format,surface->width%2 != 0,1);
    return AGL_OK;
}

AGLResult agl_bitmap_export(const AGLSurface *surface,unsigned char *data,
                             size_t capacity)
{
    size_t row,y;
    AGLResult result;
    result=bitmap_check(surface,data,capacity,&row);
    if (result != AGL_OK)
        return result;
    for(y=0;y<surface->height;++y)
        bitmap_row(data+y*row,surface->pixels+y*surface->stride,row,
                    surface->format,surface->width%2 != 0,0);
    return AGL_OK;
}

/* Coordinates have already been checked for representable endpoints.
   Nonnegative endpoints less than size_t dimensions are safe to cast. */
static int blit_fits(const AGLSurface *s,long x,long y,long right,long bottom)
{
    return x>=0 && y>=0 &&
           (unsigned long)right < (unsigned long)s->width &&
           (unsigned long)bottom < (unsigned long)s->height;
}

static unsigned int blit_read(const unsigned char *row,size_t x,AGLFormat format)
{
    if (format==AGL_INDEX4)
        return x%2 ? row[x/2]&15u : row[x/2]>>4;
    if (format==AGL_INDEX8)
        return row[x];
    return (unsigned int)row[x*2] |
           ((unsigned int)(row[x*2+1]&127u)<<8);
}

static void blit_write(unsigned char *row,size_t x,AGLFormat format,
                        unsigned int pixel)
{
    if (format==AGL_INDEX4) {
        if (x%2)
            row[x/2]=(unsigned char)((row[x/2]&0xf0u)|pixel);
        else
            row[x/2]=(unsigned char)((row[x/2]&0x0fu)|(pixel<<4));
    } else if (format==AGL_INDEX8) {
        row[x]=(unsigned char)pixel;
    } else {
        row[x*2]=(unsigned char)(pixel&255u);
        row[x*2+1]=(unsigned char)(pixel>>8);
    }
}

/* Copy one row. Fully byte-aligned opaque cases use memmove;
   other cases step in the safe direction, preserving neighbor nibbles.
   RGB555 copy ignores reserved source bit and clears it on writes. */
static void blit_row(unsigned char *dst,const unsigned char *src,
                     size_t dx,size_t sx,size_t width,AGLFormat format,
                     int keyed,unsigned int key,int backward)
{
    size_t i,n;
    unsigned int pixel;
    if (!keyed) {
        if (format==AGL_INDEX8) {
            memmove(dst+dx,src+sx,width);
            return;
        }
        if (format==AGL_RGB555) {
            dst+=dx*2;src+=sx*2;n=width*2;
            memmove(dst,src,n);
            for(i=1;i<n;i+=2) dst[i]&=127u;
            return;
        }
        if (sx%2==0 && dx%2==0 && width%2==0) {
            memmove(dst+dx/2,src+sx/2,width/2);
            return;
        }
    }
    for(i=0;i<width;++i) {
        n=backward?width-1-i:i;
        pixel=blit_read(src,sx+n,format);
        if (!keyed || pixel!=key)
            blit_write(dst,dx+n,format,pixel);
    }
}

static AGLResult blit(AGLContext *c,const AGLSurface *src,
                       long sx,long sy,long dx,long dy,size_t width,
                       size_t height,int keyed,unsigned int key)
{
    AGLSurface *dst;
    AGLResult r;
    long sr,sb,dr,db,left,top;
    size_t i,n,ssx,ssy,ddx,ddy;
    int shared,reverse_rows,reverse_pixels;

    if (src==NULL) return AGL_INVALID_ARGUMENT;
    r=draw_check(c,keyed?key:0);
    if (r!=AGL_OK) return r;
    dst=c->target;
    if (src->format!=dst->format) return AGL_UNSUPPORTED_FORMAT;
    r=end_coord(sx,width,&sr); if (r!=AGL_OK) return r;
    r=end_coord(sy,height,&sb); if (r!=AGL_OK) return r;
    r=end_coord(dx,width,&dr); if (r!=AGL_OK) return r;
    r=end_coord(dy,height,&db); if (r!=AGL_OK) return r;
    if (!blit_fits(src,sx,sy,sr,sb)) return AGL_OUT_OF_BOUNDS;
    shared=src->pixels==dst->pixels;
    if (shared && src->stride!=dst->stride) return AGL_INVALID_ARGUMENT;

    if (!c->clip_enabled) {
        if (!blit_fits(dst,dx,dy,dr,db)) return AGL_OUT_OF_BOUNDS;
    } else {
        left=larger(dx,c->clip_left); top=larger(dy,c->clip_top);
        dr=smaller(dr,c->clip_right); db=smaller(db,c->clip_bottom);
        if (left>dr || top>db) return AGL_OK;
        /* Preserve correspondence: the discarded left/top destination
           pixels must also be skipped in the source. */
        sx=advance(sx,dist(dx,left)); sy=advance(sy,dist(dy,top));
        dx=left;dy=top;
        width=(size_t)dist(dx,dr)+1;
        height=(size_t)dist(dy,db)+1;
    }
    /* Equal base and stride imply the same coordinate mapping.
       Move bottom-up when destination is below source, and right-to-left
       when it is to the right on the same rows. */
    reverse_rows=shared && dy>sy;
    reverse_pixels=shared && dy==sy && dx>sx;
    ssx=(size_t)sx;ssy=(size_t)sy;ddx=(size_t)dx;ddy=(size_t)dy;
    for(i=0;i<height;++i) {
        n=reverse_rows?height-1-i:i;
        blit_row(dst->pixels+(ddy+n)*dst->stride,
                  src->pixels+(ssy+n)*src->stride,
                  ddx,ssx,width,dst->format,keyed,key,reverse_pixels);
    }
    return AGL_OK;
}

AGLResult agl_blit(AGLContext *context,const AGLSurface *source,
                   long sx,long sy,long dx,long dy,size_t width,size_t height)
{
    return blit(context,source,sx,sy,dx,dy,width,height,0,0);
}

AGLResult agl_blit_key(AGLContext *context,const AGLSurface *source,
                       long sx,long sy,long dx,long dy,size_t width,size_t height,
                       unsigned int key)
{
    return blit(context,source,sx,sy,dx,dy,width,height,1,key);
}

AGLResult agl_object_init(AGLObject *object, const AGLSurface *source,
                          long sx, long sy, size_t width, size_t height)
{
    long right, bottom;
    AGLResult result;

    if (object == NULL || source == NULL)
        return AGL_INVALID_ARGUMENT;

    result = end_coord(sx, width, &right);
    if (result != AGL_OK) return result;
    result = end_coord(sy, height, &bottom);
    if (result != AGL_OK) return result;
    if (!blit_fits(source, sx, sy, right, bottom))
        return AGL_OUT_OF_BOUNDS;

    object->source = source;
    object->sx = sx;
    object->sy = sy;
    object->width = width;
    object->height = height;
    object->x = object->y = 0;
    object->priority = 0;
    object->key_enabled = 0;
    object->key = 0;
    object->palette_bank = AGL_PALETTE_INHERIT;

    return AGL_OK;
}

AGLResult agl_object_set_position(AGLObject *object, long x, long y)
{
    long right, bottom;
    AGLResult r;
    if (object == NULL || object->source == NULL)
        return AGL_INVALID_ARGUMENT;
    r = end_coord(x, object->width, &right);
    if (r != AGL_OK) return r;
    r = end_coord(y, object->height, &bottom);
    if (r != AGL_OK) return r;
    object->x = x;
    object->y = y;
    return AGL_OK;
}

AGLResult agl_object_clip(const AGLObject *object,
                          size_t screen_width, size_t screen_height,
                          AGLObjectRegion *region)
{
    long right, bottom, screen_right, screen_bottom, left, top;
    AGLResult r;
    if (object == NULL || object->source == NULL || region == NULL)
        return AGL_INVALID_ARGUMENT;
    r = end_coord(0, screen_width, &screen_right);
    if (r != AGL_OK) return r;
    r = end_coord(0, screen_height, &screen_bottom);
    if (r != AGL_OK) return r;
    r = end_coord(object->x, object->width, &right);
    if (r != AGL_OK) return r;
    r = end_coord(object->y, object->height, &bottom);
    if (r != AGL_OK) return r;

    left = larger(object->x, 0);
    top = larger(object->y, 0);
    right = smaller(right, screen_right);
    bottom = smaller(bottom, screen_bottom);

    if (left > right || top > bottom) {
        region->sx = region->sy = region->x = region->y = 0;
        region->width = region->height = 0;
    } else {
        region->sx = advance(object->sx, dist(object->x, left));
        region->sy = advance(object->sy, dist(object->y, top));
        region->x = left;
        region->y = top;
        region->width = (size_t)dist(left, right) + 1;
        region->height = (size_t)dist(top, bottom) + 1;
    }
    return AGL_OK;
}

AGLResult agl_object_set_priority(AGLObject *object, unsigned int priority)
{
    if (object == NULL || object->source == NULL)
        return AGL_INVALID_ARGUMENT;
    if (priority > AGL_MAX_PRIORITY)
        return AGL_OUT_OF_BOUNDS;
    object->priority = priority;
    return AGL_OK;
}

AGLResult agl_object_set_transparency(AGLObject *object, int enabled,
                                    unsigned int key)
{
    unsigned int max;
    if (object == NULL || object->source == NULL ||
        (enabled != 0 && enabled != 1))
        return AGL_INVALID_ARGUMENT;
    switch (object->source->format) {
    case AGL_INDEX4: max = 15u; break;
    case AGL_INDEX8: max = 255u; break;
    case AGL_RGB555: max = 0x7fffu; break;
    default: return AGL_UNSUPPORTED_FORMAT;
    }
    if (key > max)
        return AGL_INVALID_COLOR;
    object->key_enabled = enabled;
    object->key = key;
    return AGL_OK;
}

AGLResult agl_object_sample(const AGLObject *object, long x, long y,
                           AGLObjectPixel *pixel)
{
    const AGLSurface *source;
    unsigned long dx, dy;
    size_t sx, sy;
    unsigned int raw;
    if (object == NULL || object->source == NULL || pixel == NULL)
        return AGL_INVALID_ARGUMENT;
    if (x < 0 || y < 0)
        return AGL_OUT_OF_BOUNDS;

    source = object->source;
    if (source->format != AGL_INDEX4 && source->format != AGL_INDEX8 &&
        source->format != AGL_RGB555)
        return AGL_UNSUPPORTED_FORMAT;
    if (x < object->x || y < object->y) {
        pixel->object = NULL;
        pixel->raw = 0;
        return AGL_OK;
    }
    dx = dist(object->x, x);
    dy = dist(object->y, y);
    if (dx >= object->width || dy >= object->height) {
        pixel->object = NULL;
        pixel->raw = 0;
        return AGL_OK;
    }

    /* AGL-05A validated the source region; offsets inside the object
       necessarily map inside that same region. */
    sx = (size_t)object->sx + (size_t)dx;
    sy = (size_t)object->sy + (size_t)dy;
    raw = blit_read(source->pixels + sy * source->stride, sx,
                    source->format);
    if (object->key_enabled && raw == object->key) {
        pixel->object = NULL;
        pixel->raw = 0;
    } else {
        pixel->object = object;
        pixel->raw = raw;
    }
    return AGL_OK;
}

AGLResult agl_object_pick(const AGLObject *first, const AGLObject *second,
                         long x, long y, AGLObjectPixel *pixel)
{
    const AGLObject *front, *back;
    AGLObjectPixel candidate;
    AGLResult r;
    if (first == NULL || first->source == NULL ||
        second == NULL || second->source == NULL || pixel == NULL)
        return AGL_INVALID_ARGUMENT;

    if (first->priority > second->priority) {
        front = first;
        back = second;
    } else {
        front = second;
        back = first;
    }
    r = agl_object_sample(front, x, y, &candidate);
    if (r != AGL_OK) return r;
    if (candidate.object == NULL) {
        r = agl_object_sample(back, x, y, &candidate);
        if (r != AGL_OK) return r;
    }
    *pixel = candidate;
    return AGL_OK;
}

AGLResult agl_object_set_palette_bank(AGLObject *object,
                                     unsigned int bank)
{
    if (object == NULL || object->source == NULL)
        return AGL_INVALID_ARGUMENT;
    if (object->source->format != AGL_INDEX4)
        return AGL_UNSUPPORTED_FORMAT;
    if (bank > AGL_PALETTE_INHERIT)
        return AGL_OUT_OF_BOUNDS;
    object->palette_bank = bank;
    return AGL_OK;
}

AGLResult agl_object_resolve_rgb555(const AGLObjectPixel *pixel,
                                   unsigned int *color)
{
    const AGLObject *object;
    const AGLSurface *source;
    unsigned int bank;
    if (pixel == NULL || color == NULL)
        return AGL_INVALID_ARGUMENT;
    object = pixel->object;
    if (object == NULL)
        return AGL_NO_PIXEL;
    source = object->source;
    if (source == NULL)
        return AGL_INVALID_ARGUMENT;

    switch (source->format) {
    case AGL_INDEX4:
        if (pixel->raw > 15u) return AGL_INVALID_COLOR;
        if (source->palette == NULL) return AGL_NO_PALETTE;
        bank = object->palette_bank;
        if (bank == AGL_PALETTE_INHERIT)
            bank = source->palette_bank;
        return agl_palette_get_banked(source->palette, bank,
                                      pixel->raw, color);
    case AGL_INDEX8:
        if (pixel->raw > 255u) return AGL_INVALID_COLOR;
        if (source->palette == NULL) return AGL_NO_PALETTE;
        return agl_palette_get(source->palette, pixel->raw, color);
    case AGL_RGB555:
        if (pixel->raw > 0x7fffu) return AGL_INVALID_COLOR;
        *color = pixel->raw;
        return AGL_OK;
    default:
        return AGL_UNSUPPORTED_FORMAT;
    }
}

static AGLResult list_check(const AGLObject *const *objects, size_t count)
{
    size_t i;
    const AGLObject *o;
    if (count != 0 && objects == NULL)
        return AGL_INVALID_ARGUMENT;
    for (i = 0; i < count; ++i) {
        o = objects[i];
        if (o == NULL || o->source == NULL)
            return AGL_INVALID_ARGUMENT;
        if (o->source->format != AGL_INDEX4 &&
            o->source->format != AGL_INDEX8 &&
            o->source->format != AGL_RGB555)
            return AGL_UNSUPPORTED_FORMAT;
    }
    return AGL_OK;
}

AGLResult agl_object_list_init(AGLObjectList *list,
                               const AGLObject *const *objects,
                               size_t count)
{
    AGLResult r;
    if (list == NULL) return AGL_INVALID_ARGUMENT;
    r = list_check(objects, count);
    if (r != AGL_OK) return r;
    list->objects = objects;
    list->count = count;
    return AGL_OK;
}

/* Called after list validation. Reverse traversal: earlier entries
   cannot displace a current winner of equal priority. */
static AGLResult list_pick(const AGLObjectList *list,long x,long y,
                           AGLObjectPixel *pixel)
{
    size_t i;
    const AGLObject *o;
    AGLObjectPixel winner, candidate;
    AGLResult r;
    winner.object = NULL;
    winner.raw = 0;
    for (i = list->count; i != 0; --i) {
        o = list->objects[i-1];
        if (winner.object != NULL &&
            o->priority <= winner.object->priority)
            continue;
        r = agl_object_sample(o,x,y,&candidate);
        if (r != AGL_OK) return r;
        if (candidate.object != NULL) {
            winner = candidate;
            if (o->priority == AGL_MAX_PRIORITY) break;
        }
    }
    *pixel = winner;
    return AGL_OK;
}

AGLResult agl_object_list_sample(const AGLObjectList *list,long x,long y,
                                 AGLObjectPixel *pixel)
{
    AGLResult r;
    if (list == NULL || pixel == NULL) return AGL_INVALID_ARGUMENT;
    if (x < 0 || y < 0) return AGL_OUT_OF_BOUNDS;
    r = list_check(list->objects,list->count);
    if (r != AGL_OK) return r;
    return list_pick(list,x,y,pixel);
}

/* Exact reference result; target background is independent of
   source palettes and lower than every opaque object, even priority 0. */
static AGLResult composed_color(const AGLObjectList *list,long x,long y,
                                unsigned int background,unsigned int *color)
{
    AGLObjectPixel winner;
    AGLResult r;
    r = list_pick(list,x,y,&winner);
    if (r != AGL_OK) return r;
    if (winner.object == NULL) {
        *color = background;
        return AGL_OK;
    }
    return agl_object_resolve_rgb555(&winner,color);
}

AGLResult agl_compose(const AGLObjectList *list, AGLSurface *target,
                      unsigned int background)
{
    size_t i,x,y;
    long endpoint;
    unsigned int color;
    AGLResult r;
    if (list == NULL || target == NULL || target->pixels == NULL)
        return AGL_INVALID_ARGUMENT;
    if (target->format != AGL_RGB555) return AGL_UNSUPPORTED_FORMAT;
    if (background > 0x7fffu) return AGL_INVALID_COLOR;
    r = end_coord(0,target->width,&endpoint); if (r != AGL_OK) return r;
    r = end_coord(0,target->height,&endpoint); if (r != AGL_OK) return r;
    r = list_check(list->objects,list->count);
    if (r != AGL_OK) return r;
    for (i = 0; i < list->count; ++i)
        if (target->pixels == list->objects[i]->source->pixels)
            return AGL_INVALID_ARGUMENT;

    /* Preflight every winning pixel before touching the destination.
       In particular an occluded or keyed object may lack a palette;
       missing palette is only an error if its pixel wins. The scene
       is immutable during both passes by contract. */
    for (y = 0; y < target->height; ++y)
        for (x = 0; x < target->width; ++x) {
            r = composed_color(list,(long)x,(long)y,background,&color);
            if (r != AGL_OK) return r;
        }

    for (y = 0; y < target->height; ++y)
        for (x = 0; x < target->width; ++x) {
            r = composed_color(list,(long)x,(long)y,background,&color);
            if (r != AGL_OK) return r;
            blit_write(target->pixels+y*target->stride,x,AGL_RGB555,color);
        }
    return AGL_OK;
}

static AGLResult line_layout(size_t width,size_t height,size_t capacity)
{
    long endpoint;
    AGLResult r;
    r=end_coord(0,width,&endpoint); if(r!=AGL_OK) return r;
    r=end_coord(0,height,&endpoint); if(r!=AGL_OK) return r;
    if(width>(size_t)-1/2) return AGL_OVERFLOW;
    if(capacity<width*2) return AGL_INSUFFICIENT_STORAGE;
    return AGL_OK;
}

/* Work stays in original list order. Each span caches the actual
   source row and clipped horizontal range, once per active object. */
static AGLResult scan_spans(const AGLObjectList *list,
                            size_t width,size_t height,size_t y,
                            unsigned char *output,AGLScanSpan *work,
                            size_t capacity,size_t *count)
{
    size_t i,n=0,sy;
    AGLObjectRegion region;
    const AGLObject *o;
    AGLResult r;
    for(i=0;i<list->count;++i) {
        o=list->objects[i];
        if(output==o->source->pixels) return AGL_INVALID_ARGUMENT;
        r=agl_object_clip(o,width,height,&region);
        if(r!=AGL_OK) return r;
        if(region.width==0 || y<(size_t)region.y ||
           y-(size_t)region.y>=region.height)
            continue;
        if(n>=capacity) return AGL_INSUFFICIENT_STORAGE;
        sy=(size_t)region.sy+(y-(size_t)region.y);
        work[n].object=o;
        work[n].row=o->source->pixels+sy*o->source->stride;
        work[n].sx=(size_t)region.sx;
        work[n].left=(size_t)region.x;
        work[n].width=region.width;
        ++n;
    }
    *count=n;
    return AGL_OK;
}

static AGLResult scan_color(const AGLScanSpan *work,size_t count,
                            size_t x,unsigned int background,
                            unsigned int *color)
{
    size_t i;
    const AGLScanSpan *s;
    const AGLObject *o;
    AGLObjectPixel winner;
    unsigned int raw;
    winner.object=NULL;
    winner.raw=0;
    for(i=count;i!=0;--i) {
        s=&work[i-1];o=s->object;
        if(winner.object!=NULL && o->priority<=winner.object->priority)
            continue;
        if(x<s->left || x-s->left>=s->width) continue;
        raw=blit_read(s->row,s->sx+x-s->left,o->source->format);
        if(o->key_enabled && raw==o->key) continue;
        winner.object=o;winner.raw=raw;
        if(o->priority==AGL_MAX_PRIORITY) break;
    }
    if(winner.object==NULL) {
        *color=background;
        return AGL_OK;
    }
    return agl_object_resolve_rgb555(&winner,color);
}

AGLResult agl_scanline_render(const AGLObjectList *list,
                              size_t width,size_t height,size_t y,
                              unsigned int background,
                              unsigned char *output,size_t capacity,
                              AGLScanSpan *work,size_t work_capacity)
{
    size_t x,n;
    unsigned int color;
    AGLResult r;
    if(list==NULL || output==NULL || (work==NULL && work_capacity!=0))
        return AGL_INVALID_ARGUMENT;
    if(background>0x7fffu) return AGL_INVALID_COLOR;
    r=line_layout(width,height,capacity); if(r!=AGL_OK) return r;
    if(y>=height) return AGL_OUT_OF_BOUNDS;
    r=list_check(list->objects,list->count); if(r!=AGL_OK) return r;
    r=scan_spans(list,width,height,y,output,work,work_capacity,&n);
    if(r!=AGL_OK) return r;

    /* Preflight winning colors before changing output, as in 05E. */
    for(x=0;x<width;++x) {
        r=scan_color(work,n,x,background,&color);
        if(r!=AGL_OK) return r;
    }
    for(x=0;x<width;++x) {
        r=scan_color(work,n,x,background,&color);
        if(r!=AGL_OK) return r;
        blit_write(output,x,AGL_RGB555,color);
    }
    return AGL_OK;
}

AGLResult agl_line_buffers_init(AGLLineBuffers *lines,
                                size_t width,size_t height,
                                unsigned char *a,unsigned char *b,
                                size_t capacity)
{
    AGLResult r;
    if(lines==NULL || a==NULL || b==NULL || a==b)
        return AGL_INVALID_ARGUMENT;
    r=line_layout(width,height,capacity); if(r!=AGL_OK) return r;
    lines->buffers[0]=a;lines->buffers[1]=b;
    lines->width=width;lines->height=height;lines->capacity=capacity;
    lines->front=0;lines->ready=0;lines->next_y=0;
    return AGL_OK;
}

AGLResult agl_line_buffers_prepare(AGLLineBuffers *lines,
                                   const AGLObjectList *list,
                                   unsigned int background,
                                   AGLScanSpan *work,size_t work_capacity)
{
    AGLResult r;
    size_t i;
    if(lines==NULL || list==NULL) return AGL_INVALID_ARGUMENT;
    if(lines->ready) return AGL_BUSY;
    if(lines->next_y==lines->height) return AGL_END_OF_FRAME;
    r=list_check(list->objects,list->count); if(r!=AGL_OK) return r;
    for(i=0;i<list->count;++i)
        if(lines->buffers[lines->front]==list->objects[i]->source->pixels)
            return AGL_INVALID_ARGUMENT;
    r=agl_scanline_render(list,lines->width,lines->height,lines->next_y,
                           background,lines->buffers[1u-lines->front],
                           lines->capacity,work,work_capacity);
    if(r!=AGL_OK) return r;
    lines->ready=1;
    return AGL_OK;
}

AGLResult agl_line_buffers_swap(AGLLineBuffers *lines)
{
    if(lines==NULL) return AGL_INVALID_ARGUMENT;
    if(!lines->ready) return AGL_NOT_READY;
    lines->front=1u-lines->front;
    ++lines->next_y;
    lines->ready=0;
    return AGL_OK;
}

AGLResult agl_line_buffers_current(const AGLLineBuffers *lines,
                                   const unsigned char **pixels,size_t *y)
{
    if(lines==NULL || pixels==NULL || y==NULL) return AGL_INVALID_ARGUMENT;
    if(lines->next_y==0) return AGL_NOT_READY;
    *pixels=lines->buffers[lines->front];
    *y=lines->next_y-1;
    return AGL_OK;
}

/* Checked arithmetic keeps the model portable to 32-bit unsigned long. */
static int demand_add(unsigned long *v,unsigned long n)
{
    if(n>ULONG_MAX-*v) return 0;
    *v+=n;
    return 1;
}

static int demand_mul(unsigned long a,unsigned long b,unsigned long *v)
{
    if(b && a>ULONG_MAX/b) return 0;
    *v=a*b;
    return 1;
}

static int demand_run(const AGLBusProfile *p, AGLLineDemand *d,
                      unsigned long offset,unsigned long bytes)
{
    unsigned long first,last,words,opens,pages,transfers,t;
    if(!bytes) return 1;
    if(bytes-1>ULONG_MAX-offset) return 0;
    first=offset/p->bus_bytes;
    last=(offset+(bytes-1))/p->bus_bytes;
    if(last-first==ULONG_MAX) return 0;
    words=last-first+1;
    opens=last/p->page_words-first/p->page_words+1;
    pages=words-opens;
    return demand_mul(words,p->bus_bytes,&transfers) &&
           demand_add(&d->transfer_bytes,transfers) &&
           demand_add(&d->random_cycles,opens) &&
           demand_add(&d->page_cycles,pages) &&
           demand_mul(opens,p->random_ns,&t) &&
           demand_add(&d->fetch_ns,t) &&
           demand_mul(pages,p->page_ns,&t) &&
           demand_add(&d->fetch_ns,t);
}

AGLResult agl_estimate_scanline(const AGLObjectList *list,
                                size_t width,size_t height,size_t y,
                                const AGLBusProfile *p,AGLLineDemand *out)
{
    AGLLineDemand d;
    AGLObjectRegion region;
    AGLResult r;
    const AGLSurface *s;
    size_t i;
    long end;
    unsigned long sy,sx,n,xbyte,bytes,offset;
    if(!list || !p || !out ||
       (p->bus_bytes!=1 && p->bus_bytes!=2 && p->bus_bytes!=4) ||
       !p->page_words || !p->random_ns || !p->page_ns ||
       p->page_ns>p->random_ns || !p->budget_ns)
        return AGL_INVALID_ARGUMENT;
    r=end_coord(0,width,&end); if(r!=AGL_OK) return r;
    r=end_coord(0,height,&end); if(r!=AGL_OK) return r;
    if(y>=height) return AGL_OUT_OF_BOUNDS;
    r=list_check(list->objects,list->count); if(r!=AGL_OK) return r;
    memset(&d,0,sizeof d);
    for(i=0;i<list->count;++i) {
        s=list->objects[i]->source;
        r=agl_object_clip(list->objects[i],width,height,&region);
        if(r!=AGL_OK) return r;
        if(!region.width || y<(size_t)region.y ||
           y-(size_t)region.y>=region.height) continue;
        sy=(unsigned long)region.sy+(unsigned long)(y-(size_t)region.y);
        sx=(unsigned long)region.sx;
        n=(unsigned long)region.width;
        switch(s->format) {
        case AGL_INDEX4:
            xbyte=sx/2;
            bytes=(sx+n-1)/2-xbyte+1;
            break;
        case AGL_INDEX8: xbyte=sx; bytes=n; break;
        case AGL_RGB555:
            if(!demand_mul(sx,2,&xbyte) || !demand_mul(n,2,&bytes))
                return AGL_OVERFLOW;
            break;
        default: return AGL_UNSUPPORTED_FORMAT;
        }
        if(!demand_mul(sy,(unsigned long)s->stride,&offset) ||
           !demand_add(&offset,xbyte) ||
           !demand_add(&d.active_objects,1) ||
           !demand_add(&d.candidate_pixels,n) ||
           !demand_add(&d.source_bytes,bytes) ||
           !demand_add(&d.descriptor_bytes,p->descriptor_bytes) ||
           !demand_run(p,&d,offset,bytes) ||
           !demand_run(p,&d,0,p->descriptor_bytes))
            return AGL_OVERFLOW;
    }
    d.bandwidth_ok=d.fetch_ns<=p->budget_ns;
    d.objects_ok=!p->max_active || d.active_objects<=p->max_active;
    *out=d;
    return AGL_OK;
}

AGLResult agl_tileset_init(AGLTileset *set,const AGLSurface *atlas,
                          size_t tw,size_t th)
{
    AGLTileset next;
    if(!set || !atlas || !tw || !th || !atlas->pixels ||
       !atlas->width || !atlas->height ||
       atlas->width%tw || atlas->height%th)
        return AGL_INVALID_ARGUMENT;
    if(atlas->format!=AGL_INDEX4 && atlas->format!=AGL_INDEX8 &&
       atlas->format!=AGL_RGB555) return AGL_UNSUPPORTED_FORMAT;
    next.atlas=atlas; next.tile_width=tw; next.tile_height=th;
    next.columns=atlas->width/tw; next.rows=atlas->height/th;
    if(next.columns>AGL_TILE_LIMIT/next.rows) return AGL_OUT_OF_BOUNDS;
    next.count=next.columns*next.rows;
    *set=next;
    return AGL_OK;
}

AGLResult agl_tilemap_init(AGLTileMap *map,const AGLTileset *set,
                           size_t cols,size_t rows,size_t stride,
                           unsigned char *entries,size_t capacity)
{
    size_t minimum;
    AGLTileMap next;
    if(!map || !set || !set->atlas || !set->tile_width ||
       !set->tile_height || !entries || !cols || !rows)
        return AGL_INVALID_ARGUMENT;
    if(cols>(size_t)-1/2 || cols>(size_t)-1/set->tile_width ||
       rows>(size_t)-1/set->tile_height) return AGL_OVERFLOW;
    minimum=2*cols;
    if(!stride) stride=minimum;
    if(stride<minimum) return AGL_INVALID_ARGUMENT;
    if(rows>(size_t)-1/stride) return AGL_OVERFLOW;
    if(capacity<rows*stride) return AGL_INSUFFICIENT_STORAGE;
    next.tileset=set; next.columns=cols; next.rows=rows;
    next.stride=stride; next.capacity=capacity; next.entries=entries;
    *map=next;
    return AGL_OK;
}

static AGLResult tile_entry_check(const AGLTileMap *map,
                                   unsigned int tile,unsigned int bank)
{
    if(tile>=map->tileset->count || bank>=AGL_PALETTE_BANKS)
        return AGL_OUT_OF_BOUNDS;
    if(map->tileset->atlas->format!=AGL_INDEX4 && bank!=0)
        return AGL_UNSUPPORTED_FORMAT;
    return AGL_OK;
}

AGLResult agl_tilemap_set(AGLTileMap *map,size_t col,size_t row,
                          unsigned int tile,unsigned int bank)
{
    unsigned int word;
    unsigned char *p;
    AGLResult r;
    if(!map || !map->tileset || !map->entries) return AGL_INVALID_ARGUMENT;
    if(col>=map->columns || row>=map->rows) return AGL_OUT_OF_BOUNDS;
    r=tile_entry_check(map,tile,bank); if(r!=AGL_OK) return r;
    p=map->entries+row*map->stride+2*col;
    word=(bank<<12)|tile;
    p[0]=(unsigned char)(word&255u);
    p[1]=(unsigned char)(word>>8);
    return AGL_OK;
}

AGLResult agl_tilemap_get(const AGLTileMap *map,size_t col,size_t row,
                          unsigned int *tile,unsigned int *bank)
{
    const unsigned char *p;
    unsigned int word,t,b;
    AGLResult r;
    if(!map || !map->tileset || !map->entries || !tile || !bank ||
       tile==bank) return AGL_INVALID_ARGUMENT;
    if(col>=map->columns || row>=map->rows) return AGL_OUT_OF_BOUNDS;
    p=map->entries+row*map->stride+2*col;
    word=(unsigned int)p[0]|((unsigned int)p[1]<<8);
    t=word&4095u; b=word>>12;
    r=tile_entry_check(map,t,b); if(r!=AGL_OK) return r;
    *tile=t; *bank=b;
    return AGL_OK;
}

AGLResult agl_layer_init(AGLBackgroundLayer *layer,const AGLTileMap *map,
                         unsigned int priority)
{
    if(!layer || !map || !map->tileset || !map->entries)
        return AGL_INVALID_ARGUMENT;
    if(priority>AGL_MAX_PRIORITY) return AGL_OUT_OF_BOUNDS;
    layer->map=map; layer->priority=priority;
    layer->scroll_x=0; layer->scroll_y=0;
    layer->edge_x=AGL_EDGE_EMPTY; layer->edge_y=AGL_EDGE_EMPTY;
    layer->key_enabled=0; layer->key=0;
    return AGL_OK;
}

AGLResult agl_layer_sample(const AGLBackgroundLayer *layer,size_t x,size_t y,
                           AGLTileSample *sample)
{
    const AGLTileset *set;
    const AGLSurface *atlas;
    size_t sx,sy;
    AGLTileSample next;
    AGLResult r;
    if(!layer || !layer->map || !layer->map->tileset || !sample)
        return AGL_INVALID_ARGUMENT;
    set=layer->map->tileset; atlas=set->atlas;
    r=agl_tilemap_get(layer->map,x/set->tile_width,y/set->tile_height,
                      &next.tile,&next.bank);
    if(r!=AGL_OK) return r;
    sx=(next.tile%set->columns)*set->tile_width+x%set->tile_width;
    sy=(next.tile/set->columns)*set->tile_height+y%set->tile_height;
    next.raw=blit_read(atlas->pixels+sy*atlas->stride,sx,atlas->format);
    *sample=next;
    return AGL_OK;
}

static AGLResult layer_resolve(const AGLBackgroundLayer *layer,
                               const AGLTileSample *sample,unsigned int *color)
{
    const AGLSurface *atlas=layer->map->tileset->atlas;
    if(atlas->format==AGL_RGB555) { *color=sample->raw; return AGL_OK; }
    if(!atlas->palette) return AGL_NO_PALETTE;
    if(atlas->format==AGL_INDEX4)
        return agl_palette_get_banked(atlas->palette,sample->bank,
                                      sample->raw,color);
    return agl_palette_get(atlas->palette,sample->raw,color);
}

AGLResult agl_layer_get_rgb555(const AGLBackgroundLayer *layer,
                               size_t x,size_t y,unsigned int *color)
{
    AGLTileSample sample;
    AGLResult r;
    if(!color) return AGL_INVALID_ARGUMENT;
    r=agl_layer_sample(layer,x,y,&sample); if(r!=AGL_OK) return r;
    return layer_resolve(layer,&sample,color);
}

static int edge_valid(AGLEdgeMode mode)
{
    return mode==AGL_EDGE_EMPTY || mode==AGL_EDGE_WRAP ||
           mode==AGL_EDGE_CLAMP;
}

AGLResult agl_layer_set_scroll(AGLBackgroundLayer *layer,long x,long y)
{
    if(!layer || !layer->map) return AGL_INVALID_ARGUMENT;
    layer->scroll_x=x; layer->scroll_y=y;
    return AGL_OK;
}

AGLResult agl_layer_set_edges(AGLBackgroundLayer *layer,
                              AGLEdgeMode x,AGLEdgeMode y)
{
    if(!layer || !layer->map || !edge_valid(x) || !edge_valid(y))
        return AGL_INVALID_ARGUMENT;
    layer->edge_x=x; layer->edge_y=y;
    return AGL_OK;
}

/* C89 flat-memory contract: size_t fits unsigned long. Never form an
   overflowing x+scroll, and don't rely on signed negative remainder.
   Conversion of negative long to unsigned long is defined modulo. */
static AGLResult view_axis(size_t x,long scroll,size_t extent,
                            AGLEdgeMode mode,size_t *mapped)
{
    unsigned long a=(unsigned long)x, n=(unsigned long)extent;
    unsigned long b;
    int low=0,high=0;
    if(!n || !edge_valid(mode)) return AGL_INVALID_ARGUMENT;
    b=scroll<0?0UL-(unsigned long)scroll:(unsigned long)scroll;
    if(mode==AGL_EDGE_WRAP) {
        a%=n; b%=n;
        if(scroll<0) a=a>=b?a-b:n-(b-a);
        else a=a>=n-b?a-(n-b):a+b;
    } else {
        if(scroll<0) {
            if(a<b) low=1;
            else { a-=b; if(a>=n) high=1; }
        } else {
            if(a>=n || b>=n-a) high=1;
            else a+=b;
        }
        if(low || high) {
            if(mode==AGL_EDGE_EMPTY) return AGL_NO_PIXEL;
            a=low?0:n-1;
        }
    }
    *mapped=(size_t)a;
    return AGL_OK;
}

AGLResult agl_layer_view_sample(const AGLBackgroundLayer *layer,
                                size_t x,size_t y,AGLTileSample *sample)
{
    const AGLTileMap *map;
    size_t mx,my,width,height;
    AGLResult r;
    if(!layer || !layer->map || !layer->map->tileset || !sample ||
       !edge_valid(layer->edge_x) || !edge_valid(layer->edge_y))
        return AGL_INVALID_ARGUMENT;
    map=layer->map;
    /* Products validated by map initialization; bound geometry stable. */
    width=map->columns*map->tileset->tile_width;
    height=map->rows*map->tileset->tile_height;
    r=view_axis(x,layer->scroll_x,width,layer->edge_x,&mx);
    if(r!=AGL_OK) return r;
    r=view_axis(y,layer->scroll_y,height,layer->edge_y,&my);
    if(r!=AGL_OK) return r;
    return agl_layer_sample(layer,mx,my,sample);
}

AGLResult agl_layer_view_get_rgb555(const AGLBackgroundLayer *layer,
                                    size_t x,size_t y,unsigned int *color)
{
    AGLTileSample sample;
    AGLResult r;
    if(!color) return AGL_INVALID_ARGUMENT;
    r=agl_layer_view_sample(layer,x,y,&sample); if(r!=AGL_OK) return r;
    return layer_resolve(layer,&sample,color);
}

AGLResult agl_layer_set_transparency(AGLBackgroundLayer *layer,
                                      int enabled,unsigned int key)
{
    unsigned int max;
    if(!layer || !layer->map || !layer->map->tileset ||
       !layer->map->tileset->atlas || (enabled!=0 && enabled!=1))
        return AGL_INVALID_ARGUMENT;
    switch(layer->map->tileset->atlas->format) {
    case AGL_INDEX4: max=15;break;
    case AGL_INDEX8: max=255;break;
    case AGL_RGB555: max=0x7fff;break;
    default:return AGL_UNSUPPORTED_FORMAT;
    }
    if(key>max) return AGL_INVALID_COLOR;
    layer->key_enabled=enabled;layer->key=key;
    return AGL_OK;
}

static unsigned int blend_color(unsigned int src,unsigned int dst,
                                 unsigned int a)
{
    unsigned int shift,s,d,c=0;
    for(shift=0;shift<=10;shift+=5) {
        s=(src>>shift)&31u;d=(dst>>shift)&31u;
        c|=((a*s+(4u-a)*d+2u)/4u)<<shift;
    }
    return c;
}

AGLResult agl_rgb555_blend(unsigned int src,unsigned int dst,
                           unsigned int opacity,unsigned int *color)
{
    if(!color || opacity>AGL_OPAQUE) return AGL_INVALID_ARGUMENT;
    if(src>0x7fffu || dst>0x7fffu) return AGL_INVALID_COLOR;
    *color=blend_color(src,dst,opacity);
    return AGL_OK;
}

static unsigned int scene_priority(const AGLSceneEntry *e)
{
    return e->layer?e->layer->priority:e->object->priority;
}

static const AGLSurface *scene_surface(const AGLSceneEntry *e)
{
    return e->layer?e->layer->map->tileset->atlas:e->object->source;
}

static AGLResult scene_check(const AGLSceneEntry *entries,size_t n)
{
    size_t i;
    const AGLSceneEntry *e;
    const AGLSurface *s;
    if(n && !entries) return AGL_INVALID_ARGUMENT;
    for(i=0;i<n;++i) {
        e=&entries[i];
        if((e->layer==NULL)==(e->object==NULL) || e->opacity>AGL_OPAQUE)
            return AGL_INVALID_ARGUMENT;
        if(e->layer && (!e->layer->map || !e->layer->map->tileset ||
                       !e->layer->map->entries)) return AGL_INVALID_ARGUMENT;
        s=scene_surface(e);
        if(!s || !s->pixels || scene_priority(e)>AGL_MAX_PRIORITY)
            return AGL_INVALID_ARGUMENT;
        if(s->format!=AGL_INDEX4 && s->format!=AGL_INDEX8 &&
           s->format!=AGL_RGB555) return AGL_UNSUPPORTED_FORMAT;
    }
    return AGL_OK;
}

AGLResult agl_scene_init(AGLScene *scene,const AGLSceneEntry *entries,
                         size_t count)
{
    AGLResult r;
    if(!scene) return AGL_INVALID_ARGUMENT;
    r=scene_check(entries,count);if(r!=AGL_OK) return r;
    scene->entries=entries;scene->count=count;
    return AGL_OK;
}

static AGLResult scene_alias(const AGLScene *scene,const unsigned char *out)
{
    size_t i;
    const AGLSceneEntry *e;
    for(i=0;i<scene->count;++i) {
        e=&scene->entries[i];
        if(out==scene_surface(e)->pixels ||
           (e->layer && out==e->layer->map->entries))
            return AGL_INVALID_ARGUMENT;
    }
    return AGL_OK;
}

/* Stable insertion sort once per line: later list entries on top
   at equal priority. Does not alter borrowed scene entries. */
static AGLResult scene_order(const AGLScene *scene,AGLSceneWork *work,size_t cap)
{
    size_t i,j;
    AGLResult r;
    if(!scene || (!work && cap)) return AGL_INVALID_ARGUMENT;
    r=scene_check(scene->entries,scene->count);if(r!=AGL_OK) return r;
    if(cap<scene->count) return AGL_INSUFFICIENT_STORAGE;
    for(i=0;i<scene->count;++i) {
        j=i;
        while(j && scene_priority(work[j-1].entry)>
                   scene_priority(&scene->entries[i])) {
            work[j].entry=work[j-1].entry;--j;
        }
        work[j].entry=&scene->entries[i];
    }
    return AGL_OK;
}

static AGLResult scene_sample_color(const AGLSceneEntry *e,size_t x,size_t y,
                                    unsigned int *color)
{
    AGLTileSample tile;
    AGLObjectPixel obj;
    AGLResult r;
    if(e->layer) {
        r=agl_layer_view_sample(e->layer,x,y,&tile);
        if(r!=AGL_OK) return r;
        if(e->layer->key_enabled && tile.raw==e->layer->key) return AGL_NO_PIXEL;
        return layer_resolve(e->layer,&tile,color);
    }
    r=agl_object_sample(e->object,(long)x,(long)y,&obj);
    if(r!=AGL_OK) return r;
    if(!obj.object) return AGL_NO_PIXEL;
    return agl_object_resolve_rgb555(&obj,color);
}

/* Find nearest opaque contribution without reading hidden lower
   pixel data. Retain nearer translucent contributions in scratch,
   then apply them from back to front over the opaque base. */
static AGLResult scene_color(AGLSceneWork *work,size_t n,size_t x,size_t y,
                             unsigned int background,unsigned int *out)
{
    size_t i,start=0;
    unsigned int base=background,c;
    AGLResult r;
    AGLSceneWork *w;
    for(i=n;i;i--) {
        w=&work[i-1];w->contributes=0;
        if(!w->entry->opacity) continue;
        r=scene_sample_color(w->entry,x,y,&c);
        if(r==AGL_NO_PIXEL) continue;
        if(r!=AGL_OK) return r;
        if(w->entry->opacity==AGL_OPAQUE) {base=c;start=i;break;}
        w->color=c;w->contributes=1;
    }
    for(i=start;i<n;++i) {
        w=&work[i];
        if(w->contributes) base=blend_color(w->color,base,w->entry->opacity);
    }
    *out=base;
    return AGL_OK;
}

AGLResult agl_scene_get_rgb555(const AGLScene *scene,size_t x,size_t y,
                               unsigned int background,unsigned int *color,
                               AGLSceneWork *work,size_t work_capacity)
{
    AGLResult r;
    if(!color) return AGL_INVALID_ARGUMENT;
    if(background>0x7fffu) return AGL_INVALID_COLOR;
    if((unsigned long)x>(unsigned long)LONG_MAX ||
       (unsigned long)y>(unsigned long)LONG_MAX) return AGL_OUT_OF_BOUNDS;
    r=scene_order(scene,work,work_capacity);if(r!=AGL_OK) return r;
    return scene_color(work,scene->count,x,y,background,color);
}

AGLResult agl_scene_scanline_render(const AGLScene *scene,
                                    size_t width,size_t height,size_t y,
                                    unsigned int background,
                                    unsigned char *output,size_t capacity,
                                    AGLSceneWork *work,size_t work_capacity)
{
    AGLResult r;
    size_t x;
    unsigned int c;
    if(!output) return AGL_INVALID_ARGUMENT;
    if(background>0x7fffu) return AGL_INVALID_COLOR;
    r=line_layout(width,height,capacity);if(r!=AGL_OK) return r;
    if(y>=height) return AGL_OUT_OF_BOUNDS;
    r=scene_order(scene,work,work_capacity);if(r!=AGL_OK) return r;
    r=scene_alias(scene,output);if(r!=AGL_OK) return r;
    for(x=0;x<width;++x) {
        r=scene_color(work,scene->count,x,y,background,&c);
        if(r!=AGL_OK) return r;
    }
    for(x=0;x<width;++x) {
        r=scene_color(work,scene->count,x,y,background,&c);
        if(r!=AGL_OK) return r;
        blit_write(output,x,AGL_RGB555,c);
    }
    return AGL_OK;
}

AGLResult agl_scene_line_buffers_prepare(AGLLineBuffers *lines,
                                         const AGLScene *scene,
                                         unsigned int background,
                                         AGLSceneWork *work,size_t work_capacity)
{
    AGLResult r;
    if(!lines || !scene) return AGL_INVALID_ARGUMENT;
    if(lines->ready) return AGL_BUSY;
    if(lines->next_y==lines->height) return AGL_END_OF_FRAME;
    r=scene_check(scene->entries,scene->count);if(r!=AGL_OK) return r;
    r=scene_alias(scene,lines->buffers[lines->front]);if(r!=AGL_OK) return r;
    r=agl_scene_scanline_render(scene,lines->width,lines->height,lines->next_y,
              background,lines->buffers[1u-lines->front],lines->capacity,
              work,work_capacity);
    if(r!=AGL_OK) return r;
    lines->ready=1;
    return AGL_OK;
}

void agl_traffic_cache_reset(AGLTrafficCache *c)
{
    size_t i;
    if(!c) return;
    for(i=0;i<c->map_capacity;++i) c->maps[i].map=NULL;
    for(i=0;i<c->tile_capacity;++i) c->tiles[i].atlas=NULL;
    c->map_next=c->tile_next=0;
}

AGLResult agl_traffic_cache_init(AGLTrafficCache *c,
                                 AGLMapCacheTag *maps,size_t nm,
                                 AGLTileCacheTag *tiles,size_t nt)
{
    if(!c || (nm && !maps) || (nt && !tiles)) return AGL_INVALID_ARGUMENT;
    c->maps=maps;c->tiles=tiles;c->map_capacity=nm;c->tile_capacity=nt;
    agl_traffic_cache_reset(c);
    return AGL_OK;
}

static int map_hit(AGLTrafficCache *c,const AGLTileMap *m,size_t row,size_t col)
{
    size_t i;
    for(i=0;i<c->map_capacity;++i)
        if(c->maps[i].map==m && c->maps[i].row==row &&
           c->maps[i].col==col) return 1;
    if(c->map_capacity) {
        i=c->map_next;
        c->maps[i].map=m;c->maps[i].row=row;c->maps[i].col=col;
        c->map_next=(i+1)%c->map_capacity;
    }
    return 0;
}

static int tile_hit(AGLTrafficCache *c,const AGLSurface *a,
                    size_t x,size_t y,size_t width)
{
    size_t i;
    for(i=0;i<c->tile_capacity;++i)
        if(c->tiles[i].atlas==a && c->tiles[i].x==x &&
           c->tiles[i].y==y && c->tiles[i].width==width) return 1;
    if(c->tile_capacity) {
        i=c->tile_next;
        c->tiles[i].atlas=a;c->tiles[i].x=x;c->tiles[i].y=y;
        c->tiles[i].width=width;c->tile_next=(i+1)%c->tile_capacity;
    }
    return 0;
}

static int art_run(const AGLBusProfile *p,AGLSceneDemand *d,
                   const AGLSurface *s,size_t x,size_t y,size_t n,
                   unsigned long *payload)
{
    unsigned long sx=(unsigned long)x,bytes,xb,offset,last;
    if(!n || !demand_mul((unsigned long)y,(unsigned long)s->stride,&offset))
        return 0;
    switch(s->format) {
    case AGL_INDEX4:
        last=sx;
        if(!demand_add(&last,(unsigned long)n-1)) return 0;
        xb=sx/2;bytes=last/2-xb+1;break;
    case AGL_INDEX8: xb=sx;bytes=(unsigned long)n;break;
    case AGL_RGB555:
        if(!demand_mul(sx,2,&xb) ||
           !demand_mul((unsigned long)n,2,&bytes)) return 0;
        break;
    default: return 0;
    }
    return demand_add(&offset,xb) && demand_add(payload,bytes) &&
           demand_add(&d->bus.source_bytes,bytes) &&
           demand_run(p,&d->bus,offset,bytes);
}

static int descriptor_run(const AGLBusProfile *p,AGLSceneDemand *d)
{
    return demand_add(&d->bus.descriptor_bytes,p->descriptor_bytes) &&
           demand_run(p,&d->bus,0,p->descriptor_bytes);
}

/* Group contiguous misses into a map burst, independent of art reads.
   This models a map prefetch stage, not interleaved open-page retention. */
static AGLResult layer_traffic(const AGLBackgroundLayer *l,size_t width,
                                size_t y,const AGLBusProfile *p,
                                AGLTrafficCache *cache,AGLSceneDemand *d)
{
    const AGLTileMap *m=l->map;
    const AGLTileset *t=m->tileset;
    size_t x,mx,my,row,col,last=0,sx,sy;
    unsigned int tile,bank;
    unsigned long base,off,runoff=0,runbytes=0;
    int seen=0,active=0;
    AGLResult r;
    r=view_axis(y,l->scroll_y,m->rows*t->tile_height,l->edge_y,&my);
    if(r==AGL_NO_PIXEL) return AGL_OK;
    if(r!=AGL_OK) return r;
    row=my/t->tile_height;
    if(!demand_mul((unsigned long)row,(unsigned long)m->stride,&base))
        return AGL_OVERFLOW;
    for(x=0;x<width;++x) {
        r=view_axis(x,l->scroll_x,m->columns*t->tile_width,l->edge_x,&mx);
        if(r==AGL_NO_PIXEL) {seen=0;continue;}
        if(r!=AGL_OK) return r;
        active=1;
        if(!demand_add(&d->bus.candidate_pixels,1)) return AGL_OVERFLOW;
        col=mx/t->tile_width;
        if(seen && col==last) continue;
        seen=1;last=col;
        r=agl_tilemap_get(m,col,row,&tile,&bank);
        if(r!=AGL_OK) return r;
        if(!demand_add(&d->map_requests,1) ||
           !demand_add(&d->tile_requests,1)) return AGL_OVERFLOW;
        if(map_hit(cache,m,row,col)) {
            if(!demand_run(p,&d->bus,runoff,runbytes)) return AGL_OVERFLOW;
            runbytes=0;
        } else {
            if(!demand_mul((unsigned long)col,2,&off) ||
               !demand_add(&off,base) ||
               !demand_add(&d->map_misses,1) ||
               !demand_add(&d->map_bytes,2)) return AGL_OVERFLOW;
            if(runbytes && (runbytes>ULONG_MAX-runoff ||
                            runoff+runbytes!=off)) {
                if(!demand_run(p,&d->bus,runoff,runbytes)) return AGL_OVERFLOW;
                runbytes=0;
            }
            if(!runbytes) runoff=off;
            if(!demand_add(&runbytes,2)) return AGL_OVERFLOW;
        }
        sx=(tile%t->columns)*t->tile_width;
        sy=(tile/t->columns)*t->tile_height+my%t->tile_height;
        if(!tile_hit(cache,t->atlas,sx,sy,t->tile_width)) {
            if(!demand_add(&d->tile_misses,1) ||
               !art_run(p,d,t->atlas,sx,sy,t->tile_width,&d->tile_bytes))
                return AGL_OVERFLOW;
        }
    }
    if(!demand_run(p,&d->bus,runoff,runbytes)) return AGL_OVERFLOW;
    if(active && (!demand_add(&d->active_layers,1) || !descriptor_run(p,d)))
        return AGL_OVERFLOW;
    return AGL_OK;
}

AGLResult agl_estimate_scene_scanline(const AGLScene *scene,
                                  size_t width,size_t height,size_t y,
                                  const AGLBusProfile *p,
                                  AGLTrafficCache *cache,AGLSceneDemand *out)
{
    AGLSceneDemand d;
    AGLObjectRegion region;
    const AGLSceneEntry *e;
    size_t i;
    long end;
    AGLResult r;
    if(!scene || !p || !cache || !out ||
       (p->bus_bytes!=1 && p->bus_bytes!=2 && p->bus_bytes!=4) ||
       !p->page_words || !p->random_ns || !p->page_ns ||
       p->page_ns>p->random_ns || !p->budget_ns ||
       (cache->map_capacity && (!cache->maps ||
                                cache->map_next>=cache->map_capacity)) ||
       (cache->tile_capacity && (!cache->tiles ||
                                 cache->tile_next>=cache->tile_capacity)))
        return AGL_INVALID_ARGUMENT;
    r=end_coord(0,width,&end);if(r!=AGL_OK) return r;
    r=end_coord(0,height,&end);if(r!=AGL_OK) return r;
    if(y>=height) return AGL_OUT_OF_BOUNDS;
    r=scene_check(scene->entries,scene->count);if(r!=AGL_OK) return r;
    memset(&d,0,sizeof d);
    for(i=0;i<scene->count;++i) {
        e=&scene->entries[i];
        if(!e->opacity) continue;
        if(e->layer) {
            r=layer_traffic(e->layer,width,y,p,cache,&d);
            if(r!=AGL_OK) return r;
        } else {
            r=agl_object_clip(e->object,width,height,&region);
            if(r!=AGL_OK) return r;
            if(!region.width || y<(size_t)region.y ||
               y-(size_t)region.y>=region.height) continue;
            if(!demand_add(&d.bus.active_objects,1) ||
               !demand_add(&d.bus.candidate_pixels,(unsigned long)region.width) ||
               !art_run(p,&d,e->object->source,region.sx,
                        region.sy+(y-(size_t)region.y),region.width,&d.sprite_bytes) ||
               !descriptor_run(p,&d)) return AGL_OVERFLOW;
        }
    }
    d.bus.bandwidth_ok=d.bus.fetch_ns<=p->budget_ns;
    d.bus.objects_ok=!p->max_active || d.bus.active_objects<=p->max_active;
    *out=d;return AGL_OK;
}

AGLResult agl_present_init(AGLPresentation *p,size_t width,size_t height,
                            unsigned char *a,unsigned char *b,size_t capacity)
{
    AGLPresentation next;
    AGLResult r;
    if(!p) return AGL_INVALID_ARGUMENT;
    memset(&next,0,sizeof next);
    r=agl_line_buffers_init(&next.lines,width,height,a,b,capacity);
    if(r!=AGL_OK) return r;
    next.current.bitmap=NULL;next.current.scene=NULL;
    next.pending.bitmap=NULL;next.pending.scene=NULL;
    next.phase=AGL_DISPLAY_IDLE;
    *p=next;return AGL_OK;
}

/* Validate metadata; no scanline rendering or snapshot of source data. */
static AGLResult present_check(const AGLPresentation *p,const AGLFrame *f)
{
    const AGLSurface *s;
    AGLResult r;
    if((f->bitmap==NULL)==(f->scene==NULL)) return AGL_INVALID_ARGUMENT;
    if(f->background>0x7fffu) return AGL_INVALID_COLOR;
    if(f->scene) {
        r=scene_check(f->scene->entries,f->scene->count);
        if(r!=AGL_OK) return r;
        r=scene_alias(f->scene,p->lines.buffers[0]);
        if(r!=AGL_OK) return r;
        return scene_alias(f->scene,p->lines.buffers[1]);
    }
    s=f->bitmap;
    if(s->width!=p->lines.width || s->height!=p->lines.height ||
       s->pixels==p->lines.buffers[0] || s->pixels==p->lines.buffers[1])
        return AGL_INVALID_ARGUMENT;
    /* Reuse surface layout validation; do not change the live surface. */
    {
        AGLSurface check;
        r=agl_surface_init(&check,s->width,s->height,s->format,s->stride,
                           s->pixels,s->capacity);
    }
    if(r!=AGL_OK) return r;
    if(s->format!=AGL_RGB555) {
        if(!s->palette) return AGL_NO_PALETTE;
        if(s->palette_bank>=AGL_PALETTE_BANKS ||
           (s->format==AGL_INDEX8 && s->palette_bank)) return AGL_OUT_OF_BOUNDS;
    }
    return AGL_OK;
}

AGLResult agl_present_submit(AGLPresentation *p,const AGLFrame *f,
                              unsigned long *id)
{
    AGLResult r;
    if(!p || !f || !id) return AGL_INVALID_ARGUMENT;
    if(p->pending_id) return AGL_BUSY;
    if(p->issued==ULONG_MAX) return AGL_OVERFLOW;
    r=present_check(p,f);if(r!=AGL_OK) return r;
    p->pending=*f;
    p->pending_ex=NULL;
    p->pending_id=++p->issued;
    *id=p->pending_id;
    return AGL_OK;
}

AGLResult agl_present_status(const AGLPresentation *p,unsigned long id,
                              AGLFrameStatus *status)
{
    if(!p || !status) return AGL_INVALID_ARGUMENT;
    if(!id || id>p->issued) return AGL_OUT_OF_BOUNDS;
    if(id==p->pending_id) *status=AGL_FRAME_PENDING;
    else if(id==p->current_id) *status=AGL_FRAME_DISPLAYED;
    else *status=AGL_FRAME_RETIRED;
    return AGL_OK;
}

AGLResult agl_present_vblank(AGLPresentation *p,AGLVBlankEvent *event)
{
    AGLVBlankEvent e;
    if(!p || !event) return AGL_INVALID_ARGUMENT;
    if(p->phase==AGL_DISPLAY_VBLANK) return AGL_BUSY;
    e.previous_underruns=p->underruns;
    e.previous_unserviced=p->phase==AGL_DISPLAY_IDLE?0:
                          p->lines.height-p->lines.next_y;
    e.retired_id=0;
    if(p->pending_id) {
        e.retired_id=p->current_id;
        p->current=p->pending;p->current_id=p->pending_id;
        p->current_ex=p->pending_ex;p->pending_ex=NULL;
        p->pending_id=0;
        p->pending.bitmap=NULL;p->pending.scene=NULL;p->pending.background=0;
    }
    e.vblanks=++p->vblanks;
    e.displayed_id=p->current_id;
    p->lines.front=0;p->lines.ready=0;p->lines.next_y=0;
    p->underruns=0;p->phase=AGL_DISPLAY_VBLANK;
    *event=e;return AGL_OK;
}

AGLResult agl_present_active(AGLPresentation *p)
{
    if(!p) return AGL_INVALID_ARGUMENT;
    if(p->phase!=AGL_DISPLAY_VBLANK) return AGL_NOT_READY;
    p->phase=AGL_DISPLAY_ACTIVE;
    return AGL_OK;
}

AGLResult agl_present_prepare(AGLPresentation *p,AGLSceneWork *work,
                               size_t work_capacity)
{
    const AGLSurface *s;
    unsigned char *out;
    const unsigned char *row;
    size_t x;
    unsigned int c;
    AGLResult r;
    if(!p || (!work && work_capacity)) return AGL_INVALID_ARGUMENT;
    if(p->phase==AGL_DISPLAY_IDLE) return AGL_NOT_READY;
    if(p->lines.ready) return AGL_BUSY;
    if(p->lines.next_y==p->lines.height) return AGL_END_OF_FRAME;
    if(p->current_ex) return AGL_UNSUPPORTED_FORMAT;
    if(p->current.scene)
        return agl_scene_line_buffers_prepare(&p->lines,p->current.scene,
                      p->current.background,work,work_capacity);
    out=p->lines.buffers[1u-p->lines.front];
    s=p->current.bitmap;
    if(!s) {
        memset(out,0,p->lines.width*2);
    } else {
        /* Check all metadata before writing; validated indexed lookup
           cannot fail for any raw pixel. */
        r=present_check(p,&p->current);if(r!=AGL_OK) return r;
        row=s->pixels+p->lines.next_y*s->stride;
        for(x=0;x<p->lines.width;++x) {
            c=blit_read(row,x,s->format);
            if(s->format==AGL_INDEX4)
                (void)agl_palette_get_banked(s->palette,s->palette_bank,c,&c);
            else if(s->format==AGL_INDEX8)
                (void)agl_palette_get(s->palette,c,&c);
            blit_write(out,x,AGL_RGB555,c);
        }
    }
    p->lines.ready=1;return AGL_OK;
}

AGLResult agl_present_scanout(AGLPresentation *p,AGLPresentedLine *line)
{
    AGLPresentedLine next;
    if(!p || !line) return AGL_INVALID_ARGUMENT;
    if(p->phase!=AGL_DISPLAY_ACTIVE) return AGL_NOT_READY;
    if(p->lines.next_y==p->lines.height) return AGL_END_OF_FRAME;
    next.underrun=!p->lines.ready;
    if(next.underrun) {
        memset(p->lines.buffers[1u-p->lines.front],0,p->lines.width*2);
        p->lines.ready=1;
        ++p->underruns;
    }
    next.y=p->lines.next_y;
    next.frame_id=p->current_id;
    (void)agl_line_buffers_swap(&p->lines);
    next.pixels=p->lines.buffers[p->lines.front];
    *line=next;return AGL_OK;
}

/* Exact rational source-coordinate accumulator.
   q = floor(d*n/den), rem = (d*n) mod den.
   Setup uses binary long division without forming the potentially
   overflowing product d*n. Inner loop needs only additions/comparison. */
typedef struct {
    unsigned long q,rem,step,extra,den;
} ScaleAxis;

static void scale_start(ScaleAxis *a,unsigned long n,unsigned long den,
                        unsigned long d)
{
    unsigned long mask;
    a->q=0;a->rem=0;a->step=n/den;a->extra=n%den;a->den=den;
    mask=ULONG_MAX^(ULONG_MAX>>1);
    for(;mask;mask>>=1) {
        a->q*=2;
        if(a->rem>=den-a->rem) {
            a->rem-=den-a->rem;++a->q;
        } else a->rem+=a->rem;
        if(d&mask) {
            a->q+=a->step;
            if(a->rem>=den-a->extra) {
                a->rem-=den-a->extra;++a->q;
            } else a->rem+=a->extra;
        }
    }
}

static void scale_next(ScaleAxis *a)
{
    a->q+=a->step;
    if(a->rem>=a->den-a->extra) {
        a->rem-=a->den-a->extra;++a->q;
    } else a->rem+=a->extra;
}

static AGLResult scale_check(const AGLScaledObject *s,long *right,long *bottom)
{
    AGLResult r;
    const AGLObject *o;
    if(!s || !s->source || !s->source->source ||
       !s->source->source->pixels) return AGL_INVALID_ARGUMENT;
    if((s->rotation!=AGL_ROTATE_0 && s->rotation!=AGL_ROTATE_90 &&
        s->rotation!=AGL_ROTATE_180 && s->rotation!=AGL_ROTATE_270) ||
       (s->flips & ~(AGL_FLIP_X|AGL_FLIP_Y))) return AGL_INVALID_ARGUMENT;
    o=s->source;
    if(o->source->format!=AGL_INDEX4 && o->source->format!=AGL_INDEX8 &&
       o->source->format!=AGL_RGB555) return AGL_UNSUPPORTED_FORMAT;
    /* Validate live source window, independent of original display position. */
    r=end_coord(o->sx,o->width,right);if(r!=AGL_OK) return r;
    r=end_coord(o->sy,o->height,bottom);if(r!=AGL_OK) return r;
    if(!blit_fits(o->source,o->sx,o->sy,*right,*bottom))
        return AGL_OUT_OF_BOUNDS;
    r=end_coord(s->x,s->width,right);if(r!=AGL_OK) return r;
    return end_coord(s->y,s->height,bottom);
}

AGLResult agl_scaled_object_init(AGLScaledObject *s,const AGLObject *o,
                                 size_t width,size_t height)
{
    AGLScaledObject next;
    AGLResult r;
    long right,bottom;
    if(!s || !o) return AGL_INVALID_ARGUMENT;
    next.source=o;next.x=o->x;next.y=o->y;
    next.width=width;next.height=height;
    next.rotation=AGL_ROTATE_0;next.flips=0;
    r=scale_check(&next,&right,&bottom);if(r!=AGL_OK) return r;
    *s=next;return AGL_OK;
}

AGLResult agl_scaled_object_set_position(AGLScaledObject *s,long x,long y)
{
    AGLScaledObject next;
    AGLResult r;
    long right,bottom;
    if(!s) return AGL_INVALID_ARGUMENT;
    next=*s;next.x=x;next.y=y;
    r=scale_check(&next,&right,&bottom);if(r!=AGL_OK) return r;
    *s=next;return AGL_OK;
}

AGLResult agl_scaled_object_set_size(AGLScaledObject *s,
                                     size_t width,size_t height)
{
    AGLScaledObject next;
    AGLResult r;
    long right,bottom;
    if(!s) return AGL_INVALID_ARGUMENT;
    next=*s;next.width=width;next.height=height;
    r=scale_check(&next,&right,&bottom);if(r!=AGL_OK) return r;
    *s=next;return AGL_OK;
}

AGLResult agl_scaled_object_set_orientation(AGLScaledObject *s,
                              AGLQuarterTurn rotation,unsigned int flips)
{
    AGLScaledObject next;
    AGLResult r;
    long right,bottom;
    if(!s) return AGL_INVALID_ARGUMENT;
    next=*s;next.rotation=rotation;next.flips=flips;
    r=scale_check(&next,&right,&bottom);if(r!=AGL_OK) return r;
    *s=next;return AGL_OK;
}

static void oriented_size(const AGLScaledObject *s,size_t *w,size_t *h)
{
    if(s->rotation==AGL_ROTATE_90 || s->rotation==AGL_ROTATE_270) {
        *w=s->source->height;*h=s->source->width;
    } else {*w=s->source->width;*h=s->source->height;}
}

AGLResult agl_scaled_object_oriented_size(const AGLScaledObject *s,
                                         size_t *w,size_t *h)
{
    AGLResult r;
    long right,bottom;
    if(!w || !h || w==h) return AGL_INVALID_ARGUMENT;
    r=scale_check(s,&right,&bottom);if(r!=AGL_OK) return r;
    oriented_size(s,w,h);return AGL_OK;
}

static void scale_raw(const AGLObject *o,unsigned long dx,unsigned long dy,
                       AGLObjectPixel *pixel)
{
    const AGLSurface *s=o->source;
    size_t x=(size_t)o->sx+(size_t)dx,y=(size_t)o->sy+(size_t)dy;
    unsigned int raw=blit_read(s->pixels+y*s->stride,x,s->format);
    if(o->key_enabled && raw==o->key) {
        pixel->object=NULL;pixel->raw=0;
    } else {pixel->object=o;pixel->raw=raw;}
}

/* Inverse of rotate clockwise, reflect oriented coordinates, scale.
   Subtractions and coordinate selection; no trig or interpolation. */
static void oriented_xy(const AGLScaledObject *s,unsigned long u,
                         unsigned long v,size_t ow,size_t oh,
                         unsigned long *sx,unsigned long *sy)
{
    const AGLObject *o=s->source;
    unsigned long x,y;
    if(s->flips&AGL_FLIP_X) u=(unsigned long)ow-1-u;
    if(s->flips&AGL_FLIP_Y) v=(unsigned long)oh-1-v;
    switch(s->rotation) {
    case AGL_ROTATE_90: x=v;y=(unsigned long)o->height-1-u;break;
    case AGL_ROTATE_180: x=(unsigned long)o->width-1-u;
                       y=(unsigned long)o->height-1-v;break;
    case AGL_ROTATE_270: x=(unsigned long)o->width-1-v;y=u;break;
    default: x=u;y=v;break;
    }
    *sx=x;*sy=y;
}

static void oriented_raw(const AGLScaledObject *s,unsigned long u,
                         unsigned long v,size_t ow,size_t oh,AGLObjectPixel *pixel)
{
    unsigned long x,y;
    oriented_xy(s,u,v,ow,oh,&x,&y);scale_raw(s->source,x,y,pixel);
}

AGLResult agl_scaled_object_sample(const AGLScaledObject *s,
                                    long x,long y,AGLObjectPixel *pixel)
{
    long right,bottom;
    AGLResult r;
    ScaleAxis ax,ay;
    size_t ow,oh;
    if(!pixel) return AGL_INVALID_ARGUMENT;
    if(x<0 || y<0) return AGL_OUT_OF_BOUNDS;
    r=scale_check(s,&right,&bottom);if(r!=AGL_OK) return r;
    if(x<s->x || y<s->y || x>right || y>bottom) {
        pixel->object=NULL;pixel->raw=0;return AGL_OK;
    }
    oriented_size(s,&ow,&oh);
    scale_start(&ax,(unsigned long)ow,(unsigned long)s->width,
                 dist(s->x,x));
    scale_start(&ay,(unsigned long)oh,(unsigned long)s->height,
                 dist(s->y,y));
    oriented_raw(s,ax.q,ay.q,ow,oh,pixel);
    return AGL_OK;
}

AGLResult agl_scaled_scanline_render(const AGLScaledObject *s,
                           size_t width,size_t height,size_t y,
                           unsigned int background,unsigned char *out,
                           size_t capacity)
{
    long right,bottom,left,sr=0;
    size_t x,start=0,stop=0,ow,oh;
    ScaleAxis ax={0,0,0,0,0},ay={0,0,0,0,0},first={0,0,0,0,0};
    AGLObjectPixel pixel;
    unsigned int c;
    int pass,covered=0;
    AGLResult r;
    if(!out) return AGL_INVALID_ARGUMENT;
    if(background>0x7fffu) return AGL_INVALID_COLOR;
    r=line_layout(width,height,capacity);if(r!=AGL_OK) return r;
    if(y>=height) return AGL_OUT_OF_BOUNDS;
    r=scale_check(s,&right,&bottom);if(r!=AGL_OK) return r;
    if(out==s->source->source->pixels) return AGL_INVALID_ARGUMENT;
    (void)end_coord(0,width,&sr);
    oriented_size(s,&ow,&oh);
    left=larger(0,s->x);right=smaller(sr,right);
    if(left<=right && (long)y>=s->y && (long)y<=bottom) {
        covered=1;
        start=(size_t)left;stop=(size_t)right;
        scale_start(&first,(unsigned long)ow,
                    (unsigned long)s->width,dist(s->x,left));
        scale_start(&ay,(unsigned long)oh,
                    (unsigned long)s->height,dist(s->y,(long)y));
    }
    /* Preflight contributing pixels, then fill the output. The line
       is unchanged when preflight fails, including missing palettes. */
    for(pass=0;pass<2;++pass) {
        if(covered) ax=first;
        for(x=0;x<width;++x) {
            c=background;
            if(covered && x>=start && x<=stop) {
                oriented_raw(s,ax.q,ay.q,ow,oh,&pixel);
                if(pixel.object) {
                    r=agl_object_resolve_rgb555(&pixel,&c);
                    if(r!=AGL_OK) return r;
                }
                if(x<stop) scale_next(&ax);
            }
            if(pass) blit_write(out,x,AGL_RGB555,c);
        }
    }
    return AGL_OK;
}

/* Signed logical fixed-point operations, safe even with 32-bit long.
   Product is a fixed coefficient times an unsigned integer offset. */
static int fixed_valid(long a)
{
    return a>=AGL_FIXED_MIN && a<=AGL_FIXED_MAX;
}

static int fixed_add(long a,long b,long *out)
{
    if((b>0 && a>AGL_FIXED_MAX-b) ||
       (b<0 && a<AGL_FIXED_MIN-b)) return 0;
    *out=a+b;return 1;
}

static int fixed_mul_index(long a,unsigned long n,long *out)
{
    unsigned long mag,limit;
    if(a==0 || n==0) {*out=0;return 1;}
    mag=a<0?0UL-(unsigned long)a:(unsigned long)a;
    limit=a<0?2147483648UL:2147483647UL;
    if(n>limit/mag) return 0;
    mag*=n;
    if(a<0) *out=-(long)(mag-1)-1L;
    else *out=(long)mag;
    return 1;
}

/* Fixed evaluation order is origin + X term + Y term. */
static int affine_axis(long origin,long dxstep,long dystep,
                       unsigned long dx,unsigned long dy,long *out)
{
    long x,y,t;
    return fixed_mul_index(dxstep,dx,&x) &&
           fixed_mul_index(dystep,dy,&y) &&
           fixed_add(origin,x,&t) && fixed_add(t,y,out);
}

static int affine_coords(const AGLAffineMap *m,unsigned long dx,
                         unsigned long dy,long *u,long *v)
{
    return affine_axis(m->u0,m->ux,m->uy,dx,dy,u) &&
           affine_axis(m->v0,m->vx,m->vy,dx,dy,v);
}

static AGLResult affine_check(const AGLAffineObject *a,long *right,long *bottom)
{
    const AGLObject *o;
    const AGLAffineMap *m;
    unsigned int i,j;
    unsigned long dx,dy;
    long u,v;
    AGLResult r;
    if(!a || !a->source || !a->source->source ||
       !a->source->source->pixels) return AGL_INVALID_ARGUMENT;
    o=a->source;m=&a->map;
    if(o->source->format!=AGL_INDEX4 && o->source->format!=AGL_INDEX8 &&
       o->source->format!=AGL_RGB555) return AGL_UNSUPPORTED_FORMAT;
    r=end_coord(o->sx,o->width,right);if(r!=AGL_OK) return r;
    r=end_coord(o->sy,o->height,bottom);if(r!=AGL_OK) return r;
    if(!blit_fits(o->source,o->sx,o->sy,*right,*bottom) ||
       (unsigned long)o->width>32768UL ||
       (unsigned long)o->height>32768UL) return AGL_OUT_OF_BOUNDS;
    r=end_coord(a->x,a->width,right);if(r!=AGL_OK) return r;
    r=end_coord(a->y,a->height,bottom);if(r!=AGL_OK) return r;
    if(!fixed_valid(m->u0) || !fixed_valid(m->v0) ||
       !fixed_valid(m->ux) || !fixed_valid(m->vx) ||
       !fixed_valid(m->uy) || !fixed_valid(m->vy)) return AGL_OVERFLOW;
    /* Affine extrema occur at corners. Also checks individual products
       and intermediate sums at corners, so interior setup is safe. */
    for(i=0;i<2;++i) for(j=0;j<2;++j) {
        dx=i?(unsigned long)(a->width-1):0UL;
        dy=j?(unsigned long)(a->height-1):0UL;
        if(!affine_coords(m,dx,dy,&u,&v)) return AGL_OVERFLOW;
    }
    return AGL_OK;
}

AGLResult agl_affine_object_init(AGLAffineObject *a,
                    const AGLObject *source,long x,long y,
                    size_t width,size_t height,const AGLAffineMap *map)
{
    AGLAffineObject next;
    long right,bottom;
    AGLResult r;
    if(!a || !source || !map) return AGL_INVALID_ARGUMENT;
    next.source=source;next.x=x;next.y=y;
    next.width=width;next.height=height;next.map=*map;
    r=affine_check(&next,&right,&bottom);if(r!=AGL_OK) return r;
    *a=next;return AGL_OK;
}

AGLResult agl_affine_object_set_position(AGLAffineObject *a,long x,long y)
{
    if(!a) return AGL_INVALID_ARGUMENT;
    return agl_affine_object_init(a,a->source,x,y,a->width,a->height,&a->map);
}

AGLResult agl_affine_object_set_mapping(AGLAffineObject *a,
                    size_t width,size_t height,const AGLAffineMap *map)
{
    if(!a) return AGL_INVALID_ARGUMENT;
    return agl_affine_object_init(a,a->source,a->x,a->y,width,height,map);
}

static void affine_raw(const AGLAffineObject *a,long u,long v,
                       AGLObjectPixel *pixel)
{
    unsigned long sx,sy;
    pixel->object=NULL;pixel->raw=0;
    if(u<0 || v<0) return;
    sx=(unsigned long)u>>16;sy=(unsigned long)v>>16;
    if(sx>=(unsigned long)a->source->width ||
       sy>=(unsigned long)a->source->height) return;
    scale_raw(a->source,sx,sy,pixel);
}

AGLResult agl_affine_object_sample(const AGLAffineObject *a,
                    long x,long y,AGLObjectPixel *pixel)
{
    long right,bottom,u,v;
    AGLResult r;
    if(!pixel) return AGL_INVALID_ARGUMENT;
    if(x<0 || y<0) return AGL_OUT_OF_BOUNDS;
    r=affine_check(a,&right,&bottom);if(r!=AGL_OK) return r;
    if(x<a->x || x>right || y<a->y || y>bottom) {
        pixel->object=NULL;pixel->raw=0;return AGL_OK;
    }
    if(!affine_coords(&a->map,dist(a->x,x),dist(a->y,y),&u,&v))
        return AGL_OVERFLOW;
    affine_raw(a,u,v,pixel);return AGL_OK;
}

AGLResult agl_affine_scanline_render(const AGLAffineObject *a,
                    size_t width,size_t height,size_t y,
                    unsigned int background,unsigned char *out,
                    size_t capacity)
{
    long right,bottom,left,sr=0,u=0,v=0,u0=0,v0=0;
    size_t x,start=0,stop=0;
    unsigned int c;
    AGLObjectPixel pixel;
    int pass,covered=0;
    AGLResult r;
    if(!out) return AGL_INVALID_ARGUMENT;
    if(background>0x7fffu) return AGL_INVALID_COLOR;
    r=line_layout(width,height,capacity);if(r!=AGL_OK) return r;
    if(y>=height) return AGL_OUT_OF_BOUNDS;
    r=affine_check(a,&right,&bottom);if(r!=AGL_OK) return r;
    if(out==a->source->source->pixels) return AGL_INVALID_ARGUMENT;
    (void)end_coord(0,width,&sr);
    left=larger(0,a->x);right=smaller(sr,right);
    if(left<=right && (long)y>=a->y && (long)y<=bottom) {
        covered=1;start=(size_t)left;stop=(size_t)right;
        if(!affine_coords(&a->map,dist(a->x,left),dist(a->y,(long)y),&u0,&v0))
            return AGL_OVERFLOW;
    }
    for(pass=0;pass<2;++pass) {
        u=u0;v=v0;
        for(x=0;x<width;++x) {
            c=background;
            if(covered && x>=start && x<=stop) {
                affine_raw(a,u,v,&pixel);
                if(pixel.object) {
                    r=agl_object_resolve_rgb555(&pixel,&c);
                    if(r!=AGL_OK) return r;
                }
                /* Validated corners bound every interior coordinate.
                   Do not advance past the clipped final sample. */
                if(x<stop) {u+=a->map.ux;v+=a->map.vx;}
            }
            if(pass) blit_write(out,x,AGL_RGB555,c);
        }
    }
    return AGL_OK;
}

static void filter_clear(AGLFilteredSample *s)
{
    s->r=0;s->g=0;s->b=0;s->coverage=0;
}

static AGLResult filter_add(const AGLObjectPixel *p,unsigned long w,
                            AGLFilteredSample *s)
{
    unsigned int c;
    AGLResult r;
    if(!p->object || !w) return AGL_OK;
    r=agl_object_resolve_rgb555(p,&c);if(r!=AGL_OK) return r;
    s->r+=((c>>10)&31u)*w;
    s->g+=((c>>5)&31u)*w;
    s->b+=(c&31u)*w;
    s->coverage+=w;
    return AGL_OK;
}

static AGLResult filter_at(const AGLAffineObject *a,long u,long v,
                            AGLFilter filter,AGLFilteredSample *s)
{
    unsigned long x[2],y[2],wx[2],wy[2],w;
    unsigned int i,j;
    AGLObjectPixel p;
    AGLResult r;
    filter_clear(s);
    if(filter==AGL_FILTER_POINT) {
        affine_raw(a,u,v,&p);
        return filter_add(&p,AGL_FILTER_ONE,s);
    }
    if(u<0 || v<0) return AGL_OK;
    x[0]=(unsigned long)u>>16;y[0]=(unsigned long)v>>16;
    if(x[0]>=a->source->width || y[0]>=a->source->height) return AGL_OK;
    x[1]=x[0]+1<a->source->width?x[0]+1:x[0];
    y[1]=y[0]+1<a->source->height?y[0]+1:y[0];
    wx[1]=((unsigned long)u>>8)&255UL;wx[0]=256UL-wx[1];
    wy[1]=((unsigned long)v>>8)&255UL;wy[0]=256UL-wy[1];
    for(j=0;j<2;++j) for(i=0;i<2;++i) {
        w=wx[i]*wy[j];if(!w) continue;
        scale_raw(a->source,x[i],y[j],&p);
        r=filter_add(&p,w,s);if(r!=AGL_OK) return r;
    }
    return AGL_OK;
}

AGLResult agl_affine_filter_sample(const AGLAffineObject *a,
                  long x,long y,AGLFilter filter,AGLFilteredSample *sample)
{
    long right,bottom,u,v;
    AGLFilteredSample next;
    AGLResult r;
    if(!sample || (filter!=AGL_FILTER_POINT && filter!=AGL_FILTER_BILINEAR))
        return AGL_INVALID_ARGUMENT;
    if(x<0 || y<0) return AGL_OUT_OF_BOUNDS;
    r=affine_check(a,&right,&bottom);if(r!=AGL_OK) return r;
    filter_clear(&next);
    if(x>=a->x && x<=right && y>=a->y && y<=bottom) {
        if(!affine_coords(&a->map,dist(a->x,x),dist(a->y,y),&u,&v))
            return AGL_OVERFLOW;
        r=filter_at(a,u,v,filter,&next);if(r!=AGL_OK) return r;
    }
    *sample=next;return AGL_OK;
}

AGLResult agl_filter_over_rgb555(const AGLFilteredSample *s,
                  unsigned int bg,unsigned int *color)
{
    unsigned long inv,r,g,b;
    if(!s || !color || s->coverage>AGL_FILTER_ONE ||
       s->r>31UL*s->coverage || s->g>31UL*s->coverage ||
       s->b>31UL*s->coverage) return AGL_INVALID_ARGUMENT;
    if(bg>0x7fffu) return AGL_INVALID_COLOR;
    inv=AGL_FILTER_ONE-s->coverage;
    r=(s->r+((bg>>10)&31u)*inv+32768UL)>>16;
    g=(s->g+((bg>>5)&31u)*inv+32768UL)>>16;
    b=(s->b+(bg&31u)*inv+32768UL)>>16;
    *color=(unsigned int)((r<<10)|(g<<5)|b);return AGL_OK;
}

AGLResult agl_affine_filtered_scanline_render(const AGLAffineObject *a,
                  size_t width,size_t height,size_t y,AGLFilter filter,
                  unsigned int background,unsigned char *out,size_t capacity)
{
    long right,bottom,left,sr=0,u,v,u0=0,v0=0;
    size_t x,start=0,stop=0;
    unsigned int c;
    AGLFilteredSample s;
    int pass,covered=0;
    AGLResult r;
    if(filter==AGL_FILTER_POINT)
        return agl_affine_scanline_render(a,width,height,y,background,out,capacity);
    if(filter!=AGL_FILTER_BILINEAR || !out) return AGL_INVALID_ARGUMENT;
    if(background>0x7fffu) return AGL_INVALID_COLOR;
    r=line_layout(width,height,capacity);if(r!=AGL_OK) return r;
    if(y>=height) return AGL_OUT_OF_BOUNDS;
    r=affine_check(a,&right,&bottom);if(r!=AGL_OK) return r;
    if(out==a->source->source->pixels) return AGL_INVALID_ARGUMENT;
    (void)end_coord(0,width,&sr);
    left=larger(0,a->x);right=smaller(sr,right);
    if(left<=right && (long)y>=a->y && (long)y<=bottom) {
        covered=1;start=(size_t)left;stop=(size_t)right;
        if(!affine_coords(&a->map,dist(a->x,left),dist(a->y,(long)y),&u0,&v0))
            return AGL_OVERFLOW;
    }
    for(pass=0;pass<2;++pass) {
        u=u0;v=v0;
        for(x=0;x<width;++x) {
            c=background;
            if(covered && x>=start && x<=stop) {
                r=filter_at(a,u,v,filter,&s);if(r!=AGL_OK) return r;
                r=agl_filter_over_rgb555(&s,background,&c);if(r!=AGL_OK) return r;
                if(x<stop) {u+=a->map.ux;v+=a->map.vx;}
            }
            if(pass) blit_write(out,x,AGL_RGB555,c);
        }
    }
    return AGL_OK;
}

AGLResult agl_mip_level_rgb555(const AGLObject *o,AGLSurface *target)
{
    long right,bottom;
    size_t x,y,dx,dy,sx,sy,w,h;
    unsigned long rr,gg,bb,n;
    unsigned int c;
    AGLObjectPixel p;
    AGLResult r;
    int pass;
    if(!o || !o->source || !o->source->pixels || !target || !target->pixels ||
       o->key_enabled || target->pixels==o->source->pixels) return AGL_INVALID_ARGUMENT;
    if(target->format!=AGL_RGB555 ||
       (o->source->format!=AGL_RGB555 && o->source->format!=AGL_INDEX4 &&
        o->source->format!=AGL_INDEX8)) return AGL_UNSUPPORTED_FORMAT;
    r=end_coord(o->sx,o->width,&right);if(r!=AGL_OK) return r;
    r=end_coord(o->sy,o->height,&bottom);if(r!=AGL_OK) return r;
    if(!blit_fits(o->source,o->sx,o->sy,right,bottom)) return AGL_OUT_OF_BOUNDS;
    w=o->width/2+o->width%2;h=o->height/2+o->height%2;
    if(target->width!=w || target->height!=h) return AGL_OUT_OF_BOUNDS;
    for(pass=0;pass<2;++pass) for(y=0;y<h;++y) for(x=0;x<w;++x) {
        rr=0;gg=0;bb=0;n=0;
        for(dy=0;dy<2;++dy) for(dx=0;dx<2;++dx) {
            sx=x*2+dx;sy=y*2+dy;
            if(sx>=o->width || sy>=o->height) continue;
            scale_raw(o,(unsigned long)sx,(unsigned long)sy,&p);
            r=agl_object_resolve_rgb555(&p,&c);if(r!=AGL_OK) return r;
            rr+=(c>>10)&31u;gg+=(c>>5)&31u;bb+=c&31u;++n;
        }
        c=(unsigned int)((((rr+n/2)/n)<<10)|(((gg+n/2)/n)<<5)|((bb+n/2)/n));
        if(pass) blit_write(target->pixels+y*target->stride,x,AGL_RGB555,c);
    }
    return AGL_OK;
}

static const AGLObject *ex_object(const AGLSceneExEntry *e)
{
    if(e->scaled) return e->scaled->source;
    if(e->affine) return e->affine->source;
    return e->object;
}
static unsigned int ex_priority(const AGLSceneExEntry *e)
{
    return e->layer?e->layer->priority:ex_object(e)->priority;
}
static AGLSceneEntry ex_legacy(const AGLSceneExEntry *e)
{
    AGLSceneEntry l;
    l.layer=e->layer;l.object=ex_object(e);l.opacity=e->opacity;return l;
}
static AGLResult ex_check(const AGLSceneExEntry *entries,size_t n)
{
    size_t i;
    long right,bottom;
    AGLSceneEntry l;
    AGLResult r;
    const AGLSceneExEntry *e;
    if(n && !entries) return AGL_INVALID_ARGUMENT;
    for(i=0;i<n;++i) {
        e=&entries[i];
        if((e->layer!=NULL)+(e->object!=NULL)+(e->scaled!=NULL)+(e->affine!=NULL)!=1 ||
           (e->filter!=AGL_FILTER_POINT && !(e->affine && e->filter==AGL_FILTER_BILINEAR)))
            return AGL_INVALID_ARGUMENT;
        if(e->scaled) {r=scale_check(e->scaled,&right,&bottom);if(r!=AGL_OK) return r;}
        if(e->affine) {r=affine_check(e->affine,&right,&bottom);if(r!=AGL_OK) return r;}
        l=ex_legacy(e);
        r=scene_check(&l,1);if(r!=AGL_OK) return r;
    }
    return AGL_OK;
}
AGLResult agl_scene_ex_init(AGLSceneEx *s,const AGLSceneExEntry *entries,size_t n)
{
    AGLResult r;
    if(!s) return AGL_INVALID_ARGUMENT;
    r=ex_check(entries,n);if(r!=AGL_OK) return r;
    s->entries=entries;s->count=n;return AGL_OK;
}
static AGLResult ex_alias(const AGLSceneEx *s,const unsigned char *out)
{
    size_t i;
    AGLSceneEntry l;
    AGLScene one;
    one.entries=&l;one.count=1;
    for(i=0;i<s->count;++i) {
        l=ex_legacy(&s->entries[i]);
        if(scene_alias(&one,out)!=AGL_OK) return AGL_INVALID_ARGUMENT;
    }
    return AGL_OK;
}
static AGLResult ex_order(const AGLSceneEx *s,AGLSceneExWork *w,size_t cap)
{
    size_t i,j;
    AGLResult r;
    if(!s || (!w && cap)) return AGL_INVALID_ARGUMENT;
    r=ex_check(s->entries,s->count);if(r!=AGL_OK) return r;
    if(cap<s->count) return AGL_INSUFFICIENT_STORAGE;
    for(i=0;i<s->count;++i) {
        j=i;
        while(j && ex_priority(w[j-1].entry)>ex_priority(&s->entries[i])) {
            w[j].entry=w[j-1].entry;--j;
        }
        w[j].entry=&s->entries[i];
    }
    return AGL_OK;
}
static AGLResult ex_sample(const AGLSceneExEntry *e,size_t x,size_t y,AGLFilteredSample *s)
{
    AGLObjectPixel p;
    AGLSceneEntry l;
    AGLResult r;
    unsigned int c;
    filter_clear(s);
    if(e->affine) return agl_affine_filter_sample(e->affine,(long)x,(long)y,e->filter,s);
    if(e->scaled) {
        r=agl_scaled_object_sample(e->scaled,(long)x,(long)y,&p);
        if(r!=AGL_OK) return r;
        return filter_add(&p,AGL_FILTER_ONE,s);
    }
    l=ex_legacy(e);
    r=scene_sample_color(&l,x,y,&c);
    if(r==AGL_NO_PIXEL) return AGL_OK;
    if(r!=AGL_OK) return r;
    s->coverage=AGL_FILTER_ONE;s->r=((c>>10)&31u)*AGL_FILTER_ONE;
    s->g=((c>>5)&31u)*AGL_FILTER_ONE;s->b=(c&31u)*AGL_FILTER_ONE;
    return AGL_OK;
}
/* Combine quarter opacity and exact weighted coverage before rounding.
   Max channel numerator 31*262144, fits unsigned 32-bit. */
static unsigned int ex_over(const AGLFilteredSample *s,unsigned int opacity,unsigned int bg)
{
    unsigned long inv=4UL*AGL_FILTER_ONE-opacity*s->coverage;
    unsigned long r,g,b;
    r=(opacity*s->r+((bg>>10)&31u)*inv+131072UL)>>18;
    g=(opacity*s->g+((bg>>5)&31u)*inv+131072UL)>>18;
    b=(opacity*s->b+(bg&31u)*inv+131072UL)>>18;
    return (unsigned int)((r<<10)|(g<<5)|b);
}
static AGLResult ex_color(AGLSceneExWork *w,size_t n,size_t x,size_t y,
                          unsigned int bg,unsigned int *out)
{
    size_t i,start=0;
    AGLResult r;
    unsigned int base=bg;
    for(i=n;i;i--) {
        filter_clear(&w[i-1].sample);
        if(!w[i-1].entry->opacity) continue;
        r=ex_sample(w[i-1].entry,x,y,&w[i-1].sample);if(r!=AGL_OK) return r;
        if(w[i-1].sample.coverage==AGL_FILTER_ONE && w[i-1].entry->opacity==AGL_OPAQUE) {
            base=ex_over(&w[i-1].sample,AGL_OPAQUE,0);start=i;break;
        }
    }
    for(i=start;i<n;++i) if(w[i].sample.coverage)
        base=ex_over(&w[i].sample,w[i].entry->opacity,base);
    *out=base;return AGL_OK;
}
AGLResult agl_scene_ex_get_rgb555(const AGLSceneEx *s,size_t x,size_t y,
        unsigned int bg,unsigned int *color,AGLSceneExWork *w,size_t cap)
{
    AGLResult r;
    if(!color) return AGL_INVALID_ARGUMENT;
    if(bg>0x7fffu) return AGL_INVALID_COLOR;
    if((unsigned long)x>(unsigned long)LONG_MAX ||
       (unsigned long)y>(unsigned long)LONG_MAX) return AGL_OUT_OF_BOUNDS;
    r=ex_order(s,w,cap);if(r!=AGL_OK) return r;
    return ex_color(w,s->count,x,y,bg,color);
}
AGLResult agl_scene_ex_scanline_render(const AGLSceneEx *s,size_t width,size_t height,
        size_t y,unsigned int bg,unsigned char *out,size_t capacity,AGLSceneExWork *w,size_t cap)
{
    size_t x;
    int pass;
    unsigned int c;
    AGLResult r;
    if(!out) return AGL_INVALID_ARGUMENT;
    if(bg>0x7fffu) return AGL_INVALID_COLOR;
    r=line_layout(width,height,capacity);if(r!=AGL_OK) return r;
    if(y>=height) return AGL_OUT_OF_BOUNDS;
    r=ex_order(s,w,cap);if(r!=AGL_OK) return r;
    r=ex_alias(s,out);if(r!=AGL_OK) return r;
    for(pass=0;pass<2;++pass) for(x=0;x<width;++x) {
        r=ex_color(w,s->count,x,y,bg,&c);if(r!=AGL_OK) return r;
        if(pass) blit_write(out,x,AGL_RGB555,c);
    }
    return AGL_OK;
}
AGLResult agl_scene_ex_line_buffers_prepare(AGLLineBuffers *l,const AGLSceneEx *s,
        unsigned int bg,AGLSceneExWork *w,size_t cap)
{
    AGLResult r;
    if(!l || !s) return AGL_INVALID_ARGUMENT;
    if(l->ready) return AGL_BUSY;
    if(l->next_y==l->height) return AGL_END_OF_FRAME;
    r=ex_check(s->entries,s->count);if(r!=AGL_OK) return r;
    r=ex_alias(s,l->buffers[l->front]);if(r!=AGL_OK) return r;
    r=agl_scene_ex_scanline_render(s,l->width,l->height,l->next_y,bg,
            l->buffers[1u-l->front],l->capacity,w,cap);
    if(r!=AGL_OK) return r;
    l->ready=1;return AGL_OK;
}
AGLResult agl_present_submit_ex(AGLPresentation *p,const AGLSceneEx *s,
        unsigned int bg,unsigned long *id)
{
    AGLResult r;
    if(!p || !s || !id) return AGL_INVALID_ARGUMENT;
    if(p->pending_id) return AGL_BUSY;
    if(p->issued==ULONG_MAX) return AGL_OVERFLOW;
    if(bg>0x7fffu) return AGL_INVALID_COLOR;
    r=ex_check(s->entries,s->count);if(r!=AGL_OK) return r;
    r=ex_alias(s,p->lines.buffers[0]);if(r!=AGL_OK) return r;
    r=ex_alias(s,p->lines.buffers[1]);if(r!=AGL_OK) return r;
    p->pending.bitmap=NULL;p->pending.scene=NULL;p->pending.background=bg;
    p->pending_ex=s;p->pending_id=++p->issued;*id=p->pending_id;
    return AGL_OK;
}
AGLResult agl_present_prepare_ex(AGLPresentation *p,AGLSceneExWork *w,size_t cap)
{
    if(!p || (!w && cap)) return AGL_INVALID_ARGUMENT;
    if(p->phase==AGL_DISPLAY_IDLE) return AGL_NOT_READY;
    if(!p->current_ex) {
        if(p->current.scene) return AGL_UNSUPPORTED_FORMAT;
        return agl_present_prepare(p,NULL,0);
    }
    return agl_scene_ex_line_buffers_prepare(&p->lines,p->current_ex,
                    p->current.background,w,cap);
}

void agl_texel_cache_reset(AGLTexelCache *c)
{
    size_t i;
    if(!c) return;
    for(i=0;i<c->capacity;++i) c->tags[i].surface=NULL;
    c->next=0;
}
AGLResult agl_texel_cache_init(AGLTexelCache *c,AGLTexelWordTag *tags,
        size_t cap,unsigned long bus)
{
    if(!c || (cap && !tags) || (bus!=1 && bus!=2 && bus!=4)) return AGL_INVALID_ARGUMENT;
    c->tags=tags;c->capacity=cap;c->bus_bytes=bus;agl_texel_cache_reset(c);return AGL_OK;
}
static int word_hit(AGLTexelCache *c,const AGLSurface *s,unsigned long word)
{
    size_t i;
    for(i=0;i<c->capacity;++i)
        if(c->tags[i].surface==s && c->tags[i].word==word) return 1;
    if(c->capacity) {
        i=c->next;c->tags[i].surface=s;c->tags[i].word=word;
        c->next=(i+1)%c->capacity;
    }
    return 0;
}
static int ex_tap(const AGLObject *o,unsigned long x,unsigned long y,
        const AGLBusProfile *p,AGLTexelCache *c,AGLSceneExDemand *d)
{
    const AGLSurface *s=o->source;
    unsigned long off,xb,last,word,stop,n;
    x+=(unsigned long)o->sx;y+=(unsigned long)o->sy;
    n=s->format==AGL_RGB555?2UL:1UL;
    if(s->format==AGL_INDEX4) xb=x/2;
    else if(!demand_mul(x,n,&xb)) return 0;
    if(!demand_mul(y,(unsigned long)s->stride,&off) || !demand_add(&off,xb) ||
       n-1>ULONG_MAX-off || !demand_add(&d->taps,1)) return 0;
    last=off+n-1;stop=last/p->bus_bytes;
    for(word=off/p->bus_bytes;;++word) {
        if(!demand_add(&d->word_requests,1)) return 0;
        if(!word_hit(c,s,word)) {
            if(!demand_add(&d->word_misses,1) || !demand_add(&d->word_bytes,p->bus_bytes) ||
               !demand_add(&d->scene.bus.source_bytes,p->bus_bytes) ||
               !demand_run(p,&d->scene.bus,word*p->bus_bytes,p->bus_bytes)) return 0;
        }
        if(word==stop) break;
    }
    return 1;
}
static int ex_affine_taps(const AGLAffineObject *a,long u,long v,AGLFilter f,
        const AGLBusProfile *p,AGLTexelCache *c,AGLSceneExDemand *d)
{
    unsigned long x[2],y[2],fx,fy;
    unsigned int i,j;
    if(u<0 || v<0) return 1;
    x[0]=(unsigned long)u>>16;y[0]=(unsigned long)v>>16;
    if(x[0]>=a->source->width || y[0]>=a->source->height) return 1;
    if(f==AGL_FILTER_POINT) return ex_tap(a->source,x[0],y[0],p,c,d);
    x[1]=x[0]+1<a->source->width?x[0]+1:x[0];
    y[1]=y[0]+1<a->source->height?y[0]+1:y[0];
    fx=((unsigned long)u>>8)&255UL;fy=((unsigned long)v>>8)&255UL;
    for(j=0;j<2;++j) for(i=0;i<2;++i) {
        if((i && !fx) || (j && !fy)) continue;
        if(!ex_tap(a->source,x[i],y[j],p,c,d)) return 0;
    }
    return 1;
}
static AGLResult ex_trans_traffic(const AGLSceneExEntry *e,size_t width,size_t y,
        const AGLBusProfile *p,AGLTexelCache *c,AGLSceneExDemand *d)
{
    long left,right,bottom,x,u=0,v=0,ox,oy;
    size_t ow=0,oh=0;
    ScaleAxis ax,ay;
    unsigned long sx,sy,n;
    AGLResult r;
    if(e->scaled) {
        ox=e->scaled->x;oy=e->scaled->y;
        r=scale_check(e->scaled,&right,&bottom);
    } else {
        ox=e->affine->x;oy=e->affine->y;
        r=affine_check(e->affine,&right,&bottom);
    }
    if(r!=AGL_OK) return r;
    left=larger(0,ox);right=smaller((long)(width-1),right);
    if(left>right || (long)y<oy || (long)y>bottom) return AGL_OK;
    n=dist(left,right)+1;
    if(!demand_add(&d->transformed_objects,1) || !demand_add(&d->scene.bus.active_objects,1) ||
       !demand_add(&d->scene.bus.candidate_pixels,n) ||
       !demand_add(e->filter==AGL_FILTER_BILINEAR?&d->bilinear_pixels:&d->point_pixels,n) ||
       !descriptor_run(p,&d->scene)) return AGL_OVERFLOW;
    if(e->scaled) {
        oriented_size(e->scaled,&ow,&oh);
        scale_start(&ax,(unsigned long)ow,(unsigned long)e->scaled->width,dist(ox,left));
        scale_start(&ay,(unsigned long)oh,(unsigned long)e->scaled->height,dist(oy,(long)y));
    } else if(!affine_coords(&e->affine->map,dist(ox,left),dist(oy,(long)y),&u,&v))
        return AGL_OVERFLOW;
    for(x=left;;++x) {
        if(e->scaled) {
            oriented_xy(e->scaled,ax.q,ay.q,ow,oh,&sx,&sy);
            if(!ex_tap(e->scaled->source,sx,sy,p,c,d)) return AGL_OVERFLOW;
        } else if(!ex_affine_taps(e->affine,u,v,e->filter,p,c,d)) return AGL_OVERFLOW;
        if(x==right) break;
        if(e->scaled) scale_next(&ax);
        else {u+=e->affine->map.ux;v+=e->affine->map.vx;}
    }
    return AGL_OK;
}
AGLResult agl_estimate_scene_ex_scanline(const AGLSceneEx *s,size_t width,
        size_t height,size_t y,const AGLBusProfile *p,AGLTrafficCache *legacy,
        AGLTexelCache *c,AGLSceneExDemand *out)
{
    AGLSceneExDemand d;
    AGLObjectRegion region;
    const AGLSceneExEntry *e;
    size_t i;
    long end;
    AGLResult r;
    if(!s || !p || !legacy || !c || !out ||
       (p->bus_bytes!=1 && p->bus_bytes!=2 && p->bus_bytes!=4) ||
       c->bus_bytes!=p->bus_bytes || (c->capacity && (!c->tags || c->next>=c->capacity)) ||
       !p->page_words || !p->random_ns || !p->page_ns || p->page_ns>p->random_ns || !p->budget_ns ||
       (legacy->map_capacity && (!legacy->maps || legacy->map_next>=legacy->map_capacity)) ||
       (legacy->tile_capacity && (!legacy->tiles || legacy->tile_next>=legacy->tile_capacity)))
        return AGL_INVALID_ARGUMENT;
    r=end_coord(0,width,&end);if(r!=AGL_OK) return r;
    r=end_coord(0,height,&end);if(r!=AGL_OK) return r;
    if(y>=height) return AGL_OUT_OF_BOUNDS;
    r=ex_check(s->entries,s->count);if(r!=AGL_OK) return r;
    memset(&d,0,sizeof d);
    for(i=0;i<s->count;++i) {
        e=&s->entries[i];if(!e->opacity) continue;
        if(e->scaled || e->affine) {
            r=ex_trans_traffic(e,width,y,p,c,&d);if(r!=AGL_OK) return r;
        } else if(e->layer) {
            r=layer_traffic(e->layer,width,y,p,legacy,&d.scene);if(r!=AGL_OK) return r;
        } else {
            r=agl_object_clip(e->object,width,height,&region);if(r!=AGL_OK) return r;
            if(!region.width || y<(size_t)region.y || y-(size_t)region.y>=region.height) continue;
            if(!demand_add(&d.scene.bus.active_objects,1) ||
               !demand_add(&d.scene.bus.candidate_pixels,(unsigned long)region.width) ||
               !art_run(p,&d.scene,e->object->source,region.sx,
                  region.sy+y-(size_t)region.y,region.width,&d.scene.sprite_bytes) ||
               !descriptor_run(p,&d.scene)) return AGL_OVERFLOW;
        }
    }
    d.scene.bus.bandwidth_ok=d.scene.bus.fetch_ns<=p->budget_ns;
    d.scene.bus.objects_ok=!p->max_active || d.scene.bus.active_objects<=p->max_active;
    *out=d;return AGL_OK;
}

static int caps_status_valid(AGLCapStatus s)
{
    return s==AGL_CAP_UNKNOWN || s==AGL_CAP_UNAVAILABLE || s==AGL_CAP_AVAILABLE;
}
static int caps_limit_valid(const AGLCapLimit *l)
{
    return (l->known==0 && l->value==0) || (l->known==1 && l->value<=0xffffffffUL);
}
static int caps_slot(AGLFormat f)
{
    switch(f) {
    case AGL_INDEX4:return 0;
    case AGL_INDEX8:return 1;
    case AGL_RGB555:return 2;
    default:return -1;
    }
}
static int caps_path_valid(const AGLCapPath *p,AGLFormat f,AGLCapStatus mode,
                           AGLCapEvidence evidence)
{
    unsigned int i;
    if((p->known&~AGL_CAP_ALL) || (p->supported&~p->known)) return 0;
    if(mode==AGL_CAP_UNAVAILABLE && p->supported) return 0;
    if(evidence==AGL_CAP_PLANNING && p->supported) return 0;
    if(f!=AGL_INDEX4 && (p->supported&AGL_CAP_BANKS)) return 0;
    if(f==AGL_RGB555 && (p->supported&AGL_CAP_PALETTE)) return 0;
    if((p->supported&AGL_CAP_BANKS) && !(p->supported&AGL_CAP_PALETTE)) return 0;
    if((p->supported&AGL_CAP_BILINEAR) && !(p->supported&AGL_CAP_AFFINE)) return 0;
    if((p->supported&AGL_CAP_ORIENT) && !(p->supported&AGL_CAP_SCALE)) return 0;
    for(i=0;i<AGL_CAP_LIMIT_COUNT;++i) {
        if(!caps_limit_valid(&p->limits[i])) return 0;
        if(evidence==AGL_CAP_PLANNING && p->limits[i].known) return 0;
    }
    return 1;
}
static int caps_info_valid(const AGLCapDeviceInfo *i)
{
    if(i->major!=AGL_CAP_VERSION_MAJOR || i->minor!=AGL_CAP_VERSION_MINOR ||
       (i->evidence!=AGL_CAP_REFERENCE && i->evidence!=AGL_CAP_PLANNING &&
        i->evidence!=AGL_CAP_DRIVER) ||
       (i->memory!=AGL_CAP_MEMORY_UNKNOWN && i->memory!=AGL_CAP_MEMORY_SHARED &&
        i->memory!=AGL_CAP_MEMORY_DEDICATED && i->memory!=AGL_CAP_MEMORY_MIXED &&
        i->memory!=AGL_CAP_MEMORY_VIRTUAL) ||
       !caps_limit_valid(&i->graphics_pool_bytes)) return 0;
    if(i->evidence==AGL_CAP_PLANNING && i->graphics_pool_bytes.known) return 0;
    if(i->evidence==AGL_CAP_REFERENCE && i->memory!=AGL_CAP_MEMORY_VIRTUAL) return 0;
    return 1;
}
static int caps_mode_valid(const AGLCapMode *m,AGLCapEvidence evidence)
{
    static const AGLFormat formats[3]={AGL_INDEX4,AGL_INDEX8,AGL_RGB555};
    unsigned int i;
    if(!m->id || m->id>0xffffffffUL || !m->width || !m->height ||
       m->width>65535UL || m->height>65535UL ||
       m->refresh_millihz>0xffffffffUL || caps_slot(m->scanout_format)<0 ||
       (m->flags&~(AGL_CAP_MODE_VIRTUAL|AGL_CAP_MODE_PLANNED|AGL_CAP_MODE_INTERLACED)) ||
       !caps_status_valid(m->native_mode) || !caps_status_valid(m->software_mode)) return 0;
    if(evidence==AGL_CAP_PLANNING) {
        if(!(m->flags&AGL_CAP_MODE_PLANNED) || m->native_mode==AGL_CAP_AVAILABLE ||
           m->software_mode==AGL_CAP_AVAILABLE) return 0;
    } else if(m->flags&AGL_CAP_MODE_PLANNED) return 0;
    if(evidence==AGL_CAP_REFERENCE &&
       (!(m->flags&AGL_CAP_MODE_VIRTUAL) || m->native_mode!=AGL_CAP_UNAVAILABLE)) return 0;
    for(i=0;i<AGL_CAP_SOURCE_COUNT;++i) {
        if(!caps_path_valid(&m->sources[i].native,formats[i],m->native_mode,evidence) ||
           !caps_path_valid(&m->sources[i].software,formats[i],m->software_mode,evidence))
            return 0;
    }
    return 1;
}
AGLResult agl_caps_init(AGLCapDevice *d,const AGLCapDeviceInfo *info,
                        const AGLCapMode *modes,size_t count)
{
    size_t i,j;
    if(!d || !info || (count && !modes)) return AGL_INVALID_ARGUMENT;
    if(!caps_info_valid(info)) return AGL_INVALID_ARGUMENT;
    for(i=0;i<count;++i) {
        if(!caps_mode_valid(&modes[i],info->evidence)) return AGL_INVALID_ARGUMENT;
        for(j=0;j<i;++j) if(modes[i].id==modes[j].id) return AGL_INVALID_ARGUMENT;
    }
    d->info=*info;d->modes=modes;d->count=count;return AGL_OK;
}
static int caps_device_valid(const AGLCapDevice *d)
{
    return d && caps_info_valid(&d->info) && (!d->count || d->modes);
}
AGLResult agl_caps_mode_at(const AGLCapDevice *d,size_t index,AGLCapMode *out)
{
    if(!out || !caps_device_valid(d)) return AGL_INVALID_ARGUMENT;
    if(index>=d->count) return AGL_OUT_OF_BOUNDS;
    *out=d->modes[index];return AGL_OK;
}
static const AGLCapMode *caps_find(const AGLCapDevice *d,unsigned long id)
{
    size_t i;
    for(i=0;i<d->count;++i) if(d->modes[i].id==id) return &d->modes[i];
    return NULL;
}
AGLResult agl_caps_mode_get(const AGLCapDevice *d,unsigned long id,AGLCapMode *out)
{
    const AGLCapMode *m;
    if(!out || !caps_device_valid(d) || !id || id>0xffffffffUL) return AGL_INVALID_ARGUMENT;
    m=caps_find(d,id);if(!m) return AGL_OUT_OF_BOUNDS;
    *out=*m;return AGL_OK;
}
static AGLCapStatus caps_path_status(const AGLCapPath *p,AGLCapStatus mode,
                                     unsigned long required)
{
    if(mode==AGL_CAP_UNAVAILABLE || (required&p->known&~p->supported))
        return AGL_CAP_UNAVAILABLE;
    if(mode==AGL_CAP_UNKNOWN || (required&~p->known)) return AGL_CAP_UNKNOWN;
    return AGL_CAP_AVAILABLE;
}
AGLResult agl_caps_query(const AGLCapDevice *d,unsigned long id,AGLFormat source,
                         unsigned long required,AGLCapPolicy policy,AGLCapAnswer *out)
{
    AGLCapAnswer a;
    const AGLCapMode *m;
    const AGLCapSource *s;
    int slot=caps_slot(source);
    if(!out || !caps_device_valid(d) || !id || id>0xffffffffUL || !required ||
       (required&~AGL_CAP_ALL) ||
       (policy!=AGL_CAP_NATIVE_ONLY && policy!=AGL_CAP_ALLOW_SOFTWARE))
        return AGL_INVALID_ARGUMENT;
    if(slot<0) return AGL_UNSUPPORTED_FORMAT;
    m=caps_find(d,id);if(!m) return AGL_OUT_OF_BOUNDS;
    s=&m->sources[slot];
    a.native=caps_path_status(&s->native,m->native_mode,required);
    a.software=caps_path_status(&s->software,m->software_mode,required);
    if(d->info.evidence==AGL_CAP_PLANNING) a.decision=AGL_CAP_NO_DECISION;
    else if(a.native==AGL_CAP_AVAILABLE) a.decision=AGL_CAP_USE_NATIVE;
    else if(policy==AGL_CAP_ALLOW_SOFTWARE && a.software==AGL_CAP_AVAILABLE)
        a.decision=AGL_CAP_USE_SOFTWARE;
    else if(a.native==AGL_CAP_UNKNOWN ||
            (policy==AGL_CAP_ALLOW_SOFTWARE && a.software==AGL_CAP_UNKNOWN))
        a.decision=AGL_CAP_NO_DECISION;
    else a.decision=AGL_CAP_REJECTED;
    *out=a;return AGL_OK;
}
AGLResult agl_caps_limit(const AGLCapDevice *d,unsigned long id,AGLFormat source,
                         AGLCapPathKind path,AGLCapLimitId limit,AGLCapLimit *out)
{
    const AGLCapMode *m;
    const AGLCapPath *p;
    int slot=caps_slot(source);
    if(!out || !caps_device_valid(d) || !id || id>0xffffffffUL ||
       (path!=AGL_CAP_NATIVE_PATH && path!=AGL_CAP_SOFTWARE_PATH) ||
       limit<AGL_CAP_LIMIT_LAYERS || limit>=AGL_CAP_LIMIT_COUNT) return AGL_INVALID_ARGUMENT;
    if(slot<0) return AGL_UNSUPPORTED_FORMAT;
    m=caps_find(d,id);if(!m) return AGL_OUT_OF_BOUNDS;
    p=path==AGL_CAP_NATIVE_PATH?&m->sources[slot].native:&m->sources[slot].software;
    *out=p->limits[limit];return AGL_OK;
}
static void caps_set_limit(AGLCapPath *p,AGLCapLimitId id,unsigned long value)
{
    p->limits[id].known=1;p->limits[id].value=value;
}
AGLResult agl_caps_reference_init(AGLCapDevice *d,AGLCapMode *mode)
{
    AGLCapDeviceInfo info;
    AGLCapMode m;
    AGLCapPath *p;
    unsigned int i;
    if(!d || !mode) return AGL_INVALID_ARGUMENT;
    memset(&info,0,sizeof info);memset(&m,0,sizeof m);
    info.major=AGL_CAP_VERSION_MAJOR;info.minor=AGL_CAP_VERSION_MINOR;
    info.evidence=AGL_CAP_REFERENCE;info.memory=AGL_CAP_MEMORY_VIRTUAL;
    m.id=1;m.width=320;m.height=240;m.scanout_format=AGL_RGB555;
    m.flags=AGL_CAP_MODE_VIRTUAL;m.native_mode=AGL_CAP_UNAVAILABLE;
    m.software_mode=AGL_CAP_AVAILABLE;
    for(i=0;i<AGL_CAP_SOURCE_COUNT;++i) {
        m.sources[i].native.known=AGL_CAP_ALL;
        p=&m.sources[i].software;
        p->known=AGL_CAP_ALL;
        p->supported=AGL_CAP_ALL&~AGL_CAP_PAGE_FLIP;
        if(i!=0) p->supported&=~AGL_CAP_BANKS;
        if(i==2) p->supported&=~AGL_CAP_PALETTE;
        caps_set_limit(p,AGL_CAP_LIMIT_AFFINE_EXTENT,32768UL);
        caps_set_limit(p,AGL_CAP_LIMIT_PRIORITY,255UL);
        caps_set_limit(p,AGL_CAP_LIMIT_PALETTE_ENTRIES,i==2?0UL:256UL);
        caps_set_limit(p,AGL_CAP_LIMIT_PALETTE_BANKS,i==0?16UL:0UL);
        caps_set_limit(p,AGL_CAP_LIMIT_BANK_ENTRIES,i==0?16UL:0UL);
    }
    /* Direct assignment after internal construction/validation; no dangling
       pointer to temporary mode. Caller supplies disjoint storage. */
    if(!caps_info_valid(&info) || !caps_mode_valid(&m,info.evidence))
        return AGL_INVALID_ARGUMENT;
    *mode=m;return agl_caps_init(d,&info,mode,1);
}

/* Do not cast byte arrays to host integer pointers. Exact 32-bit
   little-endian representation across CPU word widths/endian order. */
static unsigned long rb_load32(const unsigned char *p)
{
    return (unsigned long)p[0]|((unsigned long)p[1]<<8)|
           ((unsigned long)p[2]<<16)|((unsigned long)p[3]<<24);
}
static void rb_store32(unsigned char *p,unsigned long n)
{
    unsigned int i;
    for(i=0;i<4;++i) {p[i]=(unsigned char)(n&255UL);n>>=8;}
}
static unsigned int rb_status(const AGLRB *r)
{
    unsigned int s=0;
    if(r->pending_id) s|=AGL_RB_STAT_PENDING;
    if(r->current_id && (r->current.flags&AGL_RB_ENABLE)) s|=AGL_RB_STAT_DISPLAY;
    if(r->phase==AGL_DISPLAY_VBLANK) s|=AGL_RB_STAT_VBLANK;
    if(r->phase==AGL_DISPLAY_ACTIVE) s|=AGL_RB_STAT_ACTIVE;
    if(r->irq_pending&r->irq_mask) s|=AGL_RB_STAT_IRQ;
    if(r->error!=AGL_RB_ERR_NONE) s|=AGL_RB_STAT_ERROR;
    return s;
}
int agl_rb_irq_asserted(const AGLRB *r)
{
    return r && (r->irq_pending&r->irq_mask)!=0;
}
static void rb_snapshot(AGLRB *r)
{
    unsigned char *p=r->snapshot;
    rb_store32(p,r->issued);rb_store32(p+4,r->current_id);
    rb_store32(p+8,r->pending_id);rb_store32(p+12,r->vblanks);
    rb_store32(p+16,r->retired_id);
    p[20]=(unsigned char)rb_status(r);p[21]=(unsigned char)r->irq_pending;
    p[22]=(unsigned char)r->error;p[23]=(unsigned char)r->irq_mask;
}
AGLResult agl_rb_init(AGLRB *r,const AGLCapDevice *caps,unsigned int revision)
{
    AGLRB next;
    if(!r || !caps_device_valid(caps) || caps->info.evidence!=AGL_CAP_DRIVER ||
       !caps->info.graphics_pool_bytes.known || !caps->info.graphics_pool_bytes.value ||
       revision>65535UL) return AGL_INVALID_ARGUMENT;
    memset(&next,0,sizeof next);
    next.caps=caps;next.revision=revision;next.phase=AGL_DISPLAY_IDLE;
    *r=next;return AGL_OK;
}
AGLResult agl_rb_read8(const AGLRB *r,unsigned int off,unsigned int *value)
{
    unsigned int c=0;
    static const unsigned char ident[4]={0x52,0x4e,0x42,0x57};
    if(!r || !r->caps || !value || off>=AGL_RB_APERTURE) return AGL_INVALID_ARGUMENT;
    if(off<4) c=ident[off];
    else if(off==AGL_RB_IF_MAJOR) c=1;
    else if(off==AGL_RB_IF_MINOR) c=0;
    else if(off==AGL_RB_REVISION) c=r->revision&255u;
    else if(off==AGL_RB_REVISION+1) c=(r->revision>>8)&255u;
    else if(off==AGL_RB_STATUS) c=rb_status(r);
    else if(off==AGL_RB_IRQ_MASK) c=r->irq_mask;
    else if(off==AGL_RB_IRQ_PENDING) c=r->irq_pending;
    else if(off==AGL_RB_ERROR) c=(unsigned int)r->error;
    else if(off>=AGL_RB_MODE && off<=AGL_RB_FLAGS) c=r->staging[off-AGL_RB_MODE];
    else if(off>=AGL_RB_SNAP_ISSUED) c=r->snapshot[off-AGL_RB_SNAP_ISSUED];
    *value=c;return AGL_OK;
}
static AGLResult rb_fail(AGLRB *r,AGLRBError error,AGLResult result)
{
    if(r->error==AGL_RB_ERR_NONE) r->error=error;
    r->irq_pending|=AGL_RB_IRQ_ERROR;return result;
}
static int rb_range(unsigned long addr,unsigned long len,unsigned long pool)
{
    /* No wrapping address+length comparison. */
    return addr<=pool && len<=pool-addr;
}
static AGLResult rb_submit(AGLRB *r)
{
    AGLRBFrame f;
    const AGLCapMode *m;
    const unsigned char *s=r->staging;
    unsigned long pool=r->caps->info.graphics_pool_bytes.value;
    if(r->pending_id) return rb_fail(r,AGL_RB_ERR_BUSY,AGL_BUSY);
    if(r->issued==0xffffffffUL) return rb_fail(r,AGL_RB_ERR_SEQUENCE,AGL_OVERFLOW);
    f.mode=rb_load32(s);f.list_addr=rb_load32(s+4);f.list_bytes=rb_load32(s+8);
    f.palette_addr=rb_load32(s+12);f.palette_bytes=rb_load32(s+16);
    f.background=(unsigned int)s[20]|((unsigned int)s[21]<<8);
    f.flags=s[22];
    if((f.flags&~AGL_RB_ENABLE) || f.background>0x7fffu)
        return rb_fail(r,AGL_RB_ERR_FORMAT,AGL_INVALID_ARGUMENT);
    if(!f.flags) {
        if(f.mode || f.list_addr || f.list_bytes || f.palette_addr ||
           f.palette_bytes || f.background)
            return rb_fail(r,AGL_RB_ERR_FORMAT,AGL_INVALID_ARGUMENT);
    } else {
        m=caps_find(r->caps,f.mode);
        if(!m || m->native_mode!=AGL_CAP_AVAILABLE ||
           (m->flags&(AGL_CAP_MODE_VIRTUAL|AGL_CAP_MODE_PLANNED)))
            return rb_fail(r,AGL_RB_ERR_MODE,AGL_UNSUPPORTED_FORMAT);
        if((f.list_addr&3UL) || f.list_bytes<4 || (f.list_bytes&3UL) ||
           (f.palette_addr&1UL) || (f.palette_bytes&1UL) ||
           f.palette_bytes>512UL || (!f.palette_bytes && f.palette_addr))
            return rb_fail(r,AGL_RB_ERR_FORMAT,AGL_INVALID_ARGUMENT);
        if(!rb_range(f.list_addr,f.list_bytes,pool) ||
           !rb_range(f.palette_addr,f.palette_bytes,pool))
            return rb_fail(r,AGL_RB_ERR_RANGE,AGL_OUT_OF_BOUNDS);
    }
    r->pending=f;r->pending_id=++r->issued;return AGL_OK;
}
AGLResult agl_rb_write8(AGLRB *r,unsigned int off,unsigned int value)
{
    if(!r || !r->caps) return AGL_INVALID_ARGUMENT;
    if(off>=AGL_RB_APERTURE || value>255u)
        return rb_fail(r,AGL_RB_ERR_ACCESS,AGL_INVALID_ARGUMENT);
    if(off>=AGL_RB_MODE && off<=AGL_RB_FLAGS) {
        r->staging[off-AGL_RB_MODE]=(unsigned char)value;return AGL_OK;
    }
    if(off==AGL_RB_IRQ_MASK || off==AGL_RB_IRQ_PENDING) {
        if(value&~AGL_RB_IRQ_ALL) return rb_fail(r,AGL_RB_ERR_ACCESS,AGL_INVALID_ARGUMENT);
        if(off==AGL_RB_IRQ_MASK) r->irq_mask=value;
        else {
            r->irq_pending&=~value;
            if(value&AGL_RB_IRQ_ERROR) r->error=AGL_RB_ERR_NONE;
        }
        return AGL_OK;
    }
    if(off==AGL_RB_COMMAND) {
        if(value==AGL_RB_CMD_SUBMIT) return rb_submit(r);
        if(value==AGL_RB_CMD_SNAPSHOT) {rb_snapshot(r);return AGL_OK;}
        return rb_fail(r,AGL_RB_ERR_COMMAND,AGL_INVALID_ARGUMENT);
    }
    /* Identification, status, error, snapshots, reserved bytes read-only. */
    return rb_fail(r,AGL_RB_ERR_ACCESS,AGL_INVALID_ARGUMENT);
}
AGLResult agl_rb_vblank(AGLRB *r)
{
    if(!r || !r->caps) return AGL_INVALID_ARGUMENT;
    if(r->phase==AGL_DISPLAY_VBLANK) return AGL_BUSY;
    r->vblanks=(r->vblanks==0xffffffffUL)?0UL:r->vblanks+1UL;
    r->phase=AGL_DISPLAY_VBLANK;
    r->irq_pending|=AGL_RB_IRQ_VBLANK;
    if(r->pending_id) {
        r->retired_id=r->current_id;
        r->current=r->pending;r->current_id=r->pending_id;
        memset(&r->pending,0,sizeof r->pending);r->pending_id=0;
        r->irq_pending|=AGL_RB_IRQ_LATCH;
    }
    return AGL_OK;
}
AGLResult agl_rb_active(AGLRB *r)
{
    if(!r || !r->caps) return AGL_INVALID_ARGUMENT;
    if(r->phase!=AGL_DISPLAY_VBLANK) return AGL_NOT_READY;
    r->phase=AGL_DISPLAY_ACTIVE;return AGL_OK;
}
AGLResult agl_rb_underrun(AGLRB *r)
{
    if(!r || !r->caps) return AGL_INVALID_ARGUMENT;
    if(r->phase!=AGL_DISPLAY_ACTIVE || !r->current_id ||
       !(r->current.flags&AGL_RB_ENABLE)) return AGL_NOT_READY;
    r->irq_pending|=AGL_RB_IRQ_UNDERRUN;return AGL_OK;
}
AGLResult agl_rb_get_current(const AGLRB *r,AGLRBFrame *f,unsigned long *id)
{
    if(!r || !r->caps || !f || !id) return AGL_INVALID_ARGUMENT;
    if(!r->current_id) return AGL_NOT_READY;
    *f=r->current;*id=r->current_id;return AGL_OK;
}

static unsigned int rb_u16(const unsigned char *p)
{
    return (unsigned int)p[0]|((unsigned int)p[1]<<8);
}
static long rb_i16(const unsigned char *p)
{
    unsigned int v=rb_u16(p);
    return v<32768u?(long)v:-(long)(65535UL-v)-1L;
}
static long rb_i32(const unsigned char *p)
{
    unsigned long v=rb_load32(p);
    return v<=2147483647UL?(long)v:-(long)(0xffffffffUL-v)-1L;
}
static int dl_bytes(const unsigned char *p,unsigned int count)
{
    unsigned int i;
    for(i=0;i<count;++i) if(p[i]) return 0;
    return 1;
}
static AGLResult dl_surface(const unsigned char *p,unsigned char *pool,unsigned long pool_size,
                            AGLPalette *palette,int have_palette,AGLSurface *s)
{
    unsigned long addr=rb_load32(p+4),n;
    unsigned int stride=rb_u16(p+8),w=rb_u16(p+10),h=rb_u16(p+12);
    AGLFormat f=(AGLFormat)p[2];
    AGLResult r;
    if(!stride || !w || !h) return AGL_INVALID_ARGUMENT;
    if(caps_slot(f)<0) return AGL_UNSUPPORTED_FORMAT;
    if(!demand_mul(stride,h,&n) || !rb_range(addr,n,pool_size)) return AGL_OUT_OF_BOUNDS;
    r=agl_surface_init(s,w,h,f,stride,pool+(size_t)addr,(size_t)n);
    if(r!=AGL_OK) return r;
    if(f!=AGL_RGB555) {
        if(!have_palette) return AGL_NO_PALETTE;
        return agl_surface_set_palette(s,palette,0);
    }
    return AGL_OK;
}
static AGLResult dl_record(const AGLRB *rb,const AGLRBFrame *frame,const unsigned char *p,
                unsigned char *pool,unsigned long pool_size,AGLPalette *palette,int have_palette,
                AGLRBDecodeSlot *s,AGLSceneExEntry *e)
{
    AGLResult r;
    AGLCapAnswer answer;
    AGLAffineMap m;
    unsigned int kind=p[0],flags=p[3],key,bank,priority,opacity,tile;
    unsigned long addr,n,required=AGL_CAP_SCENE;
    size_t x,y;
    memset(e,0,sizeof *e);
    if(flags&~(AGL_RB_DL_KEY|AGL_RB_DL_BILINEAR) ||
       ((flags&AGL_RB_DL_BILINEAR) && kind!=AGL_RB_DL_AFFINE)) return AGL_INVALID_ARGUMENT;
    r=dl_surface(p,pool,pool_size,palette,have_palette,&s->surface);if(r!=AGL_OK) return r;
    if(s->surface.format!=AGL_RGB555) required|=AGL_CAP_PALETTE;
    if(flags&AGL_RB_DL_KEY) required|=AGL_CAP_COLOR_KEY;
    if(kind==AGL_RB_DL_LAYER) {
        unsigned int cols=rb_u16(p+18),rows=rb_u16(p+20),stride=rb_u16(p+22);
        required|=AGL_CAP_TILEMAP;
        if(!dl_bytes(p+42,2) || !stride) return AGL_INVALID_ARGUMENT;
        addr=rb_load32(p+24);
        if(!demand_mul(stride,rows,&n) || !rb_range(addr,n,pool_size)) return AGL_OUT_OF_BOUNDS;
        r=agl_tileset_init(&s->tileset,&s->surface,rb_u16(p+14),rb_u16(p+16));
        if(r!=AGL_OK) return r;
        r=agl_tilemap_init(&s->map,&s->tileset,cols,rows,stride,pool+(size_t)addr,(size_t)n);
        if(r!=AGL_OK) return r;
        /* Preflight every map cell in host decoder. Real map DMA may
           instead validate as fetched; no timing promise here. */
        for(y=0;y<rows;++y) for(x=0;x<cols;++x) {
            r=agl_tilemap_get(&s->map,x,y,&tile,&bank);if(r!=AGL_OK) return r;
            if(bank) required|=AGL_CAP_BANKS;
        }
        priority=p[36];opacity=p[37];key=rb_u16(p+38);
        r=agl_layer_init(&s->layer,&s->map,priority);if(r!=AGL_OK) return r;
        r=agl_layer_set_scroll(&s->layer,rb_i32(p+28),rb_i32(p+32));if(r!=AGL_OK) return r;
        r=agl_layer_set_edges(&s->layer,(AGLEdgeMode)p[40],(AGLEdgeMode)p[41]);if(r!=AGL_OK) return r;
        r=agl_layer_set_transparency(&s->layer,(flags&AGL_RB_DL_KEY)!=0,key);if(r!=AGL_OK) return r;
        e->layer=&s->layer;
    } else {
        required|=AGL_CAP_OBJECTS;
        priority=p[26];opacity=p[27];key=rb_u16(p+28);bank=p[30];
        if(p[31] || bank>=16 || (bank && s->surface.format!=AGL_INDEX4))
            return AGL_INVALID_ARGUMENT;
        if(bank) required|=AGL_CAP_BANKS;
        r=agl_object_init(&s->object,&s->surface,rb_u16(p+14),rb_u16(p+16),
                              rb_u16(p+18),rb_u16(p+20));if(r!=AGL_OK) return r;
        r=agl_object_set_priority(&s->object,priority);if(r!=AGL_OK) return r;
        r=agl_object_set_transparency(&s->object,(flags&AGL_RB_DL_KEY)!=0,key);if(r!=AGL_OK) return r;
        if(s->surface.format==AGL_INDEX4) {
            r=agl_object_set_palette_bank(&s->object,bank);if(r!=AGL_OK) return r;
        }
        if(kind==AGL_RB_DL_OBJECT) {
            r=agl_object_set_position(&s->object,rb_i16(p+22),rb_i16(p+24));if(r!=AGL_OK) return r;
            e->object=&s->object;
        } else if(kind==AGL_RB_DL_SCALED) {
            required|=AGL_CAP_SCALE;
            if(p[36] || p[37]) required|=AGL_CAP_ORIENT;
            if(!dl_bytes(p+38,2)) return AGL_INVALID_ARGUMENT;
            r=agl_scaled_object_init(&s->scaled,&s->object,rb_u16(p+32),rb_u16(p+34));
            if(r!=AGL_OK) return r;
            r=agl_scaled_object_set_position(&s->scaled,rb_i16(p+22),rb_i16(p+24));if(r!=AGL_OK) return r;
            r=agl_scaled_object_set_orientation(&s->scaled,(AGLQuarterTurn)p[36],p[37]);
            if(r!=AGL_OK) return r;
            e->scaled=&s->scaled;
        } else {
            required|=AGL_CAP_AFFINE;
            if(flags&AGL_RB_DL_BILINEAR) {required|=AGL_CAP_BILINEAR;e->filter=AGL_FILTER_BILINEAR;}
            m.u0=rb_i32(p+36);m.v0=rb_i32(p+40);m.ux=rb_i32(p+44);
            m.vx=rb_i32(p+48);m.uy=rb_i32(p+52);m.vy=rb_i32(p+56);
            r=agl_affine_object_init(&s->affine,&s->object,rb_i16(p+22),rb_i16(p+24),
                                      rb_u16(p+32),rb_u16(p+34),&m);
            if(r!=AGL_OK) return r;
            e->affine=&s->affine;
        }
    }
    if(!(flags&AGL_RB_DL_KEY) && key) return AGL_INVALID_ARGUMENT;
    if(opacity>AGL_OPAQUE) return AGL_INVALID_ARGUMENT;
    if(opacity && opacity<AGL_OPAQUE) required|=AGL_CAP_OPACITY;
    r=agl_caps_query(rb->caps,frame->mode,s->surface.format,required,AGL_CAP_NATIVE_ONLY,&answer);
    if(r!=AGL_OK) return r;
    if(answer.decision!=AGL_CAP_USE_NATIVE) return AGL_UNSUPPORTED_FORMAT;
    e->opacity=opacity;return AGL_OK;
}
AGLResult agl_rb_decode_current(const AGLRB *rb,unsigned char *pool,size_t capacity,
             AGLPalette *palette,AGLRBDecodeSlot *slots,AGLSceneExEntry *entries,
             size_t cap,AGLSceneEx *scene)
{
    AGLRBFrame f;
    unsigned long id,pool_size,n,off;
    const unsigned char *p;
    unsigned int kind,len;
    size_t count,i;
    int have_palette;
    AGLResult r;
    if(!rb || !pool || !palette || !scene || (cap && (!slots || !entries)))
        return AGL_INVALID_ARGUMENT;
    r=agl_rb_get_current(rb,&f,&id);if(r!=AGL_OK) return r;
    if(!f.flags) return agl_scene_ex_init(scene,NULL,0);
    pool_size=rb->caps->info.graphics_pool_bytes.value;
    if(pool_size>(unsigned long)capacity) return AGL_INSUFFICIENT_STORAGE;
    if(f.list_bytes<AGL_RB_DL_HEADER || !rb_range(f.list_addr,f.list_bytes,pool_size) ||
       !rb_range(f.palette_addr,f.palette_bytes,pool_size)) return AGL_OUT_OF_BOUNDS;
    have_palette=f.palette_bytes==512UL;
    if(f.palette_bytes && !have_palette) return AGL_INVALID_ARGUMENT;
    p=pool+(size_t)f.list_addr;n=f.list_bytes;
    if(p[0]!=0x52 || p[1]!=0x44 || p[2]!=0x4c || p[3]!=1 || p[6] || p[7])
        return AGL_INVALID_ARGUMENT;
    count=rb_u16(p+4);
    if(count>cap) return AGL_INSUFFICIENT_STORAGE;
    if(have_palette) memcpy(palette->entries,pool+(size_t)f.palette_addr,512);
    off=AGL_RB_DL_HEADER;
    for(i=0;i<count;++i) {
        if(n-off<4) return AGL_OUT_OF_BOUNDS;
        kind=p[off];len=p[off+1];
        switch(kind) {
        case AGL_RB_DL_OBJECT:if(len!=AGL_RB_DL_OBJECT_BYTES) return AGL_INVALID_ARGUMENT;break;
        case AGL_RB_DL_SCALED:if(len!=AGL_RB_DL_SCALED_BYTES) return AGL_INVALID_ARGUMENT;break;
        case AGL_RB_DL_AFFINE:if(len!=AGL_RB_DL_AFFINE_BYTES) return AGL_INVALID_ARGUMENT;break;
        case AGL_RB_DL_LAYER:if(len!=AGL_RB_DL_LAYER_BYTES) return AGL_INVALID_ARGUMENT;break;
        default:return AGL_UNSUPPORTED_FORMAT;
        }
        if(len>n-off) return AGL_OUT_OF_BOUNDS;
        r=dl_record(rb,&f,p+(size_t)off,pool,pool_size,palette,have_palette,&slots[i],&entries[i]);
        if(r!=AGL_OK) return r;
        off+=len;
    }
    if(off!=n) return AGL_INVALID_ARGUMENT;
    return agl_scene_ex_init(scene,entries,count);
}

/* Pipeline stages carry all per-pixel state so stalls cannot lose tags,
   coordinates, palette selection, background or contributions. */
static void pipe_tap(AGLRBPipeSlot *s,size_t x,size_t y,unsigned long w)
{
    AGLRBTap *t=&s->taps[s->count++];
    t->x=x;t->y=y;t->weight=w;t->contributes=1;
}
static void pipe_object_tap(AGLRBPipeSlot *s,const AGLObject *o,
                            unsigned long x,unsigned long y,unsigned long w)
{
    pipe_tap(s,(size_t)o->sx+(size_t)x,(size_t)o->sy+(size_t)y,w);
}
static AGLResult pipe_geometry(AGLRBPipeSlot *s)
{
    const AGLSceneExEntry *e=s->job.entry;
    const AGLObject *o;
    const AGLBackgroundLayer *l;
    const AGLTileMap *map;
    const AGLTileset *t;
    long x,y,right,bottom,u,v;
    size_t mx,my,ow,oh;
    unsigned int tile,bank,i,j;
    unsigned long sx,sy,xs[2],ys[2],wx[2],wy[2],w;
    ScaleAxis ax,ay;
    AGLResult r;
    if(!e) return AGL_INVALID_ARGUMENT;
    if(s->job.background>0x7fffu) return AGL_INVALID_COLOR;
    if((unsigned long)s->job.x>(unsigned long)LONG_MAX ||
       (unsigned long)s->job.y>(unsigned long)LONG_MAX) return AGL_OUT_OF_BOUNDS;
    r=ex_check(e,1);if(r!=AGL_OK) return r;
    s->opacity=e->opacity;
    if(!e->opacity) return AGL_OK;
    x=(long)s->job.x;y=(long)s->job.y;
    if(e->layer) {
        l=e->layer;map=l->map;t=map->tileset;s->surface=t->atlas;
        s->key_enabled=l->key_enabled;s->key=l->key;
        r=view_axis((size_t)x,l->scroll_x,map->columns*t->tile_width,l->edge_x,&mx);
        if(r==AGL_NO_PIXEL) return AGL_OK;
        if(r!=AGL_OK) return r;
        r=view_axis((size_t)y,l->scroll_y,map->rows*t->tile_height,l->edge_y,&my);
        if(r==AGL_NO_PIXEL) return AGL_OK;
        if(r!=AGL_OK) return r;
        r=agl_tilemap_get(map,mx/t->tile_width,my/t->tile_height,&tile,&bank);
        if(r!=AGL_OK) return r;
        s->bank=bank;
        pipe_tap(s,(tile%t->columns)*t->tile_width+mx%t->tile_width,
                 (tile/t->columns)*t->tile_height+my%t->tile_height,65536UL);
        return AGL_OK;
    }
    o=ex_object(e);s->surface=o->source;s->key_enabled=o->key_enabled;s->key=o->key;
    s->bank=o->palette_bank==AGL_PALETTE_INHERIT?o->source->palette_bank:o->palette_bank;
    if(e->affine) {
        const AGLAffineObject *a=e->affine;
        r=affine_check(a,&right,&bottom);if(r!=AGL_OK) return r;
        if(x<a->x || y<a->y || x>right || y>bottom) return AGL_OK;
        if(!affine_coords(&a->map,dist(a->x,x),dist(a->y,y),&u,&v)) return AGL_OVERFLOW;
        if(u<0 || v<0) return AGL_OK;
        xs[0]=(unsigned long)u>>16;ys[0]=(unsigned long)v>>16;
        if(xs[0]>=o->width || ys[0]>=o->height) return AGL_OK;
        if(e->filter==AGL_FILTER_POINT) {
            pipe_object_tap(s,o,xs[0],ys[0],65536UL);return AGL_OK;
        }
        xs[1]=xs[0]+1<o->width?xs[0]+1:xs[0];ys[1]=ys[0]+1<o->height?ys[0]+1:ys[0];
        wx[1]=((unsigned long)u>>8)&255UL;wx[0]=256UL-wx[1];
        wy[1]=((unsigned long)v>>8)&255UL;wy[0]=256UL-wy[1];
        for(j=0;j<2;++j) for(i=0;i<2;++i) {
            w=wx[i]*wy[j];if(w) pipe_object_tap(s,o,xs[i],ys[j],w);
        }
    } else if(e->scaled) {
        const AGLScaledObject *a=e->scaled;
        r=scale_check(a,&right,&bottom);if(r!=AGL_OK) return r;
        if(x<a->x || y<a->y || x>right || y>bottom) return AGL_OK;
        oriented_size(a,&ow,&oh);
        scale_start(&ax,(unsigned long)ow,(unsigned long)a->width,dist(a->x,x));
        scale_start(&ay,(unsigned long)oh,(unsigned long)a->height,dist(a->y,y));
        oriented_xy(a,ax.q,ay.q,ow,oh,&sx,&sy);pipe_object_tap(s,o,sx,sy,65536UL);
    } else {
        r=end_coord(o->x,o->width,&right);if(r!=AGL_OK) return r;
        r=end_coord(o->y,o->height,&bottom);if(r!=AGL_OK) return r;
        if(x<o->x || y<o->y || x>right || y>bottom) return AGL_OK;
        pipe_object_tap(s,o,dist(o->x,x),dist(o->y,y),65536UL);
    }
    return AGL_OK;
}
static void pipe_fetch(AGLRBPipeSlot *s)
{
    unsigned int i;
    AGLRBTap *t;
    if(s->result!=AGL_OK) return;
    for(i=0;i<s->count;++i) {
        t=&s->taps[i];
        if(t->x>=s->surface->width || t->y>=s->surface->height) {s->result=AGL_OUT_OF_BOUNDS;return;}
        t->raw=blit_read(s->surface->pixels+t->y*s->surface->stride,t->x,s->surface->format);
    }
}
static void pipe_resolve(AGLRBPipeSlot *s)
{
    unsigned int i;
    AGLRBTap *t;
    if(s->result!=AGL_OK) return;
    for(i=0;i<s->count;++i) {
        t=&s->taps[i];
        if(s->key_enabled && t->raw==s->key) {t->contributes=0;continue;}
        if(s->surface->format==AGL_RGB555) t->color=t->raw;
        else if(!s->surface->palette) s->result=AGL_NO_PALETTE;
        else if(s->surface->format==AGL_INDEX4)
            s->result=agl_palette_get_banked(s->surface->palette,s->bank,t->raw,&t->color);
        else s->result=agl_palette_get(s->surface->palette,t->raw,&t->color);
        if(s->result!=AGL_OK) return;
    }
}
static void pipe_filter(AGLRBPipeSlot *s)
{
    unsigned int i,c;
    unsigned long w;
    if(s->result!=AGL_OK) return;
    filter_clear(&s->sum);
    for(i=0;i<s->count;++i) if(s->taps[i].contributes) {
        c=s->taps[i].color;w=s->taps[i].weight;
        s->sum.r+=((c>>10)&31u)*w;s->sum.g+=((c>>5)&31u)*w;s->sum.b+=(c&31u)*w;
        s->sum.coverage+=w;
    }
}
AGLResult agl_rb_pipeline_init(AGLRBPipeline *p)
{
    if(!p) return AGL_INVALID_ARGUMENT;
    memset(p,0,sizeof *p);return AGL_OK;
}
AGLResult agl_rb_pipeline_tick(AGLRBPipeline *p,const AGLRBPixelJob *input,
            int memory_ready,int output_ready,AGLRBPipeEvent *event)
{
    AGLRBPipeEvent e;
    AGLRBPipeSlot *s;
    unsigned int i;
    if(!p || !event || (memory_ready!=0 && memory_ready!=1) ||
       (output_ready!=0 && output_ready!=1)) return AGL_INVALID_ARGUMENT;
    memset(&e,0,sizeof e);
    s=&p->slots[4];
    if(s->valid) {
        e.output_valid=1;e.tag=s->job.tag;e.result=s->result;e.color=s->color;
        if(output_ready) {e.consumed=1;s->valid=0;}
    }
    for(i=4;i>0;--i) {
        if(p->slots[i].valid || !p->slots[i-1].valid ||
           (i==1 && !memory_ready && p->slots[0].count && p->slots[0].result==AGL_OK)) continue;
        p->slots[i]=p->slots[i-1];p->slots[i-1].valid=0;s=&p->slots[i];
        if(i==1) pipe_fetch(s);
        else if(i==2) pipe_resolve(s);
        else if(i==3) pipe_filter(s);
        else if(s->result==AGL_OK) s->color=ex_over(&s->sum,s->opacity,s->job.background);
    }
    if(input && !p->slots[0].valid) {
        s=&p->slots[0];memset(s,0,sizeof *s);s->job=*input;s->valid=1;
        s->result=pipe_geometry(s);e.accepted=1;
    }
    *event=e;return AGL_OK;
}

/* AGL-09D: one outstanding external transaction; cache hit can proceed
   alongside independent CPU/refresh service. Word tags, not data RAM. */
AGLResult agl_rb_mem_simulate(const AGLRBMemProfile *p,
          const AGLRBMemRequest *req,size_t count,AGLRBMemReport *report)
{
    unsigned long tags[AGL_RBM_CACHE_MAX],t,word,page=0,address=0,remaining=0;
    unsigned long cpu_old=0,refresh_old=0,latency,miss_word=0;
    unsigned int slot=0,miss_slot=0,base,ways,owner=0,last=2;
    int open=0,hit,waiting;
    size_t i;
    AGLRBMemReport r;
    if(!p || !report || (count && !req) ||
       (p->bus_bytes!=1 && p->bus_bytes!=2 && p->bus_bytes!=4) ||
       p->cache_words>AGL_RBM_CACHE_MAX || p->map_words>p->cache_words ||
       (p->map_words && p->map_words==p->cache_words) ||
       !p->page_bytes || p->page_bytes%p->bus_bytes ||
       !p->page_ticks || p->random_ticks<p->page_ticks ||
       !p->refresh_period || !p->refresh_ticks || p->refresh_ticks>=p->refresh_period ||
       !p->deadline_ticks || p->deadline_ticks>1000000UL ||
       p->cpu_period>1000000UL || p->refresh_period>1000000UL ||
       p->random_ticks>p->deadline_ticks || p->refresh_ticks>p->deadline_ticks ||
       p->cpu_base%p->bus_bytes || p->cpu_base>0xffffffffUL-256UL*p->bus_bytes ||
       count>1000000UL) return AGL_INVALID_ARGUMENT;
    for(i=0;i<count;++i)
        if(req[i].address>0xffffffffUL || req[i].kind>AGL_RBM_ART) return AGL_INVALID_ARGUMENT;
    memset(&r,0,sizeof r);
    {
        unsigned char valid[AGL_RBM_CACHE_MAX];
        memset(valid,0,sizeof valid);
        for(t=0;t<p->deadline_ticks;++t) {
            if(p->cpu_period && t%p->cpu_period==0) ++r.cpu_arrived;
            if(t%p->refresh_period==0) ++r.refresh_arrived;
            waiting=(r.gfx_done<(unsigned long)count && owner!=1);
            hit=0;word=0;slot=0;
            if(waiting) {
                word=req[r.gfx_done].address/p->bus_bytes;
                base=(p->map_words && req[r.gfx_done].kind==AGL_RBM_ART)?p->map_words:0;
                ways=p->map_words?(base?p->cache_words-base:p->map_words):p->cache_words;
                if(ways) {
                    slot=base+(unsigned int)(word%ways);
                    hit=valid[slot] && tags[slot]==word;
                }
                if(hit) {
                    ++r.gfx_done;++r.gfx_hits;waiting=0;
                    if(r.gfx_done==(unsigned long)count) r.gfx_finish=t+1;
                }
            }
            if(!remaining) {
                if(r.refresh_done<r.refresh_arrived) {
                    owner=3;remaining=p->refresh_ticks;open=0;
                } else if(r.cpu_done<r.cpu_arrived && (!waiting || last==1)) {
                    owner=2;last=2;
                    address=p->cpu_base+(r.cpu_done%256UL)*p->bus_bytes;
                    remaining=p->random_ticks;
                } else if(waiting) {
                    owner=1;last=1;miss_word=word;miss_slot=slot;
                    address=word*p->bus_bytes;
                    remaining=p->random_ticks;
                }
                /* Transaction timing/open-page state handled here, before service. */
                if(owner==1 || owner==2) {
                    unsigned long next_page=address/p->page_bytes;
                    if(open && next_page==page) remaining=p->page_ticks;
                    page=next_page;open=1;
                }
            }
            if(!remaining) {++r.idle_ticks;continue;}
            if(owner==1) ++r.gfx_bus_ticks;
            else if(owner==2) ++r.cpu_bus_ticks;
            else ++r.refresh_bus_ticks;
            --remaining;
            if(!remaining) {
                if(owner==1) {
                    if(p->cache_words) {valid[miss_slot]=1;tags[miss_slot]=miss_word;}
                    ++r.gfx_done;++r.gfx_misses;
                    if(r.gfx_done==(unsigned long)count) r.gfx_finish=t+1;
                } else if(owner==2) {
                    ++r.cpu_done;latency=t+1-cpu_old;
                    if(latency>r.cpu_max_latency) r.cpu_max_latency=latency;
                    cpu_old+=p->cpu_period;
                } else {
                    ++r.refresh_done;latency=t+1-refresh_old;
                    if(latency>r.refresh_max_latency) r.refresh_max_latency=latency;
                    refresh_old+=p->refresh_period;
                }
                owner=0;
            }
        }
    }
    if(r.cpu_arrived>r.cpu_done) r.cpu_pending_age=p->deadline_ticks-cpu_old;
    r.deadline_met=(r.gfx_done==(unsigned long)count);
    *report=r;return AGL_OK;
}
