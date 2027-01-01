#ifndef O2N_LOADFAST_H
#define O2N_LOADFAST_H
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
/* Loading screens at 60 presents a second in turns with 30 (prueba177).
 *
 * While Ocarina of Time loads a world its cores are half idle, the GPU has 3 ms
 * a frame to do and the presents are held to 30 a second. If the game takes a
 * step of its load each frame, the load waits for the frames. In turns of a
 * second the bytes read a second say whether it does. Only while much is read
 * and next to nothing drawn: neither menus, nor movies (they read under 2 MiB a
 * second), nor play.
 */
#define O2N_LF_LOOK_MS 500u
#define O2N_LF_ON (4u << 20)   /* read in a look: a load */
#define O2N_LF_OFF (1u << 20)  /* less for two looks: over */
#define O2N_LF_GPU_US 6000u    /* a frame of a loading screen takes less */
#define O2N_LF_GPU_END_US 12000u
#define O2N_LF_TURN_MS 1000u
#define O2N_LF_FIRST 300u      /* no load before this present: the logos */

typedef struct {
    uint64_t look_ms, turn_ms, look_bytes, last_ms, last_bytes;
    uint32_t idle;
    bool on, fast;
    /* this load: [0] at the game's pace, [1] fast */
    uint64_t ms[2], bytes[2];
    uint32_t frames[2];
} O2nLoadFast;

/* A present. True as a load ends: ms, bytes and frames are whole then, and stay
   until the next load begins. */
static inline bool o2n_load_fast(O2nLoadFast *l, uint64_t now_ms, uint64_t bytes, uint32_t gpu_us,
                                 uint64_t present)
{
    if (l->on) {
        l->ms[l->fast] += now_ms - l->last_ms;
        l->bytes[l->fast] += bytes - l->last_bytes;
        l->frames[l->fast]++;
    }
    l->last_ms = now_ms;
    l->last_bytes = bytes;
    bool ended = l->on && gpu_us > O2N_LF_GPU_END_US;
    if (!ended && now_ms - l->look_ms >= O2N_LF_LOOK_MS) {
        const uint64_t got = bytes - l->look_bytes;
        l->look_ms = now_ms;
        l->look_bytes = bytes;
        if (!l->on) {
            if (present >= O2N_LF_FIRST && got >= O2N_LF_ON && gpu_us < O2N_LF_GPU_US) {
                memset(l->ms, 0, sizeof(l->ms));
                memset(l->bytes, 0, sizeof(l->bytes));
                memset(l->frames, 0, sizeof(l->frames));
                l->on = l->fast = true;
                l->idle = 0;
                l->turn_ms = now_ms;
            }
            return false;
        }
        l->idle = got < O2N_LF_OFF ? l->idle + 1u : 0;
        ended = l->idle >= 2u;
    }
    if (ended) {
        l->on = l->fast = false;
        return true;
    }
    if (l->on && now_ms - l->turn_ms >= O2N_LF_TURN_MS) {
        l->turn_ms = now_ms;
        l->fast = !l->fast;
    }
    return false;
}

/* The game's own file reads (src/runtime/romfs_boot.c). */
extern uint64_t g_o2n_game_read_bytes, g_o2n_game_read_ticks, g_o2n_game_reads;
/* The first of them in order, for a pack that has them one after the other
   (prueba178): written to logs/game-reads.txt once the menu is there. */
#define O2N_GAME_READS 24000u
typedef struct {
    uint64_t off;
    uint32_t size, ms, us; /* uptime when it began, how long it took */
    uint32_t done;         /* 1: the rest is there */
} O2nGameRead;
extern O2nGameRead g_o2n_game_read[O2N_GAME_READS];
extern uint32_t g_o2n_game_read_n; /* may be over O2N_GAME_READS */
/* 1: present as soon as a frame is there (nvn_dk.c sets it, nvn.c reads it). */
extern uint32_t g_o2n_load_fast;
#endif
