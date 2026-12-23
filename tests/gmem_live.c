/* The pieces kept from build to build (o2n_gmem_live_*) make the ranges a
   whole build makes, whatever comes and goes; with a time for each. */
#include "o2n/gmem.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define SLOTS 4400u
#define PER 6u
#define CAP (O2N_GMEM_MAX_ENTRIES - 1)

typedef struct {
    uint32_t n;
    O2nGmemRange r[PER];
    uint8_t cpu[PER];
} Pool;
static Pool g_pool[SLOTS + 1];
static uint64_t g_dirty[SLOTS / 64 + 1];
static uint32_t g_seed = 7;

static uint32_t rnd(uint32_t n)
{
    g_seed = g_seed * 1664525u + 1013904223u;
    return (g_seed >> 8) % n;
}

/* spread: how far apart starts are; a small one makes pieces overlap. */
static void pool_make(uint32_t s, uint64_t spread, uint32_t most)
{
    Pool *p = &g_pool[s];
    p->n = 0;
    for (uint32_t k = rnd(most + 1); k--;) {
        const uint64_t start = 0x500000000ull + (uint64_t)rnd((uint32_t)spread) * 0x1000;
        const uint64_t size = (1 + rnd(64)) * 0x1000ull;
        const uint8_t cpu = (uint8_t)rnd(2);
        p->cpu[p->n] = cpu;
        p->r[p->n++] = (O2nGmemRange){start, start + size, cpu ? start + 0x9000000000ull : start};
    }
}

static void mark(uint32_t s)
{
    g_dirty[s / 64] |= 1ull << (s % 64);
}

static uint32_t gather(O2nGmemPiece *add)
{
    uint32_t n = 0;
    for (uint32_t s = 1; s <= SLOTS; s++) {
        if (g_dirty[s / 64] >> (s % 64) & 1) {
            for (uint32_t i = 0; i < g_pool[s].n; i++) {
                const O2nGmemRange *r = &g_pool[s].r[i];
                add[n++] = (O2nGmemPiece){r->start, r->end, r->host,
                                          (uint64_t)s << 32 | i << 1 | g_pool[s].cpu[i]};
            }
        }
    }
    return n;
}

static void whole(O2nGmemList *l, bool no_cpu)
{
    l->n = 0;
    for (uint32_t s = 1; s <= SLOTS; s++) {
        for (uint32_t i = 0; i < g_pool[s].n; i++) {
            const O2nGmemRange *r = &g_pool[s].r[i];
            if (!(no_cpu && g_pool[s].cpu[i])) {
                assert(o2n_gmem_list_add(l, r->start, r->end - r->start, r->host));
            }
        }
    }
}

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static void run(uint64_t spread, uint32_t most, uint32_t rounds, bool timed)
{
    static O2nGmemPiece add[SLOTS * PER];
    O2nGmemRange *ra = calloc(CAP, sizeof(*ra)), *rb = calloc(CAP, sizeof(*rb));
    O2nGmemLive live = {0};
    O2nGmemList list = {0};
    double t_live = 0, t_whole = 0;
    for (uint32_t s = 1; s <= SLOTS; s++) {
        pool_make(s, spread, most);
        mark(s);
    }
    for (uint32_t k = 0; k < rounds; k++) {
        const uint32_t n = gather(add);
        bool changed;
        const double t0 = now();
        assert(o2n_gmem_live_update(&live, g_dirty, add, n, &changed));
        const double t_up = now() - t0;
        for (int no_cpu = 0; no_cpu < 2; no_cpu++) {
            O2nGmemMap a = {ra, 0, CAP}, b = {rb, 0, CAP};
            uint32_t na = 0, nb = 0;
            const double t1 = now();
            const bool oa = o2n_gmem_live_build(&a, &live, no_cpu, &na);
            const double t2 = now();
            whole(&list, no_cpu);
            void *scratch = malloc(o2n_gmem_build_scratch(list.n) + 1);
            const bool ob = o2n_gmem_build(&b, &list, scratch, &nb);
            const double t3 = now();
            free(scratch);
            assert(oa == ob && na == nb && a.count == b.count);
            assert(!memcmp(ra, rb, a.count * sizeof(*ra)));
            if (k && !no_cpu) {
                t_live += t_up + (t2 - t1);
                t_whole += t3 - t2;
            }
        }
        /* The same again: no change is told. */
        const uint32_t m = gather(add);
        assert(o2n_gmem_live_update(&live, g_dirty, add, m, &changed) && !changed);
        memset(g_dirty, 0, sizeof(g_dirty));
        for (uint32_t j = rnd(4); j--;) {
            const uint32_t s = 1 + rnd(SLOTS);
            pool_make(s, spread, rnd(3) ? most : 0);
            mark(s);
        }
    }
    if (timed) {
        printf("%u pieces: %.3f ms kept, %.3f ms whole\n", live.n, t_live / (rounds - 1),
               t_whole / (rounds - 1));
    }
    free(ra);
    free(rb);
    free(list.items);
    free(live.p);
    free(live.tmp);
    free(live.heap);
}

int main(void)
{
    run(400, 1, 60, false);          /* nearly all overlap */
    run(100000, 3, 60, false);       /* many do */
    run(0x7000000, 3, 200, true);    /* few do: the game's */
    run(0x7000000, PER, 40, false);  /* past the table's room */
    run(4000000, 0, 5, false);       /* none at all */
    return 0;
}
