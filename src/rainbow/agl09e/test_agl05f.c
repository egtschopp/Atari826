#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long frames, points, scanlines;
static unsigned int art(int which, long x, long y)
{
    unsigned int v=(unsigned int)((x+3*y)%7);
    if(which<2) return v;
    if(which==2) return v*31u;
    return v*4095u;
}

static unsigned int pal_color(unsigned int address,int which)
{
    return address*97u+(which==2?17u:0u);
}

/* Independent oracle enumerates objects in ordinary list order and
   selects a later contributor on equality. Art generated separately
   from production nibble decoding. */
static const AGLObject *oracle(const AGLObjectList *list,
    const AGLObject *all,long x,long y,unsigned int *raw,unsigned int *color)
{
    const AGLObject *winner=NULL,*o;
    unsigned int v,bank;
    int which, winwhich=0;
    size_t k;
    long sx,sy;
    *raw=0;
    *color=0x1234;
    for(k=0;k<list->count;++k) {
        o=list->objects[k];
        if(x<o->x || y<o->y || x>=o->x+(long)o->width ||
           y>=o->y+(long)o->height) continue;
        which=(int)(o-all);
        sx=o->sx+x-o->x;
        sy=o->sy+y-o->y;
        v=art(which,sx,sy);
        if(o->key_enabled && v==o->key) continue;
        if(winner==NULL || o->priority>=winner->priority) {
            winner=o; *raw=v; winwhich=which;
        }
    }
    if(winner!=NULL) {
        if(winwhich<2) {
            bank=winner->palette_bank;
            if(bank==AGL_PALETTE_INHERIT) bank=3;
            *color=pal_color(16u*bank+*raw,0);
        } else if(winwhich==2) *color=pal_color(*raw,2);
        else *color=*raw;
    }
    return winner;
}

