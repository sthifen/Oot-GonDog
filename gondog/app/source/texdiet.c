#include "o2n/texdiet.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <zstd.h>

#define JRN_NAME "texture-diet.jrn"
#define LIST_NAME "texture-diet.list"
#define DONE_NAME "texture-diet.done"
#define JRN_MAGIC 0x314a54444e32324full
#define BATCH_BYTES (4u << 20)
#define BATCH_FILES 1024u
#define WINDOW (4u << 20)     /* read ahead */
#define TABLE_MAX (16u << 20)
#define PLAIN_MAX (6u << 20) /* a larger texture file is left alone: three of these at once */
#define NONE 0xFFFFFFFFu

static uint16_t rd16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static uint32_t rd32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t rd64(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }
static void wr16(uint8_t *p, uint16_t v) { memcpy(p, &v, 2); }
static void wr32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }
static void wr64(uint8_t *p, uint64_t v) { memcpy(p, &v, 8); }

static uint32_t crc32_of(uint32_t c, const void *data, size_t n)
{
    static uint32_t t[256];
    if (!t[1]) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t v = i;
            for (int k = 0; k < 8; k++) {
                v = (v >> 1) ^ (0xEDB88320u & (0u - (v & 1)));
            }
            t[i] = v;
        }
    }
    const uint8_t *p = data;
    c = ~c;
    while (n--) {
        c = t[(c ^ *p++) & 0xFF] ^ (c >> 8);
    }
    return ~c;
}

/* --- BNTX (tools/romfs-prep/diet_lib.py, diet_build.py) ---------------- */

#define TEX_MAX 64u
#define MIPS_MAX 16u

/* Block width, height and bytes of a BRTI format's high byte; bytes 0: unknown. */
static bool fmt_block(uint32_t f, uint32_t *bw, uint32_t *bh, uint32_t *bpb)
{
    static const uint8_t astc[][2] = {{4, 4}, {5, 4}, {5, 5}, {6, 5}, {6, 6}, {8, 5}, {8, 6},
                                      {8, 8}, {10, 5}, {10, 6}, {10, 8}, {10, 10}, {12, 10},
                                      {12, 12}};
    *bw = *bh = 1;
    switch (f) {
    case 0x02: *bpb = 1; return true;
    case 0x07: case 0x09: case 0x0a: *bpb = 2; return true;
    case 0x0b: case 0x0c: *bpb = 4; return true;
    case 0x1a: case 0x1d: *bw = *bh = 4; *bpb = 8; return true;
    case 0x1b: case 0x1c: case 0x1e: case 0x1f: case 0x20: *bw = *bh = 4; *bpb = 16; return true;
    default:
        if (f >= 0x2d && f <= 0x3a) {
            *bw = astc[f - 0x2d][0];
            *bh = astc[f - 0x2d][1];
            *bpb = 16;
            return true;
        }
        return false;
    }
}

typedef struct {
    uint32_t at, mips, fmt, w, h, depth, layers, blk, size, align, tdim, mipoff_p;
    uint64_t off[MIPS_MAX];
    uint32_t k;                       /* levels to take out */
    uint64_t loff[MIPS_MAX], total;   /* the whole chain's level offsets */
    uint32_t lblk[MIPS_MAX];
} Tex;

static bool chain(Tex *t)
{
    uint32_t bw, bh, bpb;
    if (!fmt_block(t->fmt >> 8, &bw, &bh, &bpb)) {
        return false;
    }
    uint64_t off = 0;
    for (uint32_t k = 0; k < t->mips; k++) {
        uint32_t w = t->w >> k ? t->w >> k : 1, h = t->h >> k ? t->h >> k : 1;
        uint64_t rows = (h + bh - 1) / bh, rb = (uint64_t)((w + bw - 1) / bw) * bpb;
        uint32_t b = t->blk & 15;
        while (b && (8ull << (b - 1)) >= rows) {
            b--;
        }
        t->loff[k] = off;
        t->lblk[k] = b;
        off += ((rb + 63) / 64) * ((rows + (8ull << b) - 1) / (8ull << b)) * (512ull << b);
    }
    t->total = off;
    return true;
}

/* A name ending in _V and two small letters: vertex animation data. */
static bool name_vat(const uint8_t *s, uint32_t n)
{
    return n >= 4 && s[n - 4] == '_' && s[n - 3] == 'V' && s[n - 2] >= 'a' && s[n - 2] <= 'z' &&
           s[n - 1] >= 'a' && s[n - 1] <= 'z';
}

static uint32_t levels_out(const Tex *t, uint32_t size)
{
    uint32_t typ = t->fmt & 0xFF, bw, bh, bpb;
    if (!fmt_block(t->fmt >> 8, &bw, &bh, &bpb) || (typ >= 3 && typ <= 5) || t->depth > 1 ||
        t->tdim != 1 || t->layers != 1 || t->mips < 2) {
        return 0;
    }
    uint32_t side = t->w > t->h ? t->w : t->h, shortest = t->w < t->h ? t->w : t->h, lim = size;
    if (size < 512 && side / shortest >= 4) { /* o2n/texlimit.h */
        uint64_t l = (uint64_t)size * (side / shortest);
        lim = l > 512 ? 512 : (uint32_t)l;
    }
    uint32_t k = 0;
    while ((side >> k) > lim && k + 1 < t->mips) {
        k++;
    }
    return k;
}

/* cap: the longest side alone decides (levels_cap), not texture_size's rule. */
static uint32_t levels_cap(const Tex *t, uint32_t cap)
{
    uint32_t side = t->w > t->h ? t->w : t->h, k = 0;
    while ((side >> k) > cap && k + 1 < t->mips) {
        k++;
    }
    return k;
}

