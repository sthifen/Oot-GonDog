#include "o2n/rawtable.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static uint64_t find(const O2nRawEnt *e, uint32_t n, uint64_t a)
{
    for (uint32_t i = 0; i < n; i++)
        if (a >= e[i].lo && a < e[i].hi) return e[i].gpu + (a - e[i].lo);
    return 0;
}
int main(void)
{
    enum { N = 3000 };
    static O2nRawEnt a[2 * N], b[2 * N];
    uint32_t n = 0, cpu, lost;
    srand(7);
    uint64_t g = 0x1000000;
    /* CPU addresses below the GPU ones, blocks in another order, gaps in both */
    for (uint32_t i = 0; i < N; i++) {
        uint64_t sz = 0x1000u * (1 + rand() % 4);
        a[N + i] = (O2nRawEnt){g, g + sz, g, i > N / 2};
        g += sz + (rand() % 3 ? 0 : 0x1000);
    }
    uint64_t c = 0x1000;
    for (uint32_t i = 0; i < N; i++) {
        const O2nRawEnt *t = &a[N + (i * 7) % N];
        a[i] = (O2nRawEnt){c, c + (t->hi - t->lo), t->gpu, t->win};
        c += t->hi - t->lo;
        assert(c < 0x1000000 * 16ull);
    }
    /* keep the two groups apart */
    for (uint32_t i = N; i < 2 * N; i++) { a[i].lo += 1ull << 36; a[i].hi += 1ull << 36; a[i].gpu += 1ull << 36; }
    for (uint32_t i = 0; i < N; i++) a[i].gpu += 1ull << 36;
    n = 2 * N;
    for (uint32_t i = 0; i < n; i++) b[i] = a[i];
    uint32_t m = o2n_raw_fit(b, n, n, &cpu, &lost);
    assert(m < n && !cpu && !lost);
    for (uint32_t i = 0; i < n; i++) {
        assert(find(b, m, a[i].lo) == a[i].gpu);
        assert(find(b, m, a[i].hi - 1) == a[i].gpu + (a[i].hi - 1 - a[i].lo));
        assert(i == 0 || a[i - 1].hi == a[i].lo || !find(b, m, a[i - 1].hi));
    }
    for (uint32_t i = 1; i < m; i++) assert(b[i].lo >= b[i - 1].hi);
    /* not enough rows: the GPU addresses all stay */
    for (uint32_t i = 0; i < n; i++) b[i] = a[i];
    m = o2n_raw_fit(b, n, N, &cpu, &lost);
    assert(m <= N && cpu && !lost);
    for (uint32_t i = N; i < n; i++) assert(find(b, m, a[i].lo) == a[i].gpu);
    /* nor for those: never more than max */
    for (uint32_t i = 0; i < n; i++) b[i] = a[i];
    m = o2n_raw_fit(b, n, 100, &cpu, &lost);
    assert(m == 100 && lost);
    assert(o2n_raw_fit(b, 0, 10, &cpu, &lost) == 0);
    puts("ok");
    return 0;
}
