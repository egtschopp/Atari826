#ifndef TRACE_H
#define TRACE_H
/* File: group (no spaces), count, width, request count, background
 * prefix, map partition words, CPU period, clear-cache, prefetch flag.
 * Then word address (decimal) and kind for each packed request. */
static void write_trace(const char *name,unsigned int count,unsigned int width,
    const AGLRBMemRequest *q,size_t words,size_t bg_words,unsigned int map,
    unsigned int cpu,unsigned int clear,unsigned int pre)
{
    size_t i;
    assert(words<=4096 && bg_words<=words);
    printf("%s %u %u %lu %lu %u %u %u %u\n",name,count,width,(unsigned long)words,(unsigned long)bg_words,map,cpu,clear,pre);
    for(i=0;i<words;i++)printf("%lu %u\n",q[i].address/2,q[i].kind);
}
#endif