static int64_t bntx_cut(uint8_t *d, size_t len, uint32_t size, bool cap)
{
    if (len < 0x60 || len > UINT32_MAX || memcmp(d, "BNTX", 4) != 0) {
        return -1;
    }
    uint32_t n = rd32(d + 0x24), old_rlt = rd32(d + 0x18);
    uint64_t arr = rd64(d + 0x28), data_off = rd64(d + 0x30);
    if (!n || n > TEX_MAX || arr > len || arr + 8ull * n > len || data_off > len - 0x10 ||
        old_rlt > len - 0x10 || rd32(d + 0x1C) != len || memcmp(d + old_rlt, "_RLT", 4) != 0 ||
        rd32(d + old_rlt + 4) != old_rlt) {
        return -1;
    }
    Tex *ts = calloc(n, sizeof(*ts));
    uint32_t order[TEX_MAX];
    int64_t rc = -1;
    if (!ts) {
        return -1;
    }
    uint32_t cut = 0;
    for (uint32_t i = 0; i < n; i++) {
        Tex *t = &ts[i];
        uint64_t o = rd64(d + arr + 8 * i);
        if (o > len || len - o < 0x90 || memcmp(d + o, "BRTI", 4) != 0) {
            goto out;
        }
        t->at = (uint32_t)o;
        t->mips = rd16(d + o + 0x16);
        t->fmt = rd32(d + o + 0x1C);
        t->w = rd32(d + o + 0x24);
        t->h = rd32(d + o + 0x28);
        t->depth = rd32(d + o + 0x2C);
        t->layers = rd32(d + o + 0x30);
        t->blk = rd32(d + o + 0x34);
        t->size = rd32(d + o + 0x50);
        t->align = rd32(d + o + 0x54);
        t->tdim = d[o + 0x5C];
        uint64_t name = rd64(d + o + 0x60), mp = rd64(d + o + 0x70);
        if (!t->mips || t->mips > MIPS_MAX || !t->w || !t->h || t->w > 65536 || t->h > 65536 ||
            !t->align || (t->align & (t->align - 1)) || name > len - 2 ||
            name + 2 + rd16(d + name) > len || mp > len || mp + 8ull * t->mips > len) {
            goto out;
        }
        t->mipoff_p = (uint32_t)mp;
        for (uint32_t k = 0; k < t->mips; k++) {
            t->off[k] = rd64(d + mp + 8 * k);
        }
        if (t->off[0] > old_rlt || t->size > old_rlt - t->off[0]) {
            goto out;
        }
        t->k = cap ? levels_cap(t, size)
                   : name_vat(d + name + 2, rd16(d + name)) ? 0 : levels_out(t, size);
        if (t->k) {
            if (!chain(t) || t->total != t->size) {
                goto out;
            }
            for (uint32_t k = 0; k < t->mips; k++) {
                if (t->off[k] - t->off[0] != t->loff[k]) {
                    goto out;
                }
            }
            cut++;
        }
        uint32_t j = i;
        while (j && ts[order[j - 1]].off[0] > t->off[0]) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = i;
    }
    if (!cut) {
        rc = 0;
        goto out;
    }
    uint64_t start = data_off + 0x10;
    uint32_t nsec = rd32(d + old_rlt + 8), hit = 0;
    if (ts[order[0]].off[0] != start || nsec > 64 || old_rlt + 0x10ull + 0x18ull * nsec > len) {
        goto out;
    }
    for (uint32_t i = 0; i < nsec; i++) {
        hit += rd32(d + old_rlt + 0x10 + 0x18 * i + 8) == data_off;
    }
    /* Where each goes, before anything is written: never past where it was. */
    uint64_t at = start, end = start;
    for (uint32_t i = 0; i < n; i++) {
        Tex *t = &ts[order[i]];
        uint64_t lead = t->k ? t->loff[t->k] : 0;
        at = (at + t->align - 1) & ~(uint64_t)(t->align - 1);
        if (at > t->off[0] + lead || t->off[0] < end) {
            goto out;
        }
        end = t->off[0] + t->size;
        at += t->size - lead;
    }
    end = (at + 0xFFF) & ~0xFFFull;
    if (hit != 1 || end > old_rlt) {
        goto out;
    }
    at = start;
    for (uint32_t i = 0; i < n; i++) {
        Tex *t = &ts[order[i]];
        uint64_t lead = t->k ? t->loff[t->k] : 0, a = (at + t->align - 1) & ~(uint64_t)(t->align - 1);
        memset(d + at, 0, a - at);
        memmove(d + a, d + t->off[0] + lead, t->size - lead);
        uint8_t *b = d + t->at;
        for (uint32_t k = 0; k < t->mips; k++) {
            uint32_t s = k + t->k < t->mips ? k + t->k : t->mips - 1;
            wr64(d + t->mipoff_p + 8 * k, a + (t->off[s] - t->off[0]) - lead);
        }
        if (t->k) {
            wr16(b + 0x16, (uint16_t)(t->mips - t->k));
            wr32(b + 0x24, t->w >> t->k ? t->w >> t->k : 1);
            wr32(b + 0x28, t->h >> t->k ? t->h >> t->k : 1);
            wr32(b + 0x34, t->lblk[t->k]);
            wr32(b + 0x50, (uint32_t)(t->size - lead));
        }
        at = a + t->size - lead;
    }
    memset(d + at, 0, end - at);
    size_t rl = len - old_rlt;
    memmove(d + end, d + old_rlt, rl);
    for (uint32_t i = 0; i < nsec; i++) {
        uint8_t *s = d + end + 0x10 + 0x18 * i;
        if (rd32(s + 8) == data_off) {
            wr32(s + 12, (uint32_t)(end - data_off));
        }
    }
    wr32(d + end + 4, (uint32_t)end);
    wr32(d + data_off + 8, (uint32_t)(end - data_off));
    wr32(d + 0x18, (uint32_t)end);
    wr32(d + 0x1C, (uint32_t)(end + rl));
    rc = (int64_t)(end + rl);
out:
    free(ts);
    return rc;
}

