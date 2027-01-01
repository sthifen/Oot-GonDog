#include "o2n/bundle.h"

#include <switch.h>

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "o2n/config.h"
#include "o2n/log.h"
#include "o2n/util.h"

static bool g_on;
static FsStorage g_img_storage;
static uint64_t g_img_base, g_img_size;
static uint64_t g_id;
static Result g_rc = 0;
static const char *g_what = "not looked for";
static uint32_t g_seeded, g_seed_failed;

#define EXTRA_DEV "o2nx"
#define EXTRA_ROOT EXTRA_DEV ":"
#define STAMP "nsp-version.txt"
static bool g_x_on, g_any;
static FsStorage g_x_storage;
static uint64_t g_x_id;
static Result g_x_rc;
static const char *g_x_what = "not looked for";
static char g_x_build[40];
static uint32_t g_replaced;

/* The root file `name` in the RomFS of storage st: its offset in the
   storage and its size. */
static bool root_file(FsStorage *st, const char *name, uint64_t *at, uint64_t *size)
{
    uint8_t h[0x50];
    if (R_FAILED(fsStorageRead(st, 0, h, sizeof(h))) || o2n_rd64(h) != sizeof(h)) {
        return false;
    }
    const uint64_t tab = o2n_rd64(h + 0x38), n = o2n_rd64(h + 0x40), data = o2n_rd64(h + 0x48);
    if (n < 0x20 || n > (1u << 20)) {
        return false;
    }
    uint8_t *t = malloc(n);
    bool found = false;
    if (t && R_SUCCEEDED(fsStorageRead(st, (s64)tab, t, n))) {
        const size_t want = strlen(name);
        for (uint64_t e = 0; !found && e + 0x20 <= n;) {
            const uint32_t len = o2n_rd32(t + e + 0x1C);
            if (len > n - e - 0x20) {
                break;
            }
            if (o2n_rd32(t + e) == 0 && len == want && memcmp(t + e + 0x20, name, len) == 0) {
                *at = data + o2n_rd64(t + e + 8);
                *size = o2n_rd64(t + e + 0x10);
                found = true;
            }
            e += 0x20 + (((uint64_t)len + 3) & ~3ull);
        }
    }
    free(t);
    return found;
}

bool o2n_bundle_start(uint64_t pid)
{
    static const NcmStorageId k_where[] = {NcmStorageId_None, NcmStorageId_SdCard,
                                           NcmStorageId_BuiltInUser};
    g_id = pid + 0x1001;
    g_what = "not installed";
    for (size_t i = 0; i < O2N_ARRAY_SIZE(k_where); i++) {
        FsStorage st;
        g_rc = fsOpenDataStorageByDataId(&st, g_id, k_where[i]);
        if (R_FAILED(g_rc)) {
            continue;
        }
        g_any = true;
        uint8_t head[4] = {0};
        s64 total = 0;
        if (!root_file(&st, O2N_BUNDLE_IMAGE, &g_img_base, &g_img_size) ||
            R_FAILED(fsStorageGetSize(&st, &total)) || (uint64_t)total < g_img_base ||
            (uint64_t)total - g_img_base < g_img_size ||
            R_FAILED(fsStorageRead(&st, (s64)g_img_base, head, sizeof(head))) ||
            o2n_rd32(head) != 0x50) {
            g_what = "installed, but its " O2N_BUNDLE_IMAGE " cannot be read";
            fsStorageClose(&st);
            continue;
        }
        g_rc = romfsMountFromDataArchive(g_id, k_where[i], O2N_BUNDLE_DEV);
        if (R_FAILED(g_rc)) {
            g_what = "installed, but it cannot be mounted";
            fsStorageClose(&st);
            continue;
        }
        g_img_storage = st;
        g_what = "mounted";
        g_on = true;
        return true;
    }
    return false;
}

/* The first line of a file, without its end. */
static bool first_line(const char *path, char *out, size_t outsz)
{
    FILE *f = fopen(path, "r");
    if (!f) {
        return false;
    }
    const bool ok = fgets(out, (int)outsz, f) != NULL;
    fclose(f);
    if (ok) {
        out[strcspn(out, "\r\n")] = 0;
    }
    return ok;
}

