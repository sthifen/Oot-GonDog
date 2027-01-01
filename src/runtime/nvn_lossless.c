/*
 * Frame generation's profile "lossless": the pictures between two frames come
 * from limitlessNX (third_party/limitlessnx, MIT), with the network of the
 * player's own Lossless.dll (limitlessnx-network.pack in the game's folder,
 * made on their PC; never part of a build). nvn_framegen.c shows them as its
 * own: same queue, same places. NVN service thread.
 */
#include <switch.h>

#include <deko3d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "limitless/fg.h"
#include "nvn_priv.h"
#include "o2n/fpsblock.h"
#include "o2n/gfx.h"
#include "o2n/log.h"

#ifdef O2N_NO_LFG /* built without limitlessNX (no external/bin/o2n-uam-018): no pack is ever taken */
#define limitless_fg_check_pack(p, n) ((void)(p), (void)(n), LimitlessFgPack_OtherVersion)
#define limitless_fg_pack_status_text(st) ((void)(st), "this build has no limitlessNX")
#define limitless_fg_create(...) ((LimitlessFg *)NULL)
#define limitless_fg_destroy(...) ((void)0)
#define limitless_fg_reset(...) ((void)0)
#define limitless_fg_flow_width(...) 0u
#define limitless_fg_flow_height(...) 0u
#define limitless_fg_input(...) ((DkImage *)NULL)
#define limitless_fg_push(...) false
#define limitless_fg_generate(...) ((DkImage *)NULL)
#endif

#define LL_PACK "limitlessnx-network.pack"
#define LL_PACK_MAX (4u << 20)
/* A frame is a push and LL_GENS generates at most, and limitlessNX has room
   for 8 such calls under way: two lists. */
#define LL_SLICES 2u
#define LL_GENS 3u
_Static_assert(LL_SLICES * (1u + LL_GENS) <= 8u, "calls under way");
#define LL_CMD 0x20000u
#define LL_O_TS (LL_SLICES * LL_CMD)
#define LL_DATA (LL_O_TS + 0x1000u)

static struct {
    void *pack;
    size_t size;
    bool failed;
    uint32_t wait; /* frames until its memory is asked for again */
    LimitlessFg *fg;
    uint32_t w, h, quality;
    DkMemBlock data;
    DkCmdBuf cb;
    DkFence fence[LL_SLICES];
    bool armed[LL_SLICES], timed[LL_SLICES];
    uint32_t slice;
} g_ll;

void o2n_ll_load(const char *dir)
{
    char path[256];
    if (g_ll.pack || snprintf(path, sizeof(path), "%s/%s", dir, LL_PACK) >= (int)sizeof(path)) {
        return;
    }
    FILE *f = fopen(path, "rb");
    if (!f) {
        O2N_INFO("NVN: frame generation: no %s: the profile \"lossless\" shows the game's frames as they are",
                 LL_PACK);
        return;
    }
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    void *p = n > 0 && n <= (long)LL_PACK_MAX ? malloc((size_t)n) : NULL;
    const bool ok = p && fread(p, 1, (size_t)n, f) == (size_t)n;
    fclose(f);
    const LimitlessFgPackStatus st = ok ? limitless_fg_check_pack(p, (size_t)n) : LimitlessFgPack_Damaged;
    if (st != LimitlessFgPack_Ok) {
        O2N_ERR("NVN: frame generation: %s cannot be used: %s", LL_PACK, limitless_fg_pack_status_text(st));
        free(p);
        return;
    }
    g_ll.pack = p;
    g_ll.size = (size_t)n;
    O2N_INFO("NVN: frame generation: %s read, %ld KiB", LL_PACK, n >> 10);
}

uint32_t o2n_ll_queue_memory(void)
{
    return g_ll.pack ? LIMITLESS_FG_QUEUE_COMMAND_MEMORY : 0;
}

/* The caller's queue is idle. */
void o2n_ll_drop(void)
{
    if (g_ll.fg) {
        limitless_fg_destroy(g_ll.fg);
        g_ll.fg = NULL;
    }
    if (g_ll.cb) {
        dkCmdBufDestroy(g_ll.cb);
        g_ll.cb = NULL;
    }
    if (g_ll.data) {
        dkMemBlockDestroy(g_ll.data);
        g_ll.data = NULL;
    }
    memset(g_ll.armed, 0, sizeof(g_ll.armed));
}

void o2n_ll_failed(void)
{
    g_ll.failed = true;
}

static bool ll_make(uint32_t w, uint32_t h, uint32_t quality)
{
    const uint32_t e0 = o2n_nvn_dk_errors();
    uint64_t used0 = 0, used1 = 0;
    svcGetInfo(&used0, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0);
    DkMemBlockMaker mm;
    dkMemBlockMakerDefaults(&mm, g_nvn.dev, LL_DATA);
    mm.flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached;
    g_ll.data = o2n_nvn_memblock(&mm);
    if (g_ll.data) {
        DkCmdBufMaker cbm;
        dkCmdBufMakerDefaults(&cbm, g_nvn.dev);
        g_ll.cb = dkCmdBufCreate(&cbm);
    }
    if (g_ll.cb) {
        LimitlessFgConfig c;
        memset(&c, 0, sizeof(c));
        c.device = g_nvn.dev;
        c.width = w;
        c.height = h;
        c.quality = quality;
        c.mode = LimitlessFgMode_2X;
        c.memblock_create = o2n_nvn_memblock;
        c.generated_images = 1;
        c.network_pack = g_ll.pack;
        c.network_pack_size = g_ll.size;
        g_ll.fg = limitless_fg_create(&c);
    }
    if (!g_ll.fg || o2n_nvn_dk_errors() != e0) {
        O2N_ERR("NVN: frame generation: lossless: no generator for %ux%u (memory?); tried again later", w, h);
        o2n_ll_drop();
        g_ll.wait = 240;
        return false;
    }
    g_ll.w = w;
    g_ll.h = h;
    g_ll.quality = quality;
    svcGetInfo(&used1, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0);
    O2N_INFO("NVN: frame generation: lossless: %s network for %ux%u, flow %ux%u, %lu KiB",
             quality ? "quality" : "performance", w, h, limitless_fg_flow_width(g_ll.fg),
             limitless_fg_flow_height(g_ll.fg), (unsigned long)((used1 - used0) >> 10));
    return true;
}