static void matrix(void)
{
    unsigned char a[40],b[40],c[60],d[90],expected[90];
    unsigned char ac[40],bc[40],cc[60];
    AGLPalette p,q;
    AGLSurface s[3],dst;
    AGLContext ctx;
    AGLObject o[4];
    const AGLObject *refs[4],*winner;
    AGLObjectList list;
    AGLObjectPixel sample;
    AGLScanSpan work[4];
    AGLLineBuffers lines;
    unsigned char line_a[14],line_b[14],temp[14],saved[14];
    const unsigned char *current;
    size_t line_no;
    unsigned int i,j,priority,mask,raw,color;
    int shift,order,n,which;
    long x,y;
    memset(a,0xa5,sizeof a);memset(b,0x5a,sizeof b);memset(c,0xa5,sizeof c);
    assert(agl_surface_init(&s[0],6,4,AGL_INDEX4,5,a+1,38)==AGL_OK);
    assert(agl_surface_init(&s[1],6,4,AGL_INDEX8,8,b+1,38)==AGL_OK);
    assert(agl_surface_init(&s[2],6,4,AGL_RGB555,14,c+1,58)==AGL_OK);
    assert(agl_surface_init(&dst,5,5,AGL_RGB555,15,d+1,88)==AGL_OK);
    assert(agl_palette_init(&p)==AGL_OK && agl_palette_init(&q)==AGL_OK);
    for(i=0;i<256;++i) {
        assert(agl_palette_set(&p,i,pal_color(i,0))==AGL_OK);
        assert(agl_palette_set(&q,i,pal_color(i,2))==AGL_OK);
    }
    assert(agl_surface_set_palette(&s[0],&p,3)==AGL_OK);
    assert(agl_surface_set_palette(&s[1],&q,0)==AGL_OK);
    assert(agl_context_init(&ctx)==AGL_OK);
    for(which=0;which<3;++which) {
        assert(agl_set_target(&ctx,&s[which])==AGL_OK);
        for(y=0;y<4;++y) for(x=0;x<6;++x)
            assert(agl_put_pixel(&ctx,x,y,art(which==0?0:which+1,x,y))==AGL_OK);
    }
    for(y=0;y<4;++y) for(x=0;x<6;++x) s[2].pixels[y*14+x*2+1]|=0x80u;
    memcpy(ac,a,sizeof a);memcpy(bc,b,sizeof b);memcpy(cc,c,sizeof c);
    assert(agl_object_init(&o[0],&s[0],1,0,4,4)==AGL_OK);
    assert(agl_object_init(&o[1],&s[0],0,1,6,3)==AGL_OK);
    assert(agl_object_init(&o[2],&s[1],2,0,4,4)==AGL_OK);
    assert(agl_object_init(&o[3],&s[2],0,0,5,4)==AGL_OK);
    assert(agl_object_set_palette_bank(&o[1],15)==AGL_OK);
    for(shift=-3;shift<=3;++shift) {
      assert(agl_object_set_position(&o[0],shift,0)==AGL_OK);
      assert(agl_object_set_position(&o[1],1,shift)==AGL_OK);
      assert(agl_object_set_position(&o[2],-shift,1)==AGL_OK);
      assert(agl_object_set_position(&o[3],2,2-shift)==AGL_OK);
      for(priority=0;priority<16;++priority) {
        for(i=0;i<4;++i)
          assert(agl_object_set_priority(&o[i],(priority>>i)&1u)==AGL_OK);
        for(mask=0;mask<16;++mask) {
          for(i=0;i<4;++i)
            assert(agl_object_set_transparency(&o[i],(int)((mask>>i)&1u),0)==AGL_OK);
          for(order=0;order<8;++order) {
            for(n=0;n<4;++n) {
              j=(unsigned int)((order<4?n:3-n)+order)%4u;
              refs[n]=&o[j];
            }
            assert(agl_object_list_init(&list,refs,4)==AGL_OK);
            memset(d,0xa5,sizeof d);memcpy(expected,d,sizeof d);
            for(y=0;y<5;++y) for(x=0;x<5;++x) {
              winner=oracle(&list,o,x,y,&raw,&color);
              assert(agl_object_list_sample(&list,x,y,&sample)==AGL_OK);
              assert(sample.object==winner && sample.raw==raw);
              expected[1+y*15+x*2]=(unsigned char)(color&255u);
              expected[2+y*15+x*2]=(unsigned char)(color>>8);
              ++points;
            }
            assert(agl_compose(&list,&dst,0x1234)==AGL_OK);
            assert(memcmp(d,expected,sizeof d)==0);
            assert(memcmp(a,ac,sizeof a)==0 && memcmp(b,bc,sizeof b)==0 &&
                   memcmp(c,cc,sizeof c)==0);
            /* Compare every individual line and both alternating buffers
               with the independent oracle and full-frame result. */
            memset(line_a,0xa5,sizeof line_a);
            memset(line_b,0xa5,sizeof line_b);
            assert(agl_line_buffers_init(&lines,5,5,line_a+1,line_b+1,12)==AGL_OK);
            for(y=0;y<5;++y) {
                memset(temp,0x5a,sizeof temp);
                assert(agl_scanline_render(&list,5,5,(size_t)y,0x1234,
                       temp+1,12,work,4)==AGL_OK);
                assert(memcmp(temp+1,expected+1+y*15,10)==0);
                assert(temp[0]==0x5a && temp[11]==0x5a &&
                       temp[12]==0x5a && temp[13]==0x5a);
                if(y!=0) {
                    assert(agl_line_buffers_current(&lines,&current,&line_no)==AGL_OK);
                    assert(line_no==(size_t)y-1);
                    memcpy(saved,current,12);
                }
                assert(agl_line_buffers_prepare(&lines,&list,0x1234,work,4)==AGL_OK);
                if(y!=0) {
                    assert(agl_line_buffers_current(&lines,&current,&line_no)==AGL_OK);
                    assert(memcmp(saved,current,12)==0 && line_no==(size_t)y-1);
                }
                assert(agl_line_buffers_swap(&lines)==AGL_OK);
                assert(agl_line_buffers_current(&lines,&current,&line_no)==AGL_OK);
                assert(line_no==(size_t)y);
                assert(current==((y%2==0)?line_b+1:line_a+1));
                assert(memcmp(current,expected+1+y*15,10)==0);
                assert(current[10]==0xa5 && current[11]==0xa5);
                assert(line_a[0]==0xa5 && line_a[13]==0xa5 &&
                       line_b[0]==0xa5 && line_b[13]==0xa5);
                ++scanlines;
            }
            assert(agl_line_buffers_prepare(&lines,&list,0x1234,work,4)==AGL_END_OF_FRAME);
            ++frames;
          }
        }
      }
    }
}