bool o2n_bundle_extra_start(uint64_t pid, const char *build)
{
    static const NcmStorageId k_where[] = {NcmStorageId_None, NcmStorageId_SdCard,
                                           NcmStorageId_BuiltInUser};
    g_x_id = pid + 0x1002;
    g_x_what = "not installed";
    for (size_t i = 0; i < O2N_ARRAY_SIZE(k_where); i++) {
        FsStorage st;
        g_x_rc = fsOpenDataStorageByDataId(&st, g_x_id, k_where[i]);
        if (R_FAILED(g_x_rc)) {
            continue;
        }
        g_any = true;
        g_x_rc = romfsMountFromDataArchive(g_x_id, k_where[i], EXTRA_DEV);
        if (R_FAILED(g_x_rc)) {
            g_x_what = "installed, but it cannot be mounted";
            fsStorageClose(&st);
            continue;
        }
        if (!first_line(EXTRA_ROOT "/build.txt", g_x_build, sizeof(g_x_build)) ||
            strcmp(g_x_build, build) != 0) {
            g_x_what = "installed, but it goes with another version of the program: not used";
            romfsUnmount(EXTRA_DEV);
            fsStorageClose(&st);
            return false;
        }
        g_x_storage = st;
        g_x_what = "mounted";
        g_x_on = true;
        return true;
    }
    return false;
}

bool o2n_bundle_on(void)
{
    return g_on;
}

bool o2n_bundle_any(void)
{
    return g_any;
}

bool o2n_bundle_mod(const char *name, uint32_t *session, uint32_t *object, uint64_t *base,
                    uint64_t *size)
{
    char file[80];
    const int n = snprintf(file, sizeof(file), "mod.%s.pack", name);
    if (!g_x_on || n <= 0 || n >= (int)sizeof(file) ||
        !root_file(&g_x_storage, file, base, size)) {
        return false;
    }
    *session = g_x_storage.s.session;
    *object = g_x_storage.s.object_id;
    return true;
}

void o2n_bundle_log(void)
{
    if (g_on) {
        O2N_INFO("bundle: the game's files come from the installed title (%016lx): image at 0x%lx, "
                 "0x%lx bytes; %u small file(s) put on the card, %u could not be",
                 (unsigned long)g_id, (unsigned long)g_img_base, (unsigned long)g_img_size,
                 g_seeded, g_seed_failed);
    } else {
        O2N_INFO("bundle: %016lx %s (0x%x); the game's files come from the SD card",
                 (unsigned long)g_id, g_what, g_rc);
    }
    O2N_INFO("bundle: this version's own files (%016lx): %s (0x%x); %u of the card's replaced",
             (unsigned long)g_x_id, g_x_what, g_x_rc, g_replaced);
}

bool o2n_bundle_folder(char *out, size_t outsz)
{
    FILE *f = g_on ? fopen(O2N_BUNDLE_ROOT "/folder.txt", "r") : NULL;
    if (!f) {
        return false;
    }
    bool ok = fgets(out, (int)outsz, f) != NULL;
    fclose(f);
    if (!ok) {
        return false;
    }
    out[strcspn(out, "\r\n")] = 0;
    return out[0] && out[0] != '.' && !strpbrk(out, "/\\:");
}

/* from to to, through to.new, so a cut copy is never taken for the file. */
static bool copy_file(const char *from, const char *to)
{
    char tmp[O2N_PATH_MAX];
    if (snprintf(tmp, sizeof(tmp), "%s.new", to) >= (int)sizeof(tmp)) {
        return false;
    }
    FILE *in = fopen(from, "rb"), *out = in ? fopen(tmp, "wb") : NULL;
    const size_t cap = 256u << 10;
    uint8_t *b = out ? malloc(cap) : NULL;
    bool ok = b != NULL;
    while (ok) {
        const size_t n = fread(b, 1, cap, in);
        if (n && fwrite(b, 1, n, out) != n) {
            ok = false;
        }
        if (n < cap) {
            ok = ok && !ferror(in);
            break;
        }
    }
    free(b);
    if (in) {
        fclose(in);
    }
    if (out && fclose(out) != 0) {
        ok = false;
    }
    if (ok && rename(tmp, to) != 0) { /* fsdev does not put a file over another */
        ok = remove(to) == 0 && rename(tmp, to) == 0;
    }
    if (!ok) {
        remove(tmp);
    }
    return ok;
}