bool o2n_ll_ready(uint32_t w, uint32_t h, uint32_t quality, DkQueue q)
{
    if (!g_ll.pack || g_ll.failed || w < 64u || h < 64u) {
        return false;
    }
    if (g_ll.fg && g_ll.w == w && g_ll.h == h && g_ll.quality == quality) {
        return true;
    }
    if (g_ll.wait) {
        g_ll.wait--;
        return false;
    }
    if (g_ll.fg) {
        dkQueueWaitIdle(q);
        o2n_ll_drop();
    }
    return ll_make(w, h, quality);
}

/* A free list; the time of the one it held goes to the summary. */
static DkCmdBuf ll_take(uint64_t *ticks, uint32_t *timed)
{
    const uint32_t s = g_ll.slice;
    if (g_ll.armed[s]) {
        dkFenceWait(&g_ll.fence[s], -1);
        g_ll.armed[s] = false;
        const volatile uint64_t *ts =
            (const volatile uint64_t *)((uint8_t *)dkMemBlockGetCpuAddr(g_ll.data) + LL_O_TS + s * 32u);
        if (g_ll.timed[s] && ts[1] && ts[3] > ts[1]) {
            *ticks += ts[3] - ts[1];
            (*timed)++;
        }
    }
    dkCmdBufClear(g_ll.cb);
    dkCmdBufAddMemory(g_ll.cb, g_ll.data, s * LL_CMD, LL_CMD);
    return g_ll.cb;
}

static void ll_copy(DkCmdBuf cb, const DkImage *from, uint32_t nvn_format, const DkImage *to)
{
    DkImageView a, b;
    dkImageViewDefaults(&a, from);
    if (nvn_format) {
        a.format = nvn_window_raw_format(nvn_format);
    }
    dkImageViewDefaults(&b, to);
    const DkImageRect all = {0, 0, 0, g_ll.w, g_ll.h, 1};
    dkCmdBufBlitImage(cb, &a, &all, &b, &all, DkBlitFlag_FilterNearest, 0);
    dkCmdBufBarrier(cb, DkBarrier_Full, DkInvalidateFlags_Image | DkInvalidateFlags_L2Cache);
}

bool o2n_ll_frame(DkQueue q, const DkFence *before, const DkImage *now, const DkImage *last,
                  uint32_t nvn_format, bool follows, const float *at, uint32_t n_at,
                  const DkImage *out, DkFence *done, uint64_t *ticks, uint32_t *timed)
{
    DkCmdBuf cb = ll_take(ticks, timed);
    const uint32_t s = g_ll.slice;
    const DkGpuAddr ts = dkMemBlockGetGpuAddr(g_ll.data) + LL_O_TS + s * 32u;
    volatile uint64_t *const tc =
        (volatile uint64_t *)((uint8_t *)dkMemBlockGetCpuAddr(g_ll.data) + LL_O_TS + s * 32u);
    tc[0] = tc[1] = tc[2] = tc[3] = 0;
    n_at = n_at < LL_GENS ? n_at : LL_GENS;
    dkCmdBufWaitFence(cb, (DkFence *)before);
    dkCmdBufReportCounter(cb, DkCounter_Timestamp, ts);
    dkCmdBufBarrier(cb, DkBarrier_Full, DkInvalidateFlags_Image | DkInvalidateFlags_L2Cache);
    if (!follows) {
        limitless_fg_reset(g_ll.fg);
    }
    ll_copy(cb, now, nvn_format, limitless_fg_input(g_ll.fg));
    bool made = limitless_fg_push(g_ll.fg, cb) && last && n_at;
    for (uint32_t i = 0; i < n_at && made; i++) {
        if (at[i] < 0.03f) { /* the frame before itself */
            ll_copy(cb, last, nvn_format, &out[i]);
            continue;
        }
        const DkImage *g = limitless_fg_generate(g_ll.fg, cb, at[i]);
        made = g != NULL;
        if (made) {
            dkCmdBufBarrier(cb, DkBarrier_Full, DkInvalidateFlags_Image | DkInvalidateFlags_L2Cache);
            ll_copy(cb, g, 0, &out[i]);
        }
    }
    if (!made) {
        ll_copy(cb, now, nvn_format, &out[0]);
    }
    dkCmdBufReportCounter(cb, DkCounter_Timestamp, ts + 16u);
    dkCmdBufSignalFence(cb, done, true);
    dkCmdBufSignalFence(cb, &g_ll.fence[s], false);
    g_ll.armed[s] = true;
    g_ll.timed[s] = made;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    dkQueueSubmitCommands(q, dkCmdBufFinishList(cb));
    dkQueueFlush(q);
    g_ll.slice = (s + 1u) % LL_SLICES;
    return made;
}
