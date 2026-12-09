/* Infer cache geometry and policy using only the public probe API. */
#include "solver.h"

/* Each candidate victim is tested in a fresh experiment: a miss must
 * not change the cache state used to test the other candidates. */
static int survives(int count, uint32_t stride, int target)
{
    cache_flush();
    for (int i=0; i<count; ++i) cache_load((uint32_t)i*stride);
    return cache_load((uint32_t)target*stride);
}

void solve(void)
{
    int b=0, s=0, E=1, policy=POLICY_LRU, wa;
    uint32_t stride;
    cache_flush();
    cache_load(0);
    while (b<31 && cache_load(1u<<b)) ++b;
    /* 2^(b+9) maps to one set for every permitted geometry. */
    stride=1u<<(b+9);
    /* Repeat independent experiments because random replacement can
     * leave the particular target resident even in an overfull set. */
    for (E=1; E<=16; ++E) {
        int lost=0;
        for (int repeat=0; repeat<24 && !lost; ++repeat)
        for (int t=0; t<=E; ++t)
            if (!survives(E+1,stride,t)) lost=1;
        if (lost) break;
    }
    /* The first power-of-two block stride causing contention is 2^s. */
    for (s=0; s<=9; ++s) {
        int lost=0;
        for (int repeat=0; repeat<24 && !lost; ++repeat)
        for (int t=0; t<=E; ++t)
            if (!survives(E+1,1u<<(b+s),t)) lost=1;
        if (lost) break;
    }
    stride=1u<<(b+s);
    cache_flush();
    cache_store(0);
    wa=cache_load(0);
    if (E>1) {
        int lru=1, fifo=1;
        /* LRU evicts line 1 after refreshing 0; FIFO evicts line 0.
         * Vary the block addresses to reject random policies. */
        for (int r=0; r<32; ++r) {
            for (int t=0; t<E; ++t) {
                int hit;
                cache_flush();
                for (int k=0; k<E; ++k)
                    cache_load((uint32_t)(k+r)*stride);
                cache_load((uint32_t)r*stride);
                cache_load((uint32_t)(r+E)*stride);
                hit=cache_load((uint32_t)(r+t)*stride);
                if (hit != (t!=1)) lru=0;
                if (hit != (t!=0)) fifo=0;
            }
        }
        policy=lru ? POLICY_LRU : fifo ? POLICY_FIFO : POLICY_RANDOM;
    }
    report(b,s,E,policy,wa);
}
