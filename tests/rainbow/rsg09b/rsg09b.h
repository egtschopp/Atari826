#ifndef RSG09B_H
#define RSG09B_H
#include "rsg09a.h"
/* Same payload capacity. 0 direct, 1 XOR-fold direct, 2 two-way LRU.
 * In all cases full word-address tags. Warm state valid only for immutable
 * contents, unchanged cache geometry and policy; invalidate on changes. */
typedef struct {
    unsigned long tag[AGL_RBM_CACHE_MAX];
    unsigned char valid[AGL_RBM_CACHE_MAX],next[AGL_RBM_CACHE_MAX];
} RSG09Cache;
void rsg09b_reset(RSG09Cache *state);
AGLResult rsg09b_simulate(const AGLRBMemProfile *p,
    const AGLRBMemRequest *req,size_t count,const RSG09Policy *policy,
    unsigned int cache_mode,RSG09Cache *state,RSG09Report *report);
/* Equal-sized packed INDEX4 rows. group=1 object-major, group=count full
 * atlas, intermediate group row strips; final short group not padded.
 * Width positive even, height/count positive. Return byte offset. */
AGLResult rsg09b_offset(unsigned int count,unsigned int width,unsigned int height,
    unsigned int group,unsigned int object,unsigned int row,unsigned int x,
    unsigned long *offset);
#endif
