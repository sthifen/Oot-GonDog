/* o2n_fg_plan and o2n_fg_sent/seen/lead (o2n/fpsblock.h) against a display of
   60 refreshes the code does not see: pictures go forward in even steps, the
   display seldom has to show one twice, and the caps hold. */
#include "o2n/fpsblock.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int run(double base, double jitter, uint32_t most, int32_t cap, double rate, double uneven, double again)
{
    const double P = 16.675;
    O2nFgPace s = {0};
    O2nFgPlan p;
    O2nFgScreen d = {0};
    bool known = false;
    float lead = 0.0f;
    double t = 1000.0, fr = 0.0, last_up = 0.0, last_at = -1.0, sum = 0.0, sq = 0.0, first = 0.0, ups[8] = {0};
    uint32_t n = 0, rep = 0, u = 0;
    srand(3);
    for (int i = 0; i < 5000; i++) {
        const double x = rand() / (double)RAND_MAX;
        const double w = base + jitter * (x * 2.0 - 1.0) + (i % 33 == 7 ? base * 0.35 : 0.0);
        t += w;
        const double done = t + base;
        o2n_fg_plan(&s, most, cap, i > 0, (float)w, 0.0f, 2, known, lead, &p);
        if (p.n > most || p.hold < cap) {
            printf("%u pictures of %u, hold %d under %d\n", p.n, most, p.hold, cap);
            return 1;
        }
        known = p.n && d.free > 0.0;
        lead = known ? o2n_fg_lead(&d, done, p.at[0], p.span) : 0.0f;
        for (uint32_t j = 0; j < (p.n ? p.n : 1u); j++) {
            const double at = p.n ? i - 1 + (double)p.at[j] : i;
            const double from = fr > done ? fr : done, up = ceil((from - 7.0) / P - 1e-6) * P + 7.0;
            uint32_t left = 0;
            d.grid = d.grid > 0.0 ? d.grid : done;
            (void)o2n_fg_sent(&d, done, p.hold);
            ups[u++ % 8u] = up;
            for (uint32_t z = 0; z < 8u; z++) {
                left += ups[z] > done;
            }
            o2n_fg_seen(&d, done, left);
            if (i > 300) {
                if (at < last_at) {
                    puts("went back");
                    return 2;
                }
                const double v = (at - last_at) / (up - last_up) * base;
                sum += v;
                sq += v * v;
                first = n++ ? first : up;
                rep += up > fr + 1.0;
            }
            last_up = up;
            last_at = at;
            fr = up + p.hold * P;
        }
    }
    const double secs = (last_up - first) / 1000.0, m = sum / n, dev = sqrt(sq / n - m * m) / m;
    if (fabs(n / secs - rate) > rate * 0.03 || dev > uneven || rep / secs > again) {
        printf("base %.0f most %u cap %d: %.1f a second (not %.0f), uneven %.3f, again %.2f a second\n",
               base, most, cap, n / secs, rate, dev, rep / secs);
        return 3;
    }
    return 0;
}

int main(void)
{
    static const double k[][2] = {{62, 8}, {50, 8}, {45, 8}, {40, 6}, {62, 16}};
    for (uint32_t i = 0; i < 5; i++) {
        if (run(k[i][0], k[i][1], 4, 1, 60, 0.08, 0.6) || run(k[i][0], k[i][1], 4, 2, 30, 0.08, 0.5)) {
            return 1;
        }
    }
    if (run(62, 8, 2, 1, 30, 0.08, 0.5) || o2n_fg_profile(0) || o2n_fg_profile(5)->made != 3 ||
        !o2n_fg_profile(6)->real || o2n_fg_profile(6)->made != 2 ||
        o2n_fg_profile(99) != o2n_fg_profile(8) || o2n_fg_profile(7)->net != 1 || o2n_fg_profile(8)->net != 2 || o2n_fg_profile(7)->real || run(62, 8, 3, 2, 30, 0.08, 0.5) ||
        run(75, 8, 3, 2, 30, 0.08, 0.5) || run(88, 6, 3, 2, 30, 0.1, 0.6)) {
        return 2;
    }
    puts("fg hold passed");
    return 0;
}