int64_t o2n_diet_bntx(uint8_t *d, size_t len, uint32_t size)
{
    return bntx_cut(d, len, size, false);
}

int64_t o2n_diet_bntx_cap(uint8_t *d, size_t len, uint32_t cap)
{
    return bntx_cut(d, len, cap, true);
}

/* --- the image ---------------------------------------------------------- */

typedef struct {
    uint32_t fe;       /* its entry in the file table */
    uint32_t size;     /* packed, now */
    uint64_t off;      /* in the image */
} File;

typedef struct {
    uint32_t fe, blob, p0, p1; /* p0 == 0: the size table */
    uint64_t off;
} Rec;

typedef struct {
    uint64_t magic, image;
    uint32_t n, blobs, crc, pad;
} JrnHead;

typedef struct {
    const O2nDietIo *io;
    const char *dir;
    uint8_t *ft, *dt;                 /* the image's file and directory tables */
    uint64_t ft_at, ft_n, dt_n, data;
    uint8_t *win;                     /* read ahead */
    uint64_t win_at;
    size_t win_n;
    Rec *rec;
    uint8_t *blob;
    uint32_t nrec, blobs;
    char *err;
    size_t errsz;
} Run;

static int fail(Run *r, const char *what)
{
    snprintf(r->err, r->errsz, "%s", what);
    return O2N_DIET_ERROR;
}

static void path_of(char *out, size_t n, const char *dir, const char *name)
{
    snprintf(out, n, "%s/%s", dir, name);
}

static bool sync_close(FILE *f)
{
    bool ok = fflush(f) == 0 && !ferror(f);
    ok = fsync(fileno(f)) == 0 && ok;
    return fclose(f) == 0 && ok;
}

bool o2n_diet_pending(const char *dir)
{
    char p[512];
    path_of(p, sizeof(p), dir, JRN_NAME);
    FILE *f = fopen(p, "rb");
    if (f) {
        fclose(f);
    }
    return f != NULL;
}

/* The journal's records into the image, then into the list, then gone. */
static int jrn_apply(Run *r, const Rec *rec, uint32_t n, const uint8_t *blob)
{
    const O2nDietIo *io = r->io;
    uint64_t at = 0;
    uint32_t lo = NONE, hi = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (rec[i].fe > r->ft_n || r->ft_n - rec[i].fe < 0x20 || rec[i].off > io->size ||
            rec[i].blob > io->size - rec[i].off) {
            return fail(r, "The recovery file belongs to a different game image.");
        }
        if (io->write(io->ctx, rec[i].off, blob + at, rec[i].blob)) {
            return fail(r, "Could not save the game files.");
        }
        at += rec[i].blob;
        wr64(r->ft + rec[i].fe + 0x10, rec[i].blob);
        lo = rec[i].fe < lo ? rec[i].fe : lo;
        hi = rec[i].fe > hi ? rec[i].fe : hi;
    }
    if (n && io->write(io->ctx, r->ft_at + lo, r->ft + lo, hi - lo + 0x20)) {
        return fail(r, "Could not save the file table for this game.");
    }
    if (io->flush(io->ctx)) {
        return fail(r, "Could not save the game files.");
    }
    char p[512];
    path_of(p, sizeof(p), r->dir, LIST_NAME);
    FILE *f = fopen(p, "ab");
    if (!f) {
        return fail(r, "Could not save the texture list.");
    }
    for (uint32_t i = 0; i < n; i++) {
        if (rec[i].p0) {
            uint32_t v[3] = {rec[i].fe, rec[i].p0, rec[i].p1};
            fwrite(v, sizeof(v), 1, f);
        }
    }
    if (!sync_close(f)) {
        return fail(r, "Could not save the texture list.");
    }
    path_of(p, sizeof(p), r->dir, JRN_NAME);
    return remove(p) == 0 ? 0 : fail(r, "Could not remove the recovery file.");
}

static int batch_commit(Run *r)
{
    if (!r->nrec) {
        return 0;
    }
    JrnHead h = {JRN_MAGIC, r->io->size, r->nrec, r->blobs, 0, 0};
    h.crc = crc32_of(crc32_of(0, r->rec, r->nrec * sizeof(Rec)), r->blob, r->blobs);
    char p[512];
    path_of(p, sizeof(p), r->dir, JRN_NAME);
    FILE *f = fopen(p, "wb");
    if (!f) {
        return fail(r, "Could not save the recovery file.");
    }
    bool ok = fwrite(&h, sizeof(h), 1, f) == 1 &&
              fwrite(r->rec, sizeof(Rec), r->nrec, f) == r->nrec &&
              fwrite(r->blob, 1, r->blobs, f) == r->blobs;
    if (!sync_close(f) || !ok) {
        remove(p);
        return fail(r, "Could not save the recovery file. Check the free space on the SD card.");
    }
    int rc = jrn_apply(r, r->rec, r->nrec, r->blob);
    r->nrec = r->blobs = 0;
    return rc;
}

