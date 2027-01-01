// rapidos_check [segundos|ver|deshacer]: hace los shaders rápidos de sdmc:/switch/ounce2nx/games/oot-test; con segundos, pausa a ese tiempo.
#include <chrono>
#include <cstdio>
#include <thread>
#include "core.hpp"
#include "rapidos.hpp"
namespace plat { void sleep_ms(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); } }
int main(int c, char** v) {
    const char* n[] = {"desconocido", "falta algo del juego", "poca memoria", "lista", "a medias", "PUESTOS", "otros completos"};
    std::string g = "sdmc:/switch/ounce2nx/games/oot-test", e;
    auto i = rapidos::check(g);
    const bool rest = getenv("RESTO"); // también los que van después
    printf("estado: %s, propios %d, faltan %u de %u, los demas %u\n", n[i.state], i.own, i.need, i.total, i.rest);
    if (c > 1 && std::string(v[1]) == "deshacer") { printf("%d %s\n", rapidos::undo(g, e), e.c_str()); return 0; }
    if (c > 1 && std::string(v[1]) == "ver") return 0;
    std::atomic<uint64_t> d{0}, t{0}; std::atomic<bool> stop{false}, end{false}; auto t0 = std::chrono::steady_clock::now();
    auto s = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
    std::thread w([&] { for (int k = 0; !end; k++) { if (c > 1 && s() > atof(v[1])) stop = true; if (k % 100 == 99) printf("%.0f s: %u de %u\n", s(), (unsigned)d, (unsigned)t), fflush(stdout); plat::sleep_ms(200); } });
    auto r = rapidos::run(g, d, t, stop, rest); end = true; w.join();
    printf("rc %d hechos %u sin hacer %u en %.1f s %s\n", r.rc, r.made, r.skipped, s(), r.err.c_str());
    i = rapidos::check(g); printf("estado: %s, propios %d, faltan %u, los demas %u\n", n[i.state], i.own, i.need, i.rest); return r.rc < 0;
}
