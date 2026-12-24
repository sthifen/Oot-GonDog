"""Memory census lines: window blocks no live texture uses, texture_size levels kept mapped under
windows, and the GPU arena's budget (nvn_dk.c win_census, cut_log, arena_log)."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]


def body(text, head):
    a = text.index(head)
    return text[a:text.index('\n}\n', a)]


class MemCensus(unittest.TestCase):
    def setUp(self):
        self.dk = (ROOT / 'src/runtime/nvn_dk.c').read_text(encoding='utf-8')

    def test_window_walk_on_the_service_thread_only(self):
        # Ranges are freed on the service thread (fine_free): only it walks them.
        self.assertIn('win_census_tick();', body(self.dk, 'static void present_reached('))
        log = body(self.dk, 'static void win_census_log(void)\n{')
        self.assertNotIn('ranges', log)
        self.assertIn('win_census_log();', body(self.dk, 'void o2n_nvn_mem_status(bool final)\n{'))
        self.assertIn('arena_log();', body(self.dk, 'void o2n_nvn_mem_status(bool final)\n{'))
        census = body(self.dk, 'static void win_census(uint64_t presents)\n{')
        # Counts only: nothing is freed, unmapped or destroyed.
        for word in ('free(', 'Destroy', 'drop', 'unmap'):
            self.assertNotIn(word, census)

    def test_window_counts(self):
        init = body(self.dk, 'static uint32_t tex_init(NvnCall *c)\n{')
        self.assertIn('h->wlead = (uint32_t)lead;', init)
        unref = body(self.dk, 'static void fine_unref(NvnTexHost *t)\n{')
        # The held levels go with the texture also when its pool went first.
        self.assertLess(unref.index('t->wlead'), unref.index('g_range_gen[t->pool - 1]'))
        # A texture that goes queues only a block of its own; window blocks wait for win_reap.
        self.assertIn('if (e->fine) {', body(self.dk, 'static void fine_queue(uint32_t slot, NvnRange *e)\n{'))
        make = body(self.dk, 'static NvnRange *range_make(')
        self.assertIn('e->pinned = !tex && !fine;', make)
        self.assertIn('g_fine_pinned_n += e->fine;', make)

    def test_window_reap(self):
        # memory_pack_pools: idle windows go only with the switch on, and never one in use.
        reap = body(self.dk, 'static void win_reap(void)\n{')
        self.assertIn('if (!g_pack_pools', reap)
        for word in ('!e->texrefs', '!e->pinned', '!e->share', '!e->stuck', 'WIN_IDLE',
                     'h->gpu == NVN_SHADER_POOL_GPU(s)'):
            self.assertIn(word, reap)
        # Their memory is packed, not given back.
        for word in ('drop', 'unmap', 'punch'):
            self.assertNotIn(word, reap)
        # A window asked for again comes back also by the index.
        make = body(self.dk, 'static NvnRange *range_make(')
        self.assertLess(make.index('e->dying = false;'), make.index('for (e = h->ranges;'))
        free = body(self.dk, 'static bool fine_free(uint32_t slot, NvnPoolHost *h, NvnRange *e)\n{')
        self.assertLess(free.index('win_unindex('), free.index('dkMemBlockDestroy('))
        # The packer looks for a block being made after it marked the chunk.
        pack = (ROOT / 'src/runtime/pack.c').read_text(encoding='utf-8')
        commit = body(pack, 'bool o2n_pack_commit(uint64_t chunk, uint64_t hash)\n{')
        self.assertLess(commit.index('bit_clr(c->bitmap'), commit.index('__ATOMIC_SEQ_CST'))
        self.assertLess(commit.index('__ATOMIC_SEQ_CST'), commit.index('o2n_nvn_pack_held('))


if __name__ == '__main__':
    unittest.main()