static void boundaries(void)
{
    unsigned char art[4]={0,1,1,1},rgb[4]={0x34,0x12,0x78,0x56};
    unsigned char a[8],b[8],snapshot[8];
    AGLSurface src,front;
    AGLObject o,p;
    const AGLObject *refs[2];
    AGLObjectList list;
    AGLScanSpan work[2];
    AGLLineBuffers lines;
    const unsigned char *current=NULL;
    size_t y=99;

    memset(a,0xa5,sizeof a);memset(b,0xa5,sizeof b);
    memcpy(snapshot,a,sizeof a);
    assert(agl_surface_init(&src,2,2,AGL_INDEX8,0,art,4)==AGL_OK);
    assert(agl_surface_init(&front,2,1,AGL_RGB555,0,rgb,4)==AGL_OK);
    assert(agl_object_init(&o,&src,0,0,2,2)==AGL_OK);
    assert(agl_object_init(&p,&front,0,0,2,1)==AGL_OK);
    refs[0]=&o;refs[1]=&p;
    assert(agl_object_list_init(&list,refs,2)==AGL_OK);
    assert(agl_line_buffers_init(&lines,2,3,a,b,8)==AGL_OK);
    assert(agl_line_buffers_current(&lines,&current,&y)==AGL_NOT_READY);
    assert(current==NULL && y==99);
    assert(agl_line_buffers_swap(&lines)==AGL_NOT_READY);
    assert(agl_line_buffers_prepare(&lines,&list,0,work,1)==AGL_INSUFFICIENT_STORAGE);
    assert(memcmp(a,snapshot,8)==0 && memcmp(b,snapshot,8)==0);
    assert(agl_line_buffers_prepare(&lines,&list,0,work,2)==AGL_OK);
    assert(agl_line_buffers_prepare(&lines,&list,0,work,2)==AGL_BUSY);
    assert(agl_line_buffers_current(&lines,&current,&y)==AGL_NOT_READY);
    assert(agl_line_buffers_swap(&lines)==AGL_OK);
    assert(agl_line_buffers_current(&lines,&current,&y)==AGL_OK && current==b && y==0);
    assert(memcmp(b,rgb,4)==0);
    assert(agl_line_buffers_swap(&lines)==AGL_NOT_READY);
    assert(agl_line_buffers_prepare(&lines,&list,0,work,1)==AGL_NO_PALETTE);
    assert(!lines.ready && lines.next_y==1 && lines.front==1);
    assert(memcmp(a,snapshot,8)==0 && memcmp(b,rgb,4)==0);
    assert(agl_object_set_transparency(&o,1,1)==AGL_OK);
    assert(agl_line_buffers_prepare(&lines,&list,0x7fff,work,1)==AGL_OK);
    assert(agl_line_buffers_swap(&lines)==AGL_OK);
    assert(agl_line_buffers_current(&lines,&current,&y)==AGL_OK && current==a && y==1);
    assert(a[0]==255 && a[1]==127 && a[2]==255 && a[3]==127);
    /* No active objects on line 2: no scratch required. */
    assert(agl_line_buffers_prepare(&lines,&list,0x1234,NULL,0)==AGL_OK);
    assert(agl_line_buffers_swap(&lines)==AGL_OK);
    assert(agl_line_buffers_current(&lines,&current,&y)==AGL_OK && current==b && y==2);
    assert(b[0]==0x34 && b[1]==0x12 && b[2]==0x34 && b[3]==0x12);
    assert(agl_line_buffers_prepare(&lines,&list,0,work,2)==AGL_END_OF_FRAME);
    memcpy(snapshot,b,8);
    assert(agl_scanline_render(&list,2,3,3,0,b,8,work,2)==AGL_OUT_OF_BOUNDS);
    assert(agl_scanline_render(&list,2,3,0,0,b,3,work,2)==AGL_INSUFFICIENT_STORAGE);
    assert(agl_scanline_render(&list,0,3,0,0,b,8,work,2)==AGL_INVALID_ARGUMENT);
    assert(agl_scanline_render(&list,2,3,0,0x8000u,b,8,work,2)==AGL_INVALID_COLOR);
    assert(agl_scanline_render(&list,2,3,0,0,b,8,NULL,2)==AGL_INVALID_ARGUMENT);
    assert(agl_scanline_render(&list,2,3,0,0,rgb,4,work,2)==AGL_INVALID_ARGUMENT);
    assert(agl_scanline_render(NULL,2,3,0,0,b,8,work,2)==AGL_INVALID_ARGUMENT);
    assert(agl_scanline_render(&list,2,3,0,0,NULL,8,work,2)==AGL_INVALID_ARGUMENT);
    assert(memcmp(snapshot,b,8)==0);
    assert(agl_line_buffers_init(&lines,2,3,a,a,8)==AGL_INVALID_ARGUMENT);
    assert(agl_line_buffers_init(&lines,2,3,a,b,3)==AGL_INSUFFICIENT_STORAGE);
    assert(lines.next_y==3 && lines.front==1);
    assert(agl_line_buffers_init(&lines,2,3,a,b,8)==AGL_OK);
    assert(lines.next_y==0 && lines.ready==0);
    assert(agl_object_list_init(&list,NULL,0)==AGL_OK);
    assert(agl_line_buffers_prepare(&lines,&list,0,NULL,0)==AGL_OK);
    assert(agl_line_buffers_swap(&lines)==AGL_OK);
    assert(agl_line_buffers_current(&lines,&current,&y)==AGL_OK && y==0);
    assert(current[0]==0 && current[1]==0);
}

int main(void)
{
    matrix();boundaries();
    printf("AGL-05F: %lu frames, %lu lines, %lu reference points passed; buffer/errors passed.\n",
           frames,scanlines,points);
    return 0;
}