/* A journal an interrupted run left: applied when whole; a broken one never
   reached the image. */
static int jrn_replay(Run *r)
{
    char p[512];
    path_of(p, sizeof(p), r->dir, JRN_NAME);
    FILE *f = fopen(p, "rb");
    if (!f) {
        return 0;
    }
    JrnHead h;
    bool ok = fread(&h, sizeof(h), 1, f) == 1 && h.magic == JRN_MAGIC && h.n <= BATCH_FILES &&
              h.blobs <= BATCH_BYTES && fread(r->rec, sizeof(Rec), h.n, f) == h.n &&
              fread(r->blob, 1, h.blobs, f) == h.blobs &&
              crc32_of(crc32_of(0, r->rec, h.n * sizeof(Rec)), r->blob, h.blobs) == h.crc;
    uint64_t sum = 0;
    for (uint32_t i = 0; ok && i < h.n; i++) {
        sum += r->rec[i].blob;
    }
    fclose(f);
    if (!ok || sum != h.blobs) {
        return remove(p) == 0 ? 0 : fail(r, "Could not remove the damaged recovery file.");
    }
    if (h.image != r->io->size) {
        return fail(r, "The recovery file belongs to a different game image.");
    }
    return jrn_apply(r, r->rec, h.n, r->blob);
}

static int batch_add(Run *r, const File *f, uint32_t p0, uint32_t p1, const uint8_t *b, uint32_t n)
{
    if (r->nrec == BATCH_FILES || r->blobs + n > BATCH_BYTES) {
        int rc = batch_commit(r);
        if (rc) {
            return rc;
        }
    }
    if (n > BATCH_BYTES) {
        return fail(r, "A texture file is too large to process.");
    }
    r->rec[r->nrec++] = (Rec){f->fe, n, p0, p1, f->off};
    memcpy(r->blob + r->blobs, b, n);
    r->blobs += n;
    return 0;
}

static const uint8_t *image_bytes(Run *r, uint64_t off, uint32_t n)
{
    if (off < r->win_at || off + n > r->win_at + r->win_n) {
        uint64_t left = r->io->size - off;
        size_t want = left < WINDOW ? (size_t)left : WINDOW;
        r->win_n = 0;
        if (n > want || r->io->read(r->io->ctx, off, r->win, want)) {
            return NULL;
        }
        r->win_at = off;
        r->win_n = want;
    }
    return r->win + (off - r->win_at);
}

static uint8_t *load_at(const O2nDietIo *io, uint64_t off, uint64_t n)
{
    if (!n || n > (256u << 20) || off > io->size || n > io->size - off) {
        return NULL;
    }
    uint8_t *b = malloc(n);
    if (b && io->read(io->ctx, off, b, n)) {
        free(b);
        b = NULL;
    }
    return b;
}

static bool ends(const uint8_t *s, uint32_t n, const char *e)
{
    size_t m = strlen(e);
    return n >= m && memcmp(s + n - m, e, m) == 0;
}

/* A file's path in the image; 0 when it does not fit or the table is odd. */
static size_t file_path(const Run *r, uint32_t fe, char *out, size_t cap)
{
    char tmp[1024];
    size_t at = sizeof(tmp);
    uint32_t n = rd32(r->ft + fe + 0x1C), dir = rd32(r->ft + fe);
    const uint8_t *s = r->ft + fe + 0x20;
    for (uint32_t depth = 0; depth < 32; depth++) {
        if (n + 1 > at) {
            return 0;
        }
        at -= n;
        memcpy(tmp + at, s, n);
        if (!dir) {
            size_t len = sizeof(tmp) - at;
            if (len + 1 > cap) {
                return 0;
            }
            memcpy(out, tmp + at, len);
            out[len] = 0;
            return len;
        }
        if (dir > r->dt_n || r->dt_n - dir < 0x18) {
            return 0;
        }
        n = rd32(r->dt + dir + 0x14);
        if (n > r->dt_n - dir - 0x18) {
            return 0;
        }
        s = r->dt + dir + 0x18;
        dir = rd32(r->dt + dir);
        tmp[--at] = '/';
    }
    return 0;
}

static int file_cmp(const void *a, const void *b)
{
    const File *x = a, *y = b;
    return x->off < y->off ? -1 : x->off > y->off;
}

static int list_cmp(const void *a, const void *b)
{
    const uint32_t *x = a, *y = b;
    return x[0] < y[0] ? -1 : x[0] > y[0];
}

/* plain packed as the game packs: a content size, no checksum, no dictionary. */
static size_t pack(ZSTD_CCtx *cc, int level, uint8_t *out, size_t cap, const uint8_t *in, size_t n)
{
    ZSTD_CCtx_reset(cc, ZSTD_reset_session_and_parameters);
    ZSTD_CCtx_setParameter(cc, ZSTD_c_compressionLevel, level);
    ZSTD_CCtx_setParameter(cc, ZSTD_c_contentSizeFlag, 1);
    ZSTD_CCtx_setParameter(cc, ZSTD_c_checksumFlag, 0);
    size_t z = ZSTD_compress2(cc, out, cap, in, n);
    return ZSTD_isError(z) ? 0 : z;
}

/* The size table's entries lowered by what the listed textures lost, so the
   game asks for less memory. Left as it is (which is safe) when odd. */
