/* Pixel shaders for passes with half the pixels across (o2n/halfpix.h). */
#include "o2n/halfpix.h"

#include <string.h>

#define FLOW_STALL 13ull
#define NOP 0x50B0000000070F00ull
#define NO_BAR (7ull << 5 | 7ull << 8)

static uint64_t rd(const uint8_t *p)
{
    uint64_t v;
    memcpy(&v, p, 8);
    return v;
}

static void wr(uint8_t *p, uint64_t v)
{
    memcpy(p, &v, 8);
}

/* A jump at from (its byte offset) to to, always taken. */
static uint64_t bra(uint32_t from, uint32_t to)
{
    return 0xE24000000007000Full | ((uint64_t)((int64_t)to - (int64_t)(from + 8)) & 0xFFFFFFu) << 20;
}

static bool is_ipa(uint64_t w)
{
    return w >> 56 == 0xE0;
}

/* What the vertices hand over is taken inside the part of the pixel that the
   triangle covers: the middle of a pixel two samples wide can lie past its
   edge, where a normal or a glint runs off to white. With one sample a pixel
   that is the pixel's middle, as before. The position (0x70 to 0x78) stays the
   middle's; 1/w (0x7C) goes with the values it divides. */
static void inside(uint8_t *code, uint32_t n)
{
    for (uint32_t i = 8; i < n; i += 8) {
        const uint64_t w = i % 32 ? rd(code + i) : 0;
        if (is_ipa(w) && (w >> 54 & 3) != 2 && !(w >> 52 & 3) && (w >> 28 & 0x3FF) >= 0x7C) {
            wr(code + i, w | 1ull << 52);
        }
    }
}

int o2n_halfpix(uint8_t *code, uint32_t *size)
{
    const uint32_t n = *size;
    uint32_t at = 0, reads = 0;
    bool cuts = false;
    if (!n || n % 32) {
        return O2N_HALFPIX_ODD;
    }
    for (uint32_t i = 8; i < n; i += 8) {
        if (i % 32 == 0) {
            continue;
        }
        const uint64_t w = rd(code + i);
        cuts |= w >> 48 == 0xE330;
        if (is_ipa(w) && (w >> 28 & 0x3FF) == 0x70) {
            at = i;
            reads++;
        }
    }
    if (!reads) {
        inside(code, n); /* once a sample: at that sample */
        return cuts ? O2N_HALFPIX_SAMPLE : O2N_HALFPIX_NONE;
    }
    const uint32_t g = at / 32 * 32, k = 21 * ((at - g) / 8 - 1);
    const uint64_t ctl = rd(code + g), f = ctl >> k & 0x1FFFFF, w = rd(code + at);
    const uint64_t bar = f >> 5 & 7, r = w & 0xFF;
    /* Always run, unscaled and not clamped, with a barrier for its result. */
    if (reads != 1 || w >> 48 != 0xE003 || (w >> 16 & 7) != 7 || (w >> 19 & 1) || bar == 7 || r == 0xFF) {
        return O2N_HALFPIX_ODD;
    }
    inside(code, n);
    wr(code + g, (ctl & ~(0x1FFFFFull << k)) | (FLOW_STALL | NO_BAR | (f & 0x1F800)) << k);
    wr(code + at, bra(at, n + 8));
    const uint64_t load = 2ull | bar << 5 | 7ull << 8;
    const uint64_t mul = 6ull | NO_BAR | 1ull << (11 + bar);
    const uint64_t add = 6ull | NO_BAR, back = FLOW_STALL | NO_BAR;
    memset(code + n, 0, O2N_HALFPIX_MORE);
    wr(code + n, load | mul << 21 | add << 42);
    wr(code + n + 8, w);
    /* FMUL r, r, c[bank][at] */
    wr(code + n + 16, 0x4C68000000070000ull | (uint64_t)O2N_HALFPIX_BANK << 34 |
                          (uint64_t)(O2N_HALFPIX_AT / 4) << 20 | r << 8 | r);
    /* FADD r, r, c[bank][at + 4] */
    wr(code + n + 24, 0x4C58000000070000ull | (uint64_t)O2N_HALFPIX_BANK << 34 |
                          (uint64_t)(O2N_HALFPIX_AT / 4 + 1) << 20 | r << 8 | r);
    wr(code + n + 32, back | (uint64_t)NO_BAR << 21 | (uint64_t)NO_BAR << 42);
    wr(code + n + 40, bra(n + 40, at + 8 == g + 32 ? at + 16 : at + 8));
    wr(code + n + 48, NOP);
    wr(code + n + 56, NOP);
    *size = n + O2N_HALFPIX_MORE;
    return O2N_HALFPIX_X;
}