/* The files of `from_dir` to dir: where missing, or (over) all of them, the
   card's old one kept as <name>.antes. Returns how many failed. */
static uint32_t seed_from(const char *from_dir, const char *dir, bool over)
{
    DIR *d = opendir(from_dir);
    if (!d) {
        return 0;
    }
    uint32_t failed = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        char from[O2N_PATH_MAX], to[O2N_PATH_MAX];
        struct stat st;
        if (e->d_name[0] == '.' ||
            snprintf(from, sizeof(from), "%s/%s", from_dir, e->d_name) >= (int)sizeof(from) ||
            snprintf(to, sizeof(to), "%s/%s", dir, e->d_name) >= (int)sizeof(to)) {
            continue;
        }
        const bool there = stat(to, &st) == 0;
        if (there && !over) {
            continue;
        }
        if (there) {
            /* Copied, not moved: a cut here leaves the card's file in place. */
            char old[O2N_PATH_MAX];
            if (snprintf(old, sizeof(old), "%s.antes", to) >= (int)sizeof(old) ||
                !copy_file(to, old)) {
                failed++;
                continue;
            }
        }
        if (copy_file(from, to)) {
            g_seeded++;
            g_replaced += there;
        } else {
            failed++;
        }
    }
    closedir(d);
    g_seed_failed += failed;
    return failed;
}

uint32_t o2n_bundle_seed(const char *dir)
{
    if (g_any && !g_x_on) {
        /* Another version runs, over files of its own: when the installed
           one comes back, it puts its files again. */
        char stamp[O2N_PATH_MAX];
        if (snprintf(stamp, sizeof(stamp), "%s/" STAMP, dir) < (int)sizeof(stamp)) {
            remove(stamp);
        }
    }
    if (g_x_on) {
        char stamp[O2N_PATH_MAX], had[40] = "";
        const bool named = snprintf(stamp, sizeof(stamp), "%s/" STAMP, dir) < (int)sizeof(stamp);
        if (named && (!first_line(stamp, had, sizeof(had)) || strcmp(had, g_x_build) != 0) &&
            seed_from(EXTRA_ROOT "/sdnew", dir, true) == 0) {
            FILE *f = fopen(stamp, "w"); /* only when all are there: else again next time */
            if (f) {
                fprintf(f, "%s\n", g_x_build);
                fclose(f);
            }
        }
        seed_from(EXTRA_ROOT "/sdnew", dir, false);
        seed_from(EXTRA_ROOT "/sd", dir, false);
    }
    if (g_on) {
        seed_from(O2N_BUNDLE_ROOT "/sd", dir, false);
    }
    return g_seed_failed;
}

bool o2n_bundle_image(uint32_t *session, uint32_t *object, uint64_t *base, uint64_t *size)
{
    if (!g_on) {
        return false;
    }
    *session = g_img_storage.s.session;
    *object = g_img_storage.s.object_id;
    *base = g_img_base;
    *size = g_img_size;
    return true;
}

bool o2n_bundle_path(char *path, size_t pathsz, const char *dir, const char *name, bool first)
{
    struct stat st;
    int n;
    if (g_x_on) {
        n = snprintf(path, pathsz, "%s/%s", EXTRA_ROOT, name);
        if (n > 0 && (size_t)n < pathsz && stat(path, &st) == 0) {
            return true;
        }
    }
    if (g_on) {
        n = snprintf(path, pathsz, "%s/%s", O2N_BUNDLE_ROOT, name);
        if (first && n > 0 && (size_t)n < pathsz && stat(path, &st) == 0) {
            return true;
        }
    }
    n = snprintf(path, pathsz, "%s/%s", dir, name);
    if (n <= 0 || (size_t)n >= pathsz) {
        return false;
    }
    if (g_on && !first && stat(path, &st) != 0) {
        char alt[O2N_PATH_MAX];
        if (snprintf(alt, sizeof(alt), "%s/%s", O2N_BUNDLE_ROOT, name) < (int)sizeof(alt) &&
            stat(alt, &st) == 0) {
            o2n_strlcpy(path, alt, pathsz);
        }
    }
    return true;
}