static int table_lower(Run *r, const File *tf, ZSTD_CCtx *cc, ZSTD_DCtx *dc, O2nDietStats *st)
{
    char p[512];
    path_of(p, sizeof(p), r->dir, LIST_NAME);
    FILE *f = fopen(p, "rb");
    if (!f) {
        return 0;
    }
    fseek(f, 0, SEEK_END);
    long bytes = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint32_t n = bytes > 0 ? (uint32_t)((size_t)bytes / 12) : 0;
    uint32_t(*list)[3] = n ? malloc((size_t)n * 12) : NULL;
    uint8_t *z = load_at(r->io, tf->off, tf->size), *t = NULL, *out = NULL;
    int rc = 0;
    bool got = list && fread(list, 12, n, f) == n;
    fclose(f);
    unsigned long long pn = z ? ZSTD_getFrameContentSize(z, tf->size) : 0;
    if (!got || !z || ZSTD_getDictID_fromFrame(z, tf->size) || pn < 22 || pn > TABLE_MAX ||
        !(t = malloc(pn)) || ZSTD_decompressDCtx(dc, t, pn, z, tf->size) != pn ||
        memcmp(t, "RESTBL", 6) != 0) {
        goto out;
    }
    uint32_t strsz = rd32(t + 10), ncrc = rd32(t + 14), nname = rd32(t + 18);
    uint64_t names = 22 + 8ull * ncrc;
    if (strsz > 1024 || names + (uint64_t)nname * (strsz + 4ull) > pn) {
        goto out;
    }
    qsort(list, n, 12, list_cmp);
    uint32_t lowered = 0;
    for (uint32_t i = 0; i < n; i++) {
        char key[1024];
        uint32_t p0 = list[i][1], p1 = list[i][2];
        if ((i && list[i][0] == list[i - 1][0]) || list[i][0] > r->ft_n - 0x20 || p1 >= p0) {
            continue;
        }
        size_t len = file_path(r, list[i][0], key, sizeof(key));
        if (len < 4) {
            continue;
        }
        if (!strcmp(key + len - 3, ".zs")) {
            key[len -= 3] = 0;
        }
        uint8_t *v = NULL;
        for (uint32_t k = 0; k < nname && !v; k++) {
            uint8_t *e = t + names + (uint64_t)k * (strsz + 4ull);
            v = len < strsz && memcmp(e, key, len + 1) == 0 ? e + strsz : NULL;
        }
        uint32_t c = crc32_of(0, key, len), a = 0, b = ncrc;
        while (!v && a < b) {
            uint32_t m = a + (b - a) / 2, e = rd32(t + 22 + 8ull * m);
            if (e == c) {
                v = t + 22 + 8ull * m + 4;
            } else if (e < c) {
                a = m + 1;
            } else {
                b = m;
            }
        }
        if (v && rd32(v) >= p0 && rd32(v) - p0 <= 0x4000) {
            wr32(v, rd32(v) - (p0 - p1));
            lowered++;
        }
    }
    if (!lowered || !(out = malloc(ZSTD_compressBound(pn)))) {
        goto out;
    }
    static const int levels[] = {6, 15, 19};
    for (uint32_t i = 0; i < 3; i++) {
        size_t zn = pack(cc, levels[i], out, ZSTD_compressBound(pn), t, pn);
        if (zn && zn <= tf->size) {
            st->table = lowered;
            rc = batch_add(r, tf, 0, 0, out, (uint32_t)zn);
            rc = rc ? rc : batch_commit(r);
            break;
        }
    }
out:
    free(list);
    free(z);
    free(t);
    free(out);
    return rc;
}

/* The marker: the size it was cut for and two files' sizes in the image, so
   that parts copied to the card again are noticed. */
static int marker_write(Run *r, uint32_t size, const uint32_t fe[2])
{
    char p[512];
    path_of(p, sizeof(p), r->dir, DONE_NAME);
    FILE *f = fopen(p, "wb");
    if (!f) {
        return fail(r, "Could not save the compression status.");
    }
    fprintf(f, "1 %u %llu", size, (unsigned long long)r->io->size);
    for (int i = 0; i < 2; i++) {
        fprintf(f, " %llu %llu", (unsigned long long)(r->ft_at + fe[i] + 0x10),
                (unsigned long long)rd64(r->ft + fe[i] + 0x10));
    }
    fprintf(f, "\n");
    if (!sync_close(f)) {
        return fail(r, "Could not save the compression status.");
    }
    path_of(p, sizeof(p), r->dir, LIST_NAME);
    remove(p);
    return 0;
}

bool o2n_diet_is_done(const O2nDietIo *io, const char *dir, uint32_t size)
{
    char p[512];
    path_of(p, sizeof(p), dir, DONE_NAME);
    FILE *f = fopen(p, "rb");
    if (!f) {
        return false;
    }
    unsigned v = 0, s = 0;
    unsigned long long img = 0, at[2] = {0, 0}, want[2] = {0, 0};
    int n = fscanf(f, "%u %u %llu %llu %llu %llu %llu", &v, &s, &img, &at[0], &want[0], &at[1],
                   &want[1]);
    fclose(f);
    if (n != 7 || v != 1 || s > size || img != io->size) {
        return false;
    }
    for (int i = 0; i < 2; i++) {
        uint8_t b[8];
        if (io->size < 8 || at[i] > io->size - 8 || io->read(io->ctx, at[i], b, 8) ||
            rd64(b) != want[i]) {
            return false;
        }
    }
    return true;
}

