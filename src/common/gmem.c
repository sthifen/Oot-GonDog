#include "o2n/gmem.h"

#include <stdlib.h>
#include <string.h>

bool o2n_gmem_add(O2nGmemMap *map, uint64_t guest, uint64_t size, uint64_t host)
{
    if (!size || guest + size < guest || host + size < host ||
        map->count > map->capacity || map->capacity >= O2N_GMEM_MAX_ENTRIES) {
        return false;
    }
    uint64_t end = guest + size;
    uint32_t first = 0;
    while (first < map->count && map->ranges[first].end <= guest) {
        first++;
    }
    uint32_t after = first;
    while (after < map->count && map->ranges[after].start < end) {
        after++;
    }
    O2nGmemRange replacement[3];
    uint32_t n = 0;
    if (first < after && map->ranges[first].start < guest) {
        replacement[n] = map->ranges[first];
        replacement[n++].end = guest;
    }
    replacement[n++] = (O2nGmemRange){guest, end, host};
    if (first < after && map->ranges[after - 1].end > end) {
        replacement[n] = map->ranges[after - 1];
        replacement[n].host += end - replacement[n].start;
        replacement[n++].start = end;
    }
    uint32_t compact = 0;
    for (uint32_t i = 0; i < n; i++) {
        O2nGmemRange r = replacement[i];
        if (compact && replacement[compact - 1].end == r.start &&
            replacement[compact - 1].host + (replacement[compact - 1].end - replacement[compact - 1].start) == r.host) {
            replacement[compact - 1].end = r.end;
        } else {
            replacement[compact++] = r;
        }
    }
    n = compact;
    if (first && map->ranges[first - 1].end == replacement[0].start &&
        map->ranges[first - 1].host + (map->ranges[first - 1].end - map->ranges[first - 1].start) == replacement[0].host) {
        first--;
        replacement[0].start = map->ranges[first].start;
        replacement[0].host = map->ranges[first].host;
    }
    if (after < map->count && replacement[n - 1].end == map->ranges[after].start &&
        replacement[n - 1].host + (replacement[n - 1].end - replacement[n - 1].start) == map->ranges[after].host) {
        replacement[n - 1].end = map->ranges[after++].end;
    }
    uint32_t count = map->count - (after - first) + n;
    if (count > map->capacity) {
        return false;
    }
    uint32_t dest = first + n;
    if (dest > after) {
        for (uint32_t i = map->count; i > after; i--) {
            map->ranges[dest + i - after - 1] = map->ranges[i - 1];
        }
    } else if (dest < after) {
        for (uint32_t i = after; i < map->count; i++) {
            map->ranges[dest + i - after] = map->ranges[i];
        }
    }
    for (uint32_t i = 0; i < n; i++) {
        map->ranges[first + i] = replacement[i];
    }
    /* Adjacent ranges with the same translation are one GPU-visible span. */
    uint32_t out = 0;
    for (uint32_t i = 0; i < count; i++) {
        O2nGmemRange r = map->ranges[i];
        if (out && map->ranges[out - 1].end == r.start &&
            map->ranges[out - 1].host + (map->ranges[out - 1].end - map->ranges[out - 1].start) == r.host) {
            map->ranges[out - 1].end = r.end;
        } else {
            map->ranges[out++] = r;
        }
    }
    map->count = out;
    return true;
}

bool o2n_gmem_list_add(O2nGmemList *list, uint64_t guest, uint64_t size, uint64_t host)
{
    if (!size || guest + size < guest || host + size < host) {
        return false;
    }
    if (list->n == list->cap) {
        uint32_t cap = list->cap ? list->cap * 2 : 4096;
        if (cap > (1u << 22)) {
            return false;
        }
        O2nGmemRange *items = realloc(list->items, (size_t)cap * sizeof(*items));
        if (!items) {
            return false;
        }
        list->items = items;
        list->cap = cap;
    }
    list->items[list->n++] = (O2nGmemRange){guest, guest + size, host};
    return true;
}

size_t o2n_gmem_build_scratch(uint32_t n)
{
    return (size_t)n * 2 * sizeof(uint32_t);
}

