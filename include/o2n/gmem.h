#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define O2N_GMEM_MAX_ENTRIES 8192u
#define O2N_GMEM_ENTRY_WORDS 8u
#define O2N_GMEM_HINT_SHIFT 21u

typedef struct {
    uint64_t start, end, host;
} O2nGmemRange;

typedef struct {
    O2nGmemRange *ranges;
    uint32_t count, capacity;
} O2nGmemMap;

/* An added mapping replaces overlaps, retaining the unaffected portions.
 * Guest and host intervals must not wrap. On failure the map is unchanged. */
bool o2n_gmem_add(O2nGmemMap *map, uint64_t guest, uint64_t size, uint64_t host);

/* The pieces of a table, in the order they are added (later ones win where
 * they overlap, as with o2n_gmem_add). The buffer grows as needed. */
typedef struct {
    O2nGmemRange *items;
    uint32_t n, cap;
} O2nGmemList;

/* false, with the list unchanged, for an empty or wrapping piece (as
 * o2n_gmem_add) or when the buffer cannot grow. */
bool o2n_gmem_list_add(O2nGmemList *list, uint64_t guest, uint64_t size, uint64_t host);

/* The map of a whole list at once: the same ranges as o2n_gmem_add for each
 * piece in order on an empty map, in O(n log n) instead of O(n^2). scratch
 * holds o2n_gmem_build_scratch(n) bytes. *needed: the number of ranges the
 * list makes, also when it is more than the map's capacity (then false). */
size_t o2n_gmem_build_scratch(uint32_t n);
bool o2n_gmem_build(O2nGmemMap *map, const O2nGmemList *list, void *scratch, uint32_t *needed);

/* Compact shader ABI: entry 0 is empty, word 7 of entry 0 is the number of
 * entries including it. Each other row is {start,end,host-start,hint,0} in
 * 32-bit words, low halves first. Hints never reference a partial chunk. */
size_t o2n_gmem_words(const O2nGmemMap *map);
bool o2n_gmem_write(const O2nGmemMap *map, uint32_t *words, size_t capacity);

/* A second index over a table o2n_gmem_write made, for shaders built with
 * o2n_meshbuild.py --flat-raw: the hint above serves only a 2 MiB chunk that
 * one range covers, so an address in any other chunk took the search of all
 * the rows, 13 reads one after the other. Word 7 of row (chunk & 0x1fff) holds
 * (chunk >> 13) + 1 << 17 | steps << 13 | row: the first row of a range in the
 * chunk, and how many halving steps from there reach the last one. Row 0 keeps
 * its count there, so chunks of that slot, the later one of two chunks on a
 * slot and those past 2^49 have none and are searched. words holds all
 * O2N_GMEM_TABLE_WORDS: the rows past the last get the highest start, so no
 * search step needs a bound. The shaders that read it also send an address
 * in no range to row 0, through the table's own GPU address in its words 4
 * and 5, which the caller writes. */
#define O2N_GMEM_TABLE_WORDS (O2N_GMEM_MAX_ENTRIES * O2N_GMEM_ENTRY_WORDS)
typedef struct {
    uint32_t chunks, several, deepest, left; /* with ranges; with more than one; most steps; not indexed */
} O2nGmemIndex;
void o2n_gmem_index(uint32_t *words, O2nGmemIndex *stats);

/* A third index, behind the table's words (o2n_wait.py's quick lookup): an
 * address's range in ONE read. The index above takes a read for the hint, one
 * for each halving step (up to 9 in Zelda: 43 % of its 2 MiB chunks hold
 * several ranges) and one for the row, each waiting for the one before.
 *
 * Sets of two entries of two words. First O2N_GMEM_QPAGE sets by 64 KiB page,
 * then O2N_GMEM_QCHUNK sets by 2 MiB chunk. A chunk's largest range goes by
 * chunk (by page if its set is full), its others by page; a page's entry is
 * looked at first. With n the page's or chunk's number, t = n >> 14 (pages)
 * or n >> 11 (chunks), its set is (n ^ t * O2N_GMEM_QMIX) & (sets - 1).
 *   word 0: (host - start) >> 12, 28 bits: what to add, of 40-bit addresses
 *   word 1: 1 << 28 | t << 18 | last << 9 | first: the range's 4 KiB pages
 *           inside the 2 MiB chunk; or, with bit 28 of word 0 set, the
 *           range covers the chunk: last whole chunks after it and first
 *           before it are the range's too
 * A range not of whole 4 KiB pages or past 40 bits, the second of two ranges
 * in a page, and what finds its set full are not here: the shader then
 * searches the table as before. words: O2N_GMEM_ALL_WORDS, after
 * o2n_gmem_index. */
#define O2N_GMEM_QPAGE 16384u
#define O2N_GMEM_QCHUNK 2048u
#define O2N_GMEM_QMIX 0x9E5u
#define O2N_GMEM_ALL_WORDS (O2N_GMEM_TABLE_WORDS + (O2N_GMEM_QPAGE + O2N_GMEM_QCHUNK) * 4u)
typedef struct {
    uint32_t pages, chunks, full, odd; /* put by page and by chunk; found no room; not of whole pages */
} O2nGmemQuick;
void o2n_gmem_quick(uint32_t *words, O2nGmemQuick *stats);
/* The same index, kept from the table before: words holds the new rows and
 * that table's index, was its was_n ranges (in order, disjoint), map the new
 * ones. Only the 2 MiB chunks that a range which came, went or changed lies in
 * are made again (a whole index took two thirds of a build, at every GPU block
 * made or freed). What found no room before is not looked at again, so now and
 * then a whole one is due. false, with the index unchanged: too much changed. */
bool o2n_gmem_quick_fix(uint32_t *words, const O2nGmemRange *was, uint32_t was_n, const O2nGmemMap *map);

/* The table's pieces kept from build to build, sorted: a change to one pool
 * replaces that pool's pieces only, and the map comes out of one pass over
 * the sorted pieces, instead of a walk over every pool and a sort (4 ms with
 * 8000 pieces, once for each GPU block made in a frame). prio: the owner's
 * slot << 32 | its place in the owner's pieces << 1 | 1 for a piece by CPU
 * address; the highest wins where pieces overlap, so the ranges are those
 * o2n_gmem_build makes of the owners' pieces one owner after the other. */
typedef struct {
    uint64_t start, end, host, prio;
} O2nGmemPiece;
typedef struct {
    O2nGmemPiece *p, *tmp;
    uint32_t *heap;
    uint32_t n, cap;
} O2nGmemLive;

/* The pieces of every owner whose bit is set in dirty (bit slot % 64 of word
 * slot / 64) become those in add (any order; add is sorted in place).
 * *changed: whether that made any difference. false, with nothing changed,
 * when there is no memory. */
bool o2n_gmem_live_update(O2nGmemLive *live, const uint64_t *dirty, O2nGmemPiece *add,
                          uint32_t n_add, bool *changed);
/* As o2n_gmem_build; no_cpu: without the pieces by CPU address. */
bool o2n_gmem_live_build(O2nGmemMap *map, O2nGmemLive *live, bool no_cpu, uint32_t *needed);
