#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Which of some GPU techniques are on, chosen from the game's own frames: one
 * technique at a time runs on and off in short turns (on, off, off, on: a slow
 * change of the scene falls on both alike), in blocks of four turns. It
 * changes only when all blocks but one say the same and the gain is worth it. When
 * all have had their turns they rest, and then it starts again: another place
 * may say otherwise. Only frames heavy enough count. */
#define O2N_GPU_TUNE_BROKEN 15u /* %: a gain past it is a picture not drawn */
#define O2N_GPU_TUNE_MAX 7u
#define O2N_GPU_TUNE_TURN 20u  /* frames a turn */
#define O2N_GPU_TUNE_LAG 8u    /* of them not counted: a time is known frames later */
#define O2N_GPU_TUNE_BLOCKS 5u
/* A gain counts from this many thousandths of the frame. It was 10 with 3
   blocks: prueba167 stood in one place, saw 0.6 to 0.9 % six times of six and
   stayed off each time. Of more blocks, all but one have to agree. */
#define O2N_GPU_TUNE_WORTH 4u
#define O2N_GPU_TUNE_REST 1200u
#define O2N_GPU_TUNE_MIN_US 20000u
#define O2N_GPU_TUNE_MAX_US 100000u /* a load, or a technique that is broken: */
#define O2N_GPU_TUNE_SLOW 6u /* so many more of them in its turns than in the others: off */

typedef struct {
    uint32_t n;    /* techniques */
    uint32_t want; /* bit k: technique k is the better one so far */
    uint32_t k, at, rest;
    uint64_t sum[O2N_GPU_TUNE_BLOCKS][2];
    uint32_t cnt[O2N_GPU_TUNE_BLOCKS][2];
    uint32_t slow[O2N_GPU_TUNE_BLOCKS][2]; /* frames past MAX_US */
    /* The last technique decided, for the log: done goes up with each. */
    uint32_t done, last, last_us[2];
    bool changed;
} O2nGpuTune;

/* A frame took gpu_us; the techniques to have on from the next one. */
uint32_t o2n_gpu_tune(O2nGpuTune *t, uint32_t gpu_us);
