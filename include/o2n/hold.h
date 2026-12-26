/*
 * A round of compute held over some frames (nvn_dk.c, gpu_dispatch_hold).
 *
 * gpu_dispatch_every leaves out work that writes a whole picture anew. Other
 * rounds append to lists: their shaders add to counters, and before each round
 * the game sets the counters back with small buffer updates. In Zelda the
 * plants are such a round: 12 shaders find the plants in sight, bend them in
 * the wind and write the mesh draws' arguments. With the round left out and the
 * counters still set back, the lists would be empty and the plants gone, so a
 * held round leaves out those updates too and the last round's lists stay.
 *
 * Which updates they are is learnt: small ones (O2N_HOLD_SMALL bytes at most)
 * into a storage buffer that the round's shaders use. The round is held only
 * after O2N_HOLD_PROVE rounds in a row in which every buffer with the
 * arguments of an indirect dispatch was set back that way, and those buffers
 * and all others set back were the same as in the round before. Until then, and again when either
 * stops, every round runs, as without the switch.
 *
 * A round starts at the first such update or the frame's first
 * dispatch of any of the line's shaders (a place may not use them all), whichever
 * comes first, and what was decided then holds to its end. An update
 * after the round's first shader may be the next round's: then nothing is held.
 *
 * Portable: tested on the host (tests/dispatch_hold.c).
 */
#ifndef O2N_HOLD_H
#define O2N_HOLD_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define O2N_HOLD_KEYS 192u
#define O2N_HOLD_BUFS 160u
#define O2N_HOLD_SMALL 64u
#define O2N_HOLD_PROVE 4u

typedef struct {
    uint64_t addr, size;
    bool args; /* arguments of an indirect dispatch */
    bool set;  /* set back in this round */
} O2nHoldBuf;

typedef struct {
    uint64_t key[O2N_HOLD_KEYS];
    uint32_t n, every;
    bool open;    /* an update started the round, its first shader is to come */
    bool decided, skip;
    uint64_t at;              /* the present of the last dispatch */
    uint64_t seen, ran;       /* the presents of the last round, of the last that ran */
    O2nHoldBuf was[O2N_HOLD_BUFS], now[O2N_HOLD_BUFS]; /* the proven round's, this one's */
    uint32_t was_n, now_n, proved;
    bool full;   /* more buffers than O2N_HOLD_BUFS */
    bool unsure; /* an update came after the round's first shader */
    uint64_t rounds, left, updates, late; /* since the last summary */
} O2nHold;

/* The round that ran is over: whether it was like the one before, with every
   argument buffer set back. */
static inline void o2n_hold_close(O2nHold *h)
{
    bool same = !h->full && !h->unsure;
    uint32_t args = 0, now_args = 0;
    for (uint32_t i = 0; i < h->now_n; i++) {
        now_args += h->now[i].args;
    }
    /* Only the buffers with arguments or set back: the game may take turns
       with those it fills itself. */
    for (uint32_t i = 0; same && i < h->was_n; i++) {
        const O2nHoldBuf *b = &h->was[i];
        if (!b->args && !b->set) {
            continue;
        }
        bool there = false;
        for (uint32_t k = 0; k < h->now_n && !there; k++) {
            there = h->now[k].addr == b->addr && h->now[k].size == b->size &&
                    h->now[k].args == b->args;
        }
        same = there && b->set;
        args += b->args;
    }
    same = same && args == now_args;
    h->proved = same && args ? h->proved + 1u : 0u;
    memcpy(h->was, h->now, sizeof(h->was[0]) * h->now_n);
    h->was_n = h->full ? 0 : h->now_n;
    h->now_n = 0;
    h->full = h->unsure = false;
    for (uint32_t i = 0; i < h->was_n; i++) {
        h->was[i].set = false;
    }
}

static inline void o2n_hold_start(O2nHold *h, uint64_t present)
{
    if (h->decided && !h->skip) {
        o2n_hold_close(h);
    }
    h->skip = h->decided && h->proved >= O2N_HOLD_PROVE && present > h->seen &&
              present - h->seen <= 2u && present - h->ran < h->every;
    h->decided = true;
    h->seen = present;
    if (!h->skip) {
        h->ran = present;
    }
    h->rounds++;
    h->left += h->skip;
}

static inline bool o2n_hold_over(const O2nHoldBuf *b, uint64_t addr, uint64_t size)
{
    return addr < b->addr + b->size && b->addr < addr + size;
}

/* An update of size bytes at addr: whether it is left out. */
static inline bool o2n_hold_update(O2nHold *h, uint64_t addr, uint64_t size, uint64_t present)
{
    if (!size || size > O2N_HOLD_SMALL) {
        return false;
    }
    bool hit = false;
    for (uint32_t i = 0; i < h->was_n && !hit; i++) {
        hit = o2n_hold_over(&h->was[i], addr, size);
    }
    if (!hit) {
        return false;
    }
    if (!h->open && h->seen != present) {
        o2n_hold_start(h, present);
        h->open = true;
    } else if (!h->open) {
        /* After the round's first shader: it may be the next round's, whose
           present has not come. What was decided stays, and no round is held
           until the order is clear again. */
        h->late++;
        h->proved = 0;
        h->unsure = true;
    }
    if (h->skip) {
        h->updates++;
        return true;
    }
    for (uint32_t i = 0; i < h->was_n; i++) {
        if (o2n_hold_over(&h->was[i], addr, size)) {
            h->was[i].set = true;
        }
    }
    return false;
}

/* The dispatch of shader key: its place in the line, or -1. */
static inline int o2n_hold_key(const O2nHold *h, uint64_t key)
{
    for (uint32_t k = 0; k < h->n; k++) {
        if (h->key[k] == key) {
            return (int)k;
        }
    }
    return -1;
}

/* Whether the dispatch of the line's shader k is left out. */
static inline bool o2n_hold_dispatch(O2nHold *h, int k, uint64_t present)
{
    (void)k;
    if (h->open) {
        h->open = false;
    } else if (!h->decided || (h->seen != present && h->at != present)) {
        o2n_hold_start(h, present);
    }
    h->at = present;
    return h->skip;
}

/* A buffer that a dispatch of a running round uses. */
static inline void o2n_hold_buffer(O2nHold *h, uint64_t addr, uint64_t size, bool args)
{
    if (!addr || !size) {
        return;
    }
    for (uint32_t i = 0; i < h->now_n; i++) {
        if (h->now[i].addr == addr && h->now[i].args == args) {
            return;
        }
    }
    if (h->now_n == O2N_HOLD_BUFS) {
        h->full = true;
        return;
    }
    h->now[h->now_n++] = (O2nHoldBuf){addr, size, args, false};
}

#endif