int o2n_diet_run(const O2nDietIo *io, const char *dir, uint32_t size, O2nDietProgress progress,
                 void *pctx, O2nDietStats *st, char *err, size_t errsz)
{
    Run r = {.io = io, .dir = dir, .err = err, .errsz = errsz};
    File *fs = NULL;
    uint8_t h[0x50], *plain = NULL, *back = NULL, *packed = NULL;
    size_t cap = 0;
    ZSTD_CCtx *cc = NULL;
    ZSTD_DCtx *dc = NULL;
    int rc = O2N_DIET_ERROR;
    memset(st, 0, sizeof(*st));
    if (io->size < sizeof(h) || io->read(io->ctx, 0, h, sizeof(h)) || rd64(h) != 0x50) {
        return fail(&r, "The game files do not form a valid RomFS image.");
    }
    r.ft_at = rd64(h + 0x38);
    r.ft_n = rd64(h + 0x40);
    r.dt_n = rd64(h + 0x20);
    r.data = rd64(h + 0x48);
    r.dt = load_at(io, rd64(h + 0x18), r.dt_n);
    r.ft = r.ft_n >= 0x20 ? load_at(io, r.ft_at, r.ft_n) : NULL;
    r.win = malloc(WINDOW);
    r.rec = malloc(BATCH_FILES * sizeof(Rec));
    r.blob = malloc(BATCH_BYTES);
    cc = ZSTD_createCCtx();
    dc = ZSTD_createDCtx();
    if (!r.dt || !r.ft || !r.win || !r.rec || !r.blob || !cc || !dc) {
        fail(&r, "Could not load the game files. Check the files and available memory.");
        goto out;
    }
    if (jrn_replay(&r)) {
        goto out;
    }
    uint32_t n = 0, nmax = 0;
    File table = {NONE, 0, 0};
    uint64_t total = 0, done = 0;
    for (uint64_t e = 0; e + 0x20 <= r.ft_n;) {
        uint32_t len = rd32(r.ft + e + 0x1C);
        uint64_t off = rd64(r.ft + e + 8), sz = rd64(r.ft + e + 0x10);
        const uint8_t *s = r.ft + e + 0x20;
        if (len > r.ft_n - e - 0x20) {
            fail(&r, "The file table for this game is damaged.");
            goto out;
        }
        bool in = r.data <= io->size && off <= io->size - r.data && sz <= io->size - r.data - off;
        File one = {(uint32_t)e, (uint32_t)sz, r.data + off};
        if (in && sz <= TABLE_MAX && ends(s, len, ".rsizetable.zs")) {
            table = one;
        } else if (in && sz >= 16 && sz <= WINDOW && ends(s, len, ".bntx.zs")) {
            if (n == nmax) {
                nmax = nmax ? nmax * 2 : 4096;
                File *g = realloc(fs, nmax * sizeof(*fs));
                if (!g) {
                    fail(&r, "There is not enough memory to continue.");
                    goto out;
                }
                fs = g;
            }
            fs[n++] = one;
            total += sz;
        }
        e += 0x20 + ((len + 3ull) & ~3ull);
    }
    if (!n) {
        fail(&r, "No textures were found in the game files.");
        goto out;
    }
    qsort(fs, n, sizeof(*fs), file_cmp);
    uint32_t mark[2] = {fs[0].fe, fs[n - 1].fe};
    for (uint32_t i = 0; i < n; i++) {
        if ((i & 15) == 0 && progress && !progress(pctx, done, total)) {
            rc = batch_commit(&r) ? O2N_DIET_ERROR : O2N_DIET_STOPPED;
            goto out;
        }
        done += fs[i].size;
        st->files++;
        const uint8_t *z = image_bytes(&r, fs[i].off, fs[i].size);
        if (!z) {
            fail(&r, "Could not read the game files.");
            goto out;
        }
        unsigned long long pn = ZSTD_getFrameContentSize(z, fs[i].size);
        if (pn != ZSTD_CONTENTSIZE_ERROR && pn != ZSTD_CONTENTSIZE_UNKNOWN && pn > PLAIN_MAX) {
            continue;
        }
        if (pn < 0x60 || pn > PLAIN_MAX || ZSTD_getDictID_fromFrame(z, fs[i].size)) {
            st->odd++;
            continue;
        }
        if (pn > cap) {
            free(plain);
            free(back);
            free(packed);
            cap = pn + (1u << 20);
            plain = malloc(cap);
            back = malloc(cap);
            packed = malloc(ZSTD_compressBound(cap));
            if (!plain || !back || !packed) {
                fail(&r, "There is not enough memory to continue.");
                goto out;
            }
        }
        if (ZSTD_decompressDCtx(dc, plain, cap, z, fs[i].size) != pn) {
            st->odd++;
            continue;
        }
        int64_t m = o2n_diet_bntx(plain, pn, size);
        if (m <= 0) {
            st->odd += m < 0;
            continue;
        }
        size_t zn = pack(cc, 6, packed, ZSTD_compressBound(cap), plain, (size_t)m);
        if (zn > fs[i].size) { /* a tiny file */
            zn = pack(cc, 19, packed, ZSTD_compressBound(cap), plain, (size_t)m);
        }
        if (!zn || zn > fs[i].size || ZSTD_decompressDCtx(dc, back, cap, packed, zn) != (size_t)m ||
            memcmp(back, plain, (size_t)m) != 0) {
            st->odd++;
            continue;
        }
        if (batch_add(&r, &fs[i], (uint32_t)pn, (uint32_t)m, packed, (uint32_t)zn)) {
            goto out;
        }
        if (!st->cut++) {
            mark[0] = fs[i].fe;
        }
        mark[1] = fs[i].fe;
        st->plain0 += pn;
        st->plain1 += (uint64_t)m;
    }
    if (batch_commit(&r)) {
        goto out;
    }
    /* The size table's packing takes the most memory: room for it. */
    free(r.win);
    free(fs);
    free(plain);
    free(back);
    free(packed);
    r.win = plain = back = packed = NULL;
    fs = NULL;
    ZSTD_freeCCtx(cc);
    cc = ZSTD_createCCtx();
    if (!cc) {
        fail(&r, "There is not enough memory to continue.");
        goto out;
    }
    if ((table.fe != NONE && table_lower(&r, &table, cc, dc, st)) ||
        marker_write(&r, size, mark)) {
        goto out;
    }
    if (progress) {
        progress(pctx, total, total);
    }
    rc = O2N_DIET_DONE;
out:
    ZSTD_freeCCtx(cc);
    ZSTD_freeDCtx(dc);
    free(r.ft);
    free(r.dt);
    free(r.win);
    free(r.rec);
    free(r.blob);
    free(fs);
    free(plain);
    free(back);
    free(packed);
    return rc;
}

