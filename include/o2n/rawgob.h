/* rawgob.h: Switch 2 tiled data the CPU writes into a texture and never
 * flushes, put in the X1's order a GOB (512 bytes) at a time.
 *
 * Every 128 bytes the two consoles' GOBs hold the 32-byte chunks at +32 and
 * +64 in each other's place. The exchange undoes itself, so each GOB must be
 * exchanged exactly once for each time the game writes it, also when the game
 * fills a texture in parts, or writes over some of it later. So a hash of
 * each GOB is kept as the runtime left it: a GOB whose bytes still give that
 * hash is done, any other was written since and is exchanged. A GOB of zeros
 * has hash 0, the same as one never looked at: the exchange changes nothing
 * there. The hashes have 32 bits: with 16, the test's model met two GOBs with
 * the same one.
 *
 * No allocation and no locks here: the caller keeps the hashes and serializes.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define O2N_RAWGOB 512u
#define O2N_RAWGOB_RUN 64u /* hashes are handed out in runs of this many */

/* CRC-32C of the 8 bytes w after c: an instruction on the console. */
static inline uint32_t o2n_rawgob_crc(uint32_t c, uint64_t w)
{
#if defined(__aarch64__)
    uint32_t r;
    __asm__(".arch_extension crc\n\tcrc32cx %w0, %w1, %x2" : "=r"(r) : "r"(c), "r"(w));
    return r;
#else
    uint64_t v = w ^ c;
    for (uint32_t i = 0; i < 64; i++) {
        v = v >> 1 ^ (v & 1 ? 0x82F63B78u : 0);
    }
    return (uint32_t)v;
#endif
}

/* Four sums side by side, then one of them: a multiplication after the other
   took some seven cycles for 8 bytes, and an area's new textures, 42 MiB in a
   few frames (prueba170), go through it twice and more. n: a multiple of 8. */
static inline uint32_t o2n_rawgob_hash(const uint8_t *p, uint32_t n)
{
    const volatile uint64_t *w = (const volatile uint64_t *)p;
    uint32_t c0 = 0, c1 = 0, c2 = 0, c3 = 0, i = 0;
    const uint32_t k = n / 8;
    uint64_t any = 0;
    for (; i + 4 <= k; i += 4) {
        const uint64_t a = w[i], b = w[i + 1], c = w[i + 2], d = w[i + 3];
        any |= a | b | c | d;
        c0 = o2n_rawgob_crc(c0, a);
        c1 = o2n_rawgob_crc(c1, b);
        c2 = o2n_rawgob_crc(c2, c);
        c3 = o2n_rawgob_crc(c3, d);
    }
    for (; i < k; i++) {
        const uint64_t a = w[i];
        any |= a;
        c0 = o2n_rawgob_crc(c0, a);
    }
    const uint32_t r = o2n_rawgob_crc(o2n_rawgob_crc(0, (uint64_t)c1 << 32 | c0), (uint64_t)c3 << 32 | c2);
    return any ? (r ? r : 1) : 0;
}

/* Exchanges the chunks of n bytes (a multiple of 128). */
static inline void o2n_rawgob_swap(uint8_t *p, uint32_t n)
{
    for (uint32_t i = 0; i < n; i += 128) {
        uint64_t *a = (uint64_t *)(p + i + 32), *b = (uint64_t *)(p + i + 64);
        for (int k = 0; k < 4; k++) {
            uint64_t x = a[k], y = b[k];
            a[k] = y;
            b[k] = x;
        }
    }
}

/* How far the texels at the two sides of a chunk's right edge lie apart, in
   a GOB of 4-byte texels: the texel at +12 is followed on its row by the one
   at +32 in the X1's order, which in the Switch 2's lies at +64. Sums of the
   bytes' distances as the GOB is (*now) and as it would be exchanged
   (*then): the right order is the smoother one in most pictures. */
static inline void o2n_rawgob_edge(const uint8_t *p, uint32_t n, uint64_t *now, uint64_t *then)
{
    for (uint32_t i = 0; i + 128 <= n; i += 128) {
        for (uint32_t k = 0; k < 4; k++) {
            int c = p[i + 12 + k], a = p[i + 32 + k], b = p[i + 64 + k];
            *now += (uint64_t)(a > c ? a - c : c - a);
            *then += (uint64_t)(b > c ? b - c : c - b);
        }
    }
}

/* A run of hashes for n GOBs in used[words] (a bit a run): the first hash's
   index, or -1 with no room. Free with the same n. */
static inline int32_t o2n_rawgob_take(uint64_t *used, uint32_t words, uint32_t n)
{
    uint32_t want = (n + O2N_RAWGOB_RUN - 1) / O2N_RAWGOB_RUN, have = 0;
    for (uint32_t i = 0; want && i < words * 64u; i++) {
        have = used[i >> 6] >> (i & 63) & 1 ? 0 : have + 1;
        if (have == want) {
            uint32_t first = i + 1 - want;
            for (uint32_t k = first; k <= i; k++) {
                used[k >> 6] |= 1ull << (k & 63);
            }
            return (int32_t)(first * O2N_RAWGOB_RUN);
        }
    }
    return -1;
}

static inline void o2n_rawgob_free(uint64_t *used, int32_t at, uint32_t n)
{
    uint32_t want = (n + O2N_RAWGOB_RUN - 1) / O2N_RAWGOB_RUN;
    for (uint32_t k = (uint32_t)at / O2N_RAWGOB_RUN, e = k + want; k < e; k++) {
        used[k >> 6] &= ~(1ull << (k & 63));
    }
}