/* Piece indices by start, in place of order: radix sort, a byte at a time,
   leaving out the bytes every start shares. A heap sort read the pieces all
   over the list, some 200,000 times for 8000 of them. tmp: n more indices. */
static void sort_start(uint32_t *order, uint32_t *tmp, uint32_t n, const O2nGmemRange *p)
{
    uint64_t any = 0;
    for (uint32_t i = 0; i < n; i++) {
        order[i] = i;
        any |= p[i].start ^ p[0].start;
    }
    uint32_t *from = order, *to = tmp;
    for (uint32_t shift = 0; shift < 64; shift += 8) {
        if (!(any >> shift & 0xFF)) {
            continue;
        }
        uint32_t at[256] = {0}, sum = 0;
        for (uint32_t i = 0; i < n; i++) {
            at[p[i].start >> shift & 0xFF]++;
        }
        for (uint32_t k = 0; k < 256; k++) {
            const uint32_t c = at[k];
            at[k] = sum;
            sum += c;
        }
        for (uint32_t i = 0; i < n; i++) {
            to[at[p[from[i]].start >> shift & 0xFF]++] = from[i];
        }
        uint32_t *t = from;
        from = to;
        to = t;
    }
    for (uint32_t i = 0; from != order && i < n; i++) {
        order[i] = from[i];
    }
}

/* Max-heap of piece indices: the latest piece added is the one that counts. */
static void heap_push(uint32_t *h, uint32_t *n, uint32_t v)
{
    uint32_t i = (*n)++;
    while (i && h[(i - 1) / 2] < v) {
        h[i] = h[(i - 1) / 2];
        i = (i - 1) / 2;
    }
    h[i] = v;
}

static void heap_pop(uint32_t *h, uint32_t *n)
{
    uint32_t v = h[--*n], i = 0;
    for (;;) {
        uint32_t c = i * 2 + 1;
        if (c >= *n) {
            break;
        }
        if (c + 1 < *n && h[c + 1] > h[c]) {
            c++;
        }
        if (v >= h[c]) {
            break;
        }
        h[i] = h[c];
        i = c;
    }
    if (*n) {
        h[i] = v;
    }
}

bool o2n_gmem_build(O2nGmemMap *map, const O2nGmemList *list, void *scratch, uint32_t *needed)
{
    const O2nGmemRange *p = list->items;
    uint32_t n = list->n;
    uint32_t *order = scratch, *heap = order + n, hn = 0;
    sort_start(order, heap, n, p); /* the sweep's heap starts empty */
    /* Sweep: the piece that counts changes only where a later piece starts
       or where the one that counts ends. */
    uint32_t count = 0, next = 0;
    O2nGmemRange last = {0, 0, 0};
    uint64_t x = n ? p[order[0]].start : 0;
    while (next < n || hn) {
        while (next < n && p[order[next]].start <= x) {
            heap_push(heap, &hn, order[next++]);
        }
        while (hn && p[heap[0]].end <= x) {
            heap_pop(heap, &hn);
        }
        if (!hn) {
            if (next == n) {
                break;
            }
            x = p[order[next]].start;
            continue;
        }
        const O2nGmemRange *top = &p[heap[0]];
        uint64_t to = top->end;
        if (next < n && p[order[next]].start < to) {
            to = p[order[next]].start;
        }
        O2nGmemRange r = {x, to, top->host + (x - top->start)};
        if (count && last.end == r.start && last.host + (last.end - last.start) == r.host) {
            last.end = r.end;
        } else {
            if (count && count <= map->capacity) {
                map->ranges[count - 1] = last;
            }
            last = r;
            count++;
        }
        x = to;
    }
    if (count && count <= map->capacity) {
        map->ranges[count - 1] = last;
    }
    if (needed) {
        *needed = count;
    }
    if (count > map->capacity || map->capacity >= O2N_GMEM_MAX_ENTRIES) {
        map->count = 0;
        return false;
    }
    map->count = count;
    return true;
}

