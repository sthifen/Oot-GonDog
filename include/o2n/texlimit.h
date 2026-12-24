#pragma once
/*
 * The longest side a w x h texture keeps under texture_size (0: no limit;
 * src/runtime/nvn.c tex_cut). A texture 4:1 or longer (sky strips,
 * gradients) is limited on its shortest side instead, its longest side at
 * most 512, what 512 keeps: at 256 or 128 a 1024x128 cloud strip would be
 * 128x16, blocky across the sky. At 512 and above nothing changes.
 *
 * An ASTC texture is not cut below astc_min (texture_astc_min, 256 without
 * the line): at 128 Zelda's ASTC trims and
 * floor edges came out magenta, the colour of an invalid ASTC block, and at
 * 256 they did not (one player's runs, 74b against 76; why is not known).
 * They are small, so the rest keeps the saving. Portable: tested on the
 * host.
 */
#include <stdbool.h>
#include <stdint.h>

#define O2N_TEX_ASTC_MIN 256u /* the default */

/* NVN's ASTC formats: 14 block sizes, linear then sRGB. */
static inline bool o2n_tex_is_astc(uint32_t nvn_format)
{
    return nvn_format >= 0x79 && nvn_format <= 0x94;
}

static inline uint32_t o2n_tex_limit(uint32_t size, uint32_t astc_min, uint32_t nvn_format,
                                     uint32_t w, uint32_t h)
{
    uint32_t lim = size;
    if (lim && lim < astc_min && o2n_tex_is_astc(nvn_format)) {
        lim = astc_min;
    }
    uint32_t side = w > h ? w : h, shortest = w < h ? w : h;
    if (lim && lim < 512 && side / shortest >= 4) {
        uint64_t l = (uint64_t)lim * (side / shortest);
        lim = l > 512 ? 512 : (uint32_t)l;
    }
    return lim;
}
