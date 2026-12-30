#include "atarigl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const unsigned long bits[3]={AGL_CAP_BITMAP,AGL_CAP_BLIT,AGL_CAP_OBJECTS};
static const AGLFormat formats[3]={AGL_INDEX4,AGL_INDEX8,AGL_RGB555};

static AGLCapDeviceInfo driver_info(void)
{
    AGLCapDeviceInfo info;
    memset(&info,0,sizeof info);
    info.major=AGL_CAP_VERSION_MAJOR;info.minor=AGL_CAP_VERSION_MINOR;
    info.evidence=AGL_CAP_DRIVER;info.memory=AGL_CAP_MEMORY_SHARED;
    return info;
}
static AGLCapMode mode_init(unsigned long id)
{
    AGLCapMode m;
    memset(&m,0,sizeof m);
    m.id=id;m.width=320;m.height=240;m.refresh_millihz=60000UL;
    m.scanout_format=AGL_RGB555;
    return m;
}
static void set_path(AGLCapPath *p,unsigned int code)
{
    unsigned int i,digit;
    memset(p,0,sizeof *p);
    for(i=0;i<3;++i) {
        digit=code%3;code/=3;
        if(digit) p->known|=bits[i];
        if(digit==2) p->supported|=bits[i];
    }
}
static AGLCapStatus oracle(unsigned int code,unsigned int mode,unsigned int mask)
{
    unsigned int i,digit,unknown=mode==0;
    if(mode==1) return AGL_CAP_UNAVAILABLE;
    for(i=0;i<3;++i) {
        digit=code%3;code/=3;
        if(!(mask&(1u<<i))) continue;
        if(digit==1) return AGL_CAP_UNAVAILABLE;
        if(digit==0) unknown=1;
    }
    return unknown?AGL_CAP_UNKNOWN:AGL_CAP_AVAILABLE;
}
static void matrix(void)
{
    AGLCapDeviceInfo info=driver_info();
    AGLCapDevice d;
    AGLCapMode m=mode_init(7);
    AGLCapAnswer a;
    unsigned int na,sa,nc,sc,mask,i,pol,j;
    unsigned long flags,n=0;
    AGLCapStatus nr,sr;
    AGLCapDecision decision;
    for(j=0;j<3;++j) for(na=0;na<3;++na) for(sa=0;sa<3;++sa)
    for(nc=0;nc<27;++nc) for(sc=0;sc<27;++sc) {
        m.native_mode=(AGLCapStatus)na;m.software_mode=(AGLCapStatus)sa;
        set_path(&m.sources[j].native,nc);set_path(&m.sources[j].software,sc);
        if((na==1 && m.sources[j].native.supported) ||
           (sa==1 && m.sources[j].software.supported)) continue;
        assert(agl_caps_init(&d,&info,&m,1)==AGL_OK);
        for(mask=1;mask<8;++mask) {
            flags=0;for(i=0;i<3;++i) if(mask&(1u<<i)) flags|=bits[i];
            nr=oracle(nc,na,mask);sr=oracle(sc,sa,mask);
            for(pol=0;pol<2;++pol) {
                if(nr==AGL_CAP_AVAILABLE) decision=AGL_CAP_USE_NATIVE;
                else if(pol && sr==AGL_CAP_AVAILABLE) decision=AGL_CAP_USE_SOFTWARE;
                else if(nr==AGL_CAP_UNKNOWN || (pol && sr==AGL_CAP_UNKNOWN))
                    decision=AGL_CAP_NO_DECISION;
                else decision=AGL_CAP_REJECTED;
                assert(agl_caps_query(&d,7,formats[j],flags,(AGLCapPolicy)pol,&a)==AGL_OK);
                assert(a.native==nr && a.software==sr && a.decision==decision);
                ++n;
            }
        }
        memset(&m.sources[j],0,sizeof m.sources[j]);
    }
    printf("AGL-09A: %lu independent mode/feature/policy route comparisons\n",n);
}
static void reference(void)
{
    AGLCapDevice d;
    AGLCapMode m,copy;
    AGLCapAnswer a;
    AGLCapLimit l;
    unsigned int i;
    unsigned long bit;
    assert(agl_caps_reference_init(&d,&m)==AGL_OK);
    assert(d.count==1 && d.info.evidence==AGL_CAP_REFERENCE);
    assert(d.info.memory==AGL_CAP_MEMORY_VIRTUAL && !d.info.graphics_pool_bytes.known);
    assert(agl_caps_mode_at(&d,0,&copy)==AGL_OK && copy.width==320 && copy.height==240);
    assert(copy.scanout_format==AGL_RGB555 && copy.refresh_millihz==0 && copy.flags==AGL_CAP_MODE_VIRTUAL);
    for(i=0;i<3;++i) for(bit=1;bit<=AGL_CAP_PAGE_FLIP;bit<<=1) {
        int absent=bit==AGL_CAP_PAGE_FLIP || (i!=0 && bit==AGL_CAP_BANKS) ||
            (i==2 && bit==AGL_CAP_PALETTE);
        assert(agl_caps_query(&d,1,formats[i],bit,AGL_CAP_NATIVE_ONLY,&a)==AGL_OK);
        assert(a.native==AGL_CAP_UNAVAILABLE && a.decision==AGL_CAP_REJECTED);
        assert(agl_caps_query(&d,1,formats[i],bit,AGL_CAP_ALLOW_SOFTWARE,&a)==AGL_OK);
        assert(a.software==(absent?AGL_CAP_UNAVAILABLE:AGL_CAP_AVAILABLE));
        assert(a.decision==(absent?AGL_CAP_REJECTED:AGL_CAP_USE_SOFTWARE));
    }
    assert(agl_caps_limit(&d,1,AGL_INDEX4,AGL_CAP_SOFTWARE_PATH,AGL_CAP_LIMIT_PALETTE_BANKS,&l)==AGL_OK);
    assert(l.known && l.value==16);
    assert(agl_caps_limit(&d,1,AGL_INDEX8,AGL_CAP_SOFTWARE_PATH,AGL_CAP_LIMIT_PALETTE_BANKS,&l)==AGL_OK);
    assert(l.known && l.value==0);
    assert(agl_caps_limit(&d,1,AGL_RGB555,AGL_CAP_SOFTWARE_PATH,AGL_CAP_LIMIT_AFFINE_EXTENT,&l)==AGL_OK);
    assert(l.known && l.value==32768UL);
    assert(agl_caps_limit(&d,1,AGL_INDEX4,AGL_CAP_SOFTWARE_PATH,AGL_CAP_LIMIT_ACTIVE_OBJECTS,&l)==AGL_OK);
    assert(!l.known && !l.value);
    assert(agl_caps_limit(&d,1,AGL_INDEX4,AGL_CAP_NATIVE_PATH,AGL_CAP_LIMIT_FETCH_NS,&l)==AGL_OK && !l.known);
}
static void example_and_errors(void)
{
    AGLCapDeviceInfo info=driver_info(),badinfo;
    AGLCapDevice d;
    AGLCapMode modes[2],copy,bad;
    AGLCapAnswer a;
    AGLCapLimit l;
    AGLCapPath *p;
    unsigned long required=AGL_CAP_AFFINE|AGL_CAP_BILINEAR;
    modes[0]=mode_init(10);modes[1]=mode_init(20);
    modes[1].width=640;modes[1].height=480;modes[1].scanout_format=AGL_INDEX4;
    modes[0].native_mode=modes[0].software_mode=AGL_CAP_AVAILABLE;
    modes[1].native_mode=AGL_CAP_AVAILABLE;modes[1].software_mode=AGL_CAP_UNKNOWN;
    info.graphics_pool_bytes.known=1;info.graphics_pool_bytes.value=262144UL;
    p=&modes[0].sources[0].native;p->known=required;p->supported=required;
    p->limits[AGL_CAP_LIMIT_ACTIVE_OBJECTS].known=1;p->limits[AGL_CAP_LIMIT_ACTIVE_OBJECTS].value=16;
    p=&modes[0].sources[1].native;p->known=required;p->supported=AGL_CAP_AFFINE;
    p=&modes[0].sources[1].software;p->known=required;p->supported=required;
    p=&modes[1].sources[0].native;p->known=required;p->supported=0;
    assert(agl_caps_init(&d,&info,modes,2)==AGL_OK);
    assert(agl_caps_mode_get(&d,20,&copy)==AGL_OK && copy.width==640);
    assert(agl_caps_query(&d,10,AGL_INDEX4,required,AGL_CAP_ALLOW_SOFTWARE,&a)==AGL_OK && a.decision==AGL_CAP_USE_NATIVE);
    assert(agl_caps_query(&d,10,AGL_INDEX8,required,AGL_CAP_ALLOW_SOFTWARE,&a)==AGL_OK && a.decision==AGL_CAP_USE_SOFTWARE);
    assert(agl_caps_query(&d,10,AGL_INDEX8,required,AGL_CAP_NATIVE_ONLY,&a)==AGL_OK && a.decision==AGL_CAP_REJECTED);
    assert(agl_caps_query(&d,20,AGL_INDEX4,required,AGL_CAP_ALLOW_SOFTWARE,&a)==AGL_OK && a.decision==AGL_CAP_NO_DECISION);
    /* Do not combine independent partial paths. */
    p=&modes[0].sources[2].native;p->known=AGL_CAP_BITMAP|AGL_CAP_BLIT;p->supported=AGL_CAP_BITMAP;
    p=&modes[0].sources[2].software;p->known=AGL_CAP_BITMAP|AGL_CAP_BLIT;p->supported=AGL_CAP_BLIT;
    assert(agl_caps_init(&d,&info,modes,2)==AGL_OK);
    assert(agl_caps_query(&d,10,AGL_RGB555,AGL_CAP_BITMAP|AGL_CAP_BLIT,AGL_CAP_ALLOW_SOFTWARE,&a)==AGL_OK);
    assert(a.native==AGL_CAP_UNAVAILABLE && a.software==AGL_CAP_UNAVAILABLE && a.decision==AGL_CAP_REJECTED);
    assert(agl_caps_limit(&d,10,AGL_INDEX4,AGL_CAP_NATIVE_PATH,AGL_CAP_LIMIT_ACTIVE_OBJECTS,&l)==AGL_OK && l.known && l.value==16);
    assert(agl_caps_limit(&d,20,AGL_INDEX4,AGL_CAP_NATIVE_PATH,AGL_CAP_LIMIT_ACTIVE_OBJECTS,&l)==AGL_OK && !l.known);
    a.decision=AGL_CAP_USE_NATIVE;
    assert(agl_caps_query(&d,10,AGL_INDEX4,0,AGL_CAP_NATIVE_ONLY,&a)==AGL_INVALID_ARGUMENT && a.decision==AGL_CAP_USE_NATIVE);
    assert(agl_caps_query(&d,10,AGL_INDEX4,0x8000UL,AGL_CAP_NATIVE_ONLY,&a)==AGL_INVALID_ARGUMENT);
    assert(agl_caps_query(&d,10,(AGLFormat)1,required,AGL_CAP_NATIVE_ONLY,&a)==AGL_UNSUPPORTED_FORMAT);
    assert(agl_caps_query(&d,99,AGL_INDEX4,required,AGL_CAP_NATIVE_ONLY,&a)==AGL_OUT_OF_BOUNDS);
    assert(agl_caps_query(&d,10,AGL_INDEX4,required,(AGLCapPolicy)99,&a)==AGL_INVALID_ARGUMENT);
    assert(agl_caps_mode_at(&d,2,&copy)==AGL_OUT_OF_BOUNDS && copy.width==640);
    assert(agl_caps_mode_get(&d,0,&copy)==AGL_INVALID_ARGUMENT);
    assert(agl_caps_limit(&d,10,AGL_INDEX4,AGL_CAP_NATIVE_PATH,AGL_CAP_LIMIT_COUNT,&l)==AGL_INVALID_ARGUMENT && !l.known);
    badinfo=info;badinfo.major=2;
    assert(agl_caps_init(&d,&badinfo,modes,2)==AGL_INVALID_ARGUMENT && d.count==2);
    badinfo=info;badinfo.graphics_pool_bytes.known=0;
    assert(agl_caps_init(&d,&badinfo,modes,2)==AGL_INVALID_ARGUMENT);
    bad=modes[0];bad.sources[0].native.known=0;
    assert(agl_caps_init(&d,&info,&bad,1)==AGL_INVALID_ARGUMENT);
    bad=modes[0];bad.sources[0].native.supported=AGL_CAP_BILINEAR;
    assert(agl_caps_init(&d,&info,&bad,1)==AGL_INVALID_ARGUMENT);
    bad=modes[0];bad.flags=AGL_CAP_MODE_PLANNED;
    assert(agl_caps_init(&d,&info,&bad,1)==AGL_INVALID_ARGUMENT);
    bad=modes[0];bad.sources[2].native.supported=AGL_CAP_BANKS;bad.sources[2].native.known=AGL_CAP_BANKS;
    assert(agl_caps_init(&d,&info,&bad,1)==AGL_INVALID_ARGUMENT);
    modes[1].id=10;
    assert(agl_caps_init(&d,&info,modes,2)==AGL_INVALID_ARGUMENT && d.count==2);
}
static void planning(void)
{
    AGLCapDeviceInfo info=driver_info();
    AGLCapDevice d;
    AGLCapMode m=mode_init(91);
    AGLCapAnswer a;
    AGLCapLimit l;
    info.evidence=AGL_CAP_PLANNING;info.memory=AGL_CAP_MEMORY_UNKNOWN;
    m.flags=AGL_CAP_MODE_PLANNED;
    assert(agl_caps_init(&d,&info,&m,1)==AGL_OK);
    assert(agl_caps_query(&d,91,AGL_INDEX4,AGL_CAP_BILINEAR,AGL_CAP_ALLOW_SOFTWARE,&a)==AGL_OK);
    assert(a.native==AGL_CAP_UNKNOWN && a.software==AGL_CAP_UNKNOWN && a.decision==AGL_CAP_NO_DECISION);
    assert(agl_caps_limit(&d,91,AGL_INDEX4,AGL_CAP_NATIVE_PATH,AGL_CAP_LIMIT_ACTIVE_OBJECTS,&l)==AGL_OK && !l.known);
    m.native_mode=AGL_CAP_AVAILABLE;
    assert(agl_caps_init(&d,&info,&m,1)==AGL_INVALID_ARGUMENT);
    m.native_mode=AGL_CAP_UNKNOWN;
    m.sources[0].native.known=m.sources[0].native.supported=AGL_CAP_BITMAP;
    assert(agl_caps_init(&d,&info,&m,1)==AGL_INVALID_ARGUMENT);
    m.sources[0].native.known=m.sources[0].native.supported=0;
    m.sources[0].native.limits[0].known=1;
    assert(agl_caps_init(&d,&info,&m,1)==AGL_INVALID_ARGUMENT);
}
int main(void)
{
    matrix();reference();example_and_errors();planning();
    puts("AGL-09A: reference, planning, mode/format separation, validation and limit tests passed");
    return 0;
}