size_t o2n_gmem_words(const O2nGmemMap *map)
{
    return ((size_t)map->count + 1) * O2N_GMEM_ENTRY_WORDS;
}

static void word64(uint32_t *out, uint64_t value)
{
    out[0] = (uint32_t)value;
    out[1] = (uint32_t)(value >> 32);
}

bool o2n_gmem_write(const O2nGmemMap *map, uint32_t *words, size_t capacity)
{
    size_t need = o2n_gmem_words(map);
    if (map->count >= O2N_GMEM_MAX_ENTRIES || capacity < need) {
        return false;
    }
    for (size_t i = 0; i < need; i++) {
        words[i] = 0;
    }
    words[7] = map->count + 1;
    for (uint32_t i = 0; i < map->count; i++) {
        const O2nGmemRange *r = &map->ranges[i];
        uint32_t *entry = words + (i + 1) * O2N_GMEM_ENTRY_WORDS;
        word64(entry, r->start);
        word64(entry + 2, r->end);
        word64(entry + 4, r->host - r->start);
        uint64_t chunk = (r->start >> O2N_GMEM_HINT_SHIFT) +
                         ((r->start & ((1ULL << O2N_GMEM_HINT_SHIFT) - 1)) != 0);
        uint64_t last = r->end >> O2N_GMEM_HINT_SHIFT;
        /* The 32-bit hint holds a 19-bit chunk tag and a 13-bit index. */
        if (last > (1u << 19)) {
            last = 1u << 19;
        }
        for (; chunk < last; chunk++) {
            uint32_t slot = (uint32_t)chunk & (O2N_GMEM_MAX_ENTRIES - 1);
            if (slot <= map->count) {
                words[slot * O2N_GMEM_ENTRY_WORDS + 6] = ((uint32_t)chunk << 13) | (i + 1);
            }
        }
    }
    return true;
}

#define GMEM_INDEX_TOP (1ull << 28) /* chunks: the tag has 15 bits */

static void index_put(uint32_t *words, uint64_t chunk, uint32_t first, uint32_t last,
                      O2nGmemIndex *st)
{
    uint32_t steps = 0;
    while ((1u << steps) < last - first + 1) {
        steps++;
    }
    st->chunks++;
    st->several += last != first;
    if (steps > st->deepest) {
        st->deepest = steps;
    }
    const uint32_t slot = (uint32_t)chunk & (O2N_GMEM_MAX_ENTRIES - 1);
    uint32_t *w = words + slot * O2N_GMEM_ENTRY_WORDS + 7;
    if (!slot || *w || first + (1u << steps) > O2N_GMEM_MAX_ENTRIES) {
        st->left++;
        return;
    }
    *w = (uint32_t)((chunk >> 13) + 1) << 17 | steps << 13 | first;
}

void o2n_gmem_index(uint32_t *words, O2nGmemIndex *stats)
{
    O2nGmemIndex st = {0, 0, 0, 0};
    const uint32_t rows = words[7] < O2N_GMEM_MAX_ENTRIES ? words[7] : O2N_GMEM_MAX_ENTRIES;
    for (uint32_t i = rows * O2N_GMEM_ENTRY_WORDS; i < O2N_GMEM_TABLE_WORDS; i++) {
        words[i] = i % O2N_GMEM_ENTRY_WORDS < 2 ? 0xFFFFFFFFu : 0;
    }
    /* The ranges are disjoint and in order, so a chunk's rows follow each other. */
    uint64_t chunk = UINT64_MAX;
    uint32_t first = 0;
    for (uint32_t i = 1; i < rows; i++) {
        const uint32_t *e = words + i * O2N_GMEM_ENTRY_WORDS;
        const uint64_t a = (e[0] | (uint64_t)e[1] << 32) >> O2N_GMEM_HINT_SHIFT;
        uint64_t b = ((e[2] | (uint64_t)e[3] << 32) - 1) >> O2N_GMEM_HINT_SHIFT;
        if (a >= GMEM_INDEX_TOP) {
            if (chunk != UINT64_MAX) {
                index_put(words, chunk, first, i - 1, &st);
                chunk = UINT64_MAX;
            }
            break;
        }
        if (b >= GMEM_INDEX_TOP) {
            b = GMEM_INDEX_TOP - 1;
        }
        if (a != chunk) {
            if (chunk != UINT64_MAX) {
                index_put(words, chunk, first, i - 1, &st);
            }
            chunk = a;
            first = i;
        }
        if (b > a) {
            index_put(words, a, first, i, &st);
            /* past one round of the slots every one is taken */
            for (uint64_t c = a + 1; c < b && c - a <= O2N_GMEM_MAX_ENTRIES; c++) {
                index_put(words, c, i, i, &st);
            }
            chunk = b;
            first = i;
        }
    }
    if (chunk != UINT64_MAX) {
        index_put(words, chunk, first, rows - 1, &st);
    }
    if (stats) {
        *stats = st;
    }
}

