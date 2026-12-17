/* Pages of lazy chunks given back and mapped again (o2n_commit_punch,
 * o2n_commit_hole_pages; tests/test_commit_pages.py). */

#include "o2n/commit.h"

#include <stdio.h>
#include <string.h>

#define BASE 0x100000000ull
#define CHUNK 0x10000ull
#define PAGE 0x1000ull
#define CHUNKS 8u

static uint8_t g_page[CHUNKS * 16]; /* 1: mapped */
static uint32_t g_maps, g_refuse;
static int g_bad;
#define CHECK(c)                                   \
    do {                                           \
        if (!(c)) {                                \
            printf("line %d: %s\n", __LINE__, #c); \
            g_bad++;                               \
        }                                          \
    } while (0)

static uint32_t set(uint64_t a, uint64_t n, uint8_t v)
{
    if (g_refuse) {
        return 0x10801;
    }
    for (uint64_t p = a; p < a + n; p += PAGE) {
        g_page[(p - BASE) / PAGE] = v;
    }
    return 0;
}
static uint32_t map(uint64_t a, uint64_t n)
{
    g_maps++;
    return set(a, n, 1);
}
static uint32_t unmap(uint64_t a, uint64_t n)
{
    return set(a, n, 0);
}
static uint32_t count(uint64_t a, uint64_t n)
{
    uint32_t c = 0;
    for (uint64_t p = a; p < a + n; p += PAGE) {
        c += g_page[(p - BASE) / PAGE];
    }
    return c;
}

int main(void)
{
    static uint64_t bits[4], holes[4];
    O2nCommit c;
    memset(&c, 0, sizeof(c));
    CHECK(o2n_commit_init(&c, BASE, CHUNKS * CHUNK, 16, bits, map));
    c.limit = CHUNKS * CHUNK;
    CHECK(o2n_commit_range(&c, BASE, 2 * CHUNK) == 0);
    /* Without the holes' bits nothing goes. */
    CHECK(o2n_commit_punch(&c, BASE + PAGE, PAGE, unmap) != 0 && count(BASE, CHUNK) == 16);
    o2n_commit_set_holes(&c, holes);
    /* Not page aligned, over two chunks, or in a chunk not mapped. */
    CHECK(o2n_commit_punch(&c, BASE + 0x800, PAGE, unmap) != 0);
    CHECK(o2n_commit_punch(&c, BASE + CHUNK - PAGE, 2 * PAGE, unmap) != 0);
    CHECK(o2n_commit_punch(&c, BASE + 4 * CHUNK, PAGE, unmap) != 0);
    CHECK(count(BASE, 2 * CHUNK) == 32);
    /* Ten pages go, the rest stays. */
    CHECK(o2n_commit_punch(&c, BASE + 2 * PAGE, 10 * PAGE, unmap) == 0);
    CHECK(count(BASE, CHUNK) == 6 && o2n_commit_has_holes(&c, BASE));
    CHECK(o2n_commit_mapped(&c, BASE));
    /* A block over mapped pages next to the hole maps nothing more. */
    CHECK(o2n_commit_hole_pages(&c, BASE + 12 * PAGE, CHUNK));
    CHECK(count(BASE, CHUNK) == 6);
    /* One that reaches into it maps only its pages, unaligned ends whole. */
    CHECK(o2n_commit_hole_pages(&c, BASE + 10 * PAGE + 0x200, 0x400));
    CHECK(count(BASE, CHUNK) == 7 && o2n_commit_has_holes(&c, BASE));
    /* A chunk that is not mapped, or no memory: the caller's way. */
    CHECK(!o2n_commit_hole_pages(&c, BASE + CHUNK, 2 * CHUNK));
    g_refuse = 1;
    CHECK(!o2n_commit_hole_pages(&c, BASE, CHUNK));
    g_refuse = 0;
    c.filling = 1;
    CHECK(!o2n_commit_hole_pages(&c, BASE, CHUNK));
    c.filling = 0;
    /* No holes: nothing to map. */
    g_maps = 0;
    CHECK(o2n_commit_hole_pages(&c, BASE + CHUNK, CHUNK) && !g_maps);
    /* The kernel gets the range: all of the chunk is back. */
    CHECK(o2n_commit_range(&c, BASE, 16) == 0);
    CHECK(count(BASE, CHUNK) == 16 && !o2n_commit_has_holes(&c, BASE));
    if (!g_bad) {
        printf("commit pages passed\n");
    }
    return g_bad != 0;
}
