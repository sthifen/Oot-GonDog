/* o2n_fg_hold (o2n/fpsblock.h) in a loop with a display: a game whose frame
   takes `work` ms never shows slower than its work, its own interval and the
   two refreshes of a pair ask for. */
#include "o2n/fpsblock.h"
#include <stdio.h>

#define R 16.667f

static float settle(float work, int32_t want, float start)
{
    float took = start, ms = start, waited = 0.0f, sum = 0.0f;
    for (int i = 0; i < 2000; i++) {
        int32_t a, own;
        o2n_fg_hold(&took, true, ms, waited, want, &a, &own);
        float hold = (float)(a + own) * R;
        ms = work > hold ? work : hold;
        waited = ms - work;
        sum += i >= 1000 ? ms : 0.0f;
    }
    return sum / 1000.0f;
}

int main(void)
{
    for (int want = 1; want <= 3; want++) {
        for (float work = 8.0f; work < 95.0f; work += 0.5f) {
            for (float start = 10.0f; start <= 100.0f; start += 30.0f) {
                float got = settle(work, want, start);
                float least = (float)(want < 2 ? 2 : want) * R;
                float most = work > least ? work : least;
                /* Three refreshes for work just under them: made 2, own 1. */
                if (got > most + 3.5f) {
                    printf("work %.1f want %d start %.0f: %.1f ms, most %.1f\n", (double)work,
                           want, (double)start, (double)got, (double)most);
                    return 1;
                }
            }
        }
    }
    int32_t a, own;
    float took = 50.0f;
    o2n_fg_hold(&took, false, 1000.0f, 0.0f, 2, &a, &own);
    if (a != 1 || own != 1) {
        return 2;
    }
    puts("fg hold passed");
    return 0;
}