/* Whether the entry is there now: false when its set is full. */
static bool quick_put(uint32_t *set, uint32_t delta, uint32_t word)
{
    for (uint32_t k = 0; k < 2; k++) {
        if (!set[2 * k + 1]) {
            set[2 * k] = delta;
            set[2 * k + 1] = word;
            return true;
        }
        if (set[2 * k + 1] >> 18 == word >> 18) {
            return true; /* a second range of the page: searched as before */
        }
    }
    return false;
}

/* A range's part inside one 2 MiB chunk. */
typedef struct {
    uint64_t base, x, end; /* the chunk's start; the part's start and end */
    uint32_t delta, ext;   /* word 0 and the low bits of word 1 by chunk */
} QuickPart;

static void quick_pages(uint32_t *pages, const QuickPart *p, O2nGmemQuick *st)
{
    const uint32_t span = (uint32_t)((p->end - 1 - p->base) >> 12) << 9 | (uint32_t)((p->x - p->base) >> 12);
    for (uint32_t n = (uint32_t)(p->x >> 16); n <= (uint32_t)((p->end - 1) >> 16); n++) {
        const uint32_t t = n >> 14;
        const uint32_t s = (n ^ t * O2N_GMEM_QMIX) & (O2N_GMEM_QPAGE - 1);
        const bool ok = quick_put(pages + s * 4u, p->delta & 0xFFFFFFFu, 1u << 28 | t << 18 | span);
        st->pages += ok;
        st->full += !ok;
    }
}

/* The chunk's largest part; by page when its set is full. */
static void quick_chunk(uint32_t *pages, uint32_t *chunks, const QuickPart *p, O2nGmemQuick *st)
{
    if (p->end == p->x) {
        return;
    }
    const uint32_t n = (uint32_t)(p->x >> O2N_GMEM_HINT_SHIFT), t = n >> 11;
    const uint32_t s = (n ^ t * O2N_GMEM_QMIX) & (O2N_GMEM_QCHUNK - 1);
    if (quick_put(chunks + s * 4u, p->delta, 1u << 28 | t << 18 | p->ext)) {
        st->chunks++;
    } else {
        quick_pages(pages, p, st);
    }
}

/* The part of range [a, b) from x to the end of x's chunk. */
static inline QuickPart quick_part(uint64_t a, uint64_t b, uint64_t d, uint64_t x, uint64_t low)
{
    QuickPart p = {x & ~low, x, 0, (uint32_t)(d >> 12) & 0xFFFFFFFu, 0};
    p.end = b - p.base > low ? p.base + low + 1 : b;
    p.ext = (uint32_t)((p.end - 1 - p.base) >> 12) << 9 | (uint32_t)((x - p.base) >> 12);
    if (p.end - x == low + 1) {
        const uint64_t pre = (p.base - a) >> O2N_GMEM_HINT_SHIFT, post = (b - p.end) >> O2N_GMEM_HINT_SHIFT;
        p.delta |= 1u << 28;
        p.ext = (uint32_t)(post < 511 ? post : 511) << 9 | (uint32_t)(pre < 511 ? pre : 511);
    }
    return p;
}

