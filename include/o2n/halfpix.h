#pragma once

/*
 * Pixel shaders for a pass drawn with half the pixels across (nvn_dk.c
 * half_set): two samples a pixel, one run for both. gl_FragCoord.x counts the
 * wide pixels there, so the shader has to double it. The one instruction that
 * reads it becomes a jump to a few added at the end of the code, which
 * multiply it by a word of the support buffer (O2N_HALFPIX_AT of constant
 * bank O2N_HALFPIX_BANK) and add the next: 1.0 and 0.0 for whole pixels, 2.0
 * and -0.5 for half of them, so one build does for both. Doubled alone, the
 * middle of a wide pixel is the edge between two columns: a texture of the
 * picture's size read there gives either one, by rounding, and white dots.
 * With -0.5 it is the middle of the left column, as with whole pixels.
 *
 * A shader that cuts shapes out (KIL) and does not read the position runs
 * once a sample: its edges stay whole.
 *
 * Every shader takes what the vertices hand over inside the covered part of
 * the pixel (centroid), or edges light up white in such a pass.
 *
 * Maxwell code: groups of 32 bytes, a scheduling word and three instructions.
 * Pure and host-tested (tests/halfpix.c).
 */

#include <stdbool.h>
#include <stdint.h>

#define O2N_HALFPIX_AT 0xF00u
#define O2N_HALFPIX_BANK 2u
#define O2N_HALFPIX_MORE 0x100u /* bytes the code may grow by */

enum { O2N_HALFPIX_NONE, O2N_HALFPIX_X, O2N_HALFPIX_SAMPLE, O2N_HALFPIX_ODD };

/* code: a pixel shader's instructions, size bytes long (a multiple of 32),
   with room for O2N_HALFPIX_MORE after them. _X: changed, it now takes *size.
   _SAMPLE: changed, and it has to run once a sample. _NONE: of the same size.
   _ODD: reads the position in a way not known here; left as it was. */
int o2n_halfpix(uint8_t *code, uint32_t *size);
