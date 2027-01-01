/* o2n_halfpix on made-up code (tests/test_halfpix.py). */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "o2n/halfpix.h"

int main(void)
{
    uint64_t c[4 + 4 + 32] = {0};
    const uint64_t nop = 0x50B0000000070F00ull, x = 0xE003FF87CFF7FF05ull & ~0ull;
    for (int slot = 1; slot <= 3; slot++) {
        memset(c, 0, sizeof(c));
        c[0] = 0;
        for (int i = 1; i < 8; i++) if (i % 4) c[i] = nop;
        c[slot] = (x & ~(0x3FFull << 28)) | 0x70ull << 28;
        c[0] = (uint64_t)(1 | 2 << 5 | 7 << 8 | 5 << 11) << 21 * (slot - 1);
        uint64_t was = c[slot];
        uint32_t n = 64;
        assert(o2n_halfpix((uint8_t *)c, &n) == O2N_HALFPIX_X && n == 64 + O2N_HALFPIX_MORE);
        assert(c[9] == was);
        const uint64_t r = was & 0xFF;
        assert((c[10] >> 48) == 0x4C68 && (c[10] >> 34 & 31) == 2 && (c[10] >> 20 & 0x3FFF) == 0xF00 / 4);
        assert((c[11] >> 48) == 0x4C58 && (c[11] >> 34 & 31) == 2 && (c[11] >> 20 & 0x3FFF) == 0xF04 / 4);
        assert((c[11] & 0xFFFFF) == (0x70000 | r << 8 | r) && c[14] == nop && c[15] == nop);
        const int64_t to = (int64_t)(c[slot] >> 20 & 0xFFFFFF) + slot * 8 + 8;
        assert(to == 72);
        int64_t back = (int64_t)(c[13] >> 20 & 0xFFFFFF);
        back = (back ^ 0x800000) - 0x800000;
        assert(104 + 8 + back == (slot == 3 ? 40 : slot * 8 + 8));
        assert((c[0] >> 21 * (slot - 1) & 0x1FFFFF) == (13u | 7u << 5 | 7u << 8 | 5u << 11));
    }
    /* Values from the vertices and 1/w: inside the triangle; y of the position and flat ones: as they were. */
    memset(c, 0, sizeof(c));
    const uint64_t at = x & ~(0x3FFull << 28) & ~(0xFull << 52);
    c[1] = at | 0x80ull << 28; c[2] = at | 0x7Cull << 28; c[3] = at | 0x74ull << 28;
    c[5] = at | 0x84ull << 28 | 2ull << 54; c[6] = nop; c[7] = nop;
    uint64_t k[8];
    memcpy(k, c, sizeof(k));
    uint32_t m = 64;
    assert(o2n_halfpix((uint8_t *)c, &m) == O2N_HALFPIX_NONE && m == 64);
    assert(c[1] == (k[1] | 1ull << 52) && c[2] == (k[2] | 1ull << 52) && c[3] == k[3] && c[5] == k[5]);
    uint32_t n = 60;
    assert(o2n_halfpix((uint8_t *)c, &n) == O2N_HALFPIX_ODD);
    puts("halfpix passed");
    return 0;
}