/* --- baked light probes ------------------------------------------------- */

int32_t o2n_diet_probe_table(uint8_t *m, size_t len)
{
    if (len < 128 || len > (1u << 20) || rd32(m) != 2 || rd32(m + 44) != 32) {
        return -1;
    }
    const uint64_t x = rd32(m + 32), y = rd32(m + 36), z = rd32(m + 40);
    if (!x || !y || !z || x > 4096 || y > 4096 || z > 4096 || x * y * z * 16 + 128 != len) {
        return -1;
    }
    /* A block: its finest level (0 to 2, 3 to 5: none of its own), then zeros. */
    for (size_t i = 128; i < len; i += 16) {
        if (rd32(m + i) > 5 || rd32(m + i + 4) || rd32(m + i + 8) || rd32(m + i + 12)) {
            return -1;
        }
    }
    int32_t n = 0;
    for (size_t i = 128; i < len; i += 16) {
        if (!rd32(m + i)) {
            wr32(m + i, 1);
            n++;
        }
    }
    if (n) {
        wr32(m + 64, 8); /* the most probes of the finest level: the least there is */
    }
    return n;
}

static bool probe_zone(const char *path)
{
    static const char *const zones[] = {
        "HyruleField", "GerudoFortress", "GerudoValley", "DeathMountainTrail", "HountedWasteland",
        "DesertColossus", "ZoraRiver", "ZoraFountain", "SacredForestMeadow", "KokiriForest",
        "LostWood", "Graveyard", "KakarikoVillage", "HyruleCastle", "DeathMountainCrater",
        "Market"};
    static const char root[] = "Bake/Probe/Scene/";
    if (strncmp(path, root, sizeof(root) - 1)) {
        return false;
    }
    for (size_t i = 0; i < sizeof(zones) / sizeof(zones[0]); i++) {
        if (!strncmp(path + sizeof(root) - 1, zones[i], strlen(zones[i]))) {
            return true;
        }
    }
    return false;
}

/* The zstd dictionary id out of the unpacked Pack/ZsDic.pack (SARC). */
static const uint8_t *sarc_dict(const uint8_t *b, size_t n, uint32_t id, size_t *len)
{
    if (n < 0x20 || memcmp(b, "SARC", 4) || memcmp(b + 0x14, "SFAT", 4)) {
        return NULL;
    }
    const uint64_t data = rd32(b + 0xC);
    const uint32_t count = rd16(b + 0x1A);
    if (data > n || 0x20 + 16ull * count > n) {
        return NULL;
    }
    for (uint32_t i = 0; i < count; i++) {
        const uint64_t s = data + rd32(b + 0x28 + 16 * i), e = data + rd32(b + 0x2C + 16 * i);
        if (s < e && e <= n && ZSTD_getDictID_fromDict(b + s, e - s) == id) {
            *len = e - s;
            return b + s;
        }
    }
    return NULL;
}

/* How long the file of sz bytes at off (in the data) may grow: files start at
   multiples of 16, the bytes up to the next one are nobody's. sz when they are not. */
static uint32_t slot_room(const Run *r, uint64_t off, uint32_t sz)
{
    const uint64_t end = off + ((sz + 15ull) & ~15ull);
    if ((off & 15) || end > r->io->size - r->data) {
        return sz;
    }
    for (uint64_t e = 0; e + 0x20 <= r->ft_n;) {
        const uint64_t at = rd64(r->ft + e + 8), n = rd64(r->ft + e + 0x10);
        if (n && at >= off + sz && at < end) {
            return sz;
        }
        e += 0x20 + ((rd32(r->ft + e + 0x1C) + 3ull) & ~3ull);
    }
    return (uint32_t)(end - off);
}

