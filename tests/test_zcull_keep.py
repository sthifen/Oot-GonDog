"""nvn_dk.c zc_*: random binds, clears, copies, draws, pixel modes and switches; the active Zcull region must
describe the bound depth target. The control (a copy that nobody tells) must fail."""
import os, re, subprocess, sys, tempfile
T = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
s = open(T + '/src/runtime/nvn_dk.c').read()
a = s.index('#define ZC_FORMAT'); b = s.index('/* --- gpu_compression ---')
C = r'''
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define O2N_INFO(...) ((void)0)
#define NVN_VIEW_LEVELS 1
#define NVN_VIEW_LAYERS 2
#define NVN_TARGET_2D 0
enum { DkImageFormat_ZF32, DkMsMode_1x };
typedef int DkCmdBuf, DkDevice, DkImageFormat, DkMsMode;
typedef struct { uint32_t set, base_level, min_layer; } NvnView;
typedef struct { uint32_t tex; NvnView view; } RecTarget;
typedef struct { bool ok, buffer; uint32_t format, target, samples, width, height, gen; } NvnTexHost;
typedef struct { struct { RecTarget depth; } last_rt; bool have_rt, ms_multi, half, have_sc0; struct { uint32_t x, y, width, height; } sc0; } NvnReplayState;
typedef struct { NvnReplayState rs; DkCmdBuf cb; } NvnQueueHost;
static struct { DkDevice dev; } g_nvn;
static NvnTexHost H[6];
static const NvnTexHost *nvn_tex_host(uint32_t t) { return &H[t]; }
static void _ZN2dk6detail6Device20calcZcullStorageInfoERNS0_16ZcullStorageInfoEjjj13DkImageFormat8DkMsMode(DkDevice d, uint32_t *z, uint32_t w, uint32_t h, uint32_t n, int f, int m) { z[0] = w; z[1] = h; }
/* The GPU: what region 0 holds. know: tiles say something; of: the picture (a number per depth content). */
static struct { bool active, know, half; long of; } R = {.active = true};
static uint32_t cfg_w;
static void o2nCmdBufSetMethod3D(DkCmdBuf c, uint32_t m, uint32_t v)
{
    if (m == 0x564) R.active = v == 0;
    if (m == 0x4B2 && v == 0x19 && R.active) R.know = false;
    if (m == 0x1F0) cfg_w = v;
}
''' + s[a:b] + r'''
static long V[6], nv = 1;
int main(int argc, char **argv)
{
    const bool control = argc > 1;
    static NvnQueueHost q;
    long uses = 0, shared = 0, bad = 0;
    srand(5);
    g_zc.q = &q; g_zc.active = true; g_zc_on = g_zc_share = true;
    for (int i = 1; i < 6; i++) H[i] = (NvnTexHost){true, false, i == 5 ? 0x32 : 0x34, 0, 1, i == 4 ? 512 : 1024, 576, 1}, V[i] = nv++;
    q.rs.have_rt = q.rs.have_sc0 = true; q.rs.sc0.width = q.rs.sc0.height = 0xFFFF;
    long frame_copy[6] = {0};
    for (long n = 0; n < 3000000; n++) {
        const uint32_t t = q.rs.last_rt.depth.tex;
        const int o = rand() % 40;
        if (o < 6) { /* bind: the pixel mode goes back first, as OP_RENDER_TARGETS does */
            if (q.rs.half) { zc_idle(0); q.rs.half = false; }
            zc_idle(0);
            const uint32_t to = rand() % 6;
            if (R.active && to != t) R.know = false; /* deko3d's macro */
            q.rs.last_rt.depth.tex = to;
        } else if (o < 8) {
            zc_idle(0); q.rs.half = !q.rs.half;
        } else if (o == 8) {
            q.rs.sc0.width = rand() % 2 ? 0xFFFF : 100;
        } else if (o < 11) { /* a clear, maybe left out by the render condition */
            if (!t) continue;
            zc_use(&q, true);
            if (rand() % 2) {
                V[t] = nv++;
                if (R.active) { R.of = V[t]; /* a whole clear is the same in either mode; a part keeps the rest */ }
            }
            if (R.active && R.of != V[t] && R.know) bad++;
        } else if (o < 13) { /* copy */
            RecTarget s = {.tex = 1 + rand() % 5}, d = {.tex = 1 + rand() % 5};
            if (s.tex == d.tex) continue;
            const bool all = rand() % 4 && H[s.tex].width == H[d.tex].width && H[s.tex].format == H[d.tex].format;
            V[d.tex] = all ? V[s.tex] : nv++;
            if (!control) zc_written(&q, &d, &s, all);
        } else if (o == 13 && rand() % 8 == 0) {
            zc_present();
        } else if (o == 14 && rand() % 20 == 0) {
            g_zc_on = rand() % 2; g_zc.sure = false;
        } else if (o == 15 && rand() % 20 == 0) {
            g_zc_share = rand() % 2; g_zc.sure = false;
        } else if (o == 16 && rand() % 50 == 0) {
            H[1 + rand() % 5].gen++;
        } else if (t) { /* a draw */
            zc_use(&q, false);
            if (R.active) {
                uses++;
                shared += g_zc.held;
                if (cfg_w != H[t].width || t == 5 || !g_zc_on) bad++;
                if (R.know && (R.of != V[t] || R.half != q.rs.half)) bad++;
            }
            const bool w = rand() % 2;
            if (w) V[t] = nv++;
            if (R.active) { R.know = true; R.of = V[t]; R.half = q.rs.half; }
        }
    }
    printf("%ld draws with the region, %ld on a copy, %ld wrong\n", uses, shared, bad);
    return control ? bad == 0 : bad != 0 || shared < 1000;
}
'''
d = tempfile.mkdtemp(); open(d + '/t.c', 'w').write(C)
subprocess.run(['cc', '-O1', '-w', '-fsanitize=undefined,address', '-o', d + '/t', d + '/t.c'], check=True)
r = [subprocess.run([d + '/t', *x], capture_output=True, text=True) for x in ([], ['control'])]
for x in r: print(x.stdout.strip(), x.stderr[-300:])
sys.exit(any(x.returncode for x in r) or print('ok') or 0)
