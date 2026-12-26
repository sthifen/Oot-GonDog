#pragma once
/*
 * The texture diet on the console: once, before the game starts, the levels
 * texture_size never draws are taken out of the textures in the game's RomFS
 * image (o2n/romfs.h), in place. The game then neither reads nor keeps them.
 * The same rule and result as tools/romfs-prep/diet_build.py with
 * O2N_DIET_DRAWN (which this is a port of): 2D textures with mip levels only,
 * and the levels kept are the game's own bytes.
 *
 * Power loss: every change goes to a journal first (whole and checked), then
 * to the image; the next start applies a whole journal again and drops a
 * broken one. The size table is lowered last, when every texture is cut.
 * Portable (zstd and stdio): tested on the host.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    void *ctx;
    uint64_t size; /* of the image */
    /* 0, or an error; off + n never passes size. */
    int (*read)(void *ctx, uint64_t off, void *buf, size_t n);
    int (*write)(void *ctx, uint64_t off, const void *buf, size_t n);
    int (*flush)(void *ctx);
} O2nDietIo;

typedef struct {
    uint32_t files, cut;       /* texture files looked at, and made smaller */
    uint32_t odd;              /* left alone: not as this expects them */
    uint32_t table;            /* size table entries lowered */
    uint64_t plain0, plain1;   /* bytes of the files made smaller, unpacked */
} O2nDietStats;

/* done and total in bytes; false stops at the next safe point. */
typedef bool (*O2nDietProgress)(void *ctx, uint64_t done, uint64_t total);

enum { O2N_DIET_ERROR = -1, O2N_DIET_DONE = 0, O2N_DIET_STOPPED = 1 };

/* Whether the image was cut for this size already (dir's marker, checked
   against the image itself, so parts copied again count as uncut). */
bool o2n_diet_is_done(const O2nDietIo *io, const char *dir, uint32_t size);

/* Whether a journal waits in dir: the image may be half written and the game
   must not start before o2n_diet_run. */
bool o2n_diet_pending(const char *dir);

/* Cuts the image for texture_size = size (128 or 256). dir: a folder for the
   journal, the list and the marker. */
int o2n_diet_run(const O2nDietIo *io, const char *dir, uint32_t size, O2nDietProgress progress,
                 void *pctx, O2nDietStats *st, char *err, size_t errsz);

/* The baked light probes outdoors without their finest level (32^3 cells a
   block, most of the memory they take): the tables Bake/Probe/Scene/<zone>/
   meta.bkprmb.zs then name the next level, as the game's own do where there is
   no finer one. A few hundred bytes in place, through the same journal; run it
   after o2n_diet_run is done. Again on a changed image it finds nothing. *changed:
   the tables written; *left: those that found no room and stay as they were. */
int o2n_diet_lights(const O2nDietIo *io, const char *dir, uint32_t *changed, uint32_t *left,
                    char *err, size_t errsz);

/* One unpacked table, in place: the blocks changed, or -1 when it is not as
   expected (m is then unchanged). */
int32_t o2n_diet_probe_table(uint8_t *m, size_t len);

/* One unpacked BNTX, in place: its new length, 0 when nothing goes, or -1
   when it is not as expected (d is then unchanged). */
int64_t o2n_diet_bntx(uint8_t *d, size_t len, uint32_t size);