/* The next part, in order; best: the largest so far of its chunk. */
static inline void quick_add(uint32_t *pages, uint32_t *chunks, QuickPart *best, QuickPart p, O2nGmemQuick *st)
{
    if (p.base != best->base) {
        quick_chunk(pages, chunks, best, st);
        *best = p;
    } else if (p.end - p.x > best->end - best->x) {
        quick_pages(pages, best, st);
        *best = p;
    } else {
        quick_pages(pages, &p, st);
    }
}

void o2n_gmem_quick(uint32_t *words, O2nGmemQuick *stats)
{
    O2nGmemQuick st = {0, 0, 0, 0};
    const uint32_t rows = words[7] < O2N_GMEM_MAX_ENTRIES ? words[7] : O2N_GMEM_MAX_ENTRIES;
    uint32_t *pages = words + O2N_GMEM_TABLE_WORDS, *chunks = pages + O2N_GMEM_QPAGE * 4u;
    memset(pages, 0, (O2N_GMEM_ALL_WORDS - O2N_GMEM_TABLE_WORDS) * sizeof(*pages));
    const uint64_t low = (1u << O2N_GMEM_HINT_SHIFT) - 1, top = 1ull << 40;
    QuickPart best = {UINT64_MAX, 0, 0, 0, 0}; /* the largest part so far of the chunk being read */
    for (uint32_t i = 1; i < rows; i++) {
        const uint32_t *e = words + i * O2N_GMEM_ENTRY_WORDS;
        const uint64_t a = e[0] | (uint64_t)e[1] << 32, b = e[2] | (uint64_t)e[3] << 32;
        const uint64_t d = e[4] | (uint64_t)e[5] << 32;
        if (((a | b | d) & 0xFFF) || b > top || a + d >= top || b + d > top) {
            st.odd++;
            continue;
        }
        for (uint64_t x = a; x < b;) {
            const QuickPart p = quick_part(a, b, d, x, low);
            x = p.end;
            quick_add(pages, chunks, &best, p, &st);
        }
    }
    quick_chunk(pages, chunks, &best, &st);
    if (stats) {
        *stats = st;
    }
}

static void quick_take(uint32_t *set, uint32_t tag)
{
    for (uint32_t k = 0; k < 2; k++) {
        if (set[2 * k + 1] >> 18 == tag) {
            set[2 * k] = set[2 * k + 1] = 0;
        }
    }
}

#define FIX_SPANS 64u   /* runs of chunks that changed */
#define FIX_CHUNKS 384u /* chunks in all; past that a whole index is as fast */
typedef struct {
    uint64_t lo[FIX_SPANS], hi[FIX_SPANS]; /* first and last chunk, in order */
    uint32_t n;
} FixSpans;

/* r's chunks change too. r comes in order of start, so a run starts no earlier
   than the last one. false: no room. */
static bool fix_mark(FixSpans *f, const O2nGmemRange *r)
{
    const uint64_t lo = r->start >> O2N_GMEM_HINT_SHIFT, hi = (r->end - 1) >> O2N_GMEM_HINT_SHIFT;
    if (f->n && lo <= f->hi[f->n - 1] + 1) {
        if (hi > f->hi[f->n - 1]) {
            f->hi[f->n - 1] = hi;
        }
        return true;
    }
    if (f->n == FIX_SPANS) {
        return false;
    }
    f->lo[f->n] = lo;
    f->hi[f->n++] = hi;
    return true;
}

