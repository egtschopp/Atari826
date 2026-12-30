#ifndef RSG09A_H
#define RSG09A_H
#include "atarigl.h"
typedef struct {
    unsigned long cpu_age; /* ticks; 0 selects original round robin */
    unsigned int cpu_run_limit; /* optional cap on opportunistic CPU drain; 0 unlimited */
} RSG09Policy;
typedef struct {
    AGLRBMemReport mem;
    unsigned long gfx_page, gfx_random, cpu_page, cpu_random;
} RSG09Report;
/* Coalesce adjacent same-kind same-word reads in ordered immutable trace.
 * In-place only; count is updated on success. No semantic/pixel data changes
 * are modeled. Does not coalesce across distinct words or request kinds. */
AGLResult rsg09_pack(AGLRBMemRequest *req,size_t *count,unsigned int bus_bytes);
AGLResult rsg09_simulate(const AGLRBMemProfile *profile,
    const AGLRBMemRequest *req,size_t count,const RSG09Policy *policy,
    RSG09Report *report);
#endif
