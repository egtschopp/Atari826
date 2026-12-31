#ifndef RTL_TIMING_H
#define RTL_TIMING_H
#include "rsg09b.h"
/* Read-only scanline service model. modes 0/1/2 follow RTL handoff.
 * lookahead permits graphics-next miss ready before the prior read completes;
 * this is a synthetic scheduling hypothesis, not qualified graphics hardware. */
typedef struct {
    RSG09Report report;
    unsigned long chain, gfx_chain, cpu_chain, idle_handoff, page_timeout, refresh_overrun;
} TimingReport;
AGLResult timing_sim(const AGLRBMemProfile *p,const AGLRBMemRequest *req,size_t n,
    const RSG09Policy *policy,unsigned int cache_mode,RSG09Cache *cache,
    unsigned int mode,int lookahead,TimingReport *out);
#endif
