/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "atari826_machine.h"
#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include <string.h>

static bool number(const char *s,unsigned maximum,unsigned *out)
{
    if(!s||!*s)return false;
    unsigned value=0;
    for(;*s;s++){
        if(*s<'0'||*s>'9')return false;
        unsigned d=(unsigned)(*s-'0');
        if(d>maximum||value>(maximum-d)/10u)return false;
        value=value*10u+d;
    }
    *out=value;return true;
}
static uint8_t expand(unsigned n){return (uint8_t)((n<<3)|(n>>2));}
static uint8_t image[A826_RAM_WORDS*2u];
static uint8_t frame[A826_WIDTH*A826_HEIGHT*3u];

int main(int argc,char **argv)
{
    unsigned frames=0,phase=0;
    bool joystick=argc==5&&strcmp(argv[4],"--joystick")==0;
    if((argc!=3&&argc!=4&&!joystick)||!number(argv[2],3600,&frames)||!frames||
       (argc>=4&&!number(argv[3],142,&phase))){
        fprintf(stderr,"usage: atari826-headless RAM_IMAGE FRAME_COUNT [CPU_PHASE_NS [--joystick]] > scanout.rgb\n");
        return 2;
    }
    FILE *in=fopen(argv[1],"rb");
    if(!in){perror(argv[1]);return 2;}
    size_t n=fread(image,1,sizeof image,in);
    int extra=fgetc(in);
    bool valid=n==sizeof image&&extra==EOF&&!ferror(in);
    if(fclose(in)!=0)valid=false;
    if(!valid){fprintf(stderr,"RAM image must contain exactly 524288 little-endian bytes\n");return 2;}
    a826_machine *m=a826_machine_create(phase*A826_TIME_PER_NS);
    if(!m||!a826_machine_load(m,image,sizeof image)){a826_machine_destroy(m);return 2;}
    int rc=0;unsigned pixels=0,written=0,input_frame=0;
    /* One initial partial blank scanline, DRAM initialization and a
       conservative bound for requested full rasters. No wall clock. */
    uint64_t limit=(uint64_t)(frames+2u)*A826_LINE_TICKS*A826_VTOTAL*A826_MEM_PERIOD;
    while(m->video.frames<frames+1u){
        if(joystick&&m->video.frames>=1&&input_frame!=m->video.frames){
            int contact=getchar();
            if(contact==EOF||!a826_machine_joystick(m,(unsigned)contact)){
                fprintf(stderr,"missing or invalid joystick contact byte\n");rc=2;break;
            }
            input_frame=m->video.frames;
        }
        a826_observation o;
        if(a826_machine_step(m,&o)||m->clock.now>limit){
            fprintf(stderr,"machine fault or virtual deadline at %"PRIu64" time units, PC=%02x:%04x\n",
                m->clock.now,m->cpu.pbr,m->cpu.pc);rc=1;break;
        }
        if(!o.pixel.valid)continue;
        a826_pixel p=o.pixel;
        if(p.frame!=written+1||p.x!=pixels%A826_WIDTH||p.y!=pixels/A826_WIDTH){
            fprintf(stderr,"invalid scanout order\n");rc=1;break;
        }
        frame[pixels*3]=expand(p.rgb555>>10);
        frame[pixels*3+1]=expand((p.rgb555>>5)&31u);
        frame[pixels*3+2]=expand(p.rgb555&31u);
        if(++pixels==A826_WIDTH*A826_HEIGHT){
            if(fwrite(frame,1,sizeof frame,stdout)!=sizeof frame){perror("scanout");rc=1;break;}
            written++;pixels=0;
            if(joystick&&fflush(stdout)!=0){rc=1;break;}
        }
    }
    if(!rc&&(written!=frames||pixels||fflush(stdout)!=0)){fprintf(stderr,"incomplete scanout\n");rc=1;}
    if(!rc)fprintf(stderr,"frames=%u phase=%u ns time_units=%"PRIu64" IRQ=%"PRIu64"/%"PRIu64
          " underruns=%"PRIu64" max_cpu_phi2=%u\n",written,phase,m->clock.now,
          m->cpu.irq_entries,m->cpu.irq_returns,m->video.underruns,m->cpu.lifetime.max_cycles);
    a826_machine_destroy(m);
    return rc;
}