int o2n_diet_lights(const O2nDietIo *io, const char *dir, uint32_t *changed, uint32_t *left,
                    char *err, size_t errsz)
{
    Run r = {.io = io, .dir = dir, .err = err, .errsz = errsz};
    uint8_t h[0x50], *dz = NULL, *dics = NULL;
    size_t dn = 0;
    ZSTD_CCtx *cc = NULL;
    ZSTD_DCtx *dc = NULL;
    int rc = O2N_DIET_ERROR;
    *changed = *left = 0;
    if (io->size < sizeof(h) || io->read(io->ctx, 0, h, sizeof(h)) || rd64(h) != 0x50) {
        return fail(&r, "The game files do not form a valid RomFS image.");
    }
    char list[512];
    path_of(list, sizeof(list), dir, LIST_NAME);
    FILE *lf = fopen(list, "rb");
    const bool had_list = lf != NULL; /* textures left half way: theirs */
    if (lf) {
        fclose(lf);
    }
    r.ft_at = rd64(h + 0x38);
    r.ft_n = rd64(h + 0x40);
    r.dt_n = rd64(h + 0x20);
    r.data = rd64(h + 0x48);
    r.dt = load_at(io, rd64(h + 0x18), r.dt_n);
    r.ft = r.ft_n >= 0x20 ? load_at(io, r.ft_at, r.ft_n) : NULL;
    r.rec = malloc(BATCH_FILES * sizeof(Rec));
    r.blob = malloc(BATCH_BYTES);
    cc = ZSTD_createCCtx();
    dc = ZSTD_createDCtx();
    if (!r.dt || !r.ft || !r.rec || !r.blob || !cc || !dc) {
        fail(&r, "Could not load the game files. Check the files and available memory.");
        goto out;
    }
    if (jrn_replay(&r)) {
        goto out;
    }
    /* Twice over the files: the dictionaries, then the tables. */
    for (int pass = 0; pass < 2; pass++) {
        for (uint64_t e = 0; e + 0x20 <= r.ft_n;) {
            const uint32_t len = rd32(r.ft + e + 0x1C);
            const uint64_t off = rd64(r.ft + e + 8), sz = rd64(r.ft + e + 0x10);
            const uint8_t *s = r.ft + e + 0x20;
            if (len > r.ft_n - e - 0x20) {
                fail(&r, "The file table for this game is damaged.");
                goto out;
            }
            const File f = {(uint32_t)e, (uint32_t)sz, r.data + off};
            char path[1024];
            const bool named = pass ? ends(s, len, "meta.bkprmb.zs") : ends(s, len, "ZsDic.pack.zs");
            e += 0x20 + ((len + 3ull) & ~3ull);
            if (!named || sz < 16 || sz > (16u << 20) || r.data > io->size ||
                off > io->size - r.data || sz > io->size - r.data - off ||
                !file_path(&r, f.fe, path, sizeof(path))) {
                continue;
            }
            if (!pass) {
                if (dics || strcmp(path, "Pack/ZsDic.pack.zs") || !(dz = load_at(io, f.off, sz))) {
                    continue;
                }
                const unsigned long long pn = ZSTD_getFrameContentSize(dz, sz);
                if (pn && pn <= (32u << 20) && (dics = malloc(pn))) {
                    dn = ZSTD_decompressDCtx(dc, dics, pn, dz, sz) == pn ? pn : 0;
                }
                continue;
            }
            if (!probe_zone(path)) {
                continue;
            }
            uint8_t *z = load_at(io, f.off, sz), *m = NULL, *back = NULL, *out = NULL;
            const unsigned long long pn = z ? ZSTD_getFrameContentSize(z, sz) : 0;
            const uint32_t id = z ? ZSTD_getDictID_fromFrame(z, sz) : 0;
            size_t kn = 0, zn = 0;
            const uint8_t *dic = id && dics ? sarc_dict(dics, dn, id, &kn) : NULL;
            bool add = pn >= 128 && pn <= (1u << 20) && (!id || dic) && (m = malloc(pn)) &&
                       (back = malloc(pn)) && (out = malloc(ZSTD_compressBound(pn))) &&
                       ZSTD_decompress_usingDict(dc, m, pn, z, sz, dic, kn) == pn &&
                       o2n_diet_probe_table(m, pn) > 0;
            /* The level that packs it smallest: these are files of 60 to 220
               bytes, and one byte more than before is one too many. First as
               small as it was, then into the padding behind it. */
            static const int levels[] = {19, 15, 11, 10, 8, 7, 6, 3};
            const uint32_t nl = sizeof(levels) / sizeof(levels[0]);
            const uint32_t room = add ? slot_room(&r, off, (uint32_t)sz) : 0;
            bool fits = false;
            for (uint32_t l = 0; add && !fits && l < 2 * nl; l++) {
                const uint32_t most = l < nl ? (uint32_t)sz : room;
                ZSTD_CCtx_reset(cc, ZSTD_reset_session_and_parameters);
                ZSTD_CCtx_setParameter(cc, ZSTD_c_compressionLevel, levels[l % nl]);
                ZSTD_CCtx_setParameter(cc, ZSTD_c_contentSizeFlag, 1);
                ZSTD_CCtx_setParameter(cc, ZSTD_c_checksumFlag, 0);
                ZSTD_CCtx_setParameter(cc, ZSTD_c_dictIDFlag, 1);
                if (dic && ZSTD_isError(ZSTD_CCtx_loadDictionary(cc, dic, kn))) {
                    break;
                }
                zn = ZSTD_compress2(cc, out, ZSTD_compressBound(pn), m, pn);
                fits = !ZSTD_isError(zn) && zn <= most && ZSTD_getDictID_fromFrame(out, zn) == id &&
                       ZSTD_decompress_usingDict(dc, back, pn, out, zn, dic, kn) == pn &&
                       !memcmp(back, m, pn);
            }
            *left += add && !fits;
            add = fits;
            const int bad = add ? batch_add(&r, &f, 0, 0, out, (uint32_t)zn) : 0;
            *changed += add && !bad;
            free(z);
            free(m);
            free(back);
            free(out);
            if (bad) {
                goto out;
            }
        }
    }
    rc = batch_commit(&r) ? O2N_DIET_ERROR : O2N_DIET_DONE;
    if (rc == O2N_DIET_DONE && !had_list) {
        remove(list); /* the journal's, empty: no texture went into it */
    }
out:
    ZSTD_freeCCtx(cc);
    ZSTD_freeDCtx(dc);
    free(r.ft);
    free(r.dt);
    free(r.rec);
    free(r.blob);
    free(dz);
    free(dics);
    return rc;
}
