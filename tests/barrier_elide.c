#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
typedef enum { DkBarrier_None, DkBarrier_Tiles, DkBarrier_Fragments, DkBarrier_Primitives, DkBarrier_Full } DkBarrier;
enum { OP_BARRIER, OP_BLEND, OP_DEPTH_STENCIL, OP_POLYGON, OP_POLY_OFFSET, OP_PRIM_RESTART, OP_PATCH_SIZE, OP_DEPTH_BOUNDS,
 OP_DEPTH_RANGES, OP_SCISSORS, OP_COLOR, OP_CHMASK, OP_RENDER_TARGETS, OP_DRAW, OP_COPY, OP_TEX, N };
typedef struct { bool bar_ok, bar_near; uint32_t bar_mode, bar_inv; } NvnQueueHost;
static uint64_t g_be_n[4]; static bool g_be_on = true;
static bool bar_keeps(uint32_t op)
{
    switch (op) {
    case OP_BARRIER:
    case OP_BLEND:
    case OP_DEPTH_STENCIL:
    case OP_POLYGON:
    case OP_POLY_OFFSET:
    case OP_PRIM_RESTART:
    case OP_PATCH_SIZE:
    case OP_DEPTH_BOUNDS:
    case OP_DEPTH_RANGES:
    case OP_SCISSORS:
    case OP_COLOR:
    case OP_CHMASK:
        return true;
    default:
        return false;
    }
}

/* Whether the barrier (b, inv) does nothing new; else it is the last one. */
static bool bar_repeats(NvnQueueHost *q, DkBarrier b, uint32_t inv)
{
    const uint32_t p = q->bar_mode;
    const bool same = b != DkBarrier_Tiles && !(inv & ~q->bar_inv) &&
                      ((uint32_t)b == p || b == DkBarrier_None ||
                       (p == DkBarrier_Full && (b == DkBarrier_Primitives || b == DkBarrier_Fragments)));
    g_be_n[0]++;
    if (same && q->bar_ok) {
        g_be_n[1]++;
        g_be_n[2] += g_be_on;
        return g_be_on;
    }
    g_be_n[3] += same && q->bar_near;
    q->bar_mode = b;
    q->bar_inv = inv;
    q->bar_ok = q->bar_near = b != DkBarrier_Tiles;
    return false;
}


/* need[m][c]: work that the wait m has not covered; cache c not emptied since work. */
int main(void) {
    NvnQueueHost q = {0}; unsigned long out = 0, bad = 0; bool dirty[5] = {0}, cache[4] = {0};
    for (long i = 0; i < 4000000; i++) {
        unsigned op = rand() % N; if (rand() % 3) op = rand() % 12;
        if (rand() % 32 == 0) { q.bar_ok = q.bar_near = false; for (int k = 0; k < 5; k++) dirty[k] = true; for (int k = 0; k < 4; k++) cache[k] = true; }
        if (q.bar_near && !bar_keeps(op)) { q.bar_ok = false; q.bar_near = op == OP_RENDER_TARGETS; }
        if (op != OP_BARRIER) { if (op >= OP_RENDER_TARGETS) { for (int k = 0; k < 5; k++) dirty[k] = true; for (int k = 0; k < 4; k++) cache[k] = true; } continue; }
        DkBarrier b = rand() % 5; uint32_t inv = rand() % 16;
        if (bar_repeats(&q, b, inv)) {
            out++;
            if (b != DkBarrier_None && dirty[b]) bad++;
            for (int k = 0; k < 4; k++) if (inv >> k & 1 && cache[k]) bad++;
            continue;
        }
        if (b == DkBarrier_Full) dirty[DkBarrier_Primitives] = dirty[DkBarrier_Fragments] = false;
        if (b != DkBarrier_None) dirty[b] = false;
        for (int k = 0; k < 4; k++) if (inv >> k & 1) cache[k] = false;
    }
    printf("%lu barreras fuera, %lu mal\n", out, bad); return bad || !out;
}
