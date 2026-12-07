#include "solver.h"

static int gb = 0;   /* 块偏移位数 */

static int probe_block(uint32_t idx)
{
    return cache_load(idx << gb);
}

/* m 个同组块能否共存 */
static int coexist(uint32_t stride, int m, int trials)
{
    int t, i;

    for (t = 0; t < trials; t++) {
        cache_flush();
        for (i = 0; i < m; i++)
            probe_block((uint32_t)i * stride);
        if (!probe_block(0))
            return 0;
    }
    return 1;
}

void solve(void)
{
    static const int allowed[9] = {1, 2, 3, 4, 5, 6, 8, 12, 16};
    int b = 0, sc, ei, best = 18, bs = 0, bE = 0, legal = 0;
    int policy = POLICY_LRU, wa;

    /* ---- 1. 块大小 ---- */
    cache_flush();
    cache_load(0);
    while (b < 31 && cache_load(1u << b))
        b++;
    gb = b;

    /* ---- 2. 组数 2^s 与相联度 E ---- */
    for (sc = 1; sc <= 9; sc++) {
        uint32_t stride = 1u << sc;
        int m;

        for (m = 1; m <= 17; m++)
            if (!coexist(stride, m, 24))
                break;
        m--;

        if (m < best) {
            best = m;
            bs = sc;
            bE = m;
        }
    }

    for (ei = 0; ei < 9; ei++)
        if (allowed[ei] == bE)
            legal = 1;
    if (!legal) {
        bs = 1;
        bE = 1;
    }

    /* ---- 3. 替换策略 ---- */
    if (bE > 1) {
        uint32_t stride = 1u << bs;
        int lru_like = 1, fifo_like = 1;
        int t, i, p0, p1;

        for (t = 0; t < 60 && (lru_like || fifo_like); t++) {
            /* 填满一组 → 访问第 0 块 → 再调入一个新块 → 看谁被换掉 */
            cache_flush();
            for (i = 0; i < bE; i++)
                probe_block((uint32_t)i * stride);
            probe_block(0);
            probe_block((uint32_t)bE * stride);
            p0 = probe_block(0);

            cache_flush();
            for (i = 0; i < bE; i++)
                probe_block((uint32_t)i * stride);
            probe_block(0);
            probe_block((uint32_t)bE * stride);
            p1 = probe_block(stride);

            if (!p0 || p1)
                lru_like = 0;
            if (p0 || !p1)
                fifo_like = 0;
        }

        if (lru_like)
            policy = POLICY_LRU;
        else if (fifo_like)
            policy = POLICY_FIFO;
        else
            policy = POLICY_RANDOM;
    }

    /* ---- 4. 写分配 ---- */
    cache_flush();
    cache_store(0);
    wa = cache_load(0) ? 1 : 0;

    report(b, bs, bE, policy, wa);
}