bool o2n_gmem_quick_fix(uint32_t *words, const O2nGmemRange *was, uint32_t was_n, const O2nGmemMap *map)
{
    FixSpans f;
    f.n = 0;
    const O2nGmemRange *now = map->ranges;
    for (uint32_t i = 0, j = 0; i < was_n || j < map->count;) {
        if (i < was_n && j < map->count && was[i].start == now[j].start && was[i].end == now[j].end &&
            was[i].host == now[j].host) {
            i++;
            j++;
            continue;
        }
        const bool old = j == map->count || (i < was_n && was[i].start <= now[j].start);
        if (!fix_mark(&f, old ? &was[i++] : &now[j++])) {
            return false;
        }
    }
    uint64_t all = 0;
    for (uint32_t k = 0; k < f.n; k++) {
        all += f.hi[k] - f.lo[k] + 1;
        if (all > FIX_CHUNKS) {
            return false;
        }
    }
    uint32_t *pages = words + O2N_GMEM_TABLE_WORDS, *chunks = pages + O2N_GMEM_QPAGE * 4u;
    const uint64_t low = (1u << O2N_GMEM_HINT_SHIFT) - 1, top = 1ull << 40;
    O2nGmemQuick st = {0, 0, 0, 0};
    for (uint32_t k = 0; k < f.n; k++) {
        /* (an index has no chunk from 2^40 on) */
        for (uint64_t c = f.lo[k]; c <= f.hi[k] && c < top >> O2N_GMEM_HINT_SHIFT; c++) {
            const uint32_t u = (uint32_t)c >> 11;
            quick_take(chunks + (((uint32_t)c ^ u * O2N_GMEM_QMIX) & (O2N_GMEM_QCHUNK - 1)) * 4u, 1u << 10 | u);
            for (uint32_t p = (uint32_t)c << 5; p < ((uint32_t)c << 5) + 32u; p++) {
                const uint32_t t = p >> 14;
                quick_take(pages + ((p ^ t * O2N_GMEM_QMIX) & (O2N_GMEM_QPAGE - 1)) * 4u, 1u << 10 | t);
            }
        }
    }
    for (uint32_t k = 0; k < f.n; k++) {
        const uint64_t from = f.lo[k] << O2N_GMEM_HINT_SHIFT, to = (f.hi[k] + 1) << O2N_GMEM_HINT_SHIFT;
        uint32_t lo = 0, hi = map->count; /* the first range that ends after from */
        while (lo < hi) {
            const uint32_t mid = (lo + hi) / 2;
            if (now[mid].end <= from) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        QuickPart best = {UINT64_MAX, 0, 0, 0, 0};
        for (; lo < map->count && now[lo].start < to; lo++) {
            const uint64_t a = now[lo].start, b = now[lo].end, d = now[lo].host - a;
            if (((a | b | d) & 0xFFF) || b > top || a + d >= top || b + d > top) {
                continue;
            }
            const uint64_t end = b < to ? b : to;
            for (uint64_t x = a > from ? a : from; x < end;) {
                const QuickPart p = quick_part(a, b, d, x, low);
                x = p.end;
                quick_add(pages, chunks, &best, p, &st);
            }
        }
        quick_chunk(pages, chunks, &best, &st);
    }
    return true;
}

static int piece_cmp(const void *a, const void *b)
{
    const O2nGmemPiece *x = a, *y = b;
    if (x->start != y->start) {
        return x->start < y->start ? -1 : 1;
    }
    return x->prio < y->prio ? -1 : x->prio > y->prio;
}

static bool piece_same(const O2nGmemPiece *a, const O2nGmemPiece *b)
{
    return a->start == b->start && a->end == b->end && a->host == b->host && a->prio == b->prio;
}

static bool live_room(O2nGmemLive *l, uint32_t want)
{
    if (want <= l->cap) {
        return true;
    }
    uint32_t cap = l->cap ? l->cap : 4096;
    while (cap < want) {
        cap *= 2;
        if (cap > (1u << 22)) {
            return false;
        }
    }
    O2nGmemPiece *p = malloc((size_t)cap * sizeof(*p));
    O2nGmemPiece *tmp = malloc((size_t)cap * sizeof(*tmp));
    uint32_t *heap = malloc((size_t)cap * sizeof(*heap));
    if (!p || !tmp || !heap) {
        free(p);
        free(tmp);
        free(heap);
        return false;
    }
    for (uint32_t i = 0; i < l->n; i++) {
        p[i] = l->p[i];
    }
    free(l->p);
    free(l->tmp);
    free(l->heap);
    l->p = p;
    l->tmp = tmp;
    l->heap = heap;
    l->cap = cap;
    return true;
}

bool o2n_gmem_live_update(O2nGmemLive *l, const uint64_t *dirty, O2nGmemPiece *add,
                          uint32_t n_add, bool *changed)
{
    *changed = false;
    if (n_add > (1u << 22) || !live_room(l, l->n + n_add)) {
        return false;
    }
    if (n_add > 1) {
        qsort(add, n_add, sizeof(*add), piece_cmp);
    }
    /* Both sorted: the pieces taken out are the new ones, one for one, when
       nothing changed. */
    uint32_t out = 0, a = 0, gone = 0;
    bool same = true;
    for (uint32_t i = 0; i < l->n; i++) {
        const O2nGmemPiece *e = &l->p[i];
        const uint32_t slot = (uint32_t)(e->prio >> 32);
        if (dirty[slot / 64] >> (slot % 64) & 1) {
            same = same && gone < n_add && piece_same(e, &add[gone]);
            gone++;
            continue;
        }
        while (a < n_add && piece_cmp(&add[a], e) < 0) {
            l->tmp[out++] = add[a++];
        }
        l->tmp[out++] = *e;
    }
    if (same && gone == n_add) {
        return true;
    }
    while (a < n_add) {
        l->tmp[out++] = add[a++];
    }
    O2nGmemPiece *t = l->p;
    l->p = l->tmp;
    l->tmp = t;
    l->n = out;
    *changed = true;
    return true;
}

/* Max-heap of piece indices by prio. */
static void live_push(const O2nGmemPiece *p, uint32_t *h, uint32_t *n, uint32_t v)
{
    uint32_t i = (*n)++;
    while (i && p[h[(i - 1) / 2]].prio < p[v].prio) {
        h[i] = h[(i - 1) / 2];
        i = (i - 1) / 2;
    }
    h[i] = v;
}

static void live_pop(const O2nGmemPiece *p, uint32_t *h, uint32_t *n)
{
    const uint32_t v = h[--*n];
    uint32_t i = 0;
    for (;;) {
        uint32_t c = i * 2 + 1;
        if (c >= *n) {
            break;
        }
        if (c + 1 < *n && p[h[c + 1]].prio > p[h[c]].prio) {
            c++;
        }
        if (p[v].prio >= p[h[c]].prio) {
            break;
        }
        h[i] = h[c];
        i = c;
    }
    if (*n) {
        h[i] = v;
    }
}

bool o2n_gmem_live_build(O2nGmemMap *map, O2nGmemLive *l, bool no_cpu, uint32_t *needed)
{
    const O2nGmemPiece *p = l->p;
    const uint32_t n = l->n;
    uint32_t *heap = l->heap, hn = 0, count = 0, next = 0;
    O2nGmemRange last = {0, 0, 0};
    uint64_t x = 0;
    for (;;) {
        while (no_cpu && next < n && (p[next].prio & 1)) {
            next++;
        }
        if (!hn) {
            if (next == n) {
                break;
            }
            x = p[next].start;
        }
        while (next < n && p[next].start <= x) {
            if (!(no_cpu && (p[next].prio & 1))) {
                live_push(p, heap, &hn, next);
            }
            next++;
        }
        while (no_cpu && next < n && (p[next].prio & 1)) {
            next++;
        }
        while (hn && p[heap[0]].end <= x) {
            live_pop(p, heap, &hn);
        }
        if (!hn) {
            continue;
        }
        const O2nGmemPiece *top = &p[heap[0]];
        uint64_t to = top->end;
        if (next < n && p[next].start < to) {
            to = p[next].start;
        }
        const O2nGmemRange r = {x, to, top->host + (x - top->start)};
        if (count && last.end == r.start && last.host + (last.end - last.start) == r.host) {
            last.end = r.end;
        } else {
            if (count && count <= map->capacity) {
                map->ranges[count - 1] = last;
            }
            last = r;
            count++;
        }
        x = to;
    }
    if (count && count <= map->capacity) {
        map->ranges[count - 1] = last;
    }
    if (needed) {
        *needed = count;
    }
    if (count > map->capacity || map->capacity >= O2N_GMEM_MAX_ENTRIES) {
        map->count = 0;
        return false;
    }
    map->count = count;
    return true;
}